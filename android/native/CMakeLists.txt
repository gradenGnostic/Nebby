cmake_minimum_required(VERSION 3.30)
project(NebbyAndroidNative LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_link_options(-Wl,-z,max-page-size=16384)
get_filename_component(MOON_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../pokemonMoondecomp" ABSOLUTE)
set(TRIAEVUM_ROOT "${MOON_ROOT}/tools/external/triaevum")
add_subdirectory("${TRIAEVUM_ROOT}/ports/android/renderer" renderer)
set(PICA "${TRIAEVUM_ROOT}/tools/oot3d/native_pica_frontend")
set(GAME "${TRIAEVUM_ROOT}/tools/oot3d/native_game_runtime")
set(BRIDGE "${MOON_ROOT}/static-recomp-work/native-renderer/moon_adapter")
add_library(moon_triaevum_frontend_native SHARED
  "${BRIDGE}/moon_triaevum_frontend.cpp" "${BRIDGE}/moon_pica_draw_submission.cpp"
  "${PICA}/oot3d_native_pica_draw_state.cpp"
  "${PICA}/oot3d_native_pica_frontend.cpp"
  "${PICA}/oot3d_native_pica_fragment_lighting_gen.cpp"
  "${PICA}/oot3d_native_pica_fragment_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_proctex.cpp"
  "${PICA}/oot3d_native_pica_program_descriptor.cpp"
  "${PICA}/oot3d_native_pica_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_transfer.cpp"
  "${GAME}/oot3d_native_pica_submission.cpp"
  "${GAME}/oot3d_native_pica_vulkan_plan.cpp"
  "${TRIAEVUM_ROOT}/tools/oot3d/third_party/azahar_pica/video_core/shader/generator/glsl_shader_decompiler.cpp")
target_include_directories(moon_triaevum_frontend_native PRIVATE
  "${TRIAEVUM_ROOT}/runtime/three_ds_recomp/include" "${PICA}" "${GAME}"
  "${TRIAEVUM_ROOT}/tools/oot3d/native_a32_runtime/upstream"
  "${TRIAEVUM_ROOT}/tools/oot3d/third_party/azahar_pica")
target_compile_definitions(moon_triaevum_frontend_native PRIVATE ENABLE_OOT3D_VULKAN)
target_compile_options(moon_triaevum_frontend_native PRIVATE -ffunction-sections -fdata-sections)
set_source_files_properties("${GAME}/oot3d_native_pica_submission.cpp"
 "${GAME}/oot3d_native_pica_vulkan_plan.cpp" "${PICA}/oot3d_native_pica_transfer.cpp"
 PROPERTIES COMPILE_OPTIONS "-fvisibility=hidden")
target_link_options(moon_triaevum_frontend_native PRIVATE -Wl,--gc-sections -Wl,--no-undefined -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384)
target_link_libraries(moon_triaevum_frontend_native PRIVATE three_ds_recomp_runtime SDL2::SDL2 vulkan)
add_subdirectory("${MOON_ROOT}/static-recomp-work/native-filesystem" filesystem)
