cmake_minimum_required(VERSION 3.26)
project(NebbyNativePica LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_C_STANDARD 23)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
find_package(SDL2 REQUIRED)
get_filename_component(WORK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(DONOR "${WORK_ROOT}/tools/external/triaevum")
set(NEBBY_VENDOR "${WORK_ROOT}/static-recomp-work/native-renderer/vendor")
# Packaged fallback: use vendored Vulkan headers when the system SDK
# (e.g. Arch without vulkan-headers) provides libvulkan but no vulkan.h.
# FindVulkan honours the Vulkan_INCLUDE_DIR cache hint.
if((NOT DEFINED Vulkan_INCLUDE_DIR OR "${Vulkan_INCLUDE_DIR}" STREQUAL "" OR "${Vulkan_INCLUDE_DIR}" MATCHES "NOTFOUND") AND EXISTS "${NEBBY_VENDOR}/vulkan_headers/include/vulkan/vulkan.h")
  set(Vulkan_INCLUDE_DIR "${NEBBY_VENDOR}/vulkan_headers/include" CACHE PATH "Packaged Vulkan headers fallback")
endif()
find_package(Vulkan REQUIRED)

if(EXISTS "${NEBBY_VENDOR}/stb/stb_image.h")
  set(THREE_DS_RECOMP_STB_SOURCE_DIR "${NEBBY_VENDOR}/stb" CACHE PATH "Packaged pinned STB source" FORCE)
endif()
if(EXISTS "${NEBBY_VENDOR}/nri/CMakeLists.txt")
  set(THREE_DS_RECOMP_NRI_SOURCE_DIR "${NEBBY_VENDOR}/nri" CACHE PATH "Packaged patched NRI source" FORCE)
endif()

foreach(DEPENDENCY IN ITEMS prism imgui monocypher threadpool vma vulkan_headers)
  string(TOUPPER "${DEPENDENCY}" DEPENDENCY_UPPER)
  if(EXISTS "${NEBBY_VENDOR}/${DEPENDENCY}")
    set(FETCHCONTENT_SOURCE_DIR_${DEPENDENCY_UPPER} "${NEBBY_VENDOR}/${DEPENDENCY}" CACHE PATH "Packaged renderer dependency" FORCE)
  endif()
endforeach()
set(THREE_DS_RECOMP_ENABLE_VULKAN ON CACHE BOOL "Canonical Vulkan backend")
set(THREE_DS_RECOMP_ENABLE_NRI ON CACHE BOOL "NRI native backend")
set(THREE_DS_RECOMP_ENABLE_CACAO ON CACHE BOOL "Enable CACAO ambience occlusion" FORCE)
set(THREE_DS_RECOMP_ENABLE_SSSR OFF CACHE BOOL "No optional reflections" FORCE)
set(THREE_DS_RECOMP_ENABLE_NRI_UPSCALER_SDKS OFF CACHE BOOL "Native fidelity only" FORCE)
set(THREE_DS_RECOMP_ENABLE_D3D12_NGX_PROVIDER OFF CACHE BOOL "Vulkan only" FORCE)
set(NRI_ENABLE_NGX_SDK OFF CACHE BOOL "No optional DLSS SDK" FORCE)
set(NRI_ENABLE_NIS_SDK OFF CACHE BOOL "No optional upscale SDK" FORCE)
set(NRI_ENABLE_SHADERMAKE OFF CACHE BOOL "Use canonical shaderc path" FORCE)
set(NRI_ENABLE_D3D11_SUPPORT OFF CACHE BOOL "Canonical Vulkan backend only" FORCE)
set(NRI_ENABLE_D3D12_SUPPORT OFF CACHE BOOL "Canonical Vulkan backend only" FORCE)
set(NRI_ENABLE_NVTX_SUPPORT OFF CACHE BOOL "No optional profiler runtime" FORCE)
add_compile_definitions(CONTROLLERBUTTONS_T=uint32_t ENABLE_OOT3D_VULKAN)
add_subdirectory("${DONOR}/runtime/triaevum_module" triaevum_module)
add_subdirectory("${DONOR}/runtime/three_ds_recomp" three_ds_recomp_runtime)
set(PICA "${DONOR}/tools/oot3d/native_pica_frontend")
set(NATIVE "${DONOR}/tools/oot3d/native_game_runtime")
set(CTR "${DONOR}/tools/oot3d/source_native_runtime")
add_library(moon_triaevum_frontend_native SHARED
  "${WORK_ROOT}/static-recomp-work/native-renderer/moon_adapter/moon_triaevum_frontend.cpp"
  "${WORK_ROOT}/static-recomp-work/native-renderer/moon_adapter/moon_pica_draw_submission.cpp"
  "${PICA}/oot3d_native_pica_draw_state.cpp"
  "${NATIVE}/oot3d_native_pica_submission.cpp"
  "${CTR}/oot3d_ctr_pica_backend.cpp"
  "${PICA}/oot3d_native_pica_frontend.cpp"
  "${PICA}/oot3d_native_pica_fragment_lighting_gen.cpp"
  "${PICA}/oot3d_native_pica_fragment_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_proctex.cpp"
  "${PICA}/oot3d_native_pica_program_descriptor.cpp"
  "${PICA}/oot3d_native_pica_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_transfer.cpp"
  "${NATIVE}/oot3d_native_pica_vulkan_plan.cpp"
  "${DONOR}/tools/oot3d/third_party/azahar_pica/video_core/shader/generator/glsl_shader_decompiler.cpp")
target_include_directories(moon_triaevum_frontend_native PRIVATE
  "${PICA}" "${NATIVE}" "${CTR}" "${DONOR}/runtime/three_ds_recomp/include"
  "${DONOR}/tools/oot3d/native_a32_runtime/upstream"
  "${DONOR}/tools/oot3d/third_party/azahar_pica")
target_compile_options(moon_triaevum_frontend_native PRIVATE -ffunction-sections -fdata-sections)
set_source_files_properties("${NATIVE}/oot3d_native_pica_submission.cpp" "${NATIVE}/oot3d_native_pica_vulkan_plan.cpp" "${PICA}/oot3d_native_pica_transfer.cpp" PROPERTIES COMPILE_OPTIONS "-fvisibility=hidden")
target_link_options(moon_triaevum_frontend_native PRIVATE -Wl,--gc-sections -Wl,--no-undefined)
target_link_libraries(moon_triaevum_frontend_native PRIVATE three_ds_recomp_runtime SDL2::SDL2 Vulkan::Vulkan)
if(WIN32)
  set_property(SOURCE "${PICA}/oot3d_native_pica_transfer.cpp" APPEND PROPERTY COMPILE_DEFINITIONS TRIAEVUM_PICA_EXTERNAL_MEMORY_ONLY)
  target_link_libraries(moon_triaevum_frontend_native PRIVATE dbghelp ksuser)
  target_sources(moon_triaevum_frontend_native PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/moon_frontend.def")
  target_link_options(moon_triaevum_frontend_native PRIVATE -Wl,--exclude-all-symbols)
  set_target_properties(moon_triaevum_frontend_native PROPERTIES PREFIX "" WINDOWS_EXPORT_ALL_SYMBOLS OFF RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
  target_compile_definitions(moon_triaevum_frontend_native PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# Focused host lifecycle probe: no game content, window, or Vulkan device.
add_executable(moon_renderer_lifecycle_tests EXCLUDE_FROM_ALL moon_renderer_lifecycle_tests.cpp)
target_link_libraries(moon_renderer_lifecycle_tests PRIVATE three_ds_recomp_runtime)
if(WIN32)
  target_compile_definitions(moon_renderer_lifecycle_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(moon_renderer_lifecycle_tests PRIVATE dbghelp ksuser)
  target_link_libraries(moon_renderer_lifecycle_tests PRIVATE "$<LINK_GROUP:RESCAN,SDL2::SDL2main,SDL2::SDL2>")
endif()
enable_testing()
add_test(NAME moon_renderer_lifecycle COMMAND moon_renderer_lifecycle_tests)
set_tests_properties(moon_renderer_lifecycle PROPERTIES TIMEOUT 15)

add_executable(nri_destroy_lifetime_tests EXCLUDE_FROM_ALL nri_destroy_lifetime_tests.cpp)
target_compile_definitions(nri_destroy_lifetime_tests PRIVATE
  NRI_ENABLE_D3D11_SUPPORT=0 NRI_ENABLE_D3D12_SUPPORT=0 NRI_ENABLE_VK_SUPPORT=0)
target_include_directories(nri_destroy_lifetime_tests PRIVATE
  "${NEBBY_VENDOR}/nri/Include" "${NEBBY_VENDOR}/nri/Source/Shared"
  "${NEBBY_VENDOR}/vulkan_headers/include")
if(WIN32)
  target_compile_definitions(nri_destroy_lifetime_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nri_destroy_lifetime COMMAND nri_destroy_lifetime_tests)
