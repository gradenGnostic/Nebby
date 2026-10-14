#include "fast/backends/gfx_native_pica_layout.h"
#include <cassert>

int main() {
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
