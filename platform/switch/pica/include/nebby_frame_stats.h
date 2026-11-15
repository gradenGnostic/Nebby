#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
namespace Nebby::SwitchPica {
// CPU intervals between completed frontend presentations, not display refreshes.
// Fixed storage, no per-frame allocation or I/O. Report at most every 10 seconds.
struct FrameStats {
    struct Summary { size_t samples; double fps, medianMs, p99Ms, low1Fps, maxMs; };
    std::array<double,1024> times{};
    size_t count=0;
    double total=0;
    bool Add(double ms) {
        if (!(ms>0) || !std::isfinite(ms)) return false;
        times[count++]=ms; total+=ms;
        return total>=10000 || count==times.size();
    }
    Summary Take() {
        if (!count) return {};
        std::sort(times.begin(),times.begin()+count);
        const double median=(times[(count-1)/2]+times[count/2])*0.5;
        const size_t worst=(count+99)/100;
        double tail=0;
        for (size_t i=count-worst;i<count;++i) tail+=times[i];
        Summary result{count,1000*count/total,median,times[(99*count+99)/100-1],1000*worst/tail,times[count-1]};
        count=0;total=0;
        return result;
    }
};
}
