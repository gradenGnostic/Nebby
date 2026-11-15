#pragma once
#include <cstdint>
namespace Fast::Deko3d {
// Low-frequency accumulators for the 2 s host report. Single render thread.
inline uint64_t NebbyConvertNs = 0;
inline uint64_t NebbyPrepareNs = 0;
inline uint64_t NebbyRecordNs = 0;
}
