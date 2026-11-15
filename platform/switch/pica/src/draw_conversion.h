// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nebby_pica.h"
#include "fast/renderer3ds/pica_render_backend.h"
#include <array>
#include <string>
namespace Nebby::SwitchPica {
struct ConvertedDraw {
    std::array<Fast::Renderer3ds::PicaVertexBindingView, NEBBY_PICA_MAX_BINDINGS> bindings;
    std::array<Fast::Renderer3ds::PicaVertexAttributeView, NEBBY_PICA_MAX_ATTRIBUTES> attributes;
    std::array<Fast::Renderer3ds::PicaTextureView, NEBBY_PICA_MAX_TEXTURES> textures;
    Fast::Renderer3ds::PicaDrawView view;
    ConvertedDraw() = default;
    ConvertedDraw(const ConvertedDraw&) = delete;
    ConvertedDraw& operator=(const ConvertedDraw&) = delete;
};
int ConvertDraw(const nebby_pica_draw_v1*, ConvertedDraw&, std::string& error);
}
