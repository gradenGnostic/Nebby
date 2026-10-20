#!/usr/bin/env bash
# Cross-build the native CTR service libraries (GSP + filesystem) for
# Android. Packaged in the APK and dlopen'd by the engine at boot.
set -euo pipefail
ABI="${ANDROID_ABI:-x86_64}"
HERE="$(dirname "$0")"
NDK="${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}"
BUILD="$HERE/_deps/services-build-$ABI"
JOBS="${CMAKE_BUILD_PARALLEL_LEVEL:-$(nproc)}"
cmake -S "$HERE/services" -B "$BUILD" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-29 \
    -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --parallel "$JOBS"
STAGE="$HERE/_deps/staged-libs/$ABI"
mkdir -p "$STAGE"
cp "$BUILD/gsp/libctr_native_gsp.so" "$BUILD/filesystem/libctr_native_filesystem.so" "$STAGE/"
"$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded "$STAGE/libctr_native_gsp.so" "$STAGE/libctr_native_filesystem.so"
echo "services built: $BUILD (ABI $ABI)"
