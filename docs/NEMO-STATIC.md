# Precompiled static Violet CPU

Nemo's static CPU mode loads a native library compiled from the matching owned
ExeFS. It does not run a game compiler or Dynarmic during launch or gameplay.
The existing NemoGPU Vulkan renderer, Horizon services and input/audio remain.
Vulkan shader translation and driver pipeline compilation are separate from
CPU instruction compilation and can still occur.

## Offline build

The compiler dependency is pinned to
`665b2f9c175be3386cb0f683b677aa443afbbf06`. Its separate checkout lives at
`runtimes/nemo/source/external/wonderrecomp-upstream`. Install the compiler/test
Python packages in its private virtual environment using
`runtimes/nemo/source/scripts/static-compiler-requirements.txt`.

From `runtimes/nemo/source`:

```sh
python3 scripts/build-static-title.py \
  --exefs /path/to/owned/updated/exefs \
  --output build/violet-static-400 --jobs 2
```

This generates every present executable module, compiles and links the native
library, then publishes `static-title.json`. Generation is cached only when
compiler revision, adapter, input identity, full instruction coverage and memory
helper contents match. Native compilation remains incremental. A changed game
revision requires another offline build. Unsupported instructions fail explicitly
if reached; the static backend never substitutes a JIT or interpreter.

## Launch through Nebby

The private `data/configs/violet-static.json` identifies a separately prepared
Violet 4.0.0 root with its own copied save and the compiled manifest:

```json
{
  "root": "/path/to/isolated/static/profile",
  "manifest": "/path/to/static-title.json"
}
```

Select **Static native (precompiled, no JIT)** in Violet's CPU settings.
**Build / Update Switch Recomp** performs the offline build; **Play with Nemo**
only verifies and loads its result. A missing, changed, incomplete or wrong-host
bundle is rejected. Nebby does not silently change static selection to hybrid.
The existing hybrid backend remains separately selectable.

The prepared static profile rejects runtime mods. The existing dynamic 60 FPS
patch is not compiled into this bundle, so selecting static disables that option.
A patched static variant would need its own offline generation and validation.

The same launch can be checked without starting the game:

```sh
python3 scripts/run-violet-update.py --root /path/to/static/profile \
  --static-manifest /path/to/static-title.json --check
```

Omit `--check` to run. This path sets `NEMO_CPU_BACKEND=wonder-static`,
`SUYU_RECOMP_STRICT=1` and `--strict`; it invokes no compiler.
Original game files and original saves are preserved by the separate profile.

## Current verification

The matching Violet 4.0.0 library reaches the real saved beach scene. An isolated
experimental LAS/check-inlining build also passed the strict runtime CPU/GPU log
gate: all four modules executed, zero Dynarmic invocations, fallback calls,
unknown targets, unsupported instructions or rejected executions. Screenshots
are in `evidence/nemo-static-perf/las-checked/`. Its settled 240–330 second window
averaged **15.536 FPS** (18 five-second presentation-rate samples, not frame-time
percentiles). This is not 60 FPS. The user closed the original comparison run
while it was loading, so no comparative speedup or loading-time reduction is
claimed from that run.

## Batched LAS experiments

The local Pokopia pipeline uses a LAS-derived lifter. Nemo's experimental
`scripts/las_nemo.py` adapts its integer ALU and ordinary memory operations to
Nemo's existing CPU state and checked memory callbacks. Other instructions keep
their existing offline native translation. This is compiler selection during
an offline build, **not runtime CPU fallback**. The standalone LAS raw-memory,
threading and rendering implementations are not imported.

The current batch selects 24 units from CPU samples, rather than rebuilding all
generated code at higher optimization. It combines live instruction-check
inlining, invocation-local checked scalar loads, internal memory-helper inlining,
selected O2/LTO and bounded local branch linking. Linked branches execute at most
32 guest words per native call, retain per-word byte checks, and return promptly
for SVCs and external targets. The rest of the game remains at O1.

Experiments must use distinct output/library and manifest names, leaving the
original `libnemo_wonder_static.so` and `static-title.json` usable. Exact private
build arguments are recorded in `evidence/nemo-static-perf/batch-build-command.json`.
The batch still needs its own real gameplay/performance test after building.

Safety checks include 1,212 instruction encodings / 9,696 Unicorn comparisons
for registers, flags and memory, repeated under UBSan. Normal-memory loads and
special-page callback routing are both exercised. The actual generated DSO
fixture checks bounded backwards loops, final register/SVC state, and rejection
when a store callback changes the very next instruction inside a native block.
These checks do not establish complete game correctness.

## Android / Mali

The builder accepts `--target android-arm64 --ndk /path/to/ndk`, sharing the
already generated sources while using a separate `native-android-arm64` object
directory and manifest. Selected hot units use Clang ThinLTO. There are no x86
ISA flags in this path. ARM64 CPU fixtures and the adapted scalar probe compile
with NDK 29; this is not a full retail Android gameplay result.

The renderer's BCn 3D unswizzle fast path is restricted to images that do not
require format conversion. Devices lacking native BCn, including applicable
Mali devices, retain the existing decompression/upload path and avoid creating
an unusable compressed-texture compute pipeline. Actual renderer compilation
and physical Mali verification are recorded separately in the handoff; no
Android FPS target is claimed without a device measurement.

See `runtimes/nemo/source/NEMO_STATE.md` for the latest build/test state.
