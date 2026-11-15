# v35: corrected structural quarantine trigger, 120 frames

## Physical test result — 2026-11-15

User reports room still dark and dialogue text missing. Retrieved log evidence:
`build/switch/logs/rendering-v35-structural-quarantine/review-20261115-122745/`.

- Quarantine armed at token 519 using current vertex state `4f991052eb078057`
  (1272 vertices), began token 520, completed the bounded interval through
  token 639 and emitted END with completed=639, retained=0, entries=0.
- FRAME markers at 549/579/609/639 show one immutable descriptor snapshot each
  (147456 bytes/frame). Peak retained allocations were 6815744 bytes (6.5 MiB).
- No collected budget-abort, slot-unsafe/fence-timeout, queue-error or deko3d
  debug messages. Correct culling, 69 stages, both caches ON and probes OFF.
- Explicit new missing fragment stages: `c0c7c9bf1d55dbad`,
  `0aef7dc463556b2b` during the interval, and `ea401cc72525bbc4` after END.
  Sources retrieved and preserved in the review's `new-shader-sources/`.
  Their use by dialogue/world draws has NOT been proved.

This is an engaged bounded quarantine with no user-visible restoration, unlike
v34's invalid test. It lowers confidence in ordinary premature reuse as the
sole cause. User observation was not pixel/timestamp-correlated to the interval,
and missing shader variants confound completeness; do not claim that all
lifetime defects are excluded. Do not attribute missing dialogue to quarantine
alone without a same-scene comparison.

A local cumulative pack now contains 72 stages, retaining all previous 69
payloads exactly. It was compiled/validated but **not installed**, to avoid
silently mixing shader coverage changes into the next depth-ownership test.
See `build/switch/shader-coverage-v35-72/manifest.json` (2604 scanned sources,
72 captured unique stages, no uncovered keys in those sources).

Next candidate v36 tests compatible shared-depth ownership; not yet deployed.

Deployed and readback verified on 2026-11-15; no app launched. Active:
`/switch/Pokemon_Moon_Rendering_v35_Quarantine_120f/Pokemon_Moon_Rendering_v35_Quarantine_120f.nro`.
156045824 bytes, SHA-256
`614a83eb29a69bf1febce8d87cbb06b5915b3c992daf1b76cc0bc47267a7e7fa`.
Previous v34 one-frame test retained disabled, along with Control and older
fallbacks. Pack/config readbacks unchanged; quarantine file override absent.
46 Python tests, existing host tests, four quarantine ASan/UBSan scenarios,
AArch64 build/link, NRO validation and zero-undefined-symbol audit passed.
Physical engagement, drain and graphics results are pending.

Not a confirmed rendering fix. v34 one-frame run looked dark, but protection
never armed: no ARM/BEGIN/FRAME/END markers exist in its collected backend log.
Runtime enabled=1 is only configuration, NOT evidence of active quarantine.

## Focused correction

The v29-specific vertex state key `423be6509314245c` was too brittle. Do not
confuse this failed selector with a failed lifetime experiment. v35 uses the
same immutable descriptor/fence-deferred resource implementation, but arms
on a structural world draw:

- color `18000000`, depth `18300000`;
- native 256x512;
- RGBA8 guest color format 0, guest D24S8 format 3;
- depth test AND depth write enabled;
- more than 6 vertices (exclude ordinary menu/fullscreen quads).

Vertex state key is logged, not required. Selection starts protection at the
NEXT complete device frame, for a bounded 120-frame observable sequence.
This is not a unique Poké Center identifier and must not be represented as one.
If the intended room is outside the interval, or BEGIN is absent, the test is
not a valid negative. No heavy logging, readbacks or new queue waits are added.

Host tests include an arbitrary alternate vertex key that successfully arms,
and reject menu quads, non-depth-writing draws, wrong target dimensions and
incompatible formats. Ownership/retirement tests still execute the real runtime
implementation against mock GPU operations, including 120-frame churn/drain,
budget-stop behavior, disabled mode and stale fence generations.

All v34/v33 controls remain: 2x/720p, both caches ON, generated O2, Rust release,
libdeko3dd, strict culling predicate, existing outline exclusions, the cumulative
69-stage pack, and existing v33 visibility operations. Quarantine memory bounds
and fail-closed behavior are documented in `RENDERING_V34.md`.

Build:

```
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Rendering_v35_Quarantine_120f.nro --performance \
  --rust-profile release --deko-validation --gpu-resource-quarantine \
  --gpu-resource-quarantine-frames 120
```

Evidence: `build/switch/logs/rendering-v35-structural-quarantine/`.
Original v34 failed-trigger logs remain in
`build/switch/logs/rendering-v34-resource-quarantine/quarantine-1f-review-20261115-121720/`.
No result should be classified as ownership success/failure until activation
and completion markers are checked against the physical scene observation.
