#pragma once
#include <cstdint>
namespace Nebby::SwitchPica {
// A structural world-pass selector, NOT a unique scene identifier. Guest
// vertex state keys vary across runs and are not reliable trigger identities.
inline bool IsMoonQuarantineWorld(uint32_t color,uint32_t depth,uint32_t width,
                                  uint32_t height,bool depthTest,bool depthWrite,
                                  uint32_t vertices,uint32_t colorFormat,uint32_t depthFormat) {
    return color==0x18000000 && depth==0x18300000 && width==256 && height==512 &&
           colorFormat==0 && depthFormat==3 && depthTest && depthWrite && vertices>6;
}
}
