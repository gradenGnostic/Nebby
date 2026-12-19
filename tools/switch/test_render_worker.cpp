#include "moon_render_worker.h"
#include "oot3d_native_pica_submission.h"
#include <atomic>
#include <cassert>
#include <future>
#include <iostream>
#include <numeric>

using Nebby::SwitchPica::MoonRenderWorker;
using namespace std::chrono_literals;

static void ordered_owned_real_snapshots() {
    MoonRenderWorker worker(4,2U<<20);
    const auto guestThread=std::this_thread::get_id();
    std::thread::id gpuThread;
    std::vector<uint64_t> serial,parallel;
    auto apply=[&](uint64_t value){
        assert(std::this_thread::get_id()!=guestThread);
        if(gpuThread==std::thread::id{})gpuThread=std::this_thread::get_id();
        assert(gpuThread==std::this_thread::get_id());parallel.push_back(value);
    };
    Oot3dNativeGame::Oot3dPicaDrawPacket guestPacket;
    for(uint64_t frame=0;frame<100;++frame) {
        // Fill -> captured draws -> transfer -> replay -> frame end. Transfers
        // synchronously fence every earlier command, never reorder late art.
        serial.push_back(10000+frame);worker.Submit([&,frame]{apply(10000+frame);});
        for(uint64_t draw=0;draw<40;++draw) {
            uint32_t value=static_cast<uint32_t>(frame*40+draw);
            guestPacket.VertexShader.Program[0]=value;
            auto submission=std::make_shared<Oot3dNativeGame::Oot3dPicaDrawSubmission>(draw,guestPacket);
            auto bytes=std::make_shared<std::vector<uint8_t>>(1024,static_cast<uint8_t>(value));
            Oot3dNativeGame::Oot3dPicaResourceSnapshot snapshot;
            snapshot.SharedBytes=bytes;submission->Resources.push_back(std::move(snapshot));
            serial.push_back(value);
            worker.Submit([&,submission,value] {
                const auto& captured=*submission;
                assert(captured.Packet.VertexShader.Program[0]==value);
                assert(captured.Resources[0].ResolvedBytes()[0]==static_cast<uint8_t>(value));
                apply(value);
            },70000);
            // Actual donor CoW storage must detach while a worker reads it.
            guestPacket.VertexShader.Program[0]=0xffffffff;
            bytes.reset();submission.reset();
        }
        serial.push_back(20000+frame);
        worker.Run([&]{apply(20000+frame);assert(serial==parallel);});
        serial.push_back(30000+frame);worker.Run([&]{apply(30000+frame);});
    }
    assert(serial==parallel);
    worker.Stop([&]{apply(40000);});assert(parallel.back()==40000);
    auto s=worker.Snapshot();assert(s.jobs==0&&s.bytes==0&&s.cancelled==0);
    assert(s.submitted==s.completed&&s.peakJobs<=4&&s.peakBytes<=2U<<20);
#ifdef NEBBY_MOON_DETAIL_PROFILE
    assert(s.barrierCalls==200&&s.barrierWaitNs>0);
#endif
}

static void bounded_backpressure_and_budget_failure() {
    MoonRenderWorker worker(2,100);
    std::promise<void> entered,release;auto gate=release.get_future().share();
    worker.Submit([&]{entered.set_value();gate.wait();},80);entered.get_future().wait();
    auto producer=std::async(std::launch::async,[&]{worker.Submit([]{},30);});
    assert(producer.wait_for(20ms)==std::future_status::timeout); // in-flight bytes stay charged
    auto s=worker.Snapshot();assert(s.bytes==80&&s.jobs==1);
    release.set_value();producer.get();worker.Run([]{});
    bool rejected=false;try{worker.Submit([]{},101);}catch(const std::length_error&){rejected=true;}
    assert(rejected);worker.Run([]{});s=worker.Snapshot();
    assert(s.peakBytes<=100&&s.peakJobs<=2&&s.producerWaitNs>0);
    worker.Stop();rejected=false;try{worker.Submit([]{});}catch(const std::runtime_error&){rejected=true;}
    assert(rejected);
    MoonRenderWorker unopened;unopened.Stop();rejected=false;
    try{unopened.Run([]{});}catch(const std::runtime_error&){rejected=true;}assert(rejected);
}

static void async_failure_discards_later_work_and_still_destroys_on_owner() {
    MoonRenderWorker worker;std::promise<void> entered,release;auto gate=release.get_future().share();
    std::thread::id owner;std::atomic<unsigned> late=0;bool destroyed=false;
    worker.Submit([&]{owner=std::this_thread::get_id();entered.set_value();gate.wait();throw std::runtime_error("GPU failed");});
    entered.get_future().wait();worker.Submit([&]{++late;});
    auto waiter=std::async(std::launch::async,[&]{
        bool failed=false;
        try{worker.Run([&]{++late;});}catch(const std::runtime_error&){failed=true;}
        assert(failed);
    });
    release.set_value();waiter.get();
    worker.Stop([&]{assert(std::this_thread::get_id()==owner);destroyed=true;});
    assert(late==0&&destroyed);auto s=worker.Snapshot();assert(!s.bytes&&!s.jobs&&s.cancelled>=1);
}

static void shutdown_never_releases_running_borrowed_references_early() {
    MoonRenderWorker worker;std::promise<void> entered,release;auto gate=release.get_future().share();
    std::atomic<bool> returned=false,finalized=false;
    auto caller=std::async(std::launch::async,[&]{
        const auto result=worker.Run([&]{entered.set_value();gate.wait();return 12345;});
        assert(result==12345);returned=true;
    });
    entered.get_future().wait();
    auto stopper=std::async(std::launch::async,[&]{worker.Stop([&]{finalized=true;});});
    assert(caller.wait_for(20ms)==std::future_status::timeout);
    assert(!returned&&!finalized);release.set_value();caller.get();stopper.get();
    assert(returned&&finalized);
}

static void cancellation_destroys_queued_inputs_before_return() {
    MoonRenderWorker worker;std::promise<void> entered,release;auto gate=release.get_future().share();
    worker.Submit([&]{entered.set_value();gate.wait();});entered.get_future().wait();
    auto owned=std::make_shared<int>(7);std::weak_ptr<int> weak=owned;
    worker.Submit([owned]{assert(*owned==7);});owned.reset();
    auto stopper=std::async(std::launch::async,[&]{worker.Stop();});
    // Stop must destroy the queued owner even while a prior command is running.
    // Verify after join rather than depending on host scheduling of Stop.
    release.set_value();stopper.get();assert(weak.expired());
}

static void cancelled_synchronous_borrow_is_destroyed_before_unwind() {
    MoonRenderWorker worker;std::promise<void> entered,release;auto gate=release.get_future().share();
    worker.Submit([&]{entered.set_value();gate.wait();});entered.get_future().wait();
    std::atomic<bool> called=false,cancelled=false;
    auto caller=std::async(std::launch::async,[&]{
        int stackValue=77;
        try{worker.Run([&]{stackValue=88;called=true;});}
        catch(const std::runtime_error&){cancelled=true;}
        assert(stackValue==77);
    });
    auto deadline=std::chrono::steady_clock::now()+2s;
    while(worker.Snapshot().jobs!=2 && std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
    assert(worker.Snapshot().jobs==2);
    auto stopper=std::async(std::launch::async,[&]{worker.Stop();});
    caller.get();assert(cancelled&&!called); // prior command is STILL running
    release.set_value();stopper.get();assert(!called&&worker.Snapshot().cancelled==1);
}

int main() {
    ordered_owned_real_snapshots();bounded_backpressure_and_budget_failure();
    async_failure_discards_later_work_and_still_destroys_on_owner();
    shutdown_never_releases_running_borrowed_references_early();
    cancellation_destroys_queued_inputs_before_return();
    cancelled_synchronous_borrow_is_destroyed_before_unwind();
    std::cout<<"render worker: owned donor snapshots/CoW, ordered fills/draws/transfers, bounded backpressure, failure/cancellation, borrowed barriers and owner-thread shutdown passed\n";
}
