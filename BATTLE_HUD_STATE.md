# Shared battle HUD checkpoint

## Command-card cleanup — 2026-10-19
- Replaced the root command artwork with glossy, individually drawn right-side
  cards matching the requested arrangement: Fight, Pokémon, Bag, Run. These are
  vector controls, not a screenshot or a bottom-framebuffer crop. Native game
  selection still owns the arrow and all actual command/page transitions.
- Real mouse integration verified against Hala: Fight opens native moves/PP;
  Pokémon opens the real party; Bag opens real items; Run produces the retail
  trainer-battle refusal. Evidence: separation-native/clean-final-{fight,party,
  bag,run}.png under data/battle-hud. No save written.
- Critical touch correction: hidden Bound panes retain identity matrices.
  Capture the drawn Picture BG_Thick child of each verified command Part after
  its native world transform instead. Real centers (Fight/Pokémon/Bag/Run):
  (303,121), (1,81), (1,165), (163,229). Duplicate/unresolved targets preserve
  original art rather than guessing coordinates. Mouse release clears touch.
- Native top HUD owner is Battle.cro +0x104ff8. Its one G2D core contains HP
  plates AND dialogue: never shrink the entire core. Verified message subtree:
  Parts Plt_Msg (vtable 0x615fc8) -> All -> Window_00 / Null_Text -> Null_Text1
  -> TextBox_01, TextBox_02. Only that subtree's draw-time world matrices move;
  each is restored afterward. Other Window_00/TextBox panes are not sufficient
  identities. Earlier Tool::TalkWindow registry assumption was disproven.
- Labels read the existing SM profile language, read-only (MyStatus 0x1200,
  language +0x35), with English default. Format facts verified against PKHeX's
  SaveBlockAccessor7SM.cs and MyStatus7.cs; no PKHeX code/software integrated.
  https://github.com/kwsch/PKHeX/blob/master/PKHeX.Core/Saves/Access/SaveBlockAccessor7SM.cs
  https://github.com/kwsch/PKHeX/blob/master/PKHeX.Core/Saves/Substructures/Gen7/MyStatus7.cs
- DejaVu Sans Bold and its license are bundled under assets/fonts. Non-Latin
  profiles and NEBBY_BATTLE_ORIGINAL_ART=1 retain native artwork. F9/F10 guards,
  native moves/PP, party and other original page handling remain in place.
- Focused checks: scripts/test-battle-command-layout.sh (all four destinations,
  release, duplicate-target/page/fallback guards); scripts/test-moon-battle-ui.sh
  (checked native tree/ABI/matrix restoration and unrelated HP preservation);
  scripts/test-moon-projection.sh (four suites); test-battle-hud-offline.sh.
- Final runtime: clean-cards-verified.log records Window_00/TextBox_01/02
  relocation. clean-cards-final-message.png shows the actual native refusal
  dialogue ending before the new command column; HP and scene remain independent.
  clean-cards-final.png shows restored compact cards after F9 original dual-screen
  was restored and returned to
  compact mode, evidenced by clean-cards-f9-fallback.png. All these files are
  local under data/battle-hud/separation-native (not published game artwork).
- Both original/test profile hashes remain
  f314d44be3515d3b319c9b4b581771234fd6b0c58fd46166bf977dbd914aa61a.
  No generated game-code regeneration, save writes, or pushes.

## Single Screen replacement — 2026-10-18
- User found the old lower-framebuffer overlay permanently covering field play.
  Root cause: default BottomPanel context; the native bootstrap never published
  the UI lifecycle updates previously supplied by the removed Zakuro app.
- Removed legacy unpaired scanout overlay branch. Native bootstrap now reads
  checked Moon UIViewManager slots and CRO lifecycle once per guest frame.
  Rotom/passive dialogue stays hidden; modal menus alone show the lower panel.
- Real battle draws use the existing HUD-separation hooks. Single Screen itself
  enables them even when a stale profile omits NEBBY_BATTLE_HUD. F9 dual-screen
  and F10 manual recovery still gate native redirection correctly.
- Runtime verified: clean loaded field, S menu, touch opens/closes a menu,
  native Fight touch opens move/PP list, move touch advances real battle.
- Evidence: data/battle-hud/separation-native/rebuilt-{field,menu,real-root,
  real-moves,real-response}.png and rebuilt-policy.log. Save copy unmodified.
- Focused native battle routing test and four projection suites pass.
- Nebby launch exposed an independently stale bundled CTR service library
  (missing ctr_native_services_set_error_presenter); rebuilt it from current
  checked-in source. Local Nebby uses the tested native executable via its
  existing-build override and canonical Nebby workspace, not the old lab runtime.
- Final actual Nebby UI launch, 1280x720 at 2x: loaded existing save into the
  Pokémon Center with unobstructed field; C opened the contextual native menu,
  Z closed it. Evidence: nebby-2x-{loaded,menu}.png. No save operation performed.

## Nebby Single Screen integration
- Enable Moon -> Mods -> Single Screen. Bundled descriptor now enables both
  NEBBY_MOD_SINGLE_SCREEN and NEBBY_BATTLE_HUD and ships in desktop staging.
- Nebby persists the checkbox; disabling it removes both flags. Single Screen
  and Detached Screens are mutually exclusive; selecting either unchecks the
  other, and launch validation rejects conflicting imported profiles.
- Native battle routing now works inside Single Screen. Optional host policy
  query disables draw interception for F9 original dual screens / F10 panel,
  then resumes it on return. Native battle transfer pairs refresh the top target
  after the relocated lower draw pass before presentation.
- Tests: 21 core +24 desktop pass (3 unrelated ignored), extra bundled-mod
  discovery test passes, nebby-ui cargo check passes. Native routing/policy test
  includes Single Screen and query-on/off guards.
- Live Single Screen=1 verified native root, mouse Fight/move, actual enemy HP
  reduction, F9 dual-screen roundtrip, F10 panel roundtrip. Evidence under
  data/battle-hud/separation-native/single-screen-*.png and single-screen-run.log.
- Native build reused the generated game archive; frontend binary updated.
  Older existing runtimes need one Build / Update Recomp to pick up host glue.
  Save hashes unchanged. No other game instance or user settings touched.

## Current direction: original Moon artwork (2026-10-18)
- User rejected generic host cards. They are removed from the native battle
  presentation. Commands, move labels/types/PP, highlights and arrows are the
  game's actual PICA artwork, not an ImGui recreation or framebuffer crop.
- Both canvases use uniform .55 scaling (normalized width .44, height .55)
  to preserve the original artwork/font proportions. Move list docks on the
  right like the supplied reference; command canvas is inset to fit its quads.
- Native cursor relocates with each page; inverse touch uses the same canvas.
  Real Fight click opened moves; Down moved the native arrow; move pointer
  selection advanced the actual battle. Original save remains isolated.
- Evidence: data/battle-hud/separation-native/original-art-{root,moves,cursor,
  response}.png and original-art.log. Test save has Z-Power, so its real Z button
  is retained (unlike the early-game reference screenshot).
- Final cleanup removes unreachable card code/unused hit rectangles. Tests:
  original-art-tests.log and original-art-projection-tests.log; final builds:
  original-art-final-build.log and original-art-final-renderer.log.
- Existing live Vulkan resize issue remains; set window size at launch.

## Earlier host-card experiment (superseded, user rejected)
- POLISH: command UI now uses four native host-rendered vertical cards with
  real retail selection/highlight, shared normalized render/touch geometry,
  and the verified command IDs. No screenshots or fabricated battle actions.
- Native root art/text is omitted only at actual draw visitors; real hitboxes
  and logic stay intact. Root cursor is replaced by the selected-card marker.
  Move/PP page uses a larger inset canvas; its actual native cursor matrix is
  transformed for drawing then restored byte-for-byte.
- Verified mouse Fight, Pokémon (real party), Bag (real item inventory), and
  Run (real trainer-escape refusal). Verified keyboard selection highlight and
  native move cursor Down. Per-frame top-HUD queue clears stale UI visibility:
  party/Bag screens no longer retain root cards. No save changes.
- Evidence: separation-native/cards-final-{root,party,bag,run}.png,
  cards-move-cursor.png, cards-root-selection.png, cards.log/cards-final.log.
- Startup sizes 1000x720 and 1280x720 verified: cards and move cursor fit.
  Existing live Vulkan resize clips output; an OnResize experiment stalled the
  Intel backend and was REVERTED. Use desired size at launch; no renderer rewrite
  included in this UI checkpoint. cards-stable-build.log is the final frontend.
- Final stable build verified again: cards-stable-root.png, cards-stable-moves.png,
  cards-stable-attack.png (opponent Fake Out), cards-stable-response.png (real
  flinch), cards-stable-turn2.png (player HP 151/189), and
  cards-stable-flamethrower.png (opponent's next attack, enemy HP reduced).
  Do not mistake that last filename for a screenshot of the fire animation.
- Working local test launch: bash data/battle-hud/separation-native/launch.sh.
  Uses copied League save and stable frontend/native executable; no game C
  regeneration. Normal kernel/service/input/renderer ownership unchanged.

### Earlier background-only checkpoint

- NEW: command and move/PP layouts overlay the actual Hala battle without their
  opaque green/blue backgrounds. Mouse Fight -> Flammenwurf produced real attack
  text and damage; keyboard X also opened moves. Native art/input preserved.
- Shared bottom-camera weather layouts need separate background suppression;
  Battle-owned G2D move layouts use the compact canvas without requiring a
  button-manager constructor. Shared top/HP layouts are excluded.
- Evidence: data/battle-hud/separation-native/layouts-root.png, layouts-moves.png,
  layouts-animation.png (attack text), layouts-attack.png (HP reduced), layouts.log.
- Routing/ABI/scope, canvas and inverse-touch focused tests pass. Latest native
  build build-layouts.log: 4.67s, existing generated game archive reused.
- Remaining polish: common cursor projection, blue/Z decorations, root buttons
  beneath moves. Party/Bag/Yes-No and disabled-mod 5:3 fallback not live-tested.
  This proves background removal, NOT completion of every battle UI page.
- Original and isolated save hashes unchanged:
  f314d44be3515d3b319c9b4b581771234fd6b0c58fd46166bf977dbd914aa61a.

### Earlier failed baseline (superseded for background removal)
- Workspace now /mnt/ext/nebby; Nemo /mnt/ext/Nemo. Moon CXI is local at
  /mnt/ext/moon-game-data/main.fully-decrypted.cxi; archive outage no longer blocks.
- User supplied a save next to Hala at the League. Copied profile, loaded it,
  spoke to Hala and entered the real battle. No long traversal required.
- Tested the existing native runtime at data/widescreen/native-target/release/
  pokemoon-native against current frontend, NEBBY_BATTLE_HUD=1, scale1.
- FAIL: entire bottom layout covers main battle, not separated controls.
  Real Fight click opens move names/PP; Flammenwurf selection executes actual
  attack text, but opaque blue UI background obscures battle/animations.
- Evidence: data/battle-hud/league-test.9R0j4H/RESULTS.txt, run.log,
  root-ready.png, fight-moves.png, move-response.png. No fabricated state.
- Original checkpoint preserved; testing used league-test.9R0j4H/profile and
  issued no save commands. Remaining pages/controller/fallback not tested.
- Next implementation: isolate native command/move primitives and omit opaque
  page/background draws; retain actual battle scene and animation visibility.

## Historical archive outage / candidate build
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
