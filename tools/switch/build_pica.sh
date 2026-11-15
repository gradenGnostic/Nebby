#!/usr/bin/env bash
# Build the isolated GPL-3.0-or-later TriAevum deko3d renderer archive.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd -P)
mkdir -p "$root/build/switch/logs"
exec > >(tee -a "$root/build/switch/logs/pica-build.log") 2>&1
trap 'rc=$?; echo "pica-build: FAILED line $LINENO: $BASH_COMMAND (exit $rc)"; exit "$rc"' ERR
echo "pica-build: $(date -u +%FT%TZ)"
ensure_link() {
  local link=$1 destination=$2
  if [[ -e "$link" || -L "$link" ]]; then
    if [[ $(realpath "$link") != "$(realpath "$destination")" ]]; then
      echo "pica-build: preserving conflicting path $link" >&2
      return 1
    fi
  else
    ln -s "$destination" "$link"
  fi
}
mkdir -p /tmp/opencode
ensure_link /tmp/opencode/nebby-switch "$root"
ensure_link /tmp/opencode/nebby-devkitpro "${NEBBY_SWITCH_SDK:-$root/build/switch/sdk/opt/devkitpro}"
export DEVKITPRO=/tmp/opencode/nebby-devkitpro
export DEVKITA64="$DEVKITPRO/devkitA64"
export PATH="$DEVKITA64/bin:$DEVKITPRO/tools/bin:$PATH"
workspace=/tmp/opencode/nebby-switch
donor=${NEBBY_PICA_DONOR:-/tmp/nebby-switch-refs/TriAevum-Switch}
if [[ ! -d "$donor/.git" ]]; then
  echo "Missing donor. Create a separate checkout of https://github.com/GustavoHenriqueRocha/TriAevum-Switch.git at commit 80ca0c240b41e432b2c815459fd1d1aa48727aa8: $donor" >&2
  exit 1
fi
python3 "$workspace/tools/switch/adapt_deko_sources.py" "$donor" "$workspace/build/switch/pica/generated"
python3 "$workspace/tools/switch/build_alias_shaders.py" \
  "$workspace/build/switch/pica/generated" "$DEVKITPRO/tools/bin/uam"
python3 "$workspace/tools/switch/adapt_moon_queue.py" \
  "$workspace/workspace/tools/external/triaevum/tools/oot3d/native_game_runtime/oot3d_native_pica_submission.cpp" \
  "$workspace/build/switch/pica/generated/oot3d_native_pica_submission.cpp"
cmake -S "$workspace/platform/switch/pica" -B "$workspace/build/switch/pica" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DNEBBY_PICA_DONOR="$donor"
cmake --build "$workspace/build/switch/pica" --target nebby_pica_reference --parallel 1
cmake --build "$workspace/build/switch/pica" --target nebby_switch_moon_frontend --parallel 2
# Pure C++ boundary checks run on the host after the single-worker cross build.
"${CXX_FOR_BUILD:-c++}" -std=c++20 -Wall -Wextra \
  -I"$workspace/platform/switch/pica/include" -I"$workspace/platform/switch/pica/src" \
  -I"$donor/runtime/three_ds_recomp/include" \
  "$workspace/platform/switch/pica/src/transfer_tests.cpp" \
  "$workspace/platform/switch/pica/src/transfer_conversion.cpp" \
  "$workspace/platform/switch/pica/src/host_services.cpp" \
  -o "$workspace/build/switch/pica/host-boundary-tests"
"$workspace/build/switch/pica/host-boundary-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -Wall -Wextra \
  -I"$workspace/platform/switch/pica/include" -I"$workspace/platform/switch/pica/src" \
  -I"$donor/runtime/three_ds_recomp/include" \
  "$workspace/platform/switch/pica/src/draw_tests.cpp" \
  "$workspace/platform/switch/pica/src/draw_conversion.cpp" \
  -o "$workspace/build/switch/pica/host-draw-tests"
"$workspace/build/switch/pica/host-draw-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -O2 -Wall -Wextra -Werror \
  "$workspace/tools/switch/test_exact_bytes_cache.cpp" \
  -o "$workspace/build/switch/pica/host-exact-bytes-cache-tests"
"$workspace/build/switch/pica/host-exact-bytes-cache-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -O2 -Wall -Wextra -Werror \
  "$workspace/tools/switch/test_render_probe_modes.cpp" \
  -o "$workspace/build/switch/pica/host-render-probe-mode-tests"
"$workspace/build/switch/pica/host-render-probe-mode-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -Wall -Wextra \
  -I"$workspace/platform/switch/pica/include" \
  "$workspace/platform/switch/pica/src/transfer_alias_tests.cpp" \
  -o "$workspace/build/switch/pica/host-transfer-alias-tests"
"$workspace/build/switch/pica/host-transfer-alias-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -Wall -Wextra -Werror \
  -I"$workspace/platform/switch/pica/include" \
  "$workspace/platform/switch/pica/src/cache_tests.cpp" \
  -o "$workspace/build/switch/pica/host-cache-tests"
"$workspace/build/switch/pica/host-cache-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -Wall -Wextra -Werror \
  -I"$workspace/platform/switch/pica/include" \
  "$workspace/platform/switch/pica/src/outline_tests.cpp" \
  -o "$workspace/build/switch/pica/host-outline-tests"
"$workspace/build/switch/pica/host-outline-tests"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -O2 -Wall -Wextra \
  -I"$workspace/workspace/tools/external/triaevum/tools/oot3d/native_pica_frontend" \
  -I"$workspace/build/switch/pica/_deps/json-src/include" \
  "$workspace/platform/switch/pica/src/parser_history_tests.cpp" \
  "$workspace/workspace/tools/external/triaevum/tools/oot3d/native_pica_frontend/oot3d_native_pica_frontend.cpp" \
  -o "$workspace/build/switch/pica/host-parser-history-tests"
"$workspace/build/switch/pica/host-parser-history-tests"
"$DEVKITA64/bin/aarch64-none-elf-ar" t "$workspace/build/switch/pica/libnebby_switch_pica.a"
"$DEVKITA64/bin/aarch64-none-elf-nm" -C -u "$workspace/build/switch/pica/libnebby_switch_pica.a" \
  > "$workspace/build/switch/pica/undefined-symbols.txt"
# Resolve archive-internal references before auditing remaining host services.
"$DEVKITA64/bin/aarch64-none-elf-ld" -r --whole-archive \
  "$workspace/build/switch/pica/libnebby_switch_pica.a" \
  "$workspace/build/switch/pica/libnebby_switch_pica_imgui.a" --no-whole-archive \
  -o "$workspace/build/switch/pica/pica-combined.o"
"$DEVKITA64/bin/aarch64-none-elf-nm" -C -u "$workspace/build/switch/pica/pica-combined.o" \
  > "$workspace/build/switch/pica/external-symbols.txt"
echo "pica-build: archives built; remaining host/SDK dependencies: build/switch/pica/external-symbols.txt"
"$DEVKITA64/bin/aarch64-none-elf-nm" -C -u "$workspace/build/switch/pica/nebby_pica_link_smoke.elf" \
  > "$workspace/build/switch/pica/final-undefined-symbols.txt"
if [[ -s "$workspace/build/switch/pica/final-undefined-symbols.txt" ]]; then
  echo "pica-build: final executable has unresolved symbols" >&2
  cat "$workspace/build/switch/pica/final-undefined-symbols.txt"
  exit 1
fi
"$DEVKITA64/bin/aarch64-none-elf-nm" -C --defined-only "$workspace/build/switch/pica/nebby_pica_link_smoke.elf" \
  > "$workspace/build/switch/pica/final-defined-symbols.txt"
echo "pica-build: final AArch64 ELF linked; no undefined symbols; GPU execution not performed"
"${CXX_FOR_BUILD:-c++}" -std=c++20 -O2 -Wall -Wextra -Werror \
  -I"$workspace/tools/switch/gpu_quarantine_mock" \
  -I"$workspace/platform/switch/pica/include" \
  "$workspace/tools/switch/test_gpu_quarantine.cpp" \
  "$workspace/platform/switch/pica/src/gpu_quarantine.cpp" \
  -o "$workspace/build/switch/pica/host-gpu-quarantine-tests"
"$workspace/build/switch/pica/host-gpu-quarantine-tests"
"$workspace/build/switch/pica/host-gpu-quarantine-tests" --budget
"$workspace/build/switch/pica/host-gpu-quarantine-tests" --window
"$workspace/build/switch/pica/host-gpu-quarantine-tests" --disabled
"${CXX_FOR_BUILD:-c++}" -std=c++20 -O2 -Wall -Wextra -Werror \
  -I"$workspace/tools/switch/gpu_quarantine_mock" \
  -I"$workspace/platform/switch/pica/include" \
  "$workspace/tools/switch/test_canonical_depth.cpp" \
  -o "$workspace/build/switch/pica/host-canonical-depth-tests"
"$workspace/build/switch/pica/host-canonical-depth-tests"
