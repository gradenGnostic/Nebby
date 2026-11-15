// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <optional>

namespace Nebby::SwitchPica {
// Guest tiled framebuffer rows run opposite the host render image. Keep the
// two coordinate systems explicit (desktop Vulkan uses the same conversion).
inline std::optional<uint32_t> TransferHostY(uint32_t hostHeight, uint32_t rowOffset, uint32_t copyHeight) {
    if (uint64_t(rowOffset) + copyHeight > hostHeight) return {};
    return hostHeight - rowOffset - copyHeight;
}
// A tile-row-aligned rebase into an 8x8 Morton surface preserves the original
// tiled traversal. Arbitrary byte offsets do not describe a rectangular image.
inline std::optional<uint32_t> TiledTransferRow(
    uint32_t base, uint32_t address, uint32_t width, uint32_t height,
    uint32_t bytesPerPixel, uint32_t format, uint32_t inputWidth,
    uint32_t outputHeight, uint32_t flags) {
    if (!width || !height || !bytesPerPixel || address < base) return {};
    if (address == base) return 0;
    if ((flags & 2U) || inputWidth != width || ((flags >> 8U) & 7U) != format) return {};
    const uint64_t tileRowBytes = uint64_t(width) * 8U * bytesPerPixel;
    const uint64_t offset = uint64_t(address) - base;
    if (offset % tileRowBytes) return {};
    const uint64_t row = offset / tileRowBytes * 8U;
    const uint32_t scaling = (flags >> 24U) & 3U;
    if (scaling == 3U || !outputHeight) return {};
    const uint64_t rows = uint64_t(outputHeight) * (scaling == 2U ? 2U : 1U);
    if (row + rows > height) return {};
    return static_cast<uint32_t>(row);
}
}
