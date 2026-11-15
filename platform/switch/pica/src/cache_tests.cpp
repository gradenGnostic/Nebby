#include "nebby_command_cache.h"
#include "nebby_render_probe.h"
#include "nebby_gpu_alias.h"
#include <cassert>
#include <map>
#include <memory>
#include <cmath>

int main() {
    using namespace Nebby::SwitchPica;
    assert((DepthStencilRgba(0xabcdef,0x91)==std::array<uint8_t,4>{0x91,0xab,0xcd,0xef}));
    assert((DepthStencilRgba(0xffffff,0xff)==std::array<uint8_t,4>{255,255,255,255}));
    assert(ExactAlias(0x18300000,0x18300000,256,512,256,512,0,3,0,true));
    assert(!ExactAlias(0x18300020,0x18300000,256,512,256,512,0,3,0,true));
    assert(!ExactAlias(0x18300000,0x18300000,128,512,256,512,0,3,0,true));
    assert(!ExactAlias(0x18300000,0x18300000,256,512,256,512,0,2,0,true));
    assert(!ExactAlias(0x18300000,0x18300000,256,512,256,512,0,3,1,true));
    assert(ExactAlias(0x18100000,0x18100000,256,512,256,512,0,0,0,false));
    // The shader must not use floor(z*0xffffff+0.5): float rounding at
    // z==1 would overflow to 0x1000000. Check the normalized round trip.
    for(uint32_t z=0;z<=0xffffff;z+=997) {
        const float sampled=float(z)/float(0xffffff);
        assert(uint32_t(std::nearbyint(sampled*float(0xffffff)))==z);
    }
    assert(uint32_t(std::nearbyint(1.0f*float(0xffffff)))==0xffffff);
    RenderProbeBudget probes(8,2);
    assert(probes.Claim(1,4) && !probes.Claim(1,1));
    assert(!probes.Claim(2,5) && probes.Claim(2,4));
    assert(!probes.Claim(3,0));
    ValidatedCommandViews validated;
    int ownerA, ownerB, view;
    validated.Mark(&view,&ownerA,4);
    assert(validated.Contains(&view,&ownerA,4));
    assert(!validated.Contains(&view,&ownerB,4) && !validated.Contains(&view,&ownerA,8));
    validated.Clear(); assert(!validated.Contains(&view,&ownerA,4));
    CommandReadCache cache; cache.budget=8;
    uint8_t source[16]{}; unsigned calls=0;
    auto read=[&](uint32_t a,uint8_t* out,size_t n) {
        ++calls; if (a+n>sizeof(source)) return false;
        std::copy(source+a,source+a+n,out);return true;
    };
    source[0]=7;
    auto first=cache.View(0,4,read); assert(first[0]==7 && calls==1);
    assert(cache.View(0,4,read).data()==first.data() && calls==1 && cache.hits==1);
    cache.View(4,4,read); assert(cache.bytes==8 && first[0]==7);
    bool bounded=false;try { cache.View(8,1,read); } catch(const std::runtime_error&) { bounded=true; }
    assert(bounded && cache.bytes==8);
    cache.Clear();source[0]=9;assert(cache.View(0,4,read)[0]==9 && calls==3);
    assert(cache.View(16,4,read).empty() && cache.bytes==4);
    assert(cache.View(0xffffffff,4,read).empty());
    struct Entry { std::shared_ptr<std::vector<uint8_t>> data; };
    std::map<int,Entry> entries;
    auto held=std::make_shared<std::vector<uint8_t>>(4,42);
    entries[1]={held}; entries[2]={std::make_shared<std::vector<uint8_t>>(4,3)};
    auto cost=[](const auto& e){return e.data->size();};
    auto stats=TrimSnapshotCache(entries,3,4,8,2,cost);
    assert(stats.bytes==8 && stats.entries==2 && stats.evictions==1);
    assert(held->at(0)==42); // Eviction cannot invalidate a pending draw's owner.
    entries[3]={std::make_shared<std::vector<uint8_t>>(4,5)};
    stats=TrimSnapshotCache(entries,3,8,8,2,cost);
    assert(entries.count(3) && stats.bytes==8 && stats.entries==1);
    bounded=false;try { TrimSnapshotCache(entries,4,9,8,2,cost); }
    catch(const std::runtime_error&) { bounded=true; }
    assert(bounded && entries.count(3));
}
