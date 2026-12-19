# Player Remaster (Battle Model)

Proof of concept for the Remaster project. This mod uses a derived content image
(`game.cxi`) so the original Moon image, normal saves, and accepted runtime
remain untouched.

- Overworld player: battle player skeleton and high-poly clothing/face/hair.
- Animations: field player motion slots are retargeted by joint name to the
  battle skeleton. Idle, walk, and run remain field-driven; battle-only joints
  stay at bind pose.
- Field colour masks: the battle part masks are copied with the battle texture
  sets so the field colour pass does not produce checkerboard cloth.
- Root motion: the field `_` motion track is preserved alongside the battle
  skeleton tracks. This is what moves the player across the world; dropping it
  left the character animating in place.
- Hair attachment: male battle hair uses `Neck_attach`; it is remapped to the
  field `Head_attach` root so the hair follows the head.
- HD textures, widescreen, single-screen, modern camera, and fullscreen are
  independent mods and remain compatible.
- The render-resolution ceiling was raised from 2x to 4x; the 4x setting now
  produces a 1024x2048 native PICA target for the top screen (from 256x512).
- SMAA 1x is enabled by this mod to smooth the remaining edges.
- FidelityFX CACAO ambient occlusion and directional shadows are enabled in the remaster renderer.

Toggle this mod in Nebby to return to the retail player model. The derived image
is a reflinked copy with only the player archives and RomFS metadata changed.

Build provenance:
- converter: `references/USUM-Studio/tools/moon_remaster_player.cpp`
- image patcher: `tools/patch_cxi.py`
- source archives: `a/1/9/6`, `a/1/9/8`, `a/1/9/9`, `a/2/0/*`, `a/2/1/*`, `a/2/2/*`
- battle counterparts: `a/1/7/0`, `a/1/7/2..4`, `a/1/7/5..9`, `a/1/8/0..2`, `a/1/8/4..9`, `a/1/9/0..5`

Current coverage: the player plus every field NPC/trainer member whose model
base name has a matching high-poly model in `a/1/7/0`. The current image
replaces 119 field character members. Actor/model IDs and map placements stay
unchanged. Lillie is `tr0001_00_fi` in the field archive and uses the
higher-poly cutscene/battle model `tr0001_00` (52 joints / 2,076 verts to
108 joints / 4,479 verts in this sample). Kukui is the field `005.bin`
model, `tr0004_00_fi`, and is mapped to the high-poly `tr0004_00` model
(1,633 verts / 52 joints to 3,327 verts / 88 joints).

Unmatched field-only character/clothing variants remain field assets and should
be audited before release. The male player hair root was remapped from the
battle neck attachment to the field head attachment so the hair follows the
head; hat/hair clipping is still a known polish issue.

## Quick start

1. Close the running game and Nebby.
2. Reopen Nebby and confirm **Player Remaster (Battle Model)** is enabled in Mods.
3. Press **Play**. No Build / Update Recomp is required for this asset mod.

The game uses the derived `game.cxi` selected by this mod; the normal library
entry and normal save profile are not replaced. The original Moon image remains
untouched.
