# Merge review — Violet static, Pokopia, research snapshot (2026-11-10)

Purpose: record every uncommitted change present in this checkout and give a
pre-merge verdict before anything is pushed to Gitea. Nothing was committed,
pushed, reset, or cleaned while producing this review.

## Commit record (added after the review)

The review below was written against the uncommitted tree. It was then committed
locally in four steps; nothing was pushed or merged.

| Commit | Contents |
| --- | --- |
| `d4ab45d` | Parent: Pokopia static backend, Violet static launcher, tests, docs, artwork, `.gitignore` for research |
| `af3101a` | Parent: Pokopia Android ARM64 port and `PokopiaGameActivity` |
| `845c6cd` | Parent: Nemo submodule pointer |
| `4fb537f` | Nemo: offline static Violet builder, 128-block slices, checked-memory/SIMD fixes, 4.0.0 camera profile |

`switch2-recomp-research/` is now ignored via `/switch2-recomp-research/`.
Push order matters: push Nemo commit `4fb537f` first, then the parent commits,
or the parent submodule pointer will reference a commit the Gitea Nemo remote
does not have.

## Verdict in one paragraph

The Codex work is real and in several places validated, but **a merge of
`feature/android-moon` into Gitea `main` right now would not include any of it**.
The branch is already pushed at `a7a1213`, and everything described below is
still uncommitted in the working tree. The Nemo static-Violet work is
uncommitted *inside a dirty submodule*, so the parent pointer still does not
reference it. The new `switch2-recomp-research/` tree must not be added as-is:
it is 3.3 GB and contains 649 MB of non-ignored nested clones. Recommended path:
commit in the slices below, push the Nemo submodule first, force-add the ignored
docs, and leave the research tree out of the merge.

## Git state

| Item | State |
| --- | --- |
| Branch | `feature/android-moon` |
| HEAD | `a7a1213 Expose Violet update, dynamic FPS and supersampling settings` |
| Remote branch | `origin/feature/android-moon` at the same `a7a1213` |
| `origin/main` | `7fcb914`; **ancestor of HEAD** (21 commits ahead, 0 behind) |
| Working tree | 20 modified paths + 17 untracked groups |
| Submodule `runtimes/nemo/source` | commit `8cafac5` + **18 modified + 14 untracked files**, pointer unchanged |
| Local `main` | stale (`36bf659`, behind remote); do not merge into it |

A Gitea PR from `feature/android-moon` to `main` today would fast-forward to
`a7a1213` and ship only the previously committed Violet/Nemo/Android work.
It would **not** contain the static Violet builder, the Pokopia backend, the
Android Pokopia port, the docs, or the artwork.

## What the features are

### 1. Violet static recompilation (Nemo `wonder-static`)

- Offline lift of every owned Violet 4.0.0 ExeFS module (`rtld`, `main`,
  `subsdk0`, `sdk`) into native C++, then a native shared library.
- At launch Nemo loads that library and sets `NEMO_CPU_BACKEND=wonder-static`,
  `SUYU_RECOMP_STRICT=1`, `--strict`. No Dynarmic, interpreter, or runtime
  compiler is invoked for CPU instructions. GPU shader translation still
  happens normally.
- Nebby validates the manifest (`scripts/nemo_static_title.py`): every NSO
  build ID/SHA-256, the ELF architecture, the library hash, and optional CPU
  features (`avx`, `fma`). Missing/changed bundles are rejected; there is no
  silent fallback to hybrid.
- The existing dynamic 60 FPS patch is incompatible with an unpatched static
  bundle, so the UI disables it and launch rejects it.
- Verified evidence: a 312 s run reached the real beach scene, executed all
  four modules, and reported **0 Dynarmic invocations, 0 fallback calls,
  0 unknown targets, 0 unsupported instructions, 0 faults**; screenshot
  `evidence/nemo-static-release/frame-240.png` shows actual gameplay. The
  later LAS/checked build averaged **15.5 FPS** in its settled window
  (`docs/NEMO-STATIC.md`), so this is correctness validation, not a 60 FPS claim.
- Not shipped: the 1.3 GB `libnemo_wonder_static.so`, ~3 GB generated C,
  the pinned upstream compiler checkout, and the private static profile are
  all ignored/private. Users must build from their own ExeFS.

### 2. Pokopia desktop static backend

- Separate `pokopia_static` process backend, Linux x86-64, AVX2 + Vulkan.
- `workspace/pokopia/` holds owned ExeFS/RomFS, generated C, runtime sources,
  object cache, Opus, shaders, executable, and profiles. It is ignored.
- `scripts/pokopia.py` supports `prepare`, `status`, `verify`, `generate`,
  `build`, `launch`, `report`; `prepare` imports an existing, identity-checked
  v12 workspace and refuses to overwrite. Builds are incremental and
  hash/signature checked; launch runs the compiled binary directly.
- Nebby integration: new `RuntimeBackend::PokopiaStatic`, CLI
  `nebby-cli pokopia ...`, desktop library page, low-end/no-shadow switches,
  import/build/regenerate/play actions, separate save profile.
- Validation recorded in `docs/POKOPIA.md` and ignored `evidence/`:
  200,431 functions / 331 C chunks generated with zero unsupported
  instructions; a 100 s launch reached the 3D world and presented 5,762 frames;
  measured movement interval ~54.9 FPS mean / 20.7 FPS 1% low, steady ~59 FPS.
  Later shared-runtime passes (shadow waits, staging reuse, texture cache)
  report no demonstrated PC FPS gain; do not convert those into claims.

### 3. Pokopia Android ARM64 port

- `platform/android/pokopia/` compiles the same generated C and runtime for
  `arm64-v8a` API 29/30 with the NDK, providing:
  - AAPCS64 fiber switch (`fiber_arm64.S`), ARM64 FPCR/FZ handling, Bionic
    thread/affinity adaptations;
  - a classic Vulkan render-pass fallback for Mali (`legacy_render.c`,
    `legacy_sync.c`, `legacy_device.c`), BC CPU decode (`bc_decode.c`),
    resolution/LOD overlays (`android_resolution.c`, `resolution_overlay.py`);
  - SDL3 JNI entry (`entry.cpp`), input bridge, low-end/shadow/render-scale
    runtime files, data deploy and monitoring scripts.
- Android app integration: `PokopiaGameActivity` (separate `:pokopia`
  process), manifest entry, `jniLibs` staging, library card and settings in
  `MoonActivity`, `continuousRedraw` control flag, launcher exclusion.
- Staged but ignored: `platform/android/_deps/pokopia-libs/arm64-v8a/libpokopia.so`
  (373 MB raw; APK-level 162 MB) and the validation layer.
- Device evidence on Galaxy A25 (arm64, Mali-G68): library load, fixed guest
  mapping, NSO relocation, `nnMain`, real Mali Vulkan device and initial
  world frames. Current measured tutorial-scene performance was about
  **7.5 FPS**, with open GPU-sync/memory issues. This is not playable and not a
  30 FPS result. The `MODLOG.md` line saying "A25 not attached" is stale
  relative to the later A25 evidence.

### 4. Switch 2 / Welcome Tour research snapshot

- `switch2-recomp-research/` is a private research workspace: AOT slice,
  Vulkan HLE feasibility, real host-backed `VkBuffer` helper, multicore
  Horizon slice, POC and evidence.
- Status: guest C++ abort root-caused and fixed; 16/16 helper tests; but NVN
  has **not** passed call 1762, no memory-pool/texture/shader/draw/frame.
  This is research, not a playable feature.
- Size/hygiene: 3.3 GB total; 804 non-ignored files / 649 MB, including a
  388 MB `ballistic` clone with its own `.git` and a 131 MB `pound` clone.
  Nested `.gitignore` protects `repos/` and `private/` but **not**
  `upstreams/`. Adding this tree as-is would bloat the repo and embed nested
  repositories. Keep it out of Gitea, or copy only selected Markdown/scripts
  into a tracked `docs/research/` folder after review.

## File inventory

### Parent repo — modified (20)

| Area | Files |
| --- | --- |
| Build/ignore/docs | `.gitignore`, `README.md`, `THIRD_PARTY_NOTICES.md`, `platform/android/MODLOG.md` |
| Core/desktop | `crates/nebby-core/src/library.rs`, `crates/nebby-cli/src/main.rs`, `crates/nebby-desktop/src/lib.rs`, `crates/nebby-desktop/src/switch.rs`, `crates/nebby-desktop/src/switch_violet.rs` |
| UI | `crates/nebby-ui/src/main.rs` |
| Violet scripts | `scripts/run-violet-update.py`, `scripts/run-violet-fps-mod.py`, `scripts/test-violet-update-launcher.py`, `scripts/test-violet-fps-mod.py` |
| Android | `platform/android/app/build.gradle`, `platform/android/app/src/main/AndroidManifest.xml`, `MoonActivity.kt`, `GameControlsView.kt`, `platform/android/launcher/build.gradle` |
| Submodule entry | `runtimes/nemo/source` (dirty content, pointer unchanged) |

### Parent repo — untracked (17 groups)

| Area | Path | Notes |
| --- | --- | --- |
| Pokopia desktop | `crates/nebby-desktop/src/pokopia.rs` | backend/CLI dispatcher |
| Pokopia scripts | `scripts/pokopia.py`, `pokopia_optimizations.py`, `pokopia_perf.py`, `pokopia-requirements.txt`, `test-pokopia.py`, `test-pokopia-perf.py` | pipeline + tests |
| Violet static validator | `scripts/nemo_static_title.py`, `test-nemo-static-title.py` | manifest validation |
| Android Pokopia | `platform/android/pokopia/` (35 tracked candidates) | port, renderer, build scripts, probes, licenses |
| Android activity | `PokopiaGameActivity.kt`, `pokopia_cover.jpg`, `pokopia_hero.jpg` | UI |
| Artwork | `assets/steamgriddb/0400A3A01EE4C000-{grids,heroes}.jpg`, `POKOPIA-SOURCES.md` | official art, provenance only |
| Research | `switch2-recomp-research/` | do **not** add as-is |

Ignored but referenced by claims: `workspace/pokopia/` (private game data,
generated C, 1.3 GB+ builds), `evidence/`, `docs/POKOPIA.md`,
`docs/POKOPIA-PERFORMANCE.md`, `docs/NEMO-STATIC.md`,
`docs/POKOPIA-ANDROID-HANDOFF.md`, `platform/android/_deps/pokopia-libs/`.

### Nemo submodule — uncommitted (18 modified, 14 untracked)

Modified: `CMakeLists.txt`, `MODLOG.md`, `NEMO_STATE.md`,
`THIRD_PARTY_NOTICES.md`, `nemo/cpu/wonder/bridge.cpp`,
`bundle/CMakeLists.txt`, `bundle/exports.cpp`, `code_guard.h`,
`execution_frame.h`, `executor.h`, `texture_cache.h`,
`vulkan_texture_cache.cpp`, `runtime/horizon/arm_recomp.cpp`,
`violet_camera_probe.h`, `wonder_bundle.cpp`, `tests/wonder_static.cpp`,
`tests/wonder_dso.cmake`, `tests/violet_camera_probe.cpp`.

Untracked (must be added or the static build/UI references will break):
`nemo/cpu/wonder/arm_simd_math.h`, `atomic_load.h`, `inline_checked.h`,
`las_helpers.h`, `nemo/runtime/horizon/checked_normal_range.h`,
`nemo/tests/checked_normal_range.cpp`, `scripts/build-static-title.py`,
`scripts/correct_simd.py`, `scripts/las-static-overlay.py`,
`scripts/las_nemo.py`, `scripts/static-compiler-requirements.txt`,
`scripts/test-arm-simd-math.py`, `scripts/test-las-nemo.py`,
`scripts/test-wonder-simd.py`.

## Verification performed for this review

| Check | Result |
| --- | --- |
| `scripts/test-violet-update-launcher.py` | 12/12 pass |
| `scripts/test-violet-fps-mod.py` | 9/9 pass |
| `scripts/test-pokopia.py` | 6/6 pass |
| `scripts/test-pokopia-perf.py` | 6/6 pass |
| `scripts/test-nemo-static-title.py` | 13/13 pass |
| `cargo test -p nebby-core` | 33/33 pass |
| `cargo test -p nebby-desktop` | 45/45 pass, 5 ignored |
| `cargo check -p nebby-ui -p nebby-cli` | pass |
| Nemo `static-fixture/static-tests fixture.raw` | pass (real emitted integer/SIMD/memory/BL/RET/BR/TLS/SVC/exclusive/fail-closed; 0 Dynarmic calls) |
| Nemo `checked-normal-range` | pass |
| `:app:assembleDebug` (arm64) | **BUILD SUCCESSFUL**, APK 209 MB, includes `libpokopia.so` (162 MB compressed) |
| Violet static gameplay | 312 s, 4 modules, 0 Dynarmic/fallback/fault; actual gameplay screenshot; ~15 FPS, not 60 |
| Android Pokopia on A25 | world reached; ~7.5 FPS; sync/memory issues open; not playable |

Not run for this review: the Nemo `test-arm-simd-math.py`, `test-las-nemo.py`,
`test-wonder-simd.py` harnesses (they require explicit `--headers/--output`
inputs), a fresh full Pokopia regeneration/build, a new A25 run, and any push.

## Merge blockers (must fix before Gitea)

1. **Nothing new is committed.** `git status` has 20 modified paths + 17
   untracked groups. A merge/push now ships none of it.
2. **Nemo pointer is stale and the submodule is dirty.** Static Violet exists
   only in the working tree. Commit the 18+14 files inside
   `runtimes/nemo/source`, push the Nemo branch, then stage the updated
   submodule pointer in the parent.
3. **Do not add `switch2-recomp-research/`.** It would add ~649 MB of
   non-ignored files plus nested `.git` directories. Either leave it out or
   first add `switch2-recomp-research/upstreams/` (and any generated/private
   leftovers) to ignore rules and copy only selected docs.
4. **Docs are ignored.** `/docs/` is in `.gitignore`; `README.md` links to
   `docs/POKOPIA.md`, which will 404 for everyone else unless the file is
   force-added (`git add -f`) or `.gitignore` gains explicit exceptions.
   `docs/NEMO-STATIC.md` and `docs/POKOPIA-ANDROID-HANDOFF.md` are also
   ignored and should be included for the same reason.
5. **Private inputs are intentionally absent.** `workspace/pokopia/` and
   `_deps/pokopia-libs/` are ignored. That is correct for game data and the
   373 MB library, but it means a fresh clone cannot play Pokopia or build the
   static Violet bundle until the user imports their own data. State this in
   README/docs rather than implying a ready-to-run Android/desktop build.

## Risks and caveats (should fix or explicitly accept)

- **Licensing:** `platform/android/pokopia/android_resolution.c` is
  GPL-3.0-or-later; the LAS renderer is MIT; bcdec is dual-licensed. The
  notices are updated, but adding GPL source to an MIT-rooted repo needs an
  explicit project decision. The private Pokopia/Nemo runtimes remain separate.
- **Artwork:** the two Pokopia JPEGs are official artwork with source links but
  no redistribution licence. This follows the existing SteamGridDB pattern;
  still a rights-holder risk.
- **Android Pokopia performance:** ~7.5 FPS on the tested A25, with
  GPU-sync/memory experiments still open. Do not advertise Android Pokopia as
  playable or as a 30 FPS result.
- **Stale docs:** `MODLOG.md` says "A25 not attached" while later A25 evidence
  exists; `NEMO_STATE.md` still says Violet static is "IN PROGRESS" while
  `docs/NEMO-STATIC.md` records a completed gameplay run. Reconcile before
  merge.
- **Large build outputs:** the static Violet `.so` is 1.3 GB and generated C is
  ~3 GB; the Android `libpokopia.so` is 373 MB. They must stay ignored and out
  of releases unless packaging is deliberately designed for them.
- **Absolute local defaults:** `scripts/run-violet-fps-mod.py` still defaults
  to `/home/granddijay/Downloads/...` and `/mnt/samsung/...` (pre-existing, but
  worth replacing with required arguments or config values).
- **UI state persistence:** selecting static clears the in-memory 60 FPS flag;
  verify the settings write path actually persists it on every selection route.

## Recommended merge sequence

1. Commit and push Nemo first:
   - add all 18 modified + 14 untracked files in
     `runtimes/nemo/source`, commit on `feature/violet-profile-settings`,
     push to `origin` (Gitea Nemo).
2. In the parent, stage the new submodule pointer plus the Violet/Pokopia
   integration in **separate commits**:
   - `Violet: offline static bundle build + strict launch validation`
   - `Pokopia: desktop static backend, CLI/UI, tests`
   - `Pokopia Android: ARM64 port + activity/UI (source only)`
   - `docs: Pokopia and static Violet handoff`
   - `assets: Pokopia artwork + provenance`
3. Force-add only the intended docs:
   `git add -f docs/POKOPIA.md docs/POKOPIA-PERFORMANCE.md docs/NEMO-STATIC.md docs/POKOPIA-ANDROID-HANDOFF.md`.
4. Leave `switch2-recomp-research/` untracked. If it must be preserved in
   Gitea, move it to a separate repository or copy summaries only after
   excluding `upstreams/`, `private/`, `repos/`, and all clones.
5. Run the test set above once more, then `git push origin feature/android-moon`.
   The branch is 21 commits ahead of `origin/main` and 0 behind, so the Gitea
   PR can fast-forward; review the file list before clicking merge.
6. Do not use `git add -A` or `git clean` in this tree.

## Decision options

- **Safest:** merge only the already-committed `a7a1213` work now, keep this
  review as the follow-up plan.
- **Recommended:** commit the slices above, exclude research, push Nemo +
  parent, then merge.
- **Do not:** merge the working tree wholesale, add `switch2-recomp-research/`,
  or claim Violet static/Android Pokopia are fully verified playable.
