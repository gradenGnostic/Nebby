#pragma once
#include <cstdint>
namespace Nebby::SwitchPica {
struct ConversionCacheStats {
    uint64_t shaderHits=0, shaderMisses=0, indexHits=0, indexMisses=0;
};
inline thread_local ConversionCacheStats conversionCacheStats;
}
