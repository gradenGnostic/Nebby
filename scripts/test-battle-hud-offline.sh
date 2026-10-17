#!/usr/bin/env bash
set -euo pipefail
task_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
task_headers="$task_root/workspace/static-recomp-work/native-renderer/moon_adapter"
task_build=$(mktemp -d /tmp/nebby-battle-hud.XXXXXX)
trap 'rm -f -- "$task_build/test"; rmdir -- "$task_build"' EXIT
task_flags=(-O1 -Wall -Wextra -Werror)
if [[ ${SANITIZE:-0} == 1 ]]; then
 task_flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer)
fi
for task_test in battle-adapter battle-navigation battle-cancel; do
 "${CXX:-c++}" -std=c++20 "${task_flags[@]}" -I "$task_headers" \
  "$task_root/scripts/test-$task_test.cpp" -o "$task_build/test"
 "$task_build/test"
 printf '%s: pass\n' "$task_test"
done
"${CC:-cc}" -std=c11 "${task_flags[@]}" \
 -I "$task_root/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native" \
 "$task_root/scripts/test-battle-pane.c" -lm -o "$task_build/test"
"$task_build/test"
printf 'battle-pane: pass\nOffline fixture tests only; live battle gate remains separate.\n'
