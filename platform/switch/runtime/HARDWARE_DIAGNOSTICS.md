# Moon physical-Switch diagnostic v1

This is a diagnostic build of the existing native Moon runtime, not a claim
that language selection, save acceptance, or 3D gameplay has been repaired.
No replacement recompiler, emulator fallback, or enabled gameplay mod is added.

## Build

```sh
bash tools/switch/build_pica.sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_HardwareDiag_v1.nro --diagnostics
```

The normal branded `Pokemon_Moon.nro` and correctness/O0/O2 baselines must remain
unchanged. The supplied icon is reused. No game needs to be launched to build.

## What changed

- CTR HID and generated `pc_input_*` overrides consume one libnx pad sample,
  rather than updating two independent `PadState` objects per frame.
- The log formatter clamps `vsnprintf`'s would-have-written return value before
  passing it to the logger (preventing an out-of-bounds read of long log lines).
- `--diagnostics` enables a runtime-only environment flag: at most 96 raw pad
  records (connection/style/attributes/buttons/stick), 128 filesystem diagnostic
  records (paths/sizes/read counts/status/FNV-1a), and 64 CFG reply records.
- CFG payload logging is restricted to language/country blocks, not identities
  or usernames. Module-load context includes the guest PC/LR and cycle count.
- At most 12 synchronized render-target/output pairs are sampled: the first
  four eligible transfers, then calls 120/121, 480/481, 840/841, 1200/1201.
  Captures are opt-in for normal builds and automatic for this diagnostic NRO.
  A fresh `switch/nebby/logs/hwdiag-v1-<tick>/` directory preserves prior images.
  If creating it fails, automatic captures are disabled and an error is logged.

No save-valid result is forced. Diagnostic records do not by themselves reveal
the game's complete save-validation decision. No save-format or language-screen
bypass is installed. The game retains its existing normal filesystem behavior;
the instrumentation itself does not modify save contents.

## Manual test

1. Copy only this NRO into its own `switch/Pokemon_Moon_HardwareDiag_v1/` folder.
   Keep the old app and all existing runtime/game/profile/shader/save files.
   No Atmosphere, firmware, bootloader, or system-module changes are needed.
2. Launch manually from full-memory title-override hbmenu (not Album).
3. When the screen appears, briefly press A and a D-pad direction. Report the
   visible screen, whether choices appear, and whether either input works.
   Do not create/save a new game over the test save.
4. Close the app manually. Preserve/download the appended runtime and frontend
   logs, backend `switch/oot3dre/logs/deko3d.txt`, and new `hwdiag-v1-*` images.
   No automatic launching, focusing, input injection, or restarts are needed.
   FTP/bsdsocket stability is a separate unresolved issue; an SD-card reader is
   an alternative to another FTP session.

For offline analysis, put the backend log beside that run's image files and run
`python3 tools/switch/analyze_gpu_readbacks.py <local-run-directory>`.
For save reads, run `python3 tools/switch/analyze_save_reads.py <runtime-log>
<local-reference-main>`. The reference must correspond to the save state during
the read; normal guest writes may legitimately change it. Matching hashes prove
matching bytes, not acceptance by the game. Inspect PNGs visually; nonblack
pixels, counters, and zero shader misses alone do not prove correct graphics.
