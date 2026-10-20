cmake_minimum_required(VERSION 3.22)
project(moon_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_library(LOG_LIB log REQUIRED)
find_library(ANDROID_LIB android REQUIRED)
find_library(AAUDIO_LIB aaudio REQUIRED)
find_package(Vulkan REQUIRED)

# Native Android platform layer for the Moon static recompilation.
#
# Reused upstream runtime code stays in the workspace (TriAevum PICA frontend,
# CTR kernel/services in ../.../remove-zakuro/runtime). This library is only
# the Android boundary: lifecycle, ANativeWindow Vulkan surface, touchscreen /
# controller HID mapping, app-private storage and the dev-only CXI pointer.
# No emulator, no game bytes, no keys are linked or bundled here.
add_library(
    moon_android
    SHARED
    moon_android_platform.cpp
)

target_include_directories(
    moon_android
    PRIVATE
    ${Vulkan_INCLUDE_DIRS}
)

# Real native CTR engine (Rust staticlib, built by build-engine.sh for both
# Android targets). Linked whole-archive so the engine's JNI entry points
# survive --gc-sections; they are resolved dynamically by the JVM.
set(MOON_ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../runtime-jni/target")
add_library(moon_engine STATIC IMPORTED GLOBAL)
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set_target_properties(moon_engine PROPERTIES IMPORTED_LOCATION
        "${MOON_ENGINE_DIR}/aarch64-linux-android/release/libmoon_android_runtime.a")
else()
    set_target_properties(moon_engine PROPERTIES IMPORTED_LOCATION
        "${MOON_ENGINE_DIR}/x86_64-linux-android/release/libmoon_android_runtime.a")
endif()

# Recompiled game code (user's own dump, built by build-game.sh from the
# desktop recomp cache; git-ignored). Exports `recomp_abi`, which flips the
# boot-report linkage gate in moon_android_platform.cpp. Absent on fresh
# checkouts: the build keeps working as platform-self-test in that case.
set(MOON_GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../game-libs")
add_library(moon_game STATIC IMPORTED GLOBAL)
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set(MOON_GAME_LIB "${MOON_GAME_DIR}/arm64-v8a/librecomp_android.a")
else()
    set(MOON_GAME_LIB "${MOON_GAME_DIR}/x86_64/librecomp_android.a")
endif()
if(EXISTS "${MOON_GAME_LIB}")
    set_target_properties(moon_game PROPERTIES IMPORTED_LOCATION "${MOON_GAME_LIB}")
    set(MOON_GAME_WHOLE moon_game)
    # Desktop parity interposition (mirrors moon-native/build.rs): the game
    # archive references these through --wrap so the shims in the archive
    # (input sync, scene projection, UI probe, camera) take effect.
    set(MOON_GAME_WRAPS
        override_0x00498930 override_0x004989E4 override_0x001049C8 f_00346C98
        override_0x004983E8 override_0x0049868C override_0x0049869C
        override_0x00498704 override_0x00498720 override_0x00498730
        override_0x00498754 override_0x00498F08 override_0x001049F8
        override_0x00498F40 override_0x00498F90 override_0x00498FD8
        f_004A3F38 f_00359BE0 f_00359DB0 f_003113F4 f_00350018
        f_001091B0 f_002A79B8 f_002A0850 f_002A0900
        f_002E6C68 f_002E6D24 f_0030B5D0
        f_0040D03C f_0040D2F8 f_004A3CF4 f_004A5674 f_0036C140
        m040_f_000338B0 m040_f_0005BCD0 m040_f_00035DEC m040_f_0006FC94)
    foreach(sym IN LISTS MOON_GAME_WRAPS)
        target_link_options(moon_android PRIVATE "LINKER:--wrap,${sym}")
    endforeach()
else()
    message(STATUS "moon_game absent (${MOON_GAME_LIB}); platform-self-test only")
    set(MOON_GAME_WHOLE "")
endif()

# SDL2 (prebuilt in _deps): the bootstrap resolves SDL_AndroidGetJNIEnv
# and SDL_AndroidGetActivity for NDK context init on SDL's thread.
add_library(sdl2_android SHARED IMPORTED GLOBAL)
if(ANDROID_ABI STREQUAL "arm64-v8a")
    set_target_properties(sdl2_android PROPERTIES IMPORTED_LOCATION
        "${MOON_ANDROID_DEPS_DIR}/sdl-libs/arm64-v8a/libSDL2.so")
else()
    set_target_properties(sdl2_android PROPERTIES IMPORTED_LOCATION
        "${MOON_ANDROID_DEPS_DIR}/sdl-libs/x86_64/libSDL2.so")
endif()

target_link_libraries(
    moon_android
    PRIVATE
    -Wl,--whole-archive
    moon_engine
    ${MOON_GAME_WHOLE}
    -Wl,--no-whole-archive
    sdl2_android
    ${LOG_LIB}
    ${ANDROID_LIB}
    ${AAUDIO_LIB}
    Vulkan::Vulkan
)

target_compile_options(
    moon_android
    PRIVATE
    -Wall -Wextra -Werror=return-type
    -ffunction-sections -fdata-sections
)
target_link_options(
    moon_android
    PRIVATE
    -Wl,--gc-sections
)
