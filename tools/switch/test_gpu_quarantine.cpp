#include "nebby_gpu_completion.h"
#include "nebby_gpu_quarantine_select.h"
#include "nebby_gpu_quarantine.h"
#include "gfx_deko3d_pica_resources.h"
#include <cassert>
#include <cstdlib>
#include <iostream>

using namespace Fast::Deko3d;
using Nebby::SwitchPica::GpuCompletion;
template<class F> void rejects(F f) { bool caught=false;try { f(); } catch(const std::logic_error&) { caught=true; } assert(caught); }
void complete(unsigned slot) { NebbyQuarantineComplete(slot,NebbyQuarantineFenceToken(slot)); }
int main(int argc,char** argv) {
    using Nebby::SwitchPica::IsMoonQuarantineWorld;
    assert(IsMoonQuarantineWorld(0x18000000,0x18300000,256,512,true,true,1272,0,3));
    assert(!IsMoonQuarantineWorld(0x18000000,0x18300000,256,512,false,false,6,0,3));
    assert(!IsMoonQuarantineWorld(0x18000000,0x18300000,256,512,true,false,1272,0,3));
    assert(!IsMoonQuarantineWorld(0x18000000,0x18300000,256,512,true,true,6,0,3));
    assert(!IsMoonQuarantineWorld(0x18180000,0x18300000,128,128,true,true,1272,0,3));
    assert(!IsMoonQuarantineWorld(0x18000000,0x18300000,256,512,true,true,1272,0,0));
    // Failed/absent submission and failed fence do not authorize arena reuse.
    GpuCompletion t;
    auto a=t.begin(0);
    rejects([&]{t.complete(0,a,true);});
    rejects([&]{t.begin(0);});
    t.submitted(0);
    auto b=t.begin(1); t.submitted(1);
    rejects([&]{t.complete(0,a,false);}); assert(!t.safe(a));
    t.complete(0,a,true); assert(t.safe(a) && !t.safe(b));
    auto c=t.begin(0); assert(c!=a);
    // Out-of-order CPU retirement cannot retire the newer recording.
    t.complete(1,b,true); assert(t.safe(b) && !t.safe(c));
    t.submitted(0); rejects([&]{t.complete(0,a,true);});
    assert(!t.safe(c)); t.complete(0,c,true); assert(t.safe(c));

    // Execute the REAL quarantine implementation against a mocked GPU API.
    setenv("MOON_GPU_RESOURCE_QUARANTINE","1",1);
    const bool window=argc>1 && std::strcmp(argv[1],"--window")==0;
    const bool disabled=argc>1 && std::strcmp(argv[1],"--disabled")==0;
    if (disabled) setenv("MOON_GPU_RESOURCE_QUARANTINE","0",1);
    setenv("MOON_GPU_RESOURCE_QUARANTINE_FRAMES",window?"120":"1",1);
    Device device; PicaResources resources;
    DkImageDescriptor images[PicaResources::kMaxImages]{};
    DkSamplerDescriptor samplers[PicaResources::kMaxSamplers]{};
    NebbyQuarantineSources(images,samplers);
    NebbyQuarantineBegin(0);
    // Arbitrary alternate state key MUST arm; no v29-specific key dependency.
    NebbyQuarantineSelect(0x18000000,0x18300000,256,512,0x0123456789abcdefULL,true,true,1272,0,3);
    assert(!NebbyQuarantineBind(device)); // never start mid-frame
    NebbyQuarantineSubmit(0);
    NebbyQuarantineBegin(1);
    if (disabled) {
        assert(!NebbyQuarantineBind(device));
        MockBlock block{4096};NebbyQuarantineDestroy(&block);
        NebbyQuarantineFree(resources,7);
        assert(destroyed.count(&block) && resources.freed.count(7));
        std::cout<<"quarantine: literal 0 keeps baseline frees/binds unchanged\n";
        return 0;
    }
    if (window) {
        std::vector<std::unique_ptr<MockBlock>> blocks;
        for(unsigned i=0;i<120;++i) {
            images[7].bytes[0]=i;
            assert(NebbyQuarantineBind(device));
            blocks.push_back(std::make_unique<MockBlock>(MockBlock{4096}));
            NebbyQuarantineDestroy(blocks.back().get());
            NebbyQuarantineFree(resources,10+i);
            assert(!destroyed.count(blocks.back().get()) && !resources.freed.count(10+i));
            unsigned slot=(i+1)%2;
            NebbyQuarantineSubmit(slot);
            complete(1-slot);
            NebbyQuarantineBegin(1-slot);
            if(i) assert(destroyed.count(blocks[i-1].get()) && resources.freed.count(9+i));
        }
        assert(!NebbyQuarantineBind(device));
        NebbyQuarantineSubmit(1);complete(0);NebbyQuarantineBegin(0);
        for(const auto& block:blocks) assert(destroyed.count(block.get()));
        assert(resources.freed.size()==120);
        std::cout<<"quarantine: 120-frame bounded window, resource churn, two-slot retention and full drain passed\n";
        return 0;
    }
    if (argc>1) {
        MockBlock large{300U<<20};
        NebbyQuarantineDestroy(&large);
        assert(!NebbyQuarantineHealthy() && !destroyed.count(&large));
        bool stopped=false;
        try { NebbyQuarantineBind(device); } catch(const std::runtime_error&) { stopped=true; }
        assert(stopped);
        // Models the EXISTING shutdown queue-idle completion, not a new wait.
        NebbyQuarantineDrain(); assert(destroyed.count(&large));
        std::cout<<"quarantine: budget failure latches rendering stop, preserves GPU allocations, shutdown drains safely\n";
        return 0;
    }
    images[7].bytes[0]=21; samplers[2].bytes[0]=31;
    assert(NebbyQuarantineBind(device));
    auto oldImages=boundImages,oldSamplers=boundSamplers;
    MockBlock image{4096},target{8192},staging{16384};
    NebbyQuarantineDestroy(&image);
    NebbyQuarantineDestroy(&target);
    NebbyQuarantineFree(resources,7);
    assert(destroyed.empty() && resources.freed.empty());
    // Descriptor source mutation must not alter a recorded generation.
    images[7].bytes[0]=22;samplers[2].bytes[0]=32;
    assert(NebbyQuarantineBind(device));
    assert(boundImages!=oldImages && boundSamplers!=oldSamplers);
    assert(reinterpret_cast<DkImageDescriptor*>(oldImages)[7].bytes[0]==21);
    assert(reinterpret_cast<DkSamplerDescriptor*>(oldSamplers)[2].bytes[0]==31);
    auto same=boundImages; assert(!NebbyQuarantineBind(device) && boundImages==same);
    NebbyQuarantineSubmit(1);
    complete(0); NebbyQuarantineBegin(0);
    assert(destroyed.empty() && resources.freed.empty()); // other slot != selected fence
    NebbyQuarantineDestroy(&staging); // retirement during drain also protected
    NebbyQuarantineSubmit(0);
    complete(1); NebbyQuarantineBegin(1);
    assert(destroyed.count(&image) && destroyed.count(&target));
    assert(!destroyed.count(&staging) && resources.freed.count(7));
    // ID 7 can now denote a NEW generation, never before old completion.
    resources.freed.erase(7);
    NebbyQuarantineFree(resources,7); assert(resources.freed.count(7));
    NebbyQuarantineSubmit(1);
    complete(0); NebbyQuarantineBegin(0);
    assert(destroyed.count(&staging));
    assert(!NebbyQuarantineBind(device));
    // Churn across many generations: no accidental token/slot equivalence.
    GpuCompletion churn;
    for(unsigned n=0;n<10000;++n) {
        auto slot=n%2;auto token=churn.begin(slot);churn.submitted(slot);
        assert(!churn.safe(token));churn.complete(slot,token,true);assert(churn.safe(token));
    }
    std::cout<<"quarantine: real descriptor snapshots, dependency retention, completion, recycled IDs, failed fences/submissions and 10000 generations passed\n";
}
