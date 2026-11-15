// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only adapter to the separately checked-out, pinned TriAevum dialect.
#include "fast/renderer3ds/pica_gl_shader_dialect.h"
#include "fast/backends/gfx_deko3d_shader_pack.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--check-pack") {
        std::ifstream input(argv[2], std::ios::binary);
        if (!input) return 2;
        std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(input), {}};
        Fast::Deko3d::ShaderPackIndex pack;
        std::string error;
        if (!pack.Parse(std::move(bytes), &error)) {
            std::cerr << error << '\n';
            return 1;
        }
        std::cout << pack.Count() << '\n';
        return 0;
    }
    if (argc != 4 || (std::string(argv[3]) != "vert" && std::string(argv[3]) != "frag")) {
        std::cerr << "usage: moon-shader-convert canonical.glsl translated.glsl vert|frag\n";
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary);
    if (!input) return 2;
    const std::string source{std::istreambuf_iterator<char>(input), {}};
    std::string translated, error;
    if (!Fast::Renderer3ds::TranslatePicaShaderToOpenGl43(source, translated, &error)) {
        std::cerr << error << '\n';
        return 1;
    }
    std::ofstream output(argv[2], std::ios::binary);
    output.write(translated.data(), translated.size());
    const auto stage = std::string(argv[3]) == "vert"
        ? Fast::Deko3d::ShaderStage::Vertex : Fast::Deko3d::ShaderStage::Fragment;
    std::cout << std::hex << std::setfill('0') << std::setw(16)
              << Fast::Deko3d::ShaderTextKey(stage, translated) << '\n';
    return output ? 0 : 2;
}
