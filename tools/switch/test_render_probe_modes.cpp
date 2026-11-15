#include "../../platform/switch/pica/include/nebby_render_probe.h"
#include "../../platform/switch/pica/include/nebby_frame_stats.h"
#include <cassert>
#include <cmath>
#include <cstdlib>
using namespace Nebby::SwitchPica;
int main() {
    unsetenv("NEBBY_TEST_FLAG"); assert(!RenderFlag("NEBBY_TEST_FLAG"));
    setenv("NEBBY_TEST_FLAG","0",1); assert(!RenderFlag("NEBBY_TEST_FLAG"));
    setenv("NEBBY_TEST_FLAG","1",1); assert(RenderFlag("NEBBY_TEST_FLAG"));
    setenv("NEBBY_TEST_FLAG","10",1); assert(!RenderFlag("NEBBY_TEST_FLAG"));
    RenderProbeBudget budget(8,2);
    assert(budget.Claim(1,4)); assert(!budget.Claim(1,4));
    assert(!budget.Claim(2,5)); assert(budget.Claim(2,4));
    assert(!budget.Claim(3,0));
    RenderProbeSnapshots snapshots;
    unsigned char bytes[]={1,2,3};
    assert(snapshots.Copy(bytes,sizeof(bytes)));
    assert(snapshots.Bytes()==3 && snapshots.Count()==1);
    assert(!snapshots.Copy(nullptr,1));
    assert(!snapshots.Copy(bytes,12U<<20));
    assert(snapshots.Copy(nullptr,0));
    FrameStats stats;
    assert(!stats.Add(0)); assert(!stats.Add(NAN));
    for (int i=0;i<99;++i) assert(!stats.Add(1000.0/30));
    assert(!stats.Add(100));
    auto s=stats.Take();
    assert(s.samples==100 && std::abs(s.medianMs-1000.0/30)<1e-9);
    assert(s.low1Fps==10 && s.maxMs==100 && s.p99Ms==1000.0/30);
    assert(std::abs(s.fps-100000.0/3400)<1e-9);
    assert(stats.Take().samples==0);
    for (int i=0;i<199;++i) assert(!stats.Add(50));
    assert(stats.Add(50));
    assert(stats.Take().fps==20);
}
