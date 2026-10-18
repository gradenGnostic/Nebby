# Single Screen — Pokémon Moon EUR 1.0 / Linux desktop

Enable in Nebby's Mod constellation. Requires Native Renderer and Native Input.
The persisted mod selection adds `NEBBY_MOD_SINGLE_SCREEN=1` to the launch plan;
disabled launches do not set it and retain the prior raw dual-screen layout.

Field gameplay keeps the scene unobstructed. Only active modal menus open a
lower-screen panel. Battles relocate real Moon layout draws into the top target,
including original artwork, text and cursor. Retail retains selection/actions.
No screenshots, generic replacement buttons or whole-screen battle overlay.

- F9: original dual-screen debug, then back to automatic composition.
- F10: manually show/hide the bottom panel as a recovery override.
- X / Z: A / B; S: game menu; IJKL: Circle Pad; arrows: D-pad.
- Mouse: original lower-screen touch coordinates mapped from the visible panel.
- Existing native gamepad path is retained.

Implementation: native Moon `screen_policy.rs` reads the checked UIViewManager
registry; `battle_ui.c` separates battle draws; the TriAevum host adapter pairs
scanout transfers before presentation. No Zakuro runtime dependency.

Title context is determined from real CRO lifecycle and a mapped UIViewManager
touch-enabled-view fallback, never image recognition, color heuristics or timers.
See `pokemonMoondecomp/static-recomp-work/single-screen/MODLOG.md` for evidence.
Android can reuse the generic region/coordinate logic with a different input shell.
