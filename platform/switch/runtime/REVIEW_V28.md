# v28 physical run: unchanged darkness, GPU capture review

User reports the exact same visual fault. Evidence:
`build/switch/logs/v28-review-20261114-212702/`.
Downloaded runtime/frontend/backend logs and all 167 files in the fresh
`gpu-v28-0000003c62b76b1c` capture directory, including 46 GPU images.

## Established

- Runtime marker confirms capture mode enabled. Build link-map evidence shows
  libdeko3dd, and the collected backend log contains zero `deko3d debug:` lines.
  This means no reported validation errors in this evidence, not proof of GPU
  resource lifetime, synchronization or shader correctness.
- At transfer 749 the partial black indoor scene already exists in the source
  target. The display-copy output is an exact byte-for-byte crop of that source.
  All eight captured source/output transfer pairs match exactly at x=0,y=0.
  See `transfer-pixel-comparison.json`, `contact-sheet.jpg`, and the rotated
  output PNGs. This localizes the *captured indoor* missing content upstream of
  the display copy. It does not test every transfer or final swapchain scanout.
- Some captured early six-vertex draws turn clear gray into black, but those
  samples also include title/menu work. They cannot be labeled the defective
  weather pass from black pixels alone.
- At selected indoor draws 4299-4301, most of the partial world image is already
  present before these blended draws; the draws make limited/no pixel changes.
  They do not reveal an intact world being completely covered by that selection.
- Later in the log two further fragment keys are explicitly absent:
  `e2b81ba46e718c4c`, `7c0cc1afde3512d7`. Their sources were retrieved.
  The 67-stage audit was complete for sources available then, not future draws.

## Limitation / next diagnostic requirement

Capture epochs were consumed by menus and indoors; the last three selected
draws show a dark gradient and small transition element, not an isolated outdoor
snow pass. The two missing-stage messages occur later. Do NOT say weather
blending has been proved responsible or ruled out. The next capture strategy
must be scene-aware or manually armed instead of exhausting the budget by
wall-clock time during title/menu/indoor work.

## Cumulative pack update, same v28 NRO

Audit all available canonical and translated source evidence again: 2749 files,
69 unique captured stages. Compile the two new keys with UAM 1.1.0 and preserve
all 67 existing DKSH payloads. Pinned donor parser and roundtrip validate the
69-stage union. Manifest: `build/switch/shader-coverage-union-v28/manifest.json`.

New pack 454144 bytes, SHA-256
`2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.
Prior 67-stage pack retained as `deko3d.pack.pre-v28-69-67stages` remotely and
its existing versioned local file. Keep v28 NRO, settings, all earlier fallbacks
and saves unchanged. No app launch. Adding these stages repairs known coverage
gaps, but whether they address the recurring darkness remains unverified.
