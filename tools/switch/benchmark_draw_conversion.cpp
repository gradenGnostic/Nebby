// Synthetic conversion benchmark; no guest data and no GPU or app launches.
#define main boundary_test_main
#include "../../platform/switch/pica/src/draw_tests.cpp"
#undef main
#include <chrono>
int main() {
    Fixture f;
    std::string vs(32768, 'v'), fs(8192, 'f');
    f.draw.vertex_shader_source = {vs.data(), vs.size()};
    f.draw.fragment_shader_source = {fs.data(), fs.size()};
    auto vi = R::IdentifyPicaShaderSource(vs), fi = R::IdentifyPicaShaderSource(fs);
    f.draw.vertex_source_identity = {vi.Id, vi.SecondaryHash, vi.Size};
    f.draw.fragment_source_identity = {fi.Id, fi.SecondaryHash, fi.Size};
    ConvertedDraw out;
    std::string error;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 20000; ++i)
        if (ConvertDraw(&f.draw, out, error) != NEBBY_PICA_OK) return 1;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start).count();
    std::printf("20000 synthetic draws: %.3f ms (%.3f us/draw)\n", ms, ms*1000/20000);
}
