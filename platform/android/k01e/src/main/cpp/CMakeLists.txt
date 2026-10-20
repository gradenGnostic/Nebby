cmake_minimum_required(VERSION 3.22)
project(moon_k01e LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ARMv7 / Android 5 GLES 3.0 host for the ASUS K01E.
#
# This target deliberately does not link Vulkan, AAudio, SDL, or the ARM64
# renderer. It links:
#   - the real 32-bit CTR engine staticlib (k01e-jni crate)
#   - TriAevum's PICA GLSL dialect translator (ES 3.00 path)
#   - EGL / GLESv3 for a genuine on-device GPU draw
#
# It is the foundation the native PICA backend will be attached to; it is not
# yet a claim that Pokémon Moon renders.

find_library(EGL_LIBRARY EGL REQUIRED)
find_library(GLES_LIBRARY GLESv3 REQUIRED)
find_library(ANDROID_LIBRARY android REQUIRED)
find_library(LOG_LIBRARY log REQUIRED)
find_library(DL_LIBRARY dl REQUIRED)

get_filename_component(NEBBY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)
set(TRIAEVUM "${NEBBY_ROOT}/workspace/tools/external/triaevum")
set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../k01e-jni/target/armv7-linux-androideabi/release")

add_library(moon_k01e SHARED
    k01e_gles.cpp
    "${TRIAEVUM}/runtime/three_ds_recomp/src/fast/renderer3ds/pica_gl_shader_dialect.cpp"
)
target_include_directories(moon_k01e PRIVATE
    "${TRIAEVUM}/runtime/three_ds_recomp/include"
)

add_library(k01e_engine STATIC IMPORTED GLOBAL)
set_target_properties(k01e_engine PROPERTIES
    IMPORTED_LOCATION "${ENGINE_DIR}/libmoon_k01e_runtime.a")

target_link_libraries(moon_k01e PRIVATE
    -Wl,--whole-archive
    k01e_engine
    -Wl,--no-whole-archive
    ${EGL_LIBRARY}
    ${GLES_LIBRARY}
    ${ANDROID_LIBRARY}
    ${LOG_LIBRARY}
    ${DL_LIBRARY}
)

target_compile_options(moon_k01e PRIVATE -Wall -Wextra -Werror=return-type)

# Adreno 320 on the K01E supports 32-bit ARM only.
set_target_properties(moon_k01e PROPERTIES
    ANDROID_ARM_MODE arm
)

add_library(k01e_game STATIC IMPORTED)
set_target_properties(k01e_game PROPERTIES IMPORTED_LOCATION
    "${NEBBY_ROOT}/platform/android/game-libs/armeabi-v7a/librecomp_android.a")
target_link_libraries(moon_k01e PRIVATE -Wl,--whole-archive k01e_game -Wl,--no-whole-archive)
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
        target_link_options(moon_k01e PRIVATE "LINKER:--wrap,${sym}")
    endforeach()
