cmake_minimum_required(VERSION 3.24)
project(NebbySwitchServices LANGUAGES C CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "NintendoSwitch")
  message(FATAL_ERROR "Use tools/switch/build_services.py and devkitPro's Switch toolchain")
endif()
set(CMAKE_CXX_STANDARD 20)
get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(work "${root}/workspace")
set(donor "${work}/tools/external/triaevum/tools/oot3d/source_native_runtime")
set(module "${work}/tools/external/triaevum/runtime/triaevum_module")
set(stage "${work}/static-recomp-work/nativeization/stage1-gsp")
add_library(ctr_native_memory STATIC
  "${stage}/ctr_native_memory.cpp" "${CMAKE_BINARY_DIR}/generated/oot3d_guest_address_space.cpp")
add_library(ctr_native_filesystem STATIC
  "${work}/static-recomp-work/native-filesystem/bridge/ctr_native_filesystem.cpp"
  "${CMAKE_BINARY_DIR}/generated/rooted_filesystem_backend.cpp")
add_library(ctr_native_gsp STATIC
  "${CMAKE_BINARY_DIR}/generated/ctr_native_gsp.cpp"
  "${module}/src/sha256.cpp"
  "${donor}/oot3d_ctr_dsp_service.cpp" "${donor}/oot3d_ctr_config_service.cpp"
  "${donor}/oot3d_ctr_apt_service.cpp" "${donor}/oot3d_ctr_ndm_service.cpp"
  "${donor}/oot3d_ctr_hid_service.cpp" "${donor}/oot3d_ctr_hid_producer.cpp"
  "${donor}/../native_game_runtime/oot3d_native_a32_dsp_hle.cpp"
  "${donor}/../third_party/azahar_audio/audio_core/codec.cpp"
  "${donor}/../third_party/azahar_audio/audio_core/interpolate.cpp"
  "${donor}/../third_party/azahar_audio/audio_core/hle/filter.cpp"
  "${donor}/../third_party/azahar_audio/audio_core/hle/mixers.cpp"
  "${donor}/../third_party/azahar_audio/audio_core/hle/source.cpp"
  "${CMAKE_BINARY_DIR}/generated/oot3d_ctr_gsp_service.cpp" "${CMAKE_BINARY_DIR}/generated/oot3d_ctr_ipc_router.cpp"
  "${donor}/oot3d_ctr_host_services.cpp"
  # Host services' ExitCurrentSourceThread requires this donor. Its unsupported
  # Windows-only stack operations retain their original errors/abort behavior.
  "${donor}/oot3d_source_execution_stack.cpp"
  "${donor}/oot3d_source_data_bindings.cpp" "${donor}/oot3d_source_function_registry.cpp")
target_compile_options(ctr_native_gsp PRIVATE
  -include "${CMAKE_CURRENT_SOURCE_DIR}/guest_svc_names.h")
set_source_files_properties("${CMAKE_BINARY_DIR}/generated/ctr_native_gsp.cpp"
  PROPERTIES COMPILE_DEFINITIONS NEBBY_CTR_WITH_LIBNX)
foreach(target ctr_native_memory ctr_native_filesystem ctr_native_gsp)
  target_include_directories(${target} PRIVATE "${donor}" "${module}/include"
    "${work}/tools/external/triaevum/tools/ctr_services"
    "${work}/static-recomp-work/nativeization/remove-zakuro/stage1-services"
    "${donor}/../native_game_runtime" "${donor}/../third_party/azahar_audio"
    "${CMAKE_BINARY_DIR}/deps")
  target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
endforeach()
add_executable(nebby_services_link_smoke link_smoke.cpp)
set_target_properties(nebby_services_link_smoke PROPERTIES SUFFIX ".elf")
target_link_libraries(nebby_services_link_smoke PRIVATE -Wl,--whole-archive
  ctr_native_gsp ctr_native_memory ctr_native_filesystem -Wl,--no-whole-archive)
target_link_options(nebby_services_link_smoke PRIVATE -Wl,--no-gc-sections
  "-Wl,-Map,${CMAKE_BINARY_DIR}/nebby_services_link_smoke.map")
add_custom_command(TARGET nebby_services_link_smoke POST_BUILD
  COMMAND "${NX_ELF2NRO_EXE}" "$<TARGET_FILE:nebby_services_link_smoke>"
    "${CMAKE_BINARY_DIR}/nebby_services_link_smoke.nro")
# Record all actual compilation inputs without editing or copying donor licenses.
file(WRITE "${CMAKE_BINARY_DIR}/source-manifest.txt" "Current Nebby CTR service donors; see transformations.json for isolated adaptations.\n")
foreach(target ctr_native_memory ctr_native_filesystem ctr_native_gsp)
  get_target_property(sources ${target} SOURCES)
  foreach(source IN LISTS sources)
    file(SHA256 "${source}" hash)
    file(APPEND "${CMAKE_BINARY_DIR}/source-manifest.txt" "${hash}  ${source}\n")
  endforeach()
endforeach()
