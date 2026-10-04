#!/usr/bin/env bash
set -euo pipefail
android_root="$(cd "$(dirname "$0")" && pwd)"
moon_root="${POKEMOON_WORKSPACE:-$(dirname "$(dirname "$android_root")")/pokemonMoondecomp}"
ndk_root="${ANDROID_NDK_HOME:-${ANDROID_HOME:-$HOME/Android/Sdk}/ndk/27.2.12479018}"
compiler="$ndk_root/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang"
archiver="$ndk_root/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar"
source_root="$moon_root/static-recomp-work/native-input/pokemoon-recomp-native/code"
output_root="$android_root/titles/pokemon_moon/arm64"
test -x "$compiler"
test -f "$source_root/recomp.h"
mkdir -p "$output_root/objects" "$android_root/build/logs"
export compiler source_root output_root
# Cross-compile existing generated code; never regenerate or modify desktop objects.
find "$source_root" -maxdepth 1 -name '*.c' -print0 |
 xargs -0 -P "${NEBBY_BUILD_JOBS:-2}" -I '{}' bash -c '
 source_file="$1"; object="$output_root/objects/$(basename "${source_file%.c}").o"
 if [[ ! -f "$object" || "$source_file" -nt "$object" || "$source_root/recomp.h" -nt "$object" ]]; then
  "$compiler" -O1 -fPIC -ffunction-sections -fdata-sections -I "$source_root" -c "$source_file" -o "$object"
 fi' _ '{}'
"$compiler" -O2 -fPIC -I "$source_root" -I "$moon_root/static-recomp-work/native-input/overrides" -c \
 "$android_root/runtime/bridge/input_registration.c" \
 -o "$output_root/objects/native_input.o"
"$archiver" rcs "$output_root/librecomp.a" "$output_root"/objects/*.o
printf 'Android ARM64 archive: %s\n' "$output_root/librecomp.a"
