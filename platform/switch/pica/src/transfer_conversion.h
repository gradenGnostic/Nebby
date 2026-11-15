// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nebby_pica.h"
#include "fast/renderer3ds/pica_render_backend.h"
namespace Nebby::SwitchPica {
int ConvertTransfer(const nebby_pica_transfer_v1* input,
                    Fast::Renderer3ds::PicaDisplayTransferView& output);
}
