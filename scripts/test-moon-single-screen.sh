#!/usr/bin/env bash
# Desktop-only fixture gate. No game, renderer device, profile or Switch access.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
adapter="$root/workspace/static-recomp-work/native-renderer/moon_adapter"
moon="$root/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native"
include="$root/workspace/tools/external/triaevum/runtime/three_ds_recomp/include"
build=$(mktemp -d "${TMPDIR:-$HOME/.cache/opencode-tmp/opencode}/moon-single-screen-tests.XXXXXX")
trap 'status=$?; if (( status != 0 )); then printf "Fixture gate failed (%s). Logs retained: %s\n" "$status" "$build" >&2; fi' EXIT
flags=(-O1 -Wall -Wextra -Werror)
if [[ ${SANITIZE:-0} == 1 ]]; then
    flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer)
fi
read -r -a sdl_cflags <<< "$(pkg-config --cflags sdl2)"
read -r -a sdl_libs <<< "$(pkg-config --libs sdl2)"
for test in battle-adapter battle-navigation battle-cancel battle-canvas-input \
            moon-detached-input pica-screen-layout battle-command-layout \
            moon-single-screen-recipes moon-single-screen-input moon-party-strip moon-native-xmenu; do
    "${CXX:-c++}" -std=c++20 "${flags[@]}" -I"$adapter" -I"$include" \
        "${sdl_cflags[@]}" "$root/scripts/test-$test.cpp" "${sdl_libs[@]}" \
        -o "$build/$test" >"$build/$test.build.log" 2>&1
    NEBBY_MOD_SINGLE_SCREEN=1 "$build/$test" >"$build/$test.run.log" 2>&1
    printf '%s: pass\n' "$test"
done
for test in battle-pane battle-canvas; do
    "${CC:-cc}" -std=c11 "${flags[@]}" -I"$moon" -I"$adapter" \
        "$root/scripts/test-$test.c" -lm -o "$build/$test" >"$build/$test.build.log" 2>&1
    "$build/$test" >"$build/$test.run.log" 2>&1
    printf '%s: pass\n' "$test"
done
if [[ -n ${NEBBY_RECOMP_CODE_DIR:-} ]]; then
    "${CC:-cc}" "${flags[@]}" -Wno-unused-function -I"$NEBBY_RECOMP_CODE_DIR" -I"$moon" -I"$adapter" \
        "$root/scripts/test-moon-battle-ui.c" "$moon/battle_ui.c" -lm \
        -o "$build/moon-battle-ui" >"$build/moon-battle-ui.build.log" 2>&1
    "$build/moon-battle-ui" >"$build/moon-battle-ui.run.log" 2>&1
    printf 'moon-battle-ui: pass\n'
else
    printf 'moon-battle-ui: SKIP (set NEBBY_RECOMP_CODE_DIR to existing generated ABI headers)\n'
fi
printf 'Offline checks only; live gameplay not tested. Logs retained: %s\n' "$build"
