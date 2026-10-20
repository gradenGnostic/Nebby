// SDL3 Android entry boundary. The game/runtime logic remains in Nemo.
#include <cstdio>
#include <exception>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <unistd.h>
#include <jni.h>
#include <SDL3/SDL.h>
#include <android/log.h>
extern int nemo_runtime_main(int, char**);
extern "C" JNIEXPORT void JNICALL
Java_com_nebby_moon_VioletGameActivity_nativeInput(JNIEnv*, jobject, jint buttons,
    jfloat x, jfloat y, jfloat rx, jfloat ry) {
    // Match the canonical Nemo keyboard bindings; SDL's queue is thread-safe.
    constexpr SDL_Scancode keys[]{SDL_SCANCODE_X, SDL_SCANCODE_Z,
        SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_LEFT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_E,
        SDL_SCANCODE_Q, SDL_SCANCODE_C, SDL_SCANCODE_V,
        SDL_SCANCODE_1, SDL_SCANCODE_3,
        SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S,
        SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_I, SDL_SCANCODE_K};
    unsigned state = static_cast<unsigned>(buttons) & 0x3fff;
    if (x < -.25f) state |= 1u << 14;
    if (x > .25f) state |= 1u << 15;
    if (y > .25f) state |= 1u << 16;
    if (y < -.25f) state |= 1u << 17;
    if (rx < -.25f) state |= 1u << 18;
    if (rx > .25f) state |= 1u << 19;
    if (ry > .25f) state |= 1u << 20;
    if (ry < -.25f) state |= 1u << 21;
    static unsigned previous = 0;
    if (!SDL_WasInit(SDL_INIT_EVENTS)) return;
    for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        if (!((state ^ previous) & (1u << i))) continue;
        SDL_Event event{};
        event.type = (state & (1u << i)) ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = keys[i];
        event.key.down = (state & (1u << i)) != 0;
        SDL_PushEvent(&event);
    }
    previous = state;
}
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc, char** argv) {
    try {
        if (argc >= 3 && std::strcmp(argv[1], "--nebby-root") == 0) {
            setenv("NEMO_ANDROID_ROOT", argv[2], 1);
            std::filesystem::create_directories(argv[2]);
            const auto log = std::filesystem::path(argv[2]) / "nemo-boot.log";
            const int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd >= 0) {
                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                close(fd);
                setvbuf(stdout, nullptr, _IOLBF, 0);
            }
            for (int i = 1; i + 2 < argc; ++i) argv[i] = argv[i + 2];
            argc -= 2;
            argv[argc] = nullptr;
        }
        return nemo_runtime_main(argc, argv);
    }
    catch (const std::exception& error) {
        __android_log_print(ANDROID_LOG_ERROR,"NebbyNemo","Runtime failed: %s",error.what());
        return 1;
    }
}
