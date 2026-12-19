#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build=$(mktemp -d "${TMPDIR:-$HOME/.cache/opencode-tmp/opencode}/moon-battle-test.XXXXXX")
trap 'status=$?; if (( status != 0 )); then printf "Battle-test fixtures failed (%s). Logs: %s\n" "$status" "$build" >&2; fi' EXIT
flags=(-O1 -g -Wall -Wextra -Werror)
if [[ ${SANITIZE:-0} == 1 ]]; then
    flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
adapter="$root/workspace/static-recomp-work/native-renderer/moon_adapter"
read -r -a sdl_cflags <<< "$(pkg-config --cflags sdl2)"
"${CXX:-c++}" -std=c++20 "${flags[@]}" "${sdl_cflags[@]}" -I"$adapter" \
    "$root/scripts/test-moon-battle-test-input.cpp" -o "$build/input" >"$build/input.build.log" 2>&1
"$build/input" >"$build/input.run.log" 2>&1
"${CC:-cc}" -std=c11 "${flags[@]}" -Wno-unused-function -I"${NEBBY_RECOMP_CODE_DIR:?set to existing Moon generated ABI headers}" \
    "$root/mods/battle-test/adapters/moon/battle_test.c" \
    "$root/mods/battle-test/adapters/moon/test_battle_test.c" \
    -o "$build/native" >"$build/native.build.log" 2>&1
"$build/native" >"$build/native.run.log" 2>&1
if [[ ${AOT_FIXTURE:-0} == 1 ]]; then
    "${CC:-cc}" -std=c11 "${flags[@]}" -Wno-unused-function -DNEBBY_BATTLE_TEST_NATIVE_FIXTURE \
        -I"$NEBBY_RECOMP_CODE_DIR" "$root/mods/battle-test/adapters/moon/battle_test.c" \
        "$root/mods/battle-test/adapters/moon/test_battle_test.c" \
        "$NEBBY_RECOMP_CODE_DIR/librecomp.a" -lm -o "$build/native-aot" >"$build/native-aot.build.log" 2>&1
    "$build/native-aot" >"$build/native-aot.run.log" 2>&1
    printf 'Actual native budget/return epilogue fixture: pass\n'
fi
rustc --edition=2024 --test \
    "$root/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native/src/battle_test_profile.rs" \
    -o "$build/profile" >"$build/profile.build.log" 2>&1
"$build/profile" >"$build/profile.run.log" 2>&1
printf 'F8 input, trainer dispatch and private-profile fixtures: pass. Offline only. Logs: %s\n' "$build"
