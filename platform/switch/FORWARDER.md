# Pokemon Moon branding and future NSP forwarders

The integrated Moon NRO uses the shared branding preparation in
`tools/switch/moon_branding.py`, also called by `build_switch_runtime.py`.
Local artwork is normalized to a baseline 256x256 RGB JPEG. Copyrighted artwork
and generated assets remain under ignored `build/switch/branding/pokemon_moon/`.

Canonical generated assets:

- `icon.jpg`: the exact icon embedded in the NRO; use these same bytes for the
  NSP forwarder's control icon (e.g. `icon_AmericanEnglish.dat` where required).
- `control.nacp`: title/publisher/version template. All 16 language title slots
  say **Pokemon Moon**; publisher is Nebby and version is 0.1.0.
- `forwarder-branding.json`: relative asset paths, icon SHA-256, title and
  suggested SD target `sdmc:/switch/nebby/pokemon_moon/Pokemon_Moon.nro`.

**A forwarder does not automatically inherit its target NRO's name/icon.**
When an NSP-forwarder tool is introduced, it must explicitly load these shared
assets for its own control NCA, preserve the requested name, and use the same
JPEG for every supported icon-language entry. Apply any forwarder-specific
title-ID/control settings required by that tool; do not invent official game
metadata or assume the original retail title ID is appropriate for homebrew.
Verify the built forwarder's control icon bytes against the manifest hash and
its language titles against `Pokemon Moon` before declaring it ready.

There is no NSP generation/installation step in the current Switch tooling.
The assets above prepare consistent branding; they do not constitute a tested
NSP forwarder. No NSP was generated as part of this metadata-only change.

To update branding without changing or launching the runtime:

```sh
python3 tools/switch/moon_branding.py \
  --elf build/switch/pokemon_moon_correctness_v3.elf \
  --output build/switch/Pokemon_Moon.nro \
  --icon "$HOME/Downloads/images.jpeg"
```

The original local artwork was found as `images.jpeg`, not `images.jpg`.
Incremental builds reuse the canonical JPEG without repeatedly recompressing
it. Use `--icon` explicitly to replace the image.
