# Single Screen — Pokémon Moon EUR 1.0 / Linux desktop

Enable in Nebby's Mod constellation. Requires Native Renderer and Native Input.
The persisted mod selection adds `NEBBY_MOD_SINGLE_SCREEN=1` to the launch plan;
disabled launches do not set it and retain the prior raw dual-screen layout.

### Development checks

The existing field/modal/native-page layouts are represented by shared recipes
in `moon_single_screen_recipes.h`; presentation and inverse touch consume the
same geometry. Native battle layouts retain retail ownership. Registered move
layouts now use the moves canvas, matching queued layouts and touch mapping.
Field Party summary (`PokeList` / `PokeViewer`) and Bag item selection
(`Bag` / `FieldBag`) now have their own single-screen stage identities while
still presenting the retail 320×240 menu; no party, summary, inventory or item
state is synthesized. Other field modals keep the shared full-height stage.

Run `bash scripts/test-moon-single-screen.sh` for offline fixtures, or prefix
with `SANITIZE=1` for ASan/UBSan. Set `NEBBY_RECOMP_CODE_DIR` to an existing local
Moon generated-code directory to include native battle ABI fixtures; otherwise
that test is explicitly skipped. Logs are retained at the printed path. This
does not build/install a runnable candidate or establish live gameplay acceptance.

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
Android can reuse the generic region/coordinate logic with a different input shell.

## Widescreen party side panel

With `NEBBY_PARTY_PANELS=1` (set by this mod), the empty side bands on
widescreen menus show a real six-slot party strip: nickname, level, current/max
HP, HP bar and status. It is read from the user's own `main` save at
`savedata/0004000000175E00/main` and is never written back. The native menu
itself stays centered and unstretched; the strip is presentation only.

`NEBBY_PILLARBOX=pattern` adds the subtle diagonal stage pattern. Use `tint`
for a plain gradient or `off` to disable the pattern. The side-panel layout is
inspired by the USUM one-screen project's widescreen side panels, adapted to
our native PICA frontend.

### Native top-screen menus

The X menu and Party list/action menu are now redrawn on the top screen. Their
D-pad/A/B input is handled by the host cursor and translated to the retail
lower-screen taps, so the game still owns every action. `NEBBY_NATIVE_XMENU=0`
or `NEBBY_NATIVE_PARTY=0` restores the lower-screen versions for those screens.
The Bag, Pokédex, summary and X-menu page 2 are still retail lower-screen and
are next in the screen-by-screen rollout.
