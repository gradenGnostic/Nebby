cmake_minimum_required(VERSION 3.20)
project(nebby_recomp_archive LANGUAGES C)

# Consume an existing local generation without touching its Linux objects.
# All COFF objects and archives live exclusively in the CMake build tree.
set(NEBBY_RECOMP_SOURCE "" CACHE PATH "Existing generated recomp C directory")
if(NOT WIN32 OR NOT MINGW)
  message(FATAL_ERROR "Use a Windows MinGW toolchain for this COFF archive")
endif()
if(NOT IS_DIRECTORY "${NEBBY_RECOMP_SOURCE}")
  message(FATAL_ERROR "NEBBY_RECOMP_SOURCE must name existing generated code")
endif()
file(GLOB recomp_sources CONFIGURE_DEPENDS "${NEBBY_RECOMP_SOURCE}/*.c")
if(NOT recomp_sources OR NOT EXISTS "${NEBBY_RECOMP_SOURCE}/entries.c")
  message(FATAL_ERROR "Incomplete recomp generation: C sources/entries.c missing")
endif()
add_library(recomp STATIC ${recomp_sources})
target_include_directories(recomp PRIVATE "${NEBBY_RECOMP_SOURCE}")
# Match 3dsrecomp/src/compile.rs: guest floating-point must not fuse.
target_compile_options(recomp PRIVATE -O2 -ffp-contract=off -fno-math-errno -w)
set_target_properties(recomp PROPERTIES OUTPUT_NAME recomp)
