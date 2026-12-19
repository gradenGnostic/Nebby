#!/usr/bin/env bash
set -euo pipefail
task_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
task_moon=$task_root/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native
task_build=$(mktemp -d /tmp/moon-battle-tests.XXXXXX)
${CC:-cc} -O2 -Wall -Wextra -Wno-unused-function -I"${NEBBY_RECOMP_CODE_DIR:?local Moon recomp code required}" -I"$task_moon" \
 -I"$task_root/workspace/static-recomp-work/native-renderer/moon_adapter" \
 "$task_root/scripts/test-moon-battle-ui.c" "$task_moon/battle_ui.c" -lm -o "$task_build/test"
"$task_build/test"
