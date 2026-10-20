#!/usr/bin/env bash
# Isolated API21 / ARMv7 build. No changes to the ARM64 application build.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
NDK="${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}"
NDK_BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
export CARGO_TARGET_ARMV7_LINUX_ANDROIDEABI_LINKER="$NDK_BIN/armv7a-linux-androideabi21-clang"
export RUSTFLAGS="-C relocation-model=pic"
cargo build --manifest-path "$HERE/k01e-jni/Cargo.toml" --offline --release --target armv7-linux-androideabi
COMMON=(-G Ninja "-DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake"
    -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release)
CACHE=()
# Reuse already downloaded, pinned sources; do not share compiled ABI artifacts.
for source in "$HERE"/_deps/renderer-build-arm64-v8a/_deps/*-src; do
    [ -d "$source" ] || continue
    name="$(basename "$source" -src)"
    CACHE+=("-DFETCHCONTENT_SOURCE_DIR_${name^^}=$source")
done
cmake -S "$HERE/k01e-frontend" -B "$HERE/_deps/k01e-renderer-build" "${COMMON[@]}" "${CACHE[@]}"
cmake --build "$HERE/_deps/k01e-renderer-build" --target moon_triaevum_frontend --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-4}"
cmake -S "$HERE/services" -B "$HERE/_deps/k01e-services-build" "${COMMON[@]}" \
    "-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=$HERE/_deps/services-build-arm64-v8a/_deps/nlohmann_json-src"
cmake --build "$HERE/_deps/k01e-services-build" --target ctr_native_gsp ctr_native_filesystem --parallel 2
STAGE="$HERE/_deps/k01e-libs/armeabi-v7a"
mkdir -p "$STAGE"
cp "$HERE/_deps/k01e-renderer-build/libmoon_triaevum_frontend.so" \
    "$HERE/_deps/k01e-renderer-build/_deps/sdl2-build/libSDL2.so" \
    "$HERE/_deps/k01e-services-build/gsp/libctr_native_gsp.so" \
    "$HERE/_deps/k01e-services-build/filesystem/libctr_native_filesystem.so" "$STAGE/"
"$NDK_BIN/llvm-strip" --strip-unneeded "$STAGE"/*.so
JAVA_HOME="${JAVA_HOME:-/usr/lib/jvm/java-17-openjdk}" ANDROID_HOME="${ANDROID_HOME:-/opt/android-sdk}" \
    /opt/gradle/gradle-8.10/bin/gradle -p "$HERE" :k01e:assembleDebug --offline --max-workers=2 --console=plain
