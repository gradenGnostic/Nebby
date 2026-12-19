# HD Textures (Moon)

This mod enables the native renderer's Azahar/Citra texture-pack path for the
Volya/Fascination Sun & Moon HD texture pack.

## Installed pack

The PNGs from `HD Textures/` were extracted flat to:

`data/texture-packs/usum-sm-hd`

That folder is private/ignored data. The mod sets:

- `OOT3D_AZAHAR_CUSTOM_TEXTURES=1`
- `OOT3D_AZAHAR_TITLE_ID=0004000000175E00`
- `OOT3D_AZAHAR_LOAD_DIRECTORY=<the folder above>`

No CXI, game file or save is modified.

## Font caveat

The pack's five `tex1_1024x1024_*` font atlases are moved to:

`data/texture-packs/hd-font-backup`

Those 2x atlases are not compatible with Moon's glyph UV layout in this
renderer and produced corrupted battle text. Moon's native font remains in use;
the rest of the HD texture pack is active.

The optional `Volya's UI` files were not installed. To use them, copy the seven
PNGs from that folder into `data/texture-packs/usum-sm-hd` and restart the game.

## Toggle

In Nebby, Mods → **HD Textures (SM/USUM)**. The setting is per title and takes
effect on the next launch.
