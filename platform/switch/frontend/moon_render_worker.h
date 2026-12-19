#pragma once
// One ordered owner of plan construction and all deko3d operations. Jobs must
// own their inputs. Run() is the ONLY API that permits borrowed references:
// it does not return until its callable has finished or been destroyed.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#ifdef __SWITCH__
extern "C" {
#include <switch/kernel/thread.h>
#include <switch/result.h>
}
// Keep Horizon svc declarations out of the guest CTR service translation unit.
extern "C" int moon_render_allowed_core(void);
#else
#include <thread>
#endif

namespace Nebby::SwitchPica {
class MoonRenderWorker final {
public:
    struct Stats {
        uint64_t submitted=0, completed=0, cancelled=0, producerWaitNs=0;
        uint64_t busyNs=0, idleNs=0, wakes=0;
        size_t jobs=0, bytes=0, peakJobs=0, peakBytes=0;
        int core=-1;
#ifdef NEBBY_MOON_DETAIL_PROFILE
        uint64_t barrierWaitNs=0,barrierCalls=0;
#endif
    };
    explicit MoonRenderWorker(size_t maxJobs=16, size_t maxBytes=64U<<20)
        : maxJobs_(maxJobs), maxBytes_(maxBytes) {
        if(!maxJobs || !maxBytes)throw std::invalid_argument("render worker empty budget");
    }
    ~MoonRenderWorker(){Stop();}
    MoonRenderWorker(const MoonRenderWorker&)=delete;
    MoonRenderWorker& operator=(const MoonRenderWorker&)=delete;

    uint64_t Submit(std::function<void()> work,size_t bytes=0) {
        if(bytes>maxBytes_)throw std::length_error("render snapshot exceeds worker byte budget");
        Start();
        std::unique_lock lock(mutex_);
        CheckOpen();
        if(stats_.jobs==maxJobs_ || bytes>maxBytes_-stats_.bytes) {
            const auto begin=Clock::now();
            progress_.wait(lock,[&]{return failure_||stopping_ ||
                (stats_.jobs<maxJobs_ && bytes<=maxBytes_-stats_.bytes);});
            stats_.producerWaitNs+=Since(begin);CheckOpen();
        }
        const uint64_t ticket=stats_.submitted+1;
        queue_.push_back({ticket,bytes,std::move(work)});
        stats_.submitted=ticket;++stats_.jobs;stats_.bytes+=bytes;
        stats_.peakJobs=std::max(stats_.peakJobs,stats_.jobs);
        stats_.peakBytes=std::max(stats_.peakBytes,stats_.bytes);
        if(waiting_){++stats_.wakes;work_.notify_one();}
        return ticket;
    }
    void Wait(uint64_t ticket) {
#ifdef NEBBY_MOON_DETAIL_PROFILE
        const auto begin=Clock::now();
#endif
        std::unique_lock lock(mutex_);
        progress_.wait(lock,[&]{return stats_.completed>=ticket ||
            ((failure_||stopping_) && running_!=ticket);});
#ifdef NEBBY_MOON_DETAIL_PROFILE
        stats_.barrierWaitNs+=Since(begin);++stats_.barrierCalls;
#endif
        if(stats_.completed>=ticket)return;
        if(failure_)std::rethrow_exception(failure_);
        throw std::runtime_error("render command cancelled by shutdown");
    }
    template<class Function> auto Run(Function&& function) {
        using Result=std::invoke_result_t<Function>;
        // A queued reference must be destroyed before Wait can report failure
        // or cancellation, even when Stop races a RUNNING synchronous command.
        if constexpr(std::is_void_v<Result>) {
            Wait(Submit([&]{function();}));
        } else {
            static_assert(!std::is_reference_v<Result>);
            std::optional<Result> result;
            Wait(Submit([&]{result.emplace(function());}));
            return std::move(*result);
        }
    }
    Stats Snapshot() const {std::lock_guard lock(mutex_);return stats_;}

    // Discard queued work, finish the single running command, then destroy
    // GPU resources on their owning thread and join. No detach, no late draws.
    void Stop(std::function<void()> final={}) noexcept {
        std::lock_guard life(lifecycle_);
        if(!started_){std::lock_guard lock(mutex_);stopping_=true;return;}
        {
            std::lock_guard lock(mutex_);
            stopping_=true;CancelQueued();final_=std::move(final);
            work_.notify_all();progress_.notify_all();
        }
#ifdef __SWITCH__
        threadWaitForExit(&thread_);threadClose(&thread_);
#else
        thread_.join();
#endif
        started_=false;
    }
private:
    using Clock=std::chrono::steady_clock;
    static uint64_t Since(Clock::time_point begin) {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
    }
    struct Entry {uint64_t ticket;size_t bytes;std::function<void()> work;};
    void CheckOpen() const {
        if(failure_)std::rethrow_exception(failure_);
        if(stopping_)throw std::runtime_error("render worker stopped");
    }
    void Start() {
        std::lock_guard life(lifecycle_);
        if(started_)return;
        {std::lock_guard lock(mutex_);CheckOpen();}
#ifdef __SWITCH__
        const int core=moon_render_allowed_core();
        if(core<0)
            throw std::runtime_error("render worker cannot query process cores");
        Result rc=threadCreate(&thread_,[](void* self){static_cast<MoonRenderWorker*>(self)->Loop();},
                               this,nullptr,1U<<20,0x2d,core);
        if(R_FAILED(rc))throw std::runtime_error("render worker threadCreate failed");
        rc=threadStart(&thread_);
        if(R_FAILED(rc)){threadClose(&thread_);throw std::runtime_error("render worker threadStart failed");}
        {std::lock_guard lock(mutex_);stats_.core=core;}
#else
        thread_=std::thread([this]{Loop();});
#endif
        started_=true;
    }
    void CancelQueued() { // mutex held; running payload stays charged until done
        for(const auto& entry:queue_){--stats_.jobs;stats_.bytes-=entry.bytes;++stats_.cancelled;}
        queue_.clear();
    }
    void Loop() noexcept {
        for(;;) {
            Entry entry;
            {
                std::unique_lock lock(mutex_);
                if(!stopping_ && queue_.empty()) {
                    const auto begin=Clock::now();waiting_=true;
                    work_.wait(lock,[&]{return stopping_||!queue_.empty();});
                    waiting_=false;stats_.idleNs+=Since(begin);
                }
                if(stopping_)break;
                entry=std::move(queue_.front());queue_.pop_front();running_=entry.ticket;
            }
            const auto begin=Clock::now();std::exception_ptr error;
            try{entry.work();}catch(...){error=std::current_exception();}
            entry.work={}; // release inputs/references BEFORE acknowledging
            {
                std::lock_guard lock(mutex_);
                stats_.busyNs+=Since(begin);--stats_.jobs;stats_.bytes-=entry.bytes;running_=0;
                if(error){failure_=error;CancelQueued();}
                else stats_.completed=entry.ticket;
                progress_.notify_all();
            }
        }
        try{if(final_)final_();}catch(...){} // join is mandatory even after GPU failure
        final_={};
    }
    const size_t maxJobs_,maxBytes_;
    mutable std::mutex mutex_;
    std::mutex lifecycle_;
    std::condition_variable work_,progress_;
    std::deque<Entry> queue_;
    std::exception_ptr failure_;
    std::function<void()> final_;
    uint64_t running_=0;
    Stats stats_;
    bool started_=false,stopping_=false,waiting_=false;
#ifdef __SWITCH__
    Thread thread_{};
#else
    std::thread thread_;
#endif
};
} // namespace Nebby::SwitchPica
