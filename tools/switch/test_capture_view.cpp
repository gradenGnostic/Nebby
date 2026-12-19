// Original Nebby fixture. PICA register facts cross-checked against the pinned
// donor's oot3d_native_pica_submission_tests.cpp, not a product code import.
#include "nebby_scoped_guest_view.h"
#include "nebby_command_cache.h"
#include "moon_render_worker.h"
#include "oot3d_native_pica_submission.h"
#include <cassert>
#include <cstring>
#include <future>
#include <iostream>
#include <chrono>

using namespace Nebby::SwitchPica;
using namespace Oot3dNativeGame;
extern "C" void moon_queue_begin_command();
struct Guest {
    std::vector<uint8_t> bytes=std::vector<uint8_t>(8192);
    size_t calls=0;
    static const uint8_t* View(void* context,uint32_t address,size_t size){
        auto& g=*static_cast<Guest*>(context);++g.calls;
        if(address<0x20000000||uint64_t(address-0x20000000)+size>g.bytes.size())return nullptr;
        return g.bytes.data()+(address-0x20000000);
    }
};
static void scopes(){
    Guest a,b;
    assert(!ScopedGuestView::Read(&a,0x20000000,1));
    {ScopedGuestView scope(&a,Guest::View);
        assert(ScopedGuestView::Read(&a,0x20000000,1)==a.bytes.data());
        assert(!ScopedGuestView::Read(&b,0x20000000,1));
        assert(!ScopedGuestView::Read(&a,0xffffffff,2));
        assert(!ScopedGuestView::Read(&a,0x20000000,0));
        assert(!ScopedGuestView::Read(&a,0x20000000,65U<<20));
        auto future=std::async(std::launch::async,[&]{return ScopedGuestView::Read(&a,0x20000000,1);});
        assert(!future.get()); // A worker cannot borrow the guest producer's view.
        try{ScopedGuestView nested(&b,Guest::View);assert(ScopedGuestView::Read(&b,0x20000000,1));throw 1;}catch(int){}
        assert(ScopedGuestView::Read(&a,0x20000000,1));
    }
    assert(!ScopedGuestView::Read(&a,0x20000000,1));
}
static Oot3dPicaDrawPacket packet(){
    Oot3dPicaDrawPacket p{};p.Indexed=true;
    for(auto [reg,value]:std::initializer_list<std::pair<unsigned,uint32_t>>{
        {0x200,0x04000000},{0x201,3},{0x202,0},{0x203,0x100},{0x205,0x10040000},
        {0x227,0x80},{0x228,3},{0x11d,0x04000040},
        {0x080,1},{0x082,(8<<16)|8},{0x085,0x04000140},{0x08e,0}})p.Registers[reg]=value;
    return p;
}
static void actual_capture_equivalence(){
    Guest g;CommandReadCache cache;uint64_t epoch=1;
    auto memory=[&](bool direct){return Oot3dPicaPhysicalMemoryView({{0,0,uint64_t{1}<<32}},
        [&,direct](uint32_t address,size_t size)->std::span<const uint8_t>{
            if(direct){if(auto* data=ScopedGuestView::Read(&g,address,size))return {data,size};}
            return cache.View(address,size,[&](uint32_t a,uint8_t* output,size_t n){
                auto* data=Guest::View(&g,a,n);if(!data)return false;std::memcpy(output,data,n);return true;});
        },[&](uint32_t,size_t)->std::optional<uint64_t>{return epoch;});};
    Oot3dNativePicaSubmissionQueue copied(memory(false)),direct(memory(true));
    MoonRenderWorker worker(4,2U<<20);
    for(unsigned frame=0;frame<100;++frame){
        ++epoch;cache.Clear();moon_queue_begin_command();
        g.bytes[0x80]=2;g.bytes[0x81]=5;g.bytes[0x82]=3;
        for(size_t i=0x100;i<g.bytes.size();++i)g.bytes[i]=uint8_t(frame+i);
        std::vector<Oot3dPicaDrawSubmission> a,b;
        {ScopedGuestView scope(&g,Guest::View);std::string error;
            assert(copied.SubmitDrawPacket(packet(),&error));copied.TakePendingDraws(a);
            assert(direct.SubmitDrawPacket(packet(),&error));direct.TakePendingDraws(b);
        }
        assert(a.size()==1&&b.size()==1&&a[0].Resources.size()==3);
        std::vector<std::vector<uint8_t>> expected;
        for(size_t i=0;i<a[0].Resources.size();++i){
            auto x=a[0].Resources[i].ResolvedBytes(),y=b[0].Resources[i].ResolvedBytes();
            assert(std::equal(x.begin(),x.end(),y.begin(),y.end()));expected.emplace_back(y.begin(),y.end());
        }
        // Guest is resumed and destroys/rewrites every source byte. Queue output
        // must still be immutable, owned and safe for an asynchronous worker.
        std::fill(g.bytes.begin(),g.bytes.end(),0xee);cache.Clear();
        auto owned=std::make_shared<std::vector<Oot3dPicaDrawSubmission>>(std::move(b));
        worker.Submit([owned,expected]{for(size_t i=0;i<expected.size();++i){
            auto bytes=(*owned)[0].Resources[i].ResolvedBytes();
            assert(std::equal(bytes.begin(),bytes.end(),expected[i].begin(),expected[i].end()));
        }},100000);
    }
    worker.Run([]{});worker.Stop();
}
static void bench(bool direct){
    Guest g;g.bytes.resize(1U<<20);CommandReadCache cache;uint64_t epoch=1;
    g.bytes[0x80]=2;g.bytes[0x81]=5;g.bytes[0x82]=3;
    Oot3dPicaPhysicalMemoryView memory({{0,0,uint64_t{1}<<32}},
        [&](uint32_t a,size_t n)->std::span<const uint8_t>{
            if(direct){if(auto* data=ScopedGuestView::Read(&g,a,n))return {data,n};}
            return cache.View(a,n,[&](uint32_t a,uint8_t* out,size_t n){auto* data=Guest::View(&g,a,n);if(!data)return false;std::memcpy(out,data,n);return true;});
        },[&](uint32_t,size_t)->std::optional<uint64_t>{return epoch;});
    Oot3dNativePicaSubmissionQueue queue(std::move(memory));auto draw=packet();draw.Registers[0x082]=(256<<16)|256;
    auto start=std::chrono::steady_clock::now();uint64_t sum=0;
    for(unsigned i=0;i<2000;++i){++epoch;cache.Clear();moon_queue_begin_command();
        ScopedGuestView scope(&g,Guest::View);std::string error;assert(queue.SubmitDrawPacket(draw,&error));
        auto draws=queue.TakePendingDraws();for(auto& r:draws[0].Resources)sum+=r.ResolvedBytes().size();
    }
    const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    std::cout<<"{\"elapsed_ns\":"<<ns<<",\"checked_resource_bytes\":"<<sum<<",\"temporary_copied_bytes\":"<<cache.copied<<"}\n";
}
int main(int argc,char** argv){if(argc>1){bench(std::string(argv[1])=="view");return 0;}
    scopes();actual_capture_equivalence();std::cout<<"capture views: scopes/thread isolation, real donor capture equivalence and immutable worker ownership passed\n";}
