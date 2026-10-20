#!/usr/bin/env bash
set -euo pipefail
task_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
task_code=${NEBBY_RECOMP_CODE_DIR:?Set NEBBY_RECOMP_CODE_DIR to your local generated Moon code directory}
task_moon=$task_root/workspace/static-recomp-work/nativeization/remove-zakuro/moon-native
task_include=$task_root/workspace/tools/external/triaevum/runtime/three_ds_recomp/include
task_build=$(mktemp -d /tmp/moon-projection-tests.XXXXXX)
# Small temporary test objects remain available for failure diagnosis.
${CXX:-c++} -std=c++20 -O2 -I"$task_include" -c "$task_moon/scene_projection_policy.cpp" -o "$task_build/policy.o"
${CC:-cc} -O2 -I"$task_code" -I"$task_moon" -c "$task_moon/scene_projection.c" -o "$task_build/scene.o"
${CC:-cc} -O2 -I"$task_code" -I"$task_moon" -c "$task_moon/ui_projection.c" -o "$task_build/hud.o"
${CXX:-c++} -std=c++20 -O2 -I"$task_moon" "$task_root/scripts/test-moon-scene-projection.cpp" "$task_build/policy.o" -o "$task_build/policy-test"
"$task_build/policy-test"
for task_test in moon-projection-abi moon-hud-projection-abi moon-ui-projection-probe; do
    task_object=scene
    if [[ "$task_test" != moon-projection-abi ]]; then task_object=hud; fi
    ${CC:-cc} -O2 -I"$task_code" -I"$task_moon" -c "$task_root/scripts/test-$task_test.c" -o "$task_build/test.o"
    ${CXX:-c++} "$task_build/test.o" "$task_build/$task_object.o" "$task_build/policy.o" -lm -o "$task_build/$task_test"
    "$task_build/$task_test" > "$task_build/$task_test.log" 2>&1
done
printf 'Moon scene/HUD projection: 4 focused suites pass. Logs: %s\n' "$task_build"
