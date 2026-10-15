cmake_minimum_required(VERSION 3.22)
project(moon_android LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_library(LOG_LIB log REQUIRED)
find_library(ANDROID_LIB android REQUIRED)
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

target_link_libraries(
    moon_android
    PRIVATE
    ${LOG_LIB}
    ${ANDROID_LIB}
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
