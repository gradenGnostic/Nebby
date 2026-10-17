# Battle HUD engineering journal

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
