#!/usr/bin/env bash
set -euo pipefail
task_bundle="$(cd "$(dirname "$0")" && pwd)"
export NEBBY_APP_ROOT="$task_bundle"
export NEBBY_DATA_DIR="${NEBBY_DATA_DIR:-$task_bundle/data}"
export POKEMOON_WORKSPACE="${POKEMOON_WORKSPACE:-$task_bundle/workspace}"
export LD_LIBRARY_PATH="$task_bundle/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
cd "$task_bundle"
exec "$task_bundle/nebby-ui" "$@"
