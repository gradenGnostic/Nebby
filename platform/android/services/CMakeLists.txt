cmake_minimum_required(VERSION 3.24)
project(MoonAndroidServices LANGUAGES C CXX)
# NDK builds of the native CTR service libraries the engine dlopen's at
# runtime (GSP + filesystem). nlohmann/json via FetchContent (upstream pin).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
include(FetchContent)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)
get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
add_subdirectory("${root}/workspace/static-recomp-work/nativeization/stage1-gsp" gsp)
add_subdirectory("${root}/workspace/static-recomp-work/native-filesystem" filesystem)
