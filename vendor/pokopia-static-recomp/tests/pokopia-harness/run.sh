#!/bin/sh
# Run one generated Pokopia function natively (DKB's generated x86-64) and against Unicorn, then diff.
# usage: run.sh <decomp-dir> <function-hex> <seed>     (decomp-dir holds main.text/rodata/data)
set -eu
D=${1:?decomp dir}; FN=${2:?function address}; SEED=${3:-1}
HERE=$(cd "$(dirname "$0")" && pwd)
POKOPIA_DECOMP="$D" "$HERE/harness2" "$D/main.text" "$FN" "$SEED" > /tmp/h_native.txt 2>&1
POKOPIA_DECOMP="$D" python3 "$HERE/uni_pokopia.py" "$D/main.text" "$FN" "$SEED" > /tmp/h_uni.txt 2>&1
diff /tmp/h_native.txt /tmp/h_uni.txt && echo "IDENTICAL $FN seed $SEED"
