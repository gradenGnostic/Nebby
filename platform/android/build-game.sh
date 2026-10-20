#!/usr/bin/env bash
# Compile the user's own decrypted-dump-derived recomp output (generated C,
# same cache the desktop build consumes) with the NDK into per-ABI
# staticlibs for the Android port. Output is git-ignored (*.a).
#
# No game bytes are committed: CODE_DIR defaults to the local desktop recomp
# cache (outside git); override it if the cache moves. The generated objects
# never leave this workstation except inside a locally installed dev APK.
set -euo pipefail
HERE="$(dirname "$0")"
CODE_DIR="${CODE_DIR:-/home/granddijay/Nebby/data/builds/0004000000175E00/recomp/35dcbae1554b911e0402c196fbce12f2f394075f01ee5c1bc3d24fdcca1ecb0f/code}"
NDK_BIN="${NDK_BIN:-/opt/android-sdk/ndk/26.3.11579264/toolchains/llvm/prebuilt/linux-x86_64/bin}"
# Same codegen contract as tools/external/3dsrecomp compile.rs: FP must round
# exactly like the interpreter, so no fused multiply-add, ever.
FLAGS=(-O2 -ffp-contract=off -fno-math-errno -w -fPIC -fvisibility=hidden -pipe)
OUT="$HERE/game-libs"
REPO="$(cd "$HERE/../.." && pwd)"
MN="$REPO/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native"
TRIAEUM_INC="$REPO/workspace/tools/external/triaevum/runtime/three_ds_recomp/include"
CAM="$REPO/mods/modern-camera"
[ -d "$CODE_DIR" ] || { echo "game code dir missing: $CODE_DIR (set CODE_DIR)"; exit 1; }
mapfile -t SOURCES < <(ls "$CODE_DIR"/code*.c "$CODE_DIR"/entries.c 2>/dev/null | sort -u)
[ "${#SOURCES[@]}" -gt 0 ] || { echo "no codeNNN.c in $CODE_DIR"; exit 1; }
echo "compiling ${#SOURCES[@]} generated sources for 2 ABIs"
build_abi() {
    local abi="$1" cc="$2" cxx="${3:-}" ar="$4"
    local dir="$OUT/$abi"
    rm -rf "$dir"; mkdir -p "$dir"
    printf '%s\n' "${SOURCES[@]}" | xargs -P "$(nproc)" -I{} sh -c \
        "$cc ${FLAGS[*]} -I\"$CODE_DIR\" -c \"{}\" -o \"$dir/\$(basename {} .c).o\"" _
    # Desktop parity shims (mirrors moon-native/build.rs): input vector
    # sync, scene projection + UI probe, modern camera. Same FP contract.
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$REPO/workspace/static-recomp-work/single-screen/overrides/native_vector_sync.c" \
        -o "$dir/native_vector_sync.o"
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$MN/scene_projection.c" -o "$dir/scene_projection.o"
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$MN/ui_projection.c" -o "$dir/ui_projection.o"
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$MN/battle_ui.c" -o "$dir/battle_ui.o"
    "$cxx" -std=c++20 -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -fno-exceptions -fno-rtti -I"$MN" -I"$TRIAEUM_INC" \
        -c "$MN/scene_projection_policy.cpp" -o "$dir/scene_projection_policy.o"
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$CAM/core/modern_camera.c" -o "$dir/modern_camera_core.o" || return 1
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$CAM/adapters/moon/camera_probe.c" -o "$dir/modern_camera_probe.o" || return 1
    # Hand-written game input definitions the override shims wrap onto.
    "$cc" -O2 -ffp-contract=off -fno-math-errno -w -fPIC -pipe \
        -I"$CODE_DIR" -c "$CODE_DIR/hand/native_input.c" -o "$dir/native_input.o" || return 1
    [ "$(ls "$dir"/*.o 2>/dev/null | wc -l)" -ge "$(( ${#SOURCES[@]} + 8 ))" ] || return 1
    "$ar" rcs "$dir/librecomp_android.a" "$dir"/*.o || return 1
    rm -f "$dir"/*.o
    echo "$abi: $(du -h "$dir/librecomp_android.a" | cut -f1)"
}
build_abi x86_64 "$NDK_BIN/x86_64-linux-android29-clang" "$NDK_BIN/x86_64-linux-android29-clang++" "$NDK_BIN/llvm-ar" & p1=$!
build_abi arm64-v8a "$NDK_BIN/aarch64-linux-android29-clang" "$NDK_BIN/aarch64-linux-android29-clang++" "$NDK_BIN/llvm-ar" & p2=$!
wait $p1; s1=$?; wait $p2; s2=$?
[ $s1 -eq 0 ] && [ $s2 -eq 0 ] || { echo "BUILD FAILED"; exit 1; }
wait
for abi in x86_64 arm64-v8a; do
    echo -n "$abi recomp_abi: "
    "$NDK_BIN/llvm-nm" "$OUT/$abi/librecomp_android.a" 2>/dev/null | grep -c "R recomp_abi" || true
done
echo "game staticlibs built under $OUT"
