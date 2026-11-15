#pragma once
#include <array>
#include <cstdint>
namespace Nebby::SwitchPica {
inline constexpr std::array<uint8_t,4> DepthStencilRgba(uint32_t depth, uint8_t stencil) {
    return {stencil,uint8_t(depth>>16),uint8_t(depth>>8),uint8_t(depth)};
}
inline constexpr bool ExactAlias(uint32_t address,uint32_t source,uint32_t width,uint32_t height,
                                uint32_t sourceWidth,uint32_t sourceHeight,uint8_t textureFormat,
                                uint8_t sourceFormat,uint8_t maxMip,bool depth) {
    return source && address==source && width && height && width==sourceWidth && height==sourceHeight &&
           textureFormat==0 && sourceFormat==(depth?3:0) && maxMip==0;
}
}
