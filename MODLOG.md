# Battle HUD engineering journal

2026-10-20 Windows Moon runtime checkpoint:
- Existing generated game C,including hand input overrides,builds into an
  isolated Windows COFF archive;Linux generation/archive untouched.
- Production renderer DLL now links with a narrow explicit C ABI,correct
  MinGW GL imports,Windows system dependencies,and external-memory transfers.
  Late override objects receive a final archive/CRT link rescan.
- Windows Moon PE boots through real TriAevum/NRI/Vulkan under Wine,loads a
  copied existing save into the Pokémon Center,accepts movement/menu input,
  and saves successfully(38writes,2commits). Original save stays untouched.
- Fixed normal-close deadlock:shared texture-pack worker must join before
  FreeLibrary enters the Windows loader lock. Explicit shutdown is idempotent
  and Configure restarts the worker. Actual renderer DLL unload now completes.
- Windows window title reads UTF16 environment and converts to UTF8 for SDL;
  exact Pokémon Moon title verified. Added focused host lifecycle/UTF8 probe
  and actual renderer DLL unload/reload regression.
- Windows runtime66PASS/5ignored;actual renderer lifecycle2PASS;Windows host
  lifecycle probePASS. Linux launcher25+28PASS/3ignored and lifecycle1PASS.
- This is diagnostic O0 game C/debug Rust on Wine/software Vulkan,not a
  production performance claim or physical Windows certification.
- Newly Windows-written save reloads into the same Pokémon Center/direction.
- Launcher now isolates Windows CMake caches under windows-gnu rather than
  trying to reuse Linux compilers/generators/ELF objects in a shared checkout.
  Focused desktop tests:Linux29PASS/3ignored;Windows28PASS/3ignored/1filtered
  (Cargo graph test requires native Windows Cargo,not installed in Wine).
- Installed checksum-verified official Windows GNU Rust1.99.1 components in
  ignored data/ (Linux downloader preserves TLS verification;Wine rustup's
  platform certificate verifier is unsupported). Real Windows Cargo now runs
  nested dependency metadata. Full Windows desktop tests29PASS/3ignored with
  no filtered Cargo graph test;Linux29PASS. Cross-tests accept an explicit
  Windows source-root spelling via NEBBY_TEST_SOURCE_ROOT.
- Windows-native Rust/Cargo1.99.1 under Wine now compiles the independent
  runtime:68testsPASS/5ignored. Native rustc plus native GCC15 compile and
  compare the real C/Rust ABI header:1PASS (no unchecked compiler skip).
- Windows-native Cargo/GCC builds actual Moon runtime against isolated COFF
  archive;Windows-native CMake/GCC15 builds filesystem and persistence1PASS.
  Windows-native CMake also builds services/Win64 stack assembly24/24.
- Native-built Moon/services/filesystem stage reaches saved field,accepts
  movement,and quits normally under Wine. Evidence moon-native-windows-field.png;
  /tmp/nebby-native-windows-moon-smoke.log. Windows UI unit tests4PASS.
- Native Windows renderer configure exposed missing Python and an external
  STB download relying on a missing SDK CA path. Build-tool SDK now includes
  Python;the exact pinned STB header is vendored with its complete dual-license
  text,provenance,and SHA256-checked CMake selection (no TLS bypass).
  Windows-native CMake config passes without developer prefix overrides or
  STB downloads;Linux lifecycle regression1PASS. Native renderer build ongoing.
- Alpha's existing generated C compiles into a separate Windows COFF archive;
  Windows-native Cargo/GCC links oras-native.exe. Under Wine it renders intro,
  reads Continue,loads the copied truck save,and accepts movement. One normal
  offline communication applet was acknowledged,no service changes. No battles.
- GCC15's NRI Vulkan build exposed a real lifetime bug:Destroy() called
  GetDevice() after the explicit object destructor. Capture allocator callbacks
  before destruction instead. Focused Linux and Windows lifetime probes PASS;
  actual NRI_VK -Werror build now PASS. Full native renderer build continues.
- Evidence:data/windows-port/evidence/moon-windows-field.png and
  moon-windows-field-menu.png;private run log /tmp/nebby-windows-moon-existing2.log.
- Alpha Windows archive build continues separately. No pushes.

2026-10-19 Import/build-dependency audit:
- CLI and UI share library-backed title resolution before status,planning,
  build,and launch. Imported absolute paths override development manifest
  fallbacks;library identity/compatibility mismatches are rejected.
- CLI subprocess regression proves imported Unicode/space-containing paths
  reach the native launch plan without needing any real game data.
- Native build records now traverse Cargo's local path dependency graph,
  including the independent runtime and recomp ABI,plus renderer vendors,
  SDK inputs,assembly/shaders/templates,title manifests,and output executable.
- Fixed build.rs being incorrectly skipped as a build directory. Source
  directory fingerprints detect added/deleted inputs without treating normal
  build-output directories as edits. Corrupt/old/empty records mean outdated,
  not current;existing working binaries remain launchable.
- Build-output exclusion uses actual CMake/Cargo markers,not broad filename
  prefixes that hide build-support sources. Generated adapter headers are
  tracked even when the AOT archive is reused. Unmanaged-build timestamp
  checks no longer sweep unrelated sibling projects or generated caches.
- UI dependency scans are throttled to two seconds and invalidated after
  configuration/job changes rather than rescanning all inputs every repaint.
- scripts/check-rust.sh and GitHub CI explicitly test both Cargo workspaces;
  root-only tests never covered the nested runtime. Local full gate passes:
  25 core +28 desktop +4 UI +1 CLI integration +68 native runtime tests,
  seven integration tests explicitly ignored. Linux UI/CLI release builds pass.
- Windows work remains paused. No game launched,game code regenerated,user
  configs altered,or remote pushed for this audit.

2026-10-19 Per-game launcher settings:
- Library selection and game import now snapshot/restore each 3DS title's mods,
  runtime features,render/window resolution,profile,and save directory.
- Legacy settings stay with their selected game;new games start with default
  mods/graphics. Planning another title's launch also uses its own settings.
- Existing keyboard bindings,camera preferences,and executable overrides were
  already title-keyed. SDK/tool locations remain intentionally shared.
- Portable path relocation now preserves custom per-game save roots;no save
  data is moved. Build indicators/progress no longer appear on unrelated games.
- Tests cover switching,restart persistence,legacy configs,real launch-plan
  environment isolation,and portable save relocation. Linux release UI builds;
  25 core +25 desktop +4 UI tests pass,3 integration tests explicitly ignored.
- No game launched,no actual user configuration rewritten,no remote push.

2026-10-19 Linux publication gate:
- Linux release builds pass:Nebby UI,Moon native runtime,Alpha native runtime,
  and production shared PICA renderer. No game-code regeneration.
- Launcher tests22 core +25 desktop pass;runtime66 pass/4ignored.
  Actual Linux production-renderer loading/export integration test also passes.
- Alpha manual/automatic screen policy,camera ABI,and synthetic battle layout
  tests pass. Synthetic battle checks are not in-game battle verification.
- Renderer rebuilt with bundle-relative $ORIGIN/../../../../lib RUNPATH.
- Source publication lint:3772 files,zero failures,five symbol-name warnings
  in attributed TriAevum donor source. No dumps,keys,or generated game archives
  added. Windows renderer remains incomplete and is not advertised as working.
- GitHub update must preserve existing public history and exclude private
  development ancestry. Nemo source publication decision remains outstanding.

2026-10-19 Windows GNU-target gate:
- Both real Moon and Alpha bootstrap/mod adapters pass Windows GNU cargo check
  using existing generated headers;no game archives regenerated or overwritten.
- Managed Windows builds explicitly select x86_64-pc-windows-gnu even when
  rustup defaults to MSVC,and stage the resulting EXE at the title manifest path.
- Desktop regression:Linux25 pass/3ignored,Windows Wine25 pass/3ignored.
- Isolated renderer-only SDK avoids CRT-header mixing with the separate
  Windows-native GCC SDK. Renderer full cross-build still running.

2026-10-19 Windows tooling/runtime checkpoint:
- Native Windows 3dsrecomp.exe analyzes the user's unchanged Moon CXI under
  Wine:115 modules,76567 functions,93.3% decoded coverage.
- SHA256-verified MSYS2 SDK now optionally includes Windows-native GCC,CMake,
  Ninja and pkgconf;licenses retained. Native Windows GCC compiled the real
  recomp ABI header and the Windows Rust ABI layout comparison passed.
- Isolated COFF archive CMake target consumes existing generated sources while
  leaving Linux objects and archives untouched;configured,not yet built.
- Bootstrap console identity uses BCrypt entropy on Windows,OS entropy on Unix.
- Windows child DLL discovery uses PATH;Linux retains LD_LIBRARY_PATH.
  Windows desktop tests25 pass/3ignored under Wine;Linux25 pass/3ignored.
- Production renderer export-loading test is explicitly ignored until supplied
  a built renderer library;it is not rendering evidence.
- Renderer cross-build remains in progress. No Windows game-frame success
  claimed;physical Windows verification remains outstanding. No pushes.

2026-10-18 performance checkpoint:
- Profiled the same loaded Hala field save at 1000x720 / 1x / Single Screen,
  native input/renderer/audio unchanged. Only one Moon instance at a time.
- Found absolute startup-clock pacing accumulated unlimited catch-up debt after
  shader/host stalls. HostPacer now rebases after >one vblank of lateness without
  skipping guest simulation ticks or changing the guest clock frequency.
- Replaced per-byte modulo/temporary-vector GX framebuffer fills with checked
  direct native backing fills, specialized for 16/24/32-bit patterns; preserves
  partial-word tails and mapped-memory fallback semantics.
- Removed redundant bottom GPU copy when that surface is not being presented;
  the original guest transfer still executes, including hidden bottom scanout.
- Added opt-in NEBBY_PROFILE_RUNTIME=1 CPU/GPU phase and actual presentation FPS
  diagnostics. Off by default; vblank throughput is not mislabeled as game FPS.
- Same steady field: before ~25-26 host vblanks/s, after ~32-36 (~25-35% higher).
  Final measured presentation ~16-18 FPS on this Haswell machine. No resolution,
  workload, synchronization or rendering fidelity reductions. RTX2060 not tested.
- Controlled two-second host pause recovered without a fast-forward burst.
- Runtime unit tests: 62 pass, 2 integration tests ignored; native battle routing
  and four scene/HUD projection suites pass. Loaded field, moved, opened/closed
  menu; save untouched. Performance is improved, not universally stall-free:
  transfer/presentation work and cold shader/pipeline creation remain costs.
- Evidence: data/battle-hud/separation-native/performance-{gpu,optimized,final}.log
  and performance-final-{field,menu}.png. Native linked game archive reused;
  no retail code regeneration. Local host executable rebuilt; no pushes.

2026-10-18: Replaced legacy always-on Single Screen scanout overlay after the
user correctly reported a field regression missed by battle-only verification.
Native title bootstrap now owns semantic UI context (verified UIViewManager
registry, passive Rotom exclusions, CRO lifecycle). Single Screen always enables
real battle draw separation; no generic buttons or screenshot controls.
Paired scanout preserves top/bottom ordering and contextual touch transforms.
Verified clean field, modal menu input, real Fight -> move list -> turn response.
Focused battle ABI/routing and all four projection suites pass. No game-code
regeneration, save writes, unrelated changes, or pushes.

Single Screen integration: bundled enableable descriptor sets both single-screen
and native battle flags. Reusable symmetric manifest conflicts prevent Detached
Screens conflicts; Nebby checkboxes uncheck the conflicting selection, persisted
profiles and launch-time validation covered by tests. Desktop staging includes
the descriptor. Native host query gates interception for F9/F10, clearing stale
routes while preserving page ownership; paired transfer refresh works while the
Single Screen flag is enabled. Live battle mouse actions and F9/F10 roundtrips
verified (single-screen-*.png/log). Core/desktop/discovery/native tests and UI
check pass. No game-code regeneration; saves unchanged. Local Gitea only.

2026-10-18 user art correction: retain Moon's original command/move artwork,
not host-generated cards. Reuse native PICA layouts with uniform aspect-correct
scale, a right-docked move list matching the supplied reference, and native
cursor relocation. The same rectangles inverse-map real touch input. Existing
isolated save/profile and bounded Hala test reused; no graphics/backend rewrite.
Verified original-art-{root,moves,cursor,response}.png: native art, native Down
cursor motion, mouse Fight/move actions and actual opponent turn response.
Uniform .55 scale preserves texture/font aspect. Z-Power remains available from
the real equipped save state. Removed unreachable host-card code/hit rectangles.
Final cleanup is behavior-identical to the live-tested early-return native path.

2026-10-18 polish: replaced distorted command art with four host-rendered cards
using authentic retail IDs/selection and latest checked native touch centers.
Scoped native Picture/window/text visitor suppression leaves game logic intact.
Move/PP canvas enlarged; native cursor draw matrix is relocated/restored with it.
Per-frame Battle+98304 top-HUD queue clears stale UI before lower page queues;
Battle+a13c0 identifies verified move/PP layout. Mouse tests opened actual Fight,
party and Bag; Run produced real trainer-escape refusal. Keyboard cursor movement
and selection highlighting verified. Focused ABI/projection and geometry tests
pass. Resize exposed missing Vulkan OnResize notification; targeted fix built,
final resize/battle gate in progress. No publication or save writes.

Resize experiment follow-up: initial 1000/1280 layouts and cursor fit verified.
Live Vulkan resize has an inherited clipping issue; adding OnResize stalls on
this Intel backend, so that experimental notification was removed. Do not claim
live resizing fixed. Stable UI frontend rebuilt (cards-stable-build.log).
Stable build's final battle gate passed: real Fight/move pointer selection
advanced actual turns (Fake Out/flinch, then damage/opponent Close Combat).
Evidence cards-stable-*.png/log. Actual cursor relocation and keyboard native
highlight verified; party/Bag/Run tested separately in cards-final-*.png.
Source projection/ABI/guard and canvas/inverse-hit tests pass. Saves unchanged.

2026-10-18: Background-removal gate passed in real Hala battle. Scoped native
Picture suppression covers page/avatar and separate bottom weather backgrounds.
Battle-owned bottom G2D move/PP layouts share the compact render/input canvas;
layouts also queued on top remain unchanged. Mouse Fight and Flammenwurf execute
real game actions, attack text and damage without opaque background coverage.
Evidence and remaining cursor/decorations/page-validation gaps: BATTLE_HUD_STATE.md.
Routing/ABI/scope and render/inverse-touch focused tests pass; incremental native
build 4.67s, no generated Moon C regeneration. Both checkpoint save hashes intact.
Reference techniques: native layout interception (OOT3DHud), draw-layer composition
(gen1recomp-ds-mod), TriAevum shared presentation/input geometry; no donor code copied.

2026-10-18: Real Hala checkpoint established: native page routing currently
overwrites the battle with bottom-page backgrounds. New scoped primitive route
uses observed native pane names, verified layout core from work+4 and checked
pivot-90 projection copies; shared battle_canvas.h supplies rendering and touch
geometry. Keep the same real command/move logic. Baseline executable preserved
at data/battle-hud/pokemoon-native-before-separation. No game regeneration.
Root native Parts confirm Fight0, Bag2, Pokemon1, Run3 (not guessed order).
Read-only traces and copied test save under data/battle-hud/separation-native.
Compatibility symlinks in Downloads for moved Nebby/Nemo restore existing
absolute build-cache dependencies; canonical projects remain /mnt/ext/nebby
and /mnt/ext/Nemo. No repositories or worktrees were reset/replaced.
Compact projection/native-background patch compiles and focused ABI tests pass;
runtime acceptance still in progress, not yet a working HUD claim.

2026-10-17: Continue attachment goal on feature/hud-separation. Existing native
recomp/TriAevum runtime is the route; no new loader, emulator or GPU migration.
Preserve staged screen-policy work. No pushes or save changes.

Offline checkpoint: shared logical navigation and resized mouse hit requests
dispatch through BattleAdapter/TouchAdapter. Tests use explicitly synthetic
fixtures only; they do not establish live Moon or Alpha support. Directional
edges, disabled slots, held-control ownership, page changes, focus/fallback and
stale generations covered; address/undefined-behavior sanitizer run passes.

Live gate remains blocked by unavailable Moon CXI on the dead archive server.
See BATTLE_HUD_STATE.md for exact paths, saved candidate and remaining title
bindings. No game launched this checkpoint. Next: verified title snapshots and
one genuine battle integration gate when the owner's dump is accessible.

Offline prompt/back checkpoint: adapters may supply an explicit verified cancel
choice. Logical Cancel dispatches that choice only; no guessed B/No semantics.
Held controls/page transitions cannot activate it; cancel wins over simultaneous
confirm, missing metadata preserves original input ownership. Snapshot transition
clears prior cancel metadata. Focused navigation/adapter/cancel/ImGui tests pass.
Portable focused suite: bash scripts/test-battle-hud-offline.sh; SANITIZE=1 adds
address/undefined-behavior checking. No title support enabled or live data invented.

2026-10-19: Clean command cards follow the supplied reference layout. All four
cards drive real native commands (moves/PP, party, items, trainer flee refusal),
using the command Parts' drawn BG_Thick centers, not stale hidden Bound matrices.
Native selection drives the arrow; no fake battle state or screenshot buttons.
Battle HUD +0x104ff8 shares its G2D core between HP and messages. Verified
Plt_Msg Parts ancestry isolates only message artwork/text; per-draw matrices
are restored. Focused C and C++ routing/layout tests and projection suites pass.
Own vector art; licensed DejaVu font packaged; read-only profile locale format
references and detailed ownership/evidence are recorded in BATTLE_HUD_STATE.md.
Unrelated staged Alpha/detached-screen changes preserved. No pushes.

2026-10-19: Alpha performance/native audit. Same saved truck scene, original
dual screens, 1280x720 window, 1x rendering, llvmpipe2 threads, same service/FS/
renderer binaries: rendered FPS14.82 ->20.55 (10 steady two-second samples,
~39% faster). Measured MOON_PRESENT_PERF, NOT guest vblank counts. The former
pacer discarded all debt after slow GPU frames, then unnecessarily slept on
the cheap alternate vblank. Keep at most16.667ms debt instead: no skipped ticks
or unbounded post-stall fast-forward; six timing tests pass. No lower resolution
or removed rendering/audio. Physical Intel remains unverified after old hangs.
Also pump native SDL events independently of GPU submissions: idle windows
now quit normally. Loaded saved field, moved player, quit; save SHA unchanged.
Alpha's isolated service cache contained an old memory object (16:42 vs17:16
source). Rebuilding that target eliminated a real post-applet heap-tail query/
AOT-page-table disagreement and restored loading. Moon services untouched.
Added production memory overlay/snapshot-tail regression and error-only FS
span diagnostics.63 unit tests +3 actual native-memory tests pass; shared
command-layout and four scene/HUD projection suites also pass.
Audit:182274 AOT entries/145 modules; no Zakuro runtime libraries/crates/symbols.
Final smoke:3317267 portable ARM fallback entries,0 generated-instruction
fallbacks,0 missing SVCs. Alpha controls still use native-owned CTR HID, not
Moon's direct input wrapper. Native services/kernel/memory/FS/GSP/DSP/platform
remain independent of Zakuro; offline/unsupported-service limits and audio
underruns remain. No battles/later-scenes/hardware-GPU blanket claim.
Evidence and exact commands: data/alpha-optimization/STATE.md,
optimized-{field,walk}.png, optimized-pacing.log, refreshed-services.log,
native-link-audit.log. Unrelated staged changes preserved. No pushes.

## 2026-10-19 — Alpha camera-relative movement

Alpha's orbit changed the view without changing the retail movement basis.
Added an Alpha-only host Circle Pad bridge, rotating by rendered/smoothed
camera yaw minus retail yaw. It borrows current checked native page tables,
requires verified free-field ownership and fresh camera state, and leaves
buttons/D-pad/touch/menu/script input untouched. No Moon adapter changes.
Nebby now enables Alpha's camera-relative setting (default on), passes its
environment option, and continues rejecting unsupported Alpha collision.

Focused camera ABI/math tests cover rotation, magnitude, opt-out, stale
camera and modal gating. Live isolated moving-truck save: forward at retail
yaw moved position153,2,81 to153,2,63; after a1.25-radian orbit, forward
moved toward negativeX to142.714,2,63. Menu opened/closed, recenter and quit
worked. No story advancement or save writes. Software Vulkan used because
Alpha previously hung this host's Intel driver. Evidence:
data/alpha-optimization/camera-relative.log and
camera-relative-{walk,menu,recenter}.png. Existing AOT archive reused.

## 2026-10-19 — Alpha single-screen native-layout experimental port

User explicitly requested compilation checks only, no battle/game launch.
Added Alpha-only button-layout ownership capture at33b840 and draw entry
14d78c (inside14d060), projection copy15eb30/caller14d804. Exact native
display argument is r1 at14d78c, NOT r2 at the outer14d060 entry.
Registered battle-owned layouts redirect display1 to0; their checked320x240
orthographic camera supplies a relocated draw-copy. Retail input/pane trees
are untouched. Reuses the existing native pass/scanout and inverse-touch
canvas using a separate page7, with no guessed Moon command IDs or cards.
Unknown layouts stay on the original bottom target; F10 offers the full
touch panel and F9 restores dual screens. Collision with detached mode is
rejected. Nebby exposes the opt-in Alpha Single Screen / Battle UI mod.

Release AOT relink, renderer build, synthetic ownership/projection/opt-out,
inverse-touch and launcher tests are the gate. No runtime/visual claims:
Alpha-specific background suppression, page coverage (moves/PP, party,
prompts), actual target ordering and interaction still need user testing.
This is an experimental first layout port, not a verified complete Moon UI
replica. Original native artwork is retained rather than fabricated cards.

## 2026-10-19 — Camera collision safety, Moon and Alpha

Moon: bounded five-ray center/edge clearance against the actual native static
collision scenes. Query boom starts40 units above retail foot-level focus,
without changing the look-at target. Removed forced45/90/180-degree orbit
escapes; contraction is immediate and existing follow smoothing controls
recovery. Unknown geometry fails closed. If collision leaves less than100
units of third-person clearance, keep the retail view and accept orbit input
instead of placing the camera inside the player. These probes approximate
volume coverage; they are not an exact swept sphere.

Alpha: added an explicitly LIMITED local reference-height guard. Verified
player model Y supplies the reference plane; pitch is limited before follow
to maintain32 units of clearance, and the smoothed pose is clamped afterward.
No fabricated geometry, no Moon addresses. Nebby calls this Ground clipping
guard, not full wall collision. Actual wall/uneven-terrain queries remain
unmapped and unsupported. Runtime truck test, mouseY+1000: pitch request-1.2
is limited; guard reports referenceY2, eyeY97.5373 during smoothing, and the
camera remains above the reference plane. No battles or save modifications.

Research-only: CTRMap-F5 GfColl.java documents walkable-height triangle data,
NOT an all-wall scene mesh. Sango camera-scroll rectangles likewise are not
wall collision. No donor implementation copied or false wall support enabled.
Links: github.com/hdent1232/CTRMap-F5 (formats/gfcollision/GfColl.java),
github.com/David-Darras/sango-plugin (overworld/native/camera_scroll_area.h).
Private DllField RTTI analysis found MapFileSimple vtable+107398 and methods
1e8cc/1ed00; these are investigation findings, not collision hook addresses.

Tests: core ground-limit/volume/unknown-query cases and Alpha ABI fixture
pass;22 launcher tests pass. Both native release executables and Nebby UI
build. Alpha save hashes unchanged. Evidence/logs/private research under
data/modern-camera-collision/ and data/alpha-optimization/collision-probe.log.
No pushes. Unrelated staged work preserved.

## 2026-10-19 — Windows portability checkpoint (goal still active)

Centralized8 native-library loaders: Unix dlopen retained; Windows uses
LoadLibraryExW/GetProcAddress/FreeLibrary with wide paths and dependent SDL
symbol lookup. Added Windows DLL/executable discovery and Explorer integration,
Ninja/GNU build selection, PE exports, BCrypt entropy, and the existing donor's
real Win64 source-stack assembly. No Linux executable or game archive replaced.
Filesystem bridge handles UTF-8 paths; Windows file flushing uses actual
FlushFileBuffers and rejects reparse handles rather than stubbing success.

Native Windows Nebby.exe built and visibly launched under an isolated Wine
prefix/app root. Fixed light-OS-theme contrast; screenshot inspected at
data/windows-port/evidence/nebby-windows-dark.png.65 Windows runtime tests
plus3 real Windows memory-DLL tests pass under Wine. Windows filesystem
persistence/write/reopen/resize/remove/traversal test passes;2 unsupported
Wine symlink-creation checks explicitly SKIP. Real Windows NTFS behavior and
directory/reparse coverage remain to verify. Linux runtime65/launcher47 tests
pass; Linux filesystem persistence/symlink test passes. Source service objects
also compile for Linux without relinking the working service library.

Not full Windows gameplay support yet: Windows TriAevum/NRI/Vulkan renderer,
PE game archives/executables, portable compiler/tool packaging and real
import/build/play gates remain. Exact commands/artifacts/remainder recorded in
ignored data/windows-port/STATE.md. No game ROM/generated game code published,
no pushes. Existing unrelated staged work remains untouched.

2026-10-20 Advanced Nemo graphics panel, saved separately per Switch title:
internal resolution25..200%, native/medium/low mip detail, anisotropic filtering,
AA, upscaling, VSync and disk shader cache. Restart required; reset available.
Switch content now scrolls so expanded settings remain reachable. Render
distance explicitly unavailable rather than a fake control; needs title LOD hook.
Mip detail uses existing mips, not asset replacement or allocation reduction.
Legacy configs/defaults preserved; inherited options cleared, invalid values
rejected and old runtimes fail capability check instead of ignoring overrides.
Desktop33tests + real Nemo capability/launch-plan integration1test PASS;
Linux UI builds and expanded panel visually verified. Evidence (local):
evidence/advanced-nemo-graphics.png. Nemo76c32ac built; real Violet house renders
with75%/+1mip/FXAA/4xAF/bicubic/FIFO/cache, actual JIT0. Runtime source pin
fast-forwarded locally to that commit; no donor/reset/generated code or pushes.

2026-10-20 Per-title controller rebinding: persisted 3DS Config.controllers and
Switch Settings.controllers, physical-name environment ABI, swap-on-conflict,
manual source/unbound choices and live press-to-bind capture. Gilrs tracks the
last active device; auto keyboard/Xbox/PlayStation/Nintendo labels, manual
override and radial deadzone. Prompt labels are IN NEBBY ONLY; game-rendered
Nintendo art unchanged. Capture cancels on focus/title changes. Legacy configs
retain defaults; inherited options cleared and unsupported runtimes explicitly
reject custom bindings. Controller profiles never leak between games.
Moon/Alpha reuse the EXISTING native Gilrs input path (no parallel SDL gamepad
path), preserving modern-camera stick/recenter handling. Add configurable
buttons/deadzone, focus gating and remapped D-pad-axis fallback; keyboard and
pad release semantics preserved. Moon rebuilt/relinked with EXISTING librecomp.a,
modern_camera=true,modern_camera_axes=true,scene_projection=true and controller
capability true. Previous executable saved data/backups/controller/. Alpha
shares code but no Alpha data/runtime integration test here. Native gamepad
focused4tests PASS. Nemo backend has a real SDL virtual-pad test (no game/GPU),
covering binding, keyboard merge, short taps, release, deadzone, analog, focus
and disconnect. Core/desktop tests and real Nemo capability plan test PASS;
Linux release UI build PASS; expanded controls visually inspected.
No physical controller connected; gameplay verification pending user. No new
gameplay/CPU generation, renderer replacement or external push.
