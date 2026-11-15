#include "nebby_canonical_depth_policy.h"
#include "nebby_canonical_depth_impl.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
using namespace Nebby::SwitchPica;
using namespace Fast::Deko3d;
int main() {
    DepthAliasView main{0,0x18000000,0x18300000,256,512,3,512,1024};
    auto alias=main;alias.color=0x18100000;
    assert(DepthAliasBytes(main)==0x80000 && CanShareMoonDepth(main,alias));
    auto partial=alias;partial.width=128;partial.height=128;partial.hostWidth=256;partial.hostHeight=256;
    assert(DepthAliasOverlap(main,partial) && !CanShareMoonDepth(main,partial));
    auto moved=alias;moved.address+=0x100;assert(DepthAliasOverlap(main,moved) && !CanShareMoonDepth(main,moved));
    moved.address=main.address+DepthAliasBytes(main);assert(!DepthAliasOverlap(main,moved));
    auto ns=alias;ns.nameSpace=1;assert(!DepthAliasOverlap(main,ns) && !CanShareMoonDepth(main,ns));
    auto format=alias;format.format=0;assert(DepthAliasBytes(format)==0x40000 && !CanShareMoonDepth(main,format));
    auto scale=alias;scale.hostWidth=256;assert(!CanShareMoonDepth(main,scale));
    auto invalid=alias;invalid.width=0xffffffff;assert(DepthAliasBytes(invalid)==0 && !DepthAliasOverlap(main,invalid));
    invalid.format=1;invalid.width=256;assert(DepthAliasBytes(invalid)==0);
    // Real runtime invalidation helper: every shared image generation sees
    // writes/clears, while independent/incompatible views are not fabricated.
    PicaTargets targets;targets.items.resize(3);
    for(unsigned n=0;n<3;++n) {auto& t=targets.items[n].second;t.Id=n+1;t.Version=10;t.DepthStencil.address=n==2?0x2000:0x1000;}
    auto& a=targets.items[0].second;auto& b=targets.items[1].second;auto& small=targets.items[2].second;
    setenv("MOON_CANONICAL_DEPTH","0",1);NebbyDepthWritten(targets,a,"draw",1);assert(b.Version==10);
    setenv("MOON_CANONICAL_DEPTH","1",1);
    ++a.Version;NebbyDepthWritten(targets,a,"draw",2);assert(a.Version==11 && b.Version==11 && small.Version==10);
    ++b.Version;NebbyDepthWritten(targets,b,"guest-fill",3);assert(a.Version==12 && b.Version==12 && small.Version==10);
    ++a.Version;NebbyDepthWritten(targets,a,"explicit-clear",4);assert(a.Version==13 && b.Version==13 && small.Version==10);
    std::cout<<"canonical depth: compatible ranges, partial overlap, incompatible views, namespaces, scale, formats and shared generation invalidation passed\n";
}
