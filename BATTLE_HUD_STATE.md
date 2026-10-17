# Shared battle HUD checkpoint

Goal: attachment 3b6fe834-779b-447d-831f-edc04c053811/pasted-text-1.txt.
Branch: feature/hud-separation. Preserve all preexisting staged/unstaged changes.

## Implemented this checkpoint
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
  Initial grid supports four choices; larger pages remain explicitly unwired.
- Binary audit found Battle+9e6b4 is NOT a selection-only setter: it stores
  owner+278 then tail-calls vtable+60 (9e6c4 activation), which reaches delegate
  via vtable+68. Do not reuse the historical two-stage battle_dispatch.h as a
  selection/activation pair: it would activate twice. Prefer authentic touch.

## Still incomplete; no interactive support claim
- Moon native root IDs remain unverified semantic mappings. Existing renderer
  correctly refuses synthetic root buttons until its CommandMap is verified.
- Existing battle_ui.c routes native layout passes but does not publish complete
  snapshots or supply a semantic command dispatcher.
- Alpha adapter, moves/PP, party, targeting, confirmation and prompts not wired.
- X/Y and US/UM remain untested adapter families; no support advertised.
- No game launched or input sent this checkpoint. Battle integration gate pending.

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
