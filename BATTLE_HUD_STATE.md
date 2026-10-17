# Shared battle HUD checkpoint

## Current runtime gate (latest)
- Native Moon executable builds successfully from current Nebby source:
  /tmp/nebby-battle-runtime-build.log (release, 1m09s).
- Isolated candidate: /tmp/nebby-moon-battle-runtime. Original known-good
  pokemoon-native restored byte-for-byte from /tmp/nebby-moon-before-battle-hud.
- Run script: bash /tmp/nebby-run-battle-hud.sh. Isolated save profile:
  /tmp/nebby-battle-profile.vmaIGg (copy; original untouched).
- Launch failed BEFORE gameplay/image loading: ImageError("Host is down
  (os error 112)"). Evidence: /tmp/nebby-battle-integration.log.
- The Moon CXI is a symlink to /mnt/ZimaOS-HD/nebby-space-archive-20261006/
  moon-game-data/main.fully-decrypted.cxi. Mounted SMB source:
  //100.126.128.42/ZimaOS-HD. stat of the target also reports Host is down.
- Bounded local search found only Alpha local-input.cxi, no regular Moon
  CXI/3DS/CCI in Downloads, .local/share or /tmp (depth6, same filesystem).
- Restore archive-host access or provide a reachable copy of the owner's Moon
  input before the genuine Moon battle gate. No game remains running.
- Actual Battle page/selection/touch observation wiring remains uncommitted in
  overlapping preexisting worktree files. Preserve it and unrelated staged work.

Goal: attachment 3b6fe834-779b-447d-831f-edc04c053811/pasted-text-1.txt.
Branch: feature/hud-separation. Preserve all preexisting staged/unstaged changes.

## Implemented this checkpoint
- Optional verified cancel choice now covers prompt/back input without inventing
  game actions. No metadata means no Cancel interception. Snapshot changes clear
  cancel state; hold/focus/fallback/animation gates remain. Cancel-only prompts
  work without a fake forward choice. Cancellation tests and ImGui tests pass.
- Portable offline suite: bash scripts/test-battle-hud-offline.sh (no ROM,
  generated game code, GPU or launcher required). SANITIZE=1 enables ASan/UBSan.
- Shared battle_hud_navigation.h adds platform-neutral directional/confirm
  controls plus mouse requests using the renderer's exact six-slot geometry.
  Disabled entries are skipped; row edges do not wrap. Held confirms, repeated
  host key events, page changes, focus loss, animations and dual-screen fallback
  cannot accidentally activate a stale choice. Requests carry snapshot generation
  and dispatch through BattleAdapter, including the authentic-touch adapter.
- scripts/test-battle-navigation.cpp passes for Moon/Alpha title identities
  with fixture snapshots: directional/disabled slots, hold/release, confirm,
  stale-generation rejection, focus/fallback gates and resized mouse geometry.
  These are offline library tests, NOT live Moon/Alpha battle verification.
  Production host bindings remain unchanged until real title data is verified.
- Navigation tests also pass address/undefined-behavior sanitizers:
  /tmp/nebby-battle-navigation-sanitizers.log. No large runtime build or launch
  needed for this offline checkpoint. Work logged in MODLOG.md.
- Shared battle_hud_layout.h extracted from Moon root layout without changing
  geometry. Existing Moon namespace remains a compatibility wrapper.
- battle_adapter.h defines owned snapshots, per-title adapters, real choice
  labels/PP, authentic touch locations and generation-checked action lookup.
- Actions reject stale snapshots, disabled choices, animation, hidden and
  unsupported pages. No guessed game data or input coordinates introduced.
- scripts/test-battle-adapter.cpp passes with -Wall -Wextra -Werror.
- Existing battle_root_test.cpp passes against extracted shared layout.
- battle_touch_adapter.h implements shared authentic-touch dispatch. Requests
  revalidate snapshot generation, action identity and native touch bounds at
  the guest tick; inject one press followed by release, including after a page
  change. Two-screen fallback cancels queued presses. No render-thread guest
  calls and no fabricated coordinates. Focused tests cover both title identities,
  stale requests, animation gating, invalid bounds, double submissions and release.
  This is unit-tested infrastructure, not a verified title binding.
- Shared battle_hud_draw.h now owns actual ImGui rendering; Moon's existing
  root renderer delegates to it. Dynamic labels/PP come solely from snapshots.
  Animation/hidden/unsupported pages suppress it. Shared draw test and original
  Moon root draw test pass with the production ImGui static library.
  Shared grid supports up to six choices with identical draw/hit geometry;
  party/target lists above six remain unsupported rather than truncated.
- Binary audit found Battle+9e6b4 is NOT a selection-only setter: it stores
  owner+278 then tail-calls vtable+60 (9e6c4 activation), which reaches delegate
  via vtable+68. Do not reuse the historical two-stage battle_dispatch.h as a
  selection/activation pair: it would activate twice. Prefer authentic touch.
- Moon now emits observed page role/raw selection from the verified queue hook
  through an optional title callback into MoonPageObservation in the frontend.
  Module unload clears state; non-root pages cancel stale root clicks. Snapshot
  generations change on page/selection transitions. Labels/touch data remain
  absent until verified; no semantic IDs guessed. C hook tests and shared adapter
  tests pass. Existing generic HostWindow observer ABI reused unchanged.
  Source wiring: battle_ui.c/.h, moon-native/src/main.rs, frontend export
  moon_battle_page_observed. Full executable subsequently built; see runtime
  gate above for launch failure caused by unavailable game data.
- Production frontend library build passes; nm -D confirms exported
  moon_battle_page_observed. Log: /tmp/nebby-battle-frontend-build.log.
- Latest focused tests: /tmp/nebby-test-battle-adapter,
  /tmp/nebby-test-battle-hud-draw, /tmp/nebby-battle-page-test.log all pass.
- Authentic pane geometry recovered from local Moon retail code using
  reverse-engineering skill (not guessed SDK struct offsets): matrix+48,
  origin byte+47, dimensions+3c/+40. Retail proof addresses 2aae08,
  4854bc,499578; pane center is transformed to touchscreen and inverse-tested
  after integer rounding. Singular/offscreen/nonfinite samples rejected.
- battle_pane.h and scripts/test-battle-pane.c cover affine geometry. Native
  CreateButtonManager definitions cache only checked bound identities; each
  queued page rereads current matrices/bounds and publishes pointer-free touch
  observations. Frontend stores them by verified page role/raw ID. This does
  NOT establish which ID means Fight/Bag/etc; no command enabled yet.
- C fixture proves actual guest-page reads reach packed native touch callback;
  C++ verifies invalidation and module-unload clearing. New export:
  moon_battle_touch_observed, wired via existing optional observer ABI.

## Still incomplete; no interactive support claim
- Moon native root IDs remain unverified semantic mappings. Existing renderer
  correctly refuses synthetic root buttons until its CommandMap is verified.
- Existing battle_ui.c routes native layout passes and publishes page/selection
  observations but lacks verified semantic labels/touch bounds and move data.
- Alpha adapter, moves/PP, party, targeting, confirmation and prompts not wired.
- X/Y and US/UM remain untested adapter families; no support advertised.
- Genuine battle gate pending: candidate launch failed before image load.
  No game launched or input sent during the later offline navigation checkpoint.

## Next actions
1. Recover root Parts identities and authentic touch bounds from Moon native
   button definitions; connect a Moon BattleAdapter, retaining retail semantics.
2. Publish generation-tagged snapshots and wire shared rendering/input through
   existing TriAevum overlay entry points; preserve original dual-screen toggle.
3. Run one genuine battle command/move interaction gate, then implement Alpha
   using the same layer with verified Alpha-specific data only.

Focused test:
    c++ -std=c++20 -Wall -Wextra -Werror -I workspace/static-recomp-work/native-renderer/moon_adapter scripts/test-battle-adapter.cpp -o /tmp/nebby-test-battle-adapter
    /tmp/nebby-test-battle-adapter

No pushes. No migration/recompilation/GPU changes. Existing development work
remains uncommitted; do not include unrelated changes in a checkpoint commit.
