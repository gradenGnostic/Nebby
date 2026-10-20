#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
# The native game runtime is its OWN Cargo workspace: --workspace at the
# repository root does not test it. Neither gate needs a game dump or GPU.
cargo test --workspace --all-targets --locked "$@"
cargo test --manifest-path workspace/static-recomp-work/nativeization/remove-zakuro/runtime/Cargo.toml \
    --all-features --lib --locked "$@"
