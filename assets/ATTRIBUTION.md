# Asset provenance

The library hero and crescent/star branding are original procedural geometry drawn by Nebby; no downloaded Pokémon artwork is used for them. The Rust implementation is covered by Nebby's MIT license.

`nebby-original.jpg` and `nebby.png` predate this redesign. Their copyright/redistribution permission is not recorded. They are preserved locally, ignored and removed from the public index, not used by the current launcher. They MUST NOT be included in public releases without permission. Pokémon characters and marks are not licensed by Nebby's MIT license.

The supplied UI reference is a design reference only, not a bundled application background.
# Personal-server artwork overlay

The launcher optionally reads local `nebby.png` (the original Nebby/Cosmog
branding) and `steamgriddb/` artwork. Neither is newly added to source control.
The development-only `scripts/fetch-library-art.py` downloads art once using
an environment-provided API key; the launcher has no SteamGridDB network/API
integration and contains no key. Per-image source/author records are saved in
ignored `steamgriddb/PROVENANCE.json`. SteamGridDB hosting does not establish
redistribution rights; this overlay is for the owner's personal server/testing,
not cleared for the eventual public repository or public packages.
