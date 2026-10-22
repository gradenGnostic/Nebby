#!/usr/bin/env bash
# Local optional dependency. Never downloads game data or keys.
set -euo pipefail
task_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
task_revision=1d64a83450e025622f3468c28fc4164dad2c5ef6
task_source="$task_root/tools/external/hactool"
task_binary="$task_root/tools/hactool"
if [[ -e "$task_source" ]]; then
    echo 'Existing hactool source preserved; refusing replacement.' >&2
    exit 2
fi
mkdir -p "$task_root/tools/external" "$task_binary"
task_temp=$(mktemp -d "$task_root/tools/external/.hactool-download.XXXXXX")
curl --fail --location --silent --show-error \
    "https://codeload.github.com/SciresM/hactool/tar.gz/$task_revision" -o "$task_temp/source.tar.gz"
mkdir "$task_source"
tar -xzf "$task_temp/source.tar.gz" --strip-components=1 -C "$task_source"
# Modern BKTR tables may leave aligned trailing padding and end payload before tables.
patch -s -d "$task_source" -p1 < "$task_root/scripts/hactool-bktr-padding.patch"
cp "$task_source/config.mk.template" "$task_source/config.mk"
make -s -C "$task_source" -j2 > "$task_temp/build.log" 2>&1
cp "$task_source/hactool" "$task_binary/hactool"
cp "$task_source/LICENSE" "$task_binary/LICENSE"
echo "hactool ready at $task_binary/hactool; source and third-party notices retained at $task_source"
