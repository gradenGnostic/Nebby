cmake_minimum_required(VERSION 3.24)
project(NebbySwitchPica LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
  message(FATAL_ERROR "Use devkitPro's Switch.cmake toolchain (tools/switch/build_pica.sh)")
endif()
set(NEBBY_PICA_DONOR "/tmp/nebby-switch-refs/TriAevum-Switch" CACHE PATH "Read-only pinned TriAevum checkout")
set(NEBBY_PICA_DONOR_COMMIT "80ca0c240b41e432b2c815459fd1d1aa48727aa8")
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${NEBBY_PICA_DONOR}" rev-parse HEAD
  OUTPUT_VARIABLE donor_head OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT donor_head STREQUAL NEBBY_PICA_DONOR_COMMIT)
  message(FATAL_ERROR "TriAevum HEAD ${donor_head}; expected ${NEBBY_PICA_DONOR_COMMIT}")
endif()
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${NEBBY_PICA_DONOR}" diff --quiet HEAD -- runtime/three_ds_recomp
  RESULT_VARIABLE donor_dirty)
if(NOT donor_dirty EQUAL 0)
  message(FATAL_ERROR "Donor runtime has local changes; refusing an unpinned build")
endif()

include(FetchContent)
# Exactly the ImGui revision requested by this donor, with its public ABI
# configuration supplied locally instead of patching either source checkout.
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG 4806a1924ff6181180bf5e4b8b79ab4394118875)
FetchContent_MakeAvailable(imgui)
FetchContent_Declare(json GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG 9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(json)
set(stb_dir "${CMAKE_BINARY_DIR}/_deps/stb")
file(MAKE_DIRECTORY "${stb_dir}")
file(DOWNLOAD
  "https://raw.githubusercontent.com/nothings/stb/0bc88af4de5fb022db643c2d8e549a0927749354/stb_image.h"
  "${stb_dir}/stb_image.h"
  EXPECTED_HASH SHA256=c54b15a689e6a1f32c75e2ec23afa442e3e0e37e894b73c1974d08679b20dd5c
  TLS_VERIFY ON)
find_package(ZLIB REQUIRED)
option(NEBBY_PICA_OOT_GRASS "Enable title-specific OoT grass enhancement" OFF)
if(NEBBY_PICA_OOT_GRASS)
  message(FATAL_ERROR "This isolated target contains no OoT grass extension; keep NEBBY_PICA_OOT_GRASS=OFF")
endif()
add_library(nebby_switch_pica_imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp" "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp" "${imgui_SOURCE_DIR}/imgui_widgets.cpp")
target_include_directories(nebby_switch_pica_imgui PUBLIC
  "${imgui_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_definitions(nebby_switch_pica_imgui PUBLIC
  IMGUI_USER_CONFIG="nebby_pica_imgui_config.h" IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
set(runtime "${NEBBY_PICA_DONOR}/runtime/three_ds_recomp")
set(backend "${runtime}/src/fast/backends")
add_library(nebby_switch_pica STATIC
  src/host_services.cpp src/stb_image.c src/transfer_conversion.cpp src/draw_conversion.cpp src/c_api.cpp src/gpu_quarantine.cpp
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d.cpp"
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d_device.cpp"
  "${backend}/gfx_deko3d_shaders.cpp"
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d_pica_resources.cpp"
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d_pica_targets.cpp"
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d_pica_draw.cpp"
  "${CMAKE_BINARY_DIR}/generated/gfx_deko3d_ui.cpp"
  "${backend}/gfx_deko3d_selection.cpp"
  "${runtime}/src/fast/oot3d/pica_texture_decode.cpp"
  "${runtime}/src/fast/oot3d/azahar_texture_pack.cpp"
  "${runtime}/src/fast/oot3d/azahar_pbr_materials.cpp"
  "${runtime}/src/fast/renderer3ds/pica_gl_shader_dialect.cpp")
target_compile_features(nebby_switch_pica PUBLIC cxx_std_20)
target_include_directories(nebby_switch_pica PUBLIC
  "${runtime}/include" "${imgui_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE "${runtime}/src" "${backend}" "${stb_dir}" "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(nebby_switch_pica PUBLIC
  IMGUI_USER_CONFIG="nebby_pica_imgui_config.h" IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
target_compile_options(nebby_switch_pica PUBLIC
  -include "${CMAKE_CURRENT_SOURCE_DIR}/include/nebby_pica_imgui_config.h")
target_compile_options(nebby_switch_pica PRIVATE -Wall -Wextra -ffunction-sections -fdata-sections)
find_library(NEBBY_DEKO3D_LIBRARY deko3d HINTS "${DEVKITPRO}/libnx/lib" REQUIRED)
target_link_libraries(nebby_switch_pica PUBLIC nebby_switch_pica_imgui "${NEBBY_DEKO3D_LIBRARY}" ZLIB::ZLIB
  PRIVATE nlohmann_json::nlohmann_json)
# A real final link, retaining every renderer object (and all its vtable methods),
# rather than letting --gc-sections hide unresolved mandatory services.
add_executable(nebby_pica_link_smoke src/link_smoke.c)
set_target_properties(nebby_pica_link_smoke PROPERTIES LINKER_LANGUAGE CXX SUFFIX ".elf")
target_link_libraries(nebby_pica_link_smoke PRIVATE
  -Wl,--whole-archive nebby_switch_pica -Wl,--no-whole-archive)
target_link_options(nebby_pica_link_smoke PRIVATE
  -Wl,--no-gc-sections "-Wl,-Map,${CMAKE_BINARY_DIR}/nebby_pica_link_smoke.map")
nx_generate_nacp(OUTPUT "${CMAKE_BINARY_DIR}/nebby_pica_link_smoke.nacp"
  NAME "Nebby PICA Link Reference" AUTHOR "Nebby contributors" VERSION "0.1.0")
nx_create_nro(nebby_pica_link_smoke NOICON
  NACP "${CMAKE_BINARY_DIR}/nebby_pica_link_smoke.nacp"
  OUTPUT "${CMAKE_BINARY_DIR}/nebby_pica_link_smoke.nro")
add_custom_target(nebby_pica_reference DEPENDS nebby_pica_link_smoke_nro)
get_target_property(pica_sources nebby_switch_pica SOURCES)
file(WRITE "${CMAKE_BINARY_DIR}/source-manifest.txt"
  "TriAevum ${donor_head}\nImGui 4806a1924ff6181180bf5e4b8b79ab4394118875\nJSON 9cca280a4d0ccf0c08f47a99aa71d1b0e52f8d03\nstb 0bc88af4de5fb022db643c2d8e549a0927749354\nOoT grass: disabled\n")
foreach(source IN LISTS pica_sources)
  if(NOT IS_ABSOLUTE "${source}")
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
  endif()
  file(SHA256 "${source}" source_hash)
  file(APPEND "${CMAKE_BINARY_DIR}/source-manifest.txt" "${source_hash}  ${source}\n")
endforeach()

# ---------------------------------------------------------------------------
# Moon deko3d frontend: real PICA parser + plan resolver + submission bridge,
# feeding the validated C ABI above. Static library for the NRO.
get_filename_component(NEBBY_WORK "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(PICA "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/native_pica_frontend")
set(NATIVE "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/native_game_runtime")
set(CTR "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/source_native_runtime")
set(DONOR_RT "${NEBBY_WORK}/workspace/tools/external/triaevum/runtime/three_ds_recomp")
set(NEBBY_JSON_INCLUDE "${CMAKE_BINARY_DIR}/_deps/json-src/include" CACHE PATH "nlohmann json headers")
set(MOON_ADAPTER "${NEBBY_WORK}/workspace/static-recomp-work/native-renderer/moon_adapter")
add_library(nebby_switch_moon_frontend STATIC
  "${CMAKE_CURRENT_SOURCE_DIR}/../frontend/moon_deko_frontend.cpp"
  "${MOON_ADAPTER}/moon_pica_draw_submission.cpp"
  "${PICA}/oot3d_native_pica_draw_state.cpp"
  "${CMAKE_BINARY_DIR}/generated/oot3d_native_pica_submission.cpp"
  "${CTR}/oot3d_ctr_pica_backend.cpp"
  "${PICA}/oot3d_native_pica_frontend.cpp"
  "${PICA}/oot3d_native_pica_fragment_lighting_gen.cpp"
  "${PICA}/oot3d_native_pica_fragment_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_proctex.cpp"
  "${PICA}/oot3d_native_pica_program_descriptor.cpp"
  "${PICA}/oot3d_native_pica_shader_gen.cpp"
  "${PICA}/oot3d_native_pica_transfer.cpp"
  "${NATIVE}/oot3d_native_pica_vulkan_plan.cpp"
  "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/third_party/azahar_pica/video_core/shader/generator/glsl_shader_decompiler.cpp"
  "${DONOR_RT}/src/fast/oot3d/pica_fragment_lighting.cpp"
  "${DONOR_RT}/src/fast/renderer3ds/pica_tev_program.cpp"
  "/tmp/nebby-switch-refs/SwitchWakerHD/runtime/third_party/fmt/src/format.cc")
target_compile_features(nebby_switch_moon_frontend PUBLIC cxx_std_20)
target_include_directories(nebby_switch_moon_frontend PRIVATE
  "${PICA}" "${NATIVE}" "${CTR}" "${DONOR_RT}/include" "${CMAKE_CURRENT_SOURCE_DIR}/include"
  "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/native_a32_runtime/upstream"
  "${NEBBY_WORK}/workspace/tools/external/triaevum/tools/oot3d/third_party/azahar_pica" "${NEBBY_JSON_INCLUDE}" "${MOON_ADAPTER}/include" "/tmp/nebby-switch-refs/SwitchWakerHD/runtime/third_party/fmt/include")
target_compile_options(nebby_switch_moon_frontend PRIVATE -O2 -ffunction-sections -fdata-sections)
target_link_libraries(nebby_switch_moon_frontend PUBLIC nebby_switch_pica)
