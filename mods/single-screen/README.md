# Single Screen — Pokémon Moon EUR 1.0 / Linux desktop

Enable in Nebby's Mod constellation. Requires Native Renderer and Native Input.
The persisted mod selection adds `NEBBY_MOD_SINGLE_SCREEN=1` to the launch plan;
disabled launches do not set it and retain the prior raw dual-screen layout.

Field gameplay keeps the scene unobstructed. Only active modal menus open a
lower-screen panel. Battles show a compact right-hand command stack styled after
the supplied reference. Every card uses the verified live Moon command identity,
selection state and native touch target. Retail still performs every action.
Move/PP, party and prompt pages retain Moon's real layout draws. No screenshots
are used as controls, and no battle state is invented.

- F9: original dual-screen debug, then back to automatic composition.
- F10: manually show/hide the bottom panel as a recovery override.
- X / Z: A / B; S: game menu; IJKL: Circle Pad; arrows: D-pad.
- Mouse: original lower-screen touch coordinates mapped from the visible panel.
- Existing native gamepad path is retained.
- The compact command labels follow the existing SM profile language (read-only).
  Latin-script languages are supported; other languages retain original art.
- `NEBBY_BATTLE_ORIGINAL_ART=1` restores the original command artwork for comparison.

Implementation: native Moon `screen_policy.rs` reads the checked UIViewManager
registry; `battle_ui.c` separates battle draws; the TriAevum host adapter pairs
scanout transfers before presentation. No Zakuro runtime dependency.

The command-card font is bundled in `assets/fonts` with its DejaVu license.
Battle dialogue uses the real `Plt_Msg` subtree, scaled into the left column;
HP plates and the scene are not resized with it. F9 restores original screens.

Title context is determined from real CRO lifecycle and a mapped UIViewManager
touch-enabled-view fallback, never image recognition, color heuristics or timers.
See `pokemonMoondecomp/static-recomp-work/single-screen/MODLOG.md` for evidence.
Android can reuse the generic region/coordinate logic with a different input shell.
