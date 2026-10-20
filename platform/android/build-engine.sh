#!/usr/bin/env bash
# Build the real native CTR engine as a staticlib for both Android ABIs.
# Output: runtime-jni/target/<triple>/release/libmoon_android_runtime.a
# Consumed by app/src/main/cpp/CMakeLists.txt (IMPORTED moon_engine).
# Reproducible: NDK r29 clang, --offline after the first fetch, logs below.
set -euo pipefail
cd "$(dirname "$0")/runtime-jni"
export NDK_BIN="${NDK_BIN:-${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/29.0.14206865}/toolchains/llvm/prebuilt/linux-x86_64/bin}"
export CARGO_TARGET_X86_64_LINUX_ANDROID_LINKER="$NDK_BIN/x86_64-linux-android29-clang"
export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$NDK_BIN/aarch64-linux-android29-clang"
export RUSTFLAGS="-C relocation-model=pic"
LOG=/tmp/moon-engine-build.log
: > "$LOG"
case "${ANDROID_ABI:-all}" in
    arm64-v8a) targets=(aarch64-linux-android) ;;
    x86_64) targets=(x86_64-linux-android) ;;
    all) targets=(x86_64-linux-android aarch64-linux-android) ;;
    *) echo "Unsupported ANDROID_ABI" >&2; exit 1 ;;
esac
for target in "${targets[@]}"; do
    cargo build --offline --release --target "$target" >>"$LOG" 2>&1
    ls -lh "target/$target/release/libmoon_android_runtime.a"
done
echo "engine staticlibs built; log: $LOG"
