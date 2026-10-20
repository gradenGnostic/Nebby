// Android input shell for the exact same single-screen policy used on PC.
#include "moon_single_screen.h"
#include <algorithm>
#include <cmath>

extern "C" void moon_android_layout(uint32_t mode) noexcept {
    MoonSingleScreen::DebugDual = mode == 1;
    MoonSingleScreen::ManualPanel = mode == 2;
}
extern "C" uint64_t moon_android_layout_mode() noexcept {
    return MoonSingleScreen::Current();
}
extern "C" void moon_android_touch(float x, float y, uint32_t down) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y)) { down = 0; x = y = 0; }
    const auto window = MoonSingleScreen::WindowId.load();
    const auto width = MoonSingleScreen::WindowWidth.load();
    const auto height = MoonSingleScreen::WindowHeight.load();
    const int px = int(std::clamp(x, 0.f, 1.f) * float(width ? width-1 : 0));
    const int py = int(std::clamp(y, 0.f, 1.f) * float(height ? height-1 : 0));
    const bool wasDown = MoonSingleScreen::MouseDown.load();
    MoonSingleScreen::MouseWindow = window;
    MoonSingleScreen::MouseX = px;
    MoonSingleScreen::MouseY = py;
    MoonSingleScreen::MouseDown = down != 0;
    if (bool(down) != wasDown) {
        SDL_Event event{};
        event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
        event.button.windowID = window;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = px; event.button.y = py;
        MoonSingleScreen::Event(nullptr, &event);
    }
}
