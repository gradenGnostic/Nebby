// SPDX-License-Identifier: GPL-3.0-or-later
#include "nebby_pica_transfer_alias.h"
#include <cassert>
#include <cstdio>
using Nebby::SwitchPica::TiledTransferRow;
int main() {
    using Nebby::SwitchPica::TransferHostY;
    assert(TransferHostY(512, 112, 400) == 0);
    assert(TransferHostY(512, 192, 320) == 0);
    assert(TransferHostY(512, 0, 400) == 112);
    assert(!TransferHostY(512, 193, 320));
    assert(!TransferHostY(512, 0xffffffff, 400));
    assert(TiledTransferRow(0x18000000, 0x1801c000, 256, 512, 4, 0, 256, 400, 0x1004) == 112);
    assert(TiledTransferRow(0x18000000, 0x18030000, 256, 512, 4, 0, 256, 320, 0x1004) == 192);
    assert(!TiledTransferRow(0x18000000, 0x18030000, 256, 512, 4, 0, 256, 321, 0x1004));
    assert(!TiledTransferRow(0x18000000, 0x1801c004, 256, 512, 4, 0, 256, 400, 0x1004));
    assert(!TiledTransferRow(0x18000000, 0x1801c000, 256, 512, 4, 0, 128, 400, 0x1004));
    assert(!TiledTransferRow(0x18000000, 0x1801c000, 256, 512, 4, 0, 256, 400, 0x1006));
    assert(!TiledTransferRow(0x18000000, 0x1801c000, 256, 512, 4, 0, 256, 400, 0x1104));
    assert(!TiledTransferRow(0x18000000, 0x17ffffff, 256, 512, 4, 0, 256, 400, 0x1004));
    assert(!TiledTransferRow(0x18000000, 0x1801c000, 256, 512, 4, 0, 256, 400, 0x02001004));
    // RGB8 and RGB565 use their own guest byte pitches, not RGBA8's pitch.
    assert(TiledTransferRow(0x18000000, 0x18015000, 256, 512, 3, 1, 256, 400, 0x1104) == 112);
    assert(TiledTransferRow(0x18000000, 0x1800e000, 256, 512, 2, 2, 256, 400, 0x1204) == 112);
    assert(!TiledTransferRow(0, 0xffffffff, 256, 512, 4, 0, 256, 400, 0x1004));
    std::puts("tile-row transfer aliases: Moon top/bottom, formats, extents and invalid layouts passed");
}
