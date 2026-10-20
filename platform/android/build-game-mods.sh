#!/usr/bin/env bash
# Refresh only the owned mod/input shims in an already built Android archive.
# Generated game objects are retained; a fresh checkout needs build-game.sh first.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
CODE_DIR="${CODE_DIR:-$REPO/data/builds/0004000000175E00/recomp/35dcbae1554b911e0402c196fbce12f2f394075f01ee5c1bc3d24fdcca1ecb0f/code}"
NDK_BIN="${NDK_BIN:-${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}/toolchains/llvm/prebuilt/linux-x86_64/bin}"
MN="$REPO/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native"
CAM="$REPO/mods/modern-camera"
TMP="$(mktemp -d /tmp/nebby-android-shims.XXXXXX)"
trap 'rm -rf "$TMP"' EXIT
case "${ANDROID_ABI:-all}" in
 arm64-v8a) ABIS=(arm64-v8a);; x86_64) ABIS=(x86_64);; all) ABIS=(arm64-v8a x86_64);; *) exit 1;;
esac
for abi in "${ABIS[@]}"; do
 triple=aarch64-linux-android
 [[ "$abi" != x86_64 ]] || triple=x86_64-linux-android
 cc="$NDK_BIN/${triple}29-clang"
 cxx="$NDK_BIN/${triple}29-clang++"
 archive="$HERE/game-libs/$abi/librecomp_android.a"
 test -f "$archive"
 out="$TMP/$abi";mkdir -p "$out"
 flags=(-O2 -ffp-contract=off -fno-math-errno -fPIC -I"$CODE_DIR")
 for name in scene_projection ui_projection battle_ui; do
  "$cc" "${flags[@]}" -c "$MN/$name.c" -o "$out/$name.o"
 done
 "$cxx" "${flags[@]}" -std=c++20 -fno-exceptions -fno-rtti \
  -I"$REPO/workspace/tools/external/triaevum/runtime/three_ds_recomp/include" \
  -c "$MN/scene_projection_policy.cpp" -o "$out/scene_projection_policy.o"
 "$cc" "${flags[@]}" -c "$CAM/core/modern_camera.c" -o "$out/modern_camera_core.o"
 "$cc" "${flags[@]}" -c "$CAM/adapters/moon/camera_probe.c" -o "$out/modern_camera_probe.o"
 cp "$archive" "$out/librecomp_android.a"
 "$NDK_BIN/llvm-ar" d "$out/librecomp_android.a" ui_projection_probe.o
 "$NDK_BIN/llvm-ar" rcs "$out/librecomp_android.a" "$out"/*.o
 mv "$out/librecomp_android.a" "$archive"
 echo "Updated Android mod shims: $abi"
done
