#!/usr/bin/env bash
# Standalone vendored Pokopia Intel overlay, not the legacy DKB experiment.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
work=${POKOPIA_WORK:-"$(dirname -- "$root")/pokopia-desktop-work"}
build="$work/build-vendor-intel"
profile=${POKOPIA_PROFILE:-"$work/profiles/vendor-intel-progressed"}
driver=/usr/share/vulkan/icd.d/intel_hasvk_icd.json
[[ -x "$build/dkb" && -f "$driver" ]] || {
    echo 'Missing vendored Intel build or Intel Haswell Vulkan driver.' >&2; exit 1;
}
python3 - "$profile" <<'PY'
from pathlib import Path
import struct, sys
p = Path(sys.argv[1])
try:
    lo, hi = struct.unpack('<QQ', (p / 'account.uid').read_bytes())
    save = p / 'save' / f'{hi:016x}{lo:016x}'
    for name in ('G00/CMNDAT.BIN', 'G00/SCSHDAT.BIN', 'G00/STGDAT01.BIN', 'S00/SYDAT.BIN'):
        if not (save / name).is_file() or not (save / name).stat().st_size:
            raise ValueError(f'missing {name}')
except (OSError, ValueError, struct.error) as e:
    sys.exit(f'Gameplay profile is not ready: {p}: {e}. Import into a new profile with pokopia_import_save.py.')
PY
exec 9>"$work/.vendor-intel-run.lock"
flock -n 9 || { echo 'Vendor Intel Pokopia is already running.' >&2; exit 1; }
ulimit -c 0
# Piped kernel core handlers can run even with a zero core rlimit. Do not dump
# the very large guest reservation or ASan shadow into the system disk.
if [[ -w /proc/self/coredump_filter ]]; then printf '0\n' > /proc/self/coredump_filter; fi
export VK_DRIVER_FILES="$driver" VK_ICD_FILENAMES="$driver"
export TOTK_GPU=vulkan TOTK_GPU_NAME=Intel TOTK_VK_RECORDER=${TOTK_VK_RECORDER:-0} TOTK_SHADOW=1
export TOTK_LOW_END=${TOTK_LOW_END:-1} TOTK_FPS_LIMIT=${TOTK_FPS_LIMIT:-30}
# 0.33 keeps text readable and measured ~1.6x the frame rate of 0.5 on the HD 4600.
export POKOPIA_RENDER_SCALE=${POKOPIA_RENDER_SCALE:-0.33}
# Optional, deeper low-end: 0.5 halves the object/cell switch distance and the
# camera far plane again (POKOPIA_LOD_FACTOR / POKOPIA_VIEW_FACTOR, 1 = off).
export LD_LIBRARY_PATH="$build:$work/build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
printf 'Pokopia: vendored Intel runtime; profile: %s\n' "$profile" >&2
cd -- "$build"
if [[ $# -eq 0 ]]; then set -- --boot; fi
exec "$build/dkb" --exefs "$work/exefs" --romfs "$work/romfs" --profile "$profile" "$@"
