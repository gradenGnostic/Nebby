#include "fast/backends/gfx_native_pica_layout.h"
#include "fast/backends/window_work_area.h"
#include <cassert>

int main() {
    const auto small=Fast::FitWindowWorkArea({40,40,1280,720},{0,0,1280,672},32,8,8,8);
    assert(small.Y>=32&&small.Y+small.Height+8<=672);
    assert(small.X>=8&&small.X+small.Width+8<=1280);
    const auto second=Fast::FitWindowWorkArea({-999,-999,1920,1080},{-1280,20,1280,680},24,4,4,4);
    assert(second.X>=-1276&&second.Y>=44);
    assert(second.Y+second.Height+4<=700);
    for (unsigned scale = 1; scale <= 4; ++scale) {
        const auto top = Fast::FitNativePicaPresentation(1280, 360,
            400.f * scale, 240.f * scale);
        auto bottom = Fast::FitNativePicaPresentation(1280, 360,
            320.f * scale, 240.f * scale);
        bottom.Y += Fast::NativePicaScreenYOffset(true, 320, 360);
        assert(top.Y >= 0 && top.Y + top.Height <= 360);
        assert(bottom.Y >= 360 && bottom.Y + bottom.Height <= 720);
        assert(Fast::NativePicaScreenYOffset(true, 400, 360) == 0);
        assert(Fast::NativePicaScreenYOffset(false, 320, 360) == 0);
    }
}
