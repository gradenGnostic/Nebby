cmake_minimum_required(VERSION 3.24)
project(MoonK01eRenderer LANGUAGES C CXX)
# Configured by build-renderer.sh with the NDK Android toolchain.
# Mirrors upstream TriAevum ports/android/renderer, rooted at Nebby's
# vendored three_ds_recomp snapshot (verified identical Android recipes).
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
add_compile_definitions(CONTROLLERBUTTONS_T=uint32_t)
set(THREE_DS_RECOMP_ENABLE_VULKAN OFF CACHE BOOL "" FORCE)
set(THREE_DS_RECOMP_ENABLE_NRI OFF CACHE BOOL "" FORCE)
set(THREE_DS_RECOMP_ENABLE_CACAO OFF CACHE BOOL "" FORCE)
set(THREE_DS_RECOMP_ENABLE_SSSR OFF CACHE BOOL "" FORCE)
# The retained compatibility backend uses GLES headers on Android, never
# desktop GL. This does not select GLES for the application: Vulkan/NRI
# remains the target.
set(USE_OPENGLES ON CACHE BOOL "" FORCE)
set(ENABLE_SCRIPTING OFF CACHE BOOL "" FORCE)
get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
add_subdirectory("${root}/workspace/tools/external/triaevum/runtime/three_ds_recomp" renderer)
add_compile_definitions(CONTROLLERBUTTONS_T=uint32_t NEBBY_PICA_GLES3)
target_compile_definitions(three_ds_recomp_runtime PRIVATE NEBBY_PICA_GLES3)

# Moon PICA frontend shared library: dlopen'd by the engine at runtime
# (PicaFrontend/HostWindow ABI). Same sources as the desktop
# runtime-project build; SDL2 comes from three_ds_recomp's Android
# FetchContent, NRI/Vulkan from the runtime above.
set(DONOR "${root}/workspace/tools/external/triaevum")
set(MOON_ADAPTER "${root}/workspace/static-recomp-work/native-renderer/moon_adapter")
set(PICA "${DONOR}/tools/oot3d/native_pica_frontend")
set(NATIVE "${DONOR}/tools/oot3d/native_game_runtime")
set(CTR "${DONOR}/tools/oot3d/source_native_runtime")
add_library(moon_triaevum_frontend SHARED
  "${CMAKE_CURRENT_SOURCE_DIR}/moon_gles_frontend.cpp"
  "${MOON_ADAPTER}/moon_pica_draw_submission.cpp"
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
target_include_directories(moon_triaevum_frontend PRIVATE
  "${MOON_ADAPTER}"
  "${PICA}" "${NATIVE}" "${CTR}" "${DONOR}/runtime/three_ds_recomp/include"
  "${DONOR}/tools/oot3d/native_a32_runtime/upstream"
  "${DONOR}/tools/oot3d/third_party/azahar_pica")
target_compile_options(moon_triaevum_frontend PRIVATE -ffunction-sections -fdata-sections)
set_source_files_properties("${NATIVE}/oot3d_native_pica_submission.cpp" "${NATIVE}/oot3d_native_pica_vulkan_plan.cpp" "${PICA}/oot3d_native_pica_transfer.cpp" PROPERTIES COMPILE_OPTIONS "-fvisibility=hidden")
target_link_options(moon_triaevum_frontend PRIVATE -Wl,--gc-sections -Wl,--no-undefined)
target_link_libraries(moon_triaevum_frontend PRIVATE three_ds_recomp_runtime SDL2::SDL2 EGL GLESv3 android log)

# API21's 32-bit stdio has no fseeko64; this renderer reads only small host
# resources. The game image is region-read separately through Rust FileExt.
target_compile_options(three_ds_recomp_runtime PRIVATE -U_FILE_OFFSET_BITS)
target_compile_definitions(moon_triaevum_frontend PRIVATE ENABLE_OOT3D_VULKAN ENABLE_OPENGL USE_OPENGLES)
