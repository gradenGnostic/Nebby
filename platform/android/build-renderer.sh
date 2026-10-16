#!/usr/bin/env bash
# Cross-build the real TriAevum PICA/Vulkan/NRI renderer for Android.
# Mirrors upstream scripts/build-android-renderer.sh, rooted at Nebby's
# vendored snapshot. Output (git-ignored _deps) is a static
# three_ds_recomp_runtime the APK links; title/game code is NOT rebuilt
# here, so renderer/platform iteration stays fast.
set -euo pipefail
ABI="${ANDROID_ABI:-x86_64}"
HERE="$(dirname "$0")"
NDK="${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}"
BUILD="$HERE/_deps/renderer-build-$ABI"
JOBS="${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}"
[ -f "$NDK/build/cmake/android.toolchain.cmake" ] || { echo "NDK missing: $NDK"; exit 1; }
cmake -S "$HERE/renderer" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-29 \
    -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --target three_ds_recomp_runtime --parallel "$JOBS"
echo "renderer built: $BUILD (ABI $ABI)"
