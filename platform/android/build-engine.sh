#!/usr/bin/env bash
# Build the real native CTR engine as a staticlib for both Android ABIs.
# Output: runtime-jni/target/<triple>/release/libmoon_android_runtime.a
# Consumed by app/src/main/cpp/CMakeLists.txt (IMPORTED moon_engine).
# Reproducible: NDK r26 clang, --offline after the first fetch, logs below.
set -euo pipefail
cd "$(dirname "$0")/runtime-jni"
export NDK_BIN=/app/.local/android-sdk/ndk/26.3.11579264/toolchains/llvm/prebuilt/linux-x86_64/bin
export CARGO_TARGET_X86_64_LINUX_ANDROID_LINKER="$NDK_BIN/x86_64-linux-android29-clang"
export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$NDK_BIN/aarch64-linux-android29-clang"
export RUSTFLAGS="-C relocation-model=pic"
LOG=/tmp/moon-engine-build.log
: > "$LOG"
cargo build --offline --release --target x86_64-linux-android >>"$LOG" 2>&1
cargo build --offline --release --target aarch64-linux-android >>"$LOG" 2>&1
ls -lh target/x86_64-linux-android/release/libmoon_android_runtime.a \
       target/aarch64-linux-android/release/libmoon_android_runtime.a
echo "engine staticlibs built; log: $LOG"
