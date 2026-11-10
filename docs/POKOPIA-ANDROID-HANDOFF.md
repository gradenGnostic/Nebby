# Pokopia Android continuation

Active goal: boot real Pokopia through Nebby's existing Android launcher on Galaxy A25; desktop runtime and saves stay intact. No emulation fallback, no game assets in tracked files.

## Device and toolchain (2026-11-03)

- ADB serial R5CX608Y1SN, SM-A256B, Android 16/API 36, arm64-v8a.
- Stock Mali-G68 driver, Vulkan 1.1.177. Native executable probe verified on phone.
- BC, float64, shaderInt64 absent; ASTC/ETC2 supported. No dynamic rendering/synchronization2/extended dynamic state advertised. Timeline semaphore extension supported. Buffer alignment 64 bytes.
- Device local heaps: 6,651,568,128 and 104,857,600 bytes; integrated shared memory, not extra physical RAM. MemTotal 7,575,992 KiB, MemAvailable about 3 GB at first probe. Storage initially 9 GB free.
- Guest mapping tests at 0x7000000000, 0x8000000, 0x100000000 succeeded with safe MAP_FIXED_NOREPLACE and one-page commitment. This shell-process result is not yet app-process verification.
- NDK `/opt/android-sdk/ndk/29.0.14206865`, API29 clang. Gradle8.10, AGP8.5.2, compileSdk34, JDK17.

## Existing architecture

`platform/android/app`: com.nebby.moon.debug. MoonActivity is the library; MoonGameActivity uses SDL2/libmoon_android, VioletGameActivity uses namespaced SDL3/libnemo in :violet. Existing GameControlsView and ControlBackend are shared. Existing package saves must survive adb install -r. Never uninstall or clear data.

Pokopia desktop is `workspace/pokopia`, v12, independent game profile. Android changes are prepared in `workspace/pokopia/android/runtime`, leaving desktop and generated C untouched. `platform/android/pokopia/port.py` reproduces the runtime overlay. `build.py game|runtime|all --jobs 2` uses a separate incremental ARM64 object cache. Runtime-only changes must reuse generated objects.

## Verified checkpoints

- Connected device and stock Vulkan capabilities captured.
- First unchanged generated C chunk compiles for ARM64 with portable FP helpers.
- All 331 chunks plus 3 module tables (334 inputs) compiled; ARM64 shared library linked with --no-undefined.
- All 96 runtime/boundary objects compiled. FP directed-rounding/FZ and fiber roundtrip probes PASS on phone.
- APK build PASS. With injected ABI, the fresh APK is in `app/build/intermediates/apk/debug`, NOT the stale `outputs/apk` file. Always use `pokopia/build-apk.sh`.
- Owned ExeFS and full RomFS hashes verified after transfer. Phone storage about 2.2 GB free after game data.
- Guest launch not yet verified.

## Port decisions

- Existing generated portable C is retained; x86-only MXCSR slow paths use fenv on ARM64, guest FZ synchronized to host FPCR. Full guest FP behavior needs on-device test coverage.
- AAPCS64 fiber assembly saves x19-x30, d8-d15, FPCR/FPSR; Android platform register x18 remains per host thread.
- The optional x86 asynchronous redirect cannot execute on ARM64. Temporarily use the existing cooperative scheduler; unsupported redirect entry aborts explicitly. No CPU emulation.
- Bionic thread join/affinity adaptations are local to the Android overlay.
- Use vendored Vulkan headers for declarations; this does not supply unsupported GPU features. Actual renderer fallback work still required.

## References and evidence

All six requested upstream repositories fetched into ignored `evidence/pokopia-android/upstreams`. They are references, not wholesale replacement runtimes. Inspect upstream AGENTS before edits; no edits to SDL or upstream clones are needed.

LASRecompAndroid/BOTWRecompAndroid have classic render pass and synchronization1 adapters plus BC CPU decode; TOTKDroid has ARM64 Android platform/runtime examples. nx2android uses native code loading and requires BC-capable GPUs for its supported path, so it cannot be adopted unchanged for this Mali. xFractals/pokopia-native provides Pokopia NVN2/game-specific reference material.

Evidence root: `evidence/pokopia-android/`. `device-vulkan.json` is Android's full vkjson; `capabilities.txt` is the native NDK probe; build logs and incoming diff are retained. `platform/android/pokopia/capabilities.c` is the reproducible probe source.

## Commands

```sh
cd /home/granddijay/Nebby
adb -s R5CX608Y1SN devices -l
python3 platform/android/pokopia/build.py game --jobs 2
python3 platform/android/pokopia/build.py runtime --jobs 2
adb shell /data/local/tmp/nebby-pokopia-capabilities
```

## Latest checkpoint

- Debug APK installed via `adb install -r -t` (test-only injected ABI build). Pokopia is selectable in existing Nebby library and uses a separate :pokopia process, SDL3 lifecycle, GameControlsView and independent private save.
- Real phone launch verified library loading, fixed guest mapping, NSO relocation, SDK init, actual `nnMain`.
- First build correctly rejected Vulkan1.1. Legacy build created the real Mali Vulkan device, VMA and timeline semaphore and continued into game graphics setup. This is milestone6, not rendered gameplay.
- Classic render passes adapted from a single MIT LASRecompAndroid file; synchronization1 adapters tested by GPU buffer copy and a nine-submission timeline batch. Fixed state moved into GKey/graphics pipeline creation. Recorder optimization disabled while classic passes are integrated.
- BC1-BC7 CPU decode added to Android texture upload/WriteTexels paths. Signed BC4, BC1 RGB/edge bounds and BC6 HDR alpha probes PASS on phone. GPU-written BC re-encoding/readback remains unsupported, as with existing decoded ASTC readback; do not claim full texture correctness yet.
- 233 captured real shader inputs compiled on the desktop with f64=0, sbuf=64, subgroups16/16/16 and gather8, then transferred privately. None declares Int64/Float64. One missing formatless-read capability is repaired in runtime module creation (the phone supports the feature); ordinary shader interlock declaration stripping already existed. This build-time compilation avoids executing the Linux NativeAOT translator on Android. Unseen shader variants still need build-time compilation; the runtime does not fake a successful translation.
- Legacy boot was killed by Android LOW_MEMORY: exit-info reports RSS4.5GB. monitor status peaked VmRSS4,974,584KiB, mostly RssFile4,740,876KiB; smaps_rollup at that sampling pair reports much less normal process memory. GPU driver mappings are not captured faithfully by ordinary PSS. Do not confuse reserved VA108GB with resident or physical RAM. Full-pool GPU shadows are the suspected allocation source.
- Current staged fix: defer import-pool backing and allocate shadow buffers for actual NVN buffer/binding ranges; retain existing dirty synchronization/write-back/retirement. Metadata source `android_pool.inc`. Device maxStorageBufferRange is268435456. Overlapping backing growth explicitly aborts pending a safe implementation; this may be the next blocker. Fix also points translator identity at runtime/totk_xlate.id (previous legacy run used an all-zero identity and could not use the prepared cache).
- `runtime-lazy*.log`, `apk-lazy.log`, `install-lazy.log`: current rebuild/deployment; inspect process/session before repeating.

**Not verified:** Loading Ditto, any game frame, world geometry, gameplay, audio playback, FPS. Current next action: launch the lazy-pool build through Nebby, capture boot log plus memory/exit-info, resolve the next concrete allocation/rendering failure.

Build artifacts: unstripped `workspace/pokopia/android/libpokopia.unstripped.so`, staged stripped library under `_deps/pokopia-libs/arm64-v8a`; no ExeFS/RomFS or asset files in APK; the privately generated native game library is included for this local test. Previous APK and Moon/Violet saves backed up under evidence root. Header publishing is atomic to avoid modifying compiler inputs in place.

### Continuation: exact buffer ranges

The lazy run passed first graphics pipeline creation/frame-5 draw recording, then
exited with status70 (not LOW_MEMORY). `boot-lazy-final.log`, `exit-lazy.txt`,
`boot-range-probe.log` identify allocator padding as the next blocker: NVN buffers
`[0x23853a100,0x2386ba100)` and `[0x2386ba100,0x2386ea100)` are adjacent, but
rounding their index entries to pages created a false overlap. Current change
keeps logical index ranges exact, keeps backing allocation page alignment inside
shadow_pool, and clamps resolved available bytes to the logical end. Real overlap
still aborts; safe growth/migration remains unimplemented if actually needed.

Build cache now hashes included `.inc` files as well as headers. Previous build
logic ignored changes to android_pool.inc; the diagnostic build forced the full
runtime header closure and confirmed raw/selected requests on phone. Generated
game chunks remain cached. Latest build/test labels `exact-range`.

Memory-lazy monitor sampled peak VmRSS2,241,796KiB, RssAnon1,637,844KiB,
RssFile592,056KiB. These are sampled process counters, not independent GPU memory
measurements; no visible game frame or FPS is verified yet.

### Loading Ditto verified on actual device

User observed Ditto jumping; fresh screenshot `evidence/pokopia-android/ditto-live.png`
confirms the real game loading sprite (sideways/stretched). Second capture
`ditto-live-2.png`, log `boot-ditto-live.log`, memory `meminfo-ditto-live.txt`.
Milestone7 VERIFIED. User explicitly requests waiting for loading/gameplay before
fixing orientation; do not rebuild/restart this live run for orientation yet.
Current process29710 remains alive. Frame logs reported initial60s918frames,
15.3FPS/1%low7.3, then547frames9.1FPS/1%low4.0. These measure loading animation,
not 3D gameplay performance. Latest top RSS2.7GB, threadcount115; guest worker
threads active. World/gameplay/player movement remain unverified. Watch current
run and inspect progress if loading persists. Log `boot-loading-watch.log`.

### Device loss and orientation investigation

User now authorizes fixing orientation alongside GPU failure. Exact-range run
reached1951frames, additional real postprocessing pipelines, then
VK_ERROR_DEVICE_LOST. `boot-loading-watch-3.log`, `exit-ditto.txt`,
`logcat-ditto-exit.txt`. No world scene was captured before exit.

Khronos Android validation v1.4.363.1 downloaded into ignored evidence; ARM64
layer staged temporarily alongside libpokopia. Enabled debug settings:
enable_gpu_debug_layers=1, gpu_debug_app=com.nebby.moon.debug,
gpu_debug_layers=VK_LAYER_KHRONOS_validation,
gpu_debug_layer_app=com.nebby.moon.debug. Initial enable_gpu_debug_layers and
gpu_debug_app were null. Remove these temporary settings after debugging.
Validation enabled in entry.cpp. Layer consumes additional memory; do not treat
validation-run FPS as performance baseline.

Validation identifies prebuilt compute modules32x32 and1024x1 exceeding Mali512
invocations; actual dispatch tracing added to distinguish unused prewarm stages.
Oversized1024x1 module has shared memory/barriers; arbitrary local-size reduction
would be incorrect.32x32 modules have no shared/barrier/subgroup instructions.
No compute-size workaround implemented yet. Another validation error was opaque
swapchain alpha unsupported (only INHERIT); select actual supported alpha now.

Orientation: original preTransform=currentTransform falsely declares pre-rotated
content. Request IDENTITY if supported. Keep queried currentExtent (2263x954);
swapping dimensions caused recreate loop. Android SUBOPTIMAL is expected for
identity on a rotated surface; don't recreate solely for SUBOPTIMAL, still
handle actual resize and OUT_OF_DATE. Current test label surface-stable,
installed successfully; inspect live process/log before restarting.

Orientation VERIFIED fixed: `evidence/pokopia-android/orientation-stable-2.png`
shows upright, proportionate loading Ditto. Identity transform, unchanged queried
extent, actual supported compositeAlpha and no SUBOPTIMAL recreate loop are the
combined working presentation fix. Latest live process3063, label surface-stable.
Do not revert to previous transform or swap width/height.

The upright validation run also loses the device on loading transition, now at
frame1560 (frame count varies). `boot-surface-stable-final.log`: actual dispatch
32x32 shader input prefixf399e59f groups16,16,1; 1024x1 shaderc313dd0d groups1,1024,1
twice. Both exceed512 and are actually used. This confirms a real compatibility
blocker, not solely unused prewarm errors. Orientation fix remains verified.
Preserved local APK `workspace/pokopia/android/nebby-ditto-upright.apk`, hash in
`evidence/pokopia-android/ditto-upright-apk.sha256`. Need correct virtualized
compute workgroups (including shared memory/barriers for1024x1 FFT shader).

### Compute coarsening implemented and deployed

`platform/android/pokopia/coarsen-shaders.py` builds offline GLSL/SPIR-V using
SPIRV-Cross (source cloned under ignored upstreams, binary workspace Android
spirv-cross-build/spirv-cross), glslangValidator, spirv-val. 19 oversized shader
modules pass SPIR-V validation. Independent32x32 workgroups execute two logical
y-halves per physical lane using32x16; group counts unchanged.1024x1 uniform FFT
uses512 lanes, executes both logical halves within each original barrier phase,
then synchronizes. All original arithmetic/indexing/resources retained. Unknown
barrier shapes rejected. No invocation, shared write or synchronization skipped.
Generated shaders remain private ignored assets; tracked files contain only the
transformer and synthetic verification harness.

`compute-compare.c`: actual Vulkan original versus coarsened FFT on RTX2060SUPER
using synthetic input,8192complex output samples, max_error0,16384nonzero values.
Actual Mali coarsened run succeeds. Cross-device32768float components finite,
max difference0.0016040802, RMS0.000156974595, peak622.99646,
max/peak2.5747822e-6. A first strict allclose(rtol1e-4,atol1e-3) comparison failed
24components; report measured difference, don't claim bitwise cross-device
identity. Same-GPU original/coarsened equivalence is exact for this sample.
Evidence fft-compare.txt, fft-mali-probe.txt, fft-cross-device.txt and raw arrays.

19 coarsened `.spv` files deployed over matching private Mali cache entries;
original cache on desktop is unchanged. Current run label coarsened, same APK
surface-stable. Runtime-only/no generated C/APK rebuild needed for shader cache
update. Check live log/pid before restarting. Need verify loading transition and
next errors. GLSL-generated modules have real local_size<=512. Reflection JSON
remains unchanged (same resources/bindings). Orientation stays upright.

### Coarsening fixes limits but device loss persists

`boot-coarsened-live.log`: no workgroup-limit validation errors, actual transition
frame1563 dispatches32x16 and512x1, but still VK_ERROR_DEVICE_LOST. Do not claim
GPU failure fixed. Correctness fallback remains necessary, additional blocker
exists. Mali standalone FFT stress with1024rows (same1x1024groups as realgame),
2097152nonzero components and no invalid outputs passes; fft-mali-stress.txt.

Temporary diagnostic overlay in mali.py activates serial GPU completion checks
at first dispatch with>=512physicalinvocations. After each recorded op: end pass,
vk_sync_split submits real work, vkQueueWaitIdle checks, log operation/checkpoint,
restore commandbuffer bindings/state. Every original command retained. This can
alter timing; if failure disappears investigate synchronization/lifetime rather
than treating serialization as permanent performance fix. CurrentAPK label
gpu-checkpoint, installed, launched. Preserve upright presentation/coarsened
phone cache. Next action inspect checkpoint logs at loading transition.

### Serial transition results / buffer aliasing

`boot-gpu-checkpoint-live.log`: all68GPUcheckpoints complete atframe1572,
including bothFFT dispatches. No device loss under per-op serial submission;
this narrows remaining fault toward synchronization/lifetime or render-pass
boundary handling. Does not establish a permanent serialization fix.

Next fatal is a true range overlap: raw0x241ee2740+0x400020 followed by
0x2422e2740+0x100020 (32bytes overlap). Current android_pool.inc keeps ordinary
non-COMPRESSIBLE/non-SHADER_CODE buffer pools in one backing, on first use, to
preserve arbitrary aliasing. Texture/compressible multi-GiB heap remains lazy
(wholesale allocation was LOW_MEMORY). This temporarily disables range splitting
for ordinary buffer pools, may cost memory/copy bandwidth; measure before tuning.
Latest build buffer-alias in progress. Serial GPU checkpoints retained to reach
next milestone, later bisect serialization down to the required correctness
barrier/lifetime rule. monitor.py accepts optional duration seconds; >45s samples
once per second. Need long startup memory capture with new policy.

Buffer-alias run loses GPU before coarsened dispatch/serial checks activate,
after first60s264frames (4.4FPS). Whole332MiB shadow makes original unsafe CPU
rewrite race more likely. Not a confirmed causal proof yet. Current prepared
mode2 waits queue idle before vk_mem_shadow_sync overwrites mapped shadows.
HOST_COHERENT alone does not synchronize ownership. Mode1 retains per-op GPU
checkpoints. entry reads private runtime/gpu-sync-mode ('1'/'2'), default2.
Build label shadow-owner. This is conservative correctness synchronization,
performance may need buffer-range snapshots/rings after gameplay is stable.
Do not claim GPU failure fixed until phone passes transition. Buffer-alias APK
preserved workspace/pokopia/android/nebby-buffer-alias.apk; logs/exit captured.

### Shadow ownership wait did not fix device loss

Mode2 shadow-owner run failed early before a compute dispatch, same device-lost
error. `boot-shadow-owner-final.log`, `exit-shadow-owner.txt`. Do not claim
ownership wait as proven root-cause fix. Full regular-pool backing also caused
earlier GPU losses and copy bandwidth cost, so reverted that experimental policy.

Current read-alias policy keeps small exact ranges. When two ranges overlap,
allow duplicate backings only as read views: check no pending GPU write intersects
the shared bytes; mark both views alias. vk_mem_gpu_pending explicitly aborts any
later GPU write through an aliased view (conservative; needs shared backing if
used). This preserves identical read data while rejecting unsupported alias
writes instead of silently making stale GPU data. Hypothesis: observed32byte
vertex-range overlap is read-only. Need verify on actual loading transition.
Latest build label read-alias; select mode1 via private gpu-sync-mode file to
retain the known transition-completing per-op GPU diagnostics. Mode2 remains
available for later synchronization isolation, default2 in entry.

Read-alias APK built/installed, private files/pokopia/runtime/gpu-sync-mode now1;
current run PID11435, label read-alias, 900s memory monitor. No generated game
recompile. First60s737frames12.3FPS (loading only), no validation errors so far.
Inspect boot-read-alias-live.log/current phone before touching active run.
Per-op checkpoints activate at first coarsened dispatch. Future mode2 trial must
use this smaller-backing policy too; mode2 failure was tested with whole332MiB
pool, so allocation and synchronization variables were not isolated in that run.

### Read-only alias assumption disproven; buddy backing trial

After user save-file question/resume: current phone exited; latest log copied to
boot-read-alias-current.log. Per-op checks68allcomplete, then alias guard finds a
pending GPU write in the32shared bytes. Therefore duplicate read-only backings
are not applicable. Removed this policy/alias flags/guard.

android_pool.inc now rounds the actual selected view to the smallest
pool-relative power-of-two buddy interval (minimum existing4KiBshadow page;
clamp at pool end). Adjacent overlapping views resolve to the same VkBuffer.
The observed old4MiB+32range0x241ee2740 and new1MiB+32range0x2422e2740 both fit
one8MiBbacking[0x241bfa000,0x2423fa000). This is derived, not a fixed game address
or unconditional success. Main early64MiBNVNbuffer expands128MiB, still less
than whole332MiBpool. Existing backing growth/coalescing remains explicitly
fatal if a future larger buddy overlaps a live smaller buddy; requires safe
migration if encountered. No GPU alias writes ignored.

Latest build labels buddy and buddy-page (second ensures minimum page granularity
included). Install-buddy-page pending in tool session36624, inspect log/session
before launch. Phone private gpu-sync-mode remains1 (per-op checks). Prepared
mode2 ownership wait not claimed fix; was tested with whole-pool policy and failed.
Current next action launch buddy-page APK, monitor through transition, check
actual screenshot. Upright Ditto already verified; no world/gameplay yet.

### Deferred shared-backing migration implemented

Buddy run PID14062 reached first60s505frames8.4FPS then needed same-base2MiB->4MiB
growth[0x240ffa000,...], before transition. Latest overlay adds proper deferred
migration for draw/dispatch preparation (and UpdateUB whose resolve precedes copy):
- android_materialize requests migration and returns an unresolved preparation;
  actual guest vkCmdDraw/Dispatch calls in vk_exec_draw.c are guarded while pending.
- walk completes the valid preparation prefix via barrier/split, waits queue idle,
  calls vk_android_migrate, clears binding caches, retries the SAME guest op.
  No guest draw/dispatch is omitted from the completed stream.
- migration allocates larger nested buddy, copies guest bytes then overlays old
  mapped GPU contents (including not-yet-written-back GPU writes), removes old
  entries, publishes new shared backing/index generation. Old buffers/metadata
  stay alive on parent list until finalization; shutdown handles retired children.
- growth outside supported retryable preparation still fatal, not stubbed; later
  xfer growth may need another safe path if actually encountered.
Runtime100inputsPASS. Latest link/apk/install-migration underway session15493.
Phone gpu-sync-mode remains1. Need launch and capture migration logs; no claimed
world/gameplay yet. Retained old allocations cost memory, measure via long monitor.

Migration-mode1 run PID15005 successfully migrated2backings into4MiBregion,
then continued2minutes; 60s555frames9.2FPS followed340frames5.6FPS. Later GPU lost
before coarsened-dispatch checkpoints activated. Capture boot-migration-live.log.
This means allocator stop resolved, GPU fault still unresolved. Current next run
uses SAME APK/policy with private gpu-sync-mode2, testing shadow ownership wait
with smaller buddy backings (previous mode2 test used whole332MiBpool). Label
migration-owner; monitor session35980. No rebuild required. Inspect current
phone/log before restart. Consider checkpoints from first op if this still fails;
current mode1 activates only at first coarsened dispatch, too late for early loss.

### Full-boot checkpoints and external-memory probes

Migration-owner mode2 reachedtransitionframe1035 then device-lost again. Log
boot-migration-owner-live.log. Between-submission ownership wait insufficient.
Latest APK full-checkpoints: mode1 checks every GPU op FROM BOOT (active=1),
also enables VK_EXT_validation_features synchronization validation. Built and
installed successfully before probes, now launched (monitor session50774 label
full-checkpoints). Need inspect actual log/pid; no new zero-copy integration yet.

New relevant reference: nx2android/probes/vkzc.c (MIT per README sectionLicense,
nxnative/LICENSE copyright2026seedds). Compiled unmodified probe into ignored
workspace/android, ran standalone while game inactive:
- opaqueFD buffer export fails vkCreateBuffer -1000072003.
- ordinary Vulkan mapped-memory mremap fails EINVAL.
- AHB BLOB CPU_READ/WRITE_OFTEN maps/imports but WRONG data, cached incoherency.
- private variant with CPU_READ/WRITE_RARELY maps/imports and both64MiBCPU->GPU
  copy/rewrite checks have0wrongwords. CPUread64MiB747ms vsanonymous21ms confirms
  uncached mapping; CPUwrite6.9ms. VkMemoryType1flags0xb, not HOST_COHERENT even
  though external rawfd mapping behaves uncached. Must not assume ordinary
  cached AHB mapping coherent or enable without further API/coherency checks.
Evidence vkzc-{fd,remap,ahb,ahb-rarely}.txt, probe source private variant
vkzc-rarely.c, original nx2android clone. Device advertises AHB/externalFD/dmabuf.
Potential path avoids shadow mirrors and copies using imported AHB memory at
existing guest addresses. NOT IMPLEMENTED. Must preserve guest bytes and stop
CPU guest/host writers during fixed remapping; blind live mmap could lose writes.
Thread pause/signal/quiescence protocol needed, plus safe restore at finalization
and allocation ownership/lifetime; don't blindly remap running guest memory.

Actual latest full-checkpoints launch: PID13428, mode1, checkpoint2256/frame226,
new log boot-full-checkpoints-current.log. Earlier boot-full-checkpoints-live.log
was STALE mode2 log: cold launcher tap happened before UI ready; retry after
UI inspection launched correctly. Verify PID+NEBBY_GPU_SYNC_MODE/log freshness
when launching, don't attribute stale log to a new test. Sync validation enabled;
no new validation errors yet. Screenshot full-checkpoints-current.png (black
between loading animation frames, not3D). Battery screenshot12%; USB state in
battery-current.txt. Avoid running memory-import GPU probes concurrently with
active game (they ran while library screen inactive).

Full-boot diagnostic ACTUAL run PID13428 completed6109per-opcheckpoints atframe547,
then device-lost, with no unmatched guest checkpoint and no synchronization
validation error (only expected identity-transform performance warning).
Log boot-full-checkpoints-final.log. This means per-op guest-stream waits are
not sufficient; upload/presentation/final signal submissions outside walk remain.
Latest all-submits build now wraps BOTH vkQueueSubmit and vkQueueSubmit2 adapters
with mode>=3 begin/complete logging and queue idle before caller releases queue
lock, records caller library offset/CB/signals. Also checks vkQueuePresentKHR
inside queue lock. Mode3 preserves normal guest command-buffer structure, traces
all submissions; mode4 additionally per-op splits/waits. entry accepts1..4.
Build session93296, logs runtime/link/apk-all-submits. Need install, private
runtime/gpu-sync-mode3, launch only after UI ready, verify fresh log/PID. This
should identify failing upload/present/final guest batch. No AHB integration yet.

### User steering: lower resolution and fix touch controls

User confirms title/PressA reached but laggy, touch controls didn't progress;
requests0.5x or0.3x. All-submits mode3 reached real title repeatedly (screenshot
all-submits-transition.png, log boot-title-verified.log), non-silent audio samples
reach SDL (peaks3k..4k). No audible verification yet. Later processSIG9/status9,
RSS3.6GB, no runtimefatal; could be external/user exit or pressure, not provenLMK.

Implemented frame-latched Android tap edges (minimum2present frames), separate
nativeResetInput for pause/forcedrelease, JNI/raw/guest/npad logging. Needed
because shortdown/up pulses can be missed at3..5FPS. Must verifyactualApress.

New PRIMARY reference drakolordx7/pokopia-recomp (cloned under evidence). Verified
Pokopia2.0.1NSObuild76a489f3bd3642fa5e18bd83d32c98bacc5f7d0e matches its getter/site
analysis. GenericTOTK_RENDER_SCALE has no Pokopia patchsets and woulddo nothing.
Android resolution_overlay.py copies ONLY4generatedchunks into ignoredAndroid
workspace, preserving originalgeneratedsources, renames4originalgetterdefs and
adds correct viewport/dynres/terrain-copy hook calls. android_resolution.c calls
originalgetters then scalesdimensions; fixes authored1920x1080 viewports/screen
constants/replay and80x45terrain occlusion source rect. Default0.5=960x540,
0.3=576x324. envPOKOPIA_RENDER_SCALE, private runtime/render-scale file. Overlay
refuses otherNSObuilds. GPL3analysis/adaptation notices recorded. Helpers prototype
checks exactsites; only4generatedARMobjects rebuilt (PASS), notallgame.

Pokopia pause menu now offers Renderresolution(restart):0.5x,0.3x,1x, persistsfile
thenreturns to library torestart. Nativeentrydefault0.5. Frame-latch changes are
Pokopia-specific, sharedMoon/VioletGameControlsView remainsunchanged.
Latest link/apk-halfres-input PASS; tool51216 completed. NEEDINSTALL/TEST. Keep
mode3to retain known title-reaching queue ordering. VerifyfreshPID/log960x540,
newtitle screenshot, shortA tap leadsactualguestnpad, thencontinue save/world.

### Black world / performance investigation (latest user request)
Captured actual gameplay UI with entirely black world in black-world-user.png;
boot-black-world-user.log confirms gameplay continued, non-silent PCM, but world
geometry not verified. Exited via am force-stop per user instruction. Gameplay
falls to0.2..0.5FPS; recorded1%low3.9FPS is unreliable/stale, do not report as
real gameplay1%low. Replay ~5.5seconds/frame.
Concrete rendering blocker:44distinct shader translation failures, unavailable
Android translator. Previous in_store only persisted successful translations,
so unseen inputs were LOST. port.py now saves real inputs even on translator
unavailable. Capture build installed; got first16new requests near title.
prepare-device-shaders.py pulls inputs only while process stopped, compiles
with host Mali options, preserves host originals against device-coarsened
imports, applies supported coarsening and deploys cache.249inputs compiledPASS
(6translations, remaining variants reuse masks). Must capture remaining world
requests after next run, compile/deploy/retry. Native shader translator still
missing; this is offline preparation, not a complete standalone shader solution.
Performance evidence: atframe600153923MiBshadowcopies/2033untrackedqueries in40s;
stock kernel userfaultfd WP unavailable. Added opt-in NEBBY_SHADOW_FREEZE via
private runtime/shadow-freeze=1. Reuses existing mem_freeze/thaw on2MiBregions,
stamps whole region into shared generations after each thaw, keeps unfreezable
regions dirty, protects BEFORE copying. Existing host I/O mem_thaw hold retained.
ARM fault port had err=0 so could never thaw frozen pages; now decodes actual
LinuxARM64 ESR context WnR/EC with bounds checks (android_fault.h). Real device
fault-probe.c PASS (1writefault, correct retried value123), fault-probe.txt.
Validation now opt-in via runtime/validation=1 (defaultoff), retained diagnostics
and mode3queuewaits. Do not remove mode3waits blindly: prior modeslostGPU.
Latest runtime/link/apk-shadow-freeze PASS, install underway.

Write tracking first test: loading frame600shadow data copied5068MiB in1.845s
versus153923MiB/40.08s before. First60sec627frames/10.4FPS vs5.5before, but
not equivalent gameplay and laterloading slowedto0.8FPS. Do not claimplayable.
Initialfreezeonlyshadow, textures stilluntracked: simpleperf secondloading
sample13.89%self pokopia_bc_decode, textureuploadcallstack~17%. Extended
android_stamp_untracked to vk_mem_changed/snap_regions/query_stamp shared
generationtable, freezes/stampswhole2MiBregion on every observed thaw.
Refusedfreeze staysdirty. Protectedbeforecopy, existinghostI/Othaw retained.
CPUprofiler works ONLY shell simpleperf record --app com.nebby.moon.debug
-p PID --duration10 -g -o /data/local/tmp/NAME.data (run-as directlyfails
security.perf_harden; no systempropertychange needed). Loading reports in
simpleperf-report.txt/simpleperf-callgraph.txt/loading2-{report,children}.txt;
first rawsample loading-perf.data.17%SDL/SkiaUIpath. GameControlsView now has
backendcontinuousRedraw defaulttrue (Moon/Violet unchanged), Pokopia overrides
false, drawsontouch/layout/reloadonly. Mustverifyoverlaystaysvisible/inputworks
whilegameupdates; continuousredraw had letterboxcompositingworkaroundcomment.
Verbosequeue/dispatch/presentlogs nowoff unlessprivate runtime/gpu-trace=1.
IMPORTANTmode3stillwaitsEVERYsubmit/present; traceoffdoesNOTremovequeuewaits.
Latest runtime/link/apk/install-texture-freeze PASS. Freshlaunchunderway.
Private shadow-freeze=1, gpu-sync-mode=3,render-scale=0.5,validationdefault0.
NativeAOTshadertranslator stillhostonly; Androidcaptured249inputvariants,
only16oforiginal44failurescapturedbeforestoppingtitle. Needcontinuepasttitle
intoworld, pullcompilemissinginputsagain. Shader preparationrefusesliveprocess
andcoarsensoversizednewmodules; preservebaselinecacheoriginals.

### Low graphics and real3D diagnosis (Nov4 latest)
User authorized lower graphics/LOD aiming30FPS. AddedLowpresetmenu(restart):
0.3x576x324; mipbias+1/anisotropy1x onlymipmappednoncomparisontextures, UIand
shadowcomparison samplersunchanged. Balanced0.5originalsamplers/LOD.
Actualplaced/batchedobjectLODthreshold directionverifiedprimaryreference
pkp_quality.cpp. main_0061Androidoverlay adjusts transient SIMDthresholds
(s11 after uniqueFOP_MUL11,1,0; s0beforecallwithreturnPC08f3ff4), 0.25squared
threshold =>halfLODswitchdistance. Originalgeneratedsourcesuntouched;5overlay
objectsrebuilt, nofullrecomp. Main2.0.1buildIDcheckretained.
Files entry.cpp/mali.py/android_resolution.c/resolution_overlay.py/
PokopiaGameActivity.kt/THIRD_PARTY_NOTICES.md. runtime/game/link/apk/install
low-lodPASS. Backup workspace/pokopia/android/nebby-before-3d-low-preset.apk.
Privatefilesrender-scale0.3,low-graphics1,shadow-freeze1,gpu-sync-mode3.
Useraskedleaveuntouchedwhiletesting; complied. Thenuserreportslagandaskswhy,
authorizedread-onlydiagnosisrunningPID1944.
CRITICALVERIFIED: lag-current.png ACTUALWORLDcharacters/terrain/textures/UI
allvisibleupright. Blackworldfixedwithcapturedshadercache+priorchanges.
boot-lag-current.log: placedLODhithook, shaderfailures0, but3D79frames/60.6s
=1.3FPS, worstframe1.1seconds~0.8..0.9secondsreplay. Reported1%low3.9is
clampedhistogrambug, doNOTreportasrealmetric.
Realdevice12secsimpleperf sample perf-3d-lag.data/report/children.txt:
clock_gettime13.94%inclusive/13.58%vDSOself, SDL_UpdateJoysticks13.27%
inclusive, vk_sync_submit21.18%inclusive/vk_exec_record20.18%inclusive.
Percentagesoverlap, donotsum. NativeSDLmainThread2022near94%ofonecore.
Memory-3d-lag.txt smapsRSS357820KiB/PSS322603KiB/SwapPss4801012KiB
(~4.6GiBswap). TopRES~2GBincludes~1.8GBGPU/sharedmappingsnotinordinary
smapsresidentcount; doNOTcallRSSsmallmemoryfootprint. System~6GBswapused.
Thermalstatus0/AP43.8C(no reportedthermalrestriction). Pressurefilesdenied;
notneededtoinferlargeswappedworkingdata, butexactstallcostnotyetproved.
Stockmode3stillserializesEVERYsubmit/present(toretainsolvedGPUstability).
Likelynexttargets: excessiveCPUtiming/inputpolling, buffer/resource/memory
workingpressure andprecisesubmissionownershipfixallowingGPUoverlap. Lower
res/LODalonedonotproduce30FPS. Noapprestartormutationduringlatestdiagnosis.

### Runtime-overhead fixes in progress (user authorized)
Previoususeraskedleaveitwhiletesting; laterexplicitlyauthorizedfixes. Appwas
alreadyexited(noPID) atstart. Backup nebby-before-runtime-overhead.apk.
Inputchanges: disableSDL_AUTO_UPDATE_JOYSTICKS(inourwindowinit), manual
SDL_UpdateGamepads max125Hz underinputmutex, retainhotplugandJNIinstantinput.
Firstouterempty-wait1mssleepFAILEDtoreducefullwindowcore: SDLAndroid
SDL_WaitEventTimeoutloopsinternally. Currentfixinport.py replacesOUR
window_mainloopwithbounded64SDL_PollEventbatch+2msplat_wait_ns. NoSDL/upstream
filesedited. Runtimeevent-loop build/link/apkPASS. Installunderway.
Memory: TOTK_TEX_VRAM_PRESSURE=20Low/30Balanced vsdesktop90. Existing
rendererpathdropsONLYreleasedCPU-reconstructibletextures; noactiveRTdrop.
legacy_sync.c aggregates256serialqueuewaits,total/maxms. Knownmode3still
retained. Loadingwaitsummary~370..400ms/256waits(~1.5msavg),max~11ms;
needactualworldwaitstatisticsbeforechangingordering.
Test1PID8471(earlyloading) stillThread2window~97%onecore; profile
perf-poll-fix-report.txt9.64%clockself. Exitedforcorrectedlooptest.
Private runtime/totk.ini createdonlytrace=perf fornewrun(counts
releasedtextures/pressureeviction/reuploads/perfstates); previouslyfileabsent.
Disabletraceafterdiagnostic. DoNOToverwriteotheruserconfigiffilelaterchanges.
Currentconfiglowgraphics1/render0.3/shadowfreeze1/syncmode3.
Nextinstallcompletion->launchlibrarywaitready->Play,verifyfreshPID,topwindow
CPUshoulddrop,profileafterreal3D,compareSwapPss/evictions/frame/waits.

### 2026-11-04 shared-runtime integration and low-end profile

The input/event-loop/texture-quality work is now in `workspace/pokopia/source/runtime`,
not in `port.py`/`mali.py`, so desktop and Android use one implementation and
Android generation cannot double-apply patches. `port.py` still owns Android-only
ABI/renderer adaptation and `entry.cpp` owns Android launch defaults.

New shared settings: `TOTK_LOW_END`, `TOTK_MIP_BIAS`, `TOTK_ANISO`, `TOTK_PAD_HZ`.
Android reads `runtime/low-graphics` and `runtime/render-scale`; with no files it
defaults low-end on at 0.3x, +1 mip bias, 1x anisotropy, 20% texture pressure and
125 Hz pad polling. Desktop low-end requests 75% scale, but this workspace has
no generated resolution patch sets, so that request is inert there. The library page now has a persisted Low-end Performance Mode
switch, and the in-game Graphics preset still overrides resolution. The LOD
distance reduction keys off `TOTK_LOW_END` (not `POKOPIA_LOW_GRAPHICS`).

Validation is explicitly disabled with `VK_LOADER_LAYERS_DISABLE` whenever
`runtime/validation` is not `1`; set that file to `1` and relaunch to debug. This
targets Android's global `enable_gpu_debug_layers`/`gpu_debug_app` override.

Texture cache counters (hits/misses/uploads/reuploads/evictions/resident MiB)
print under `TOTK_TRACE=perf`. A measured PC `-O2` guest-code rebuild regressed
replay and was reverted to `-O1`; ARM64 generated code keeps `-O1` plus hidden
visibility. PC same-scene results: normal 52.3 FPS / 15.3 1% low, low-end 52.4 /
18.7 at the 60 s mark (1% low varies several FPS between runs); prior matching
interval was 49.7 / 19.6.

Built APK: `platform/android/app/build/outputs/apk/debug/app-debug.apk`, 326 MiB,
SHA-256 `9560a1ba2ba77be50bcfee21641f6f2f1d5e6c0c54dabd6191f812f3b619403f`.
No phone was attached for this pass. Current Android FPS and the 30 FPS target
remain unmeasured; the older ~2.3 FPS profile is not evidence for this build.

### Next device check (not run)

1. `adb install -r -t platform/android/app/build/outputs/apk/debug/app-debug.apk`.
2. Launch Pokopia from the library and check the library switch is on in a fresh
   install (or toggle it and relaunch).
3. In `adb logcat`/`pokopia-boot.log`, confirm `POKOPIA_LOW_END=1`, `vk: sampler
   profile: low-end 1, mip bias +1.00, anisotropy 1`, the chosen render scale,
   and `vk: validation layers off`.
4. Confirm `libVkLayer_khronos_validation.so` is absent from the process maps
   during the run; if it is still present, the loader ignored
   `VK_LOADER_LAYERS_DISABLE` and the global GPU debug setting must be cleared
   on the device (do not change it permanently without the user's say-so).
5. Profile 60 s of actual 3D gameplay with simpleperf, then record FPS, frame
   time, RSS/PSS/SwapPss, and texture-cache counters. Only then compare against
   the 30 FPS target; do not infer it from the PC runs.

### 2026-11-04 extreme shared runtime campaign

Read `evidence/pokopia-extreme/HANDOFF.md` for exact current work and `docs/POKOPIA-PERFORMANCE.md` for switches/report export. Texture snapshots now suppress only byte-identical CPU uploads; guest/GPU write semantics remain conservative. Desktop disjoint mirror flushes reduce measured transfer bytes by about 90%, but Android uses `TOTK_SHADOW=1` and `TOTK_MIRROR_MB=0`: do not attribute the mirror gain to Mali. Android queue-idle shadow ownership remains enabled.

Actual installed desktop validation passed the latest real 3D run with zero errors and zero shader failures. Unused fragment output warnings remain. Mirror verification previously showed rare mismatches on both original and changed builds; exact attribution remains unresolved and must not be described as a zero-mismatch test.

The native ARM64 library and APK cross-build pass. Keep physical-device FPS and Mali behavior unconfirmed until an A25 run. Original desktop fallback: `workspace/pokopia/build/pokopia-pre-extreme`. No game assets, generated game source or original saves were edited.

Latest follow-up: shared empty-shadow waits and fence-completed staging reuse implemented and tested. See `evidence/pokopia-shadow-pass/SUMMARY.md` and `HANDOFF.md`. Staging creations reduced about91%; no demonstrated PC FPS gain. Android APK rebuilt, hash in `evidence/pokopia-shadow-pass/android-apk.sha256`. Physical A25 still untested.

Latest feature: persisted **Disable shadows** (default off) on desktop and Android library/pause menu; restart required. Actual comparison-sampled D16 atlas caster draws disabled, comparison visibility forced fully lit, scene depth preserved. PC real3D and active Vulkan validation pass; Android APK rebuilt but phone untested. See `evidence/pokopia-no-shadows/SUMMARY.md` and latest APK hash there. Original memory `TOTK_SHADOW` remains separate.
