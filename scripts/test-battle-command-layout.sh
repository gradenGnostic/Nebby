#!/usr/bin/env bash
set -euo pipefail
task_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
task_binary=$(mktemp /tmp/nebby-command-layout.XXXXXX)
trap 'rm -f -- "$task_binary"' EXIT
read -r -a task_sdl_cflags <<< "$(pkg-config --cflags sdl2)"
read -r -a task_sdl_libs <<< "$(pkg-config --libs sdl2)"
"${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror \
 -I "$task_root/workspace/static-recomp-work/native-renderer/moon_adapter" \
 -I "$task_root/workspace/tools/external/triaevum/runtime/three_ds_recomp/include" \
 "${task_sdl_cflags[@]}" "$task_root/scripts/test-battle-command-layout.cpp" \
 "${task_sdl_libs[@]}" -o "$task_binary"
NEBBY_MOD_SINGLE_SCREEN=1 "$task_binary"
