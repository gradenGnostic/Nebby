# Independent Moon runtime verification — 2026-10-04

STATUS: WORKING (desktop smoke scope; battles left for user)

Executable: `static-recomp-work/native-renderer/moon-target/release/pokemoon-native`
Nebby Moon profile: `nebby/titles/moon.json`, native profile and independent build manifest.
Original reference executable/launcher remain available and unchanged.
Experimental titles retain the legacy launch-plan branch. No pushes.

## Ownership and hard gate

| Domain | Actual owner | Zakuro calls |
|---|---|---:|
| Services/IPC | ProcessServices, native directory/router and service objects | 0 |
| Kernel | NativeScheduler typed object/handle namespace | 0 |
| Threads/waits/time | Native execution pump, ProcessTiming, native thread contexts | 0 |
| Loader/bootstrap | NativeProcessImage/NativeProcess, linked ABI4 archive, native CRO loader | 0 |
| Window/input | HostWindow production SDL ABI, native input state, gilrs host adapter | 0 |
| Audio output | Native CPAL sink receiving native DSP PCM | 0 |

These zeros are structural, not a wrapper-counter claim: the independent crate
dependency tree and executable plus all three explicitly loaded production
libraries pass `audit.sh` (cargo tree, ldd, readelf, demangled nm).
`link-audit.log` records exact tested binary/library hashes.
Zakuro runtime libraries=0; Zakuro runtime symbols=0; Zakuro fallback calls=0.

Native GSP/PICA, DSP, HID, filesystem, memory, kernel, scheduler, services and
platform are active. TriAevum/NRI/Vulkan remains the renderer.
No reference Vulkan framebuffer is copied into the candidate renderer.
Portable ARM fallback is an independent MIT implementation, NOT Zakuro:
final run `interpreter_fallback_entries=6848970`, AOT internal fallback=0.
Static-recompiled archive remains unchanged; this is not a claim of 100% AOT.

## Final smoke and limitations

Production Nebby `Desktop::launch`/`launch_plan` launches the native Moon title;
the source-only smoke example uses temporary Nebby settings, not user settings.
Existing copied Lilo/Mount Lanakila save loads into the Pokémon Center.
Player moves, normal menu opens/closes, resize works, normal exit=0.
Original dual-screen presentation; Single Screen OFF; no battles/story testing.
Input stays native. Gamepad backend links; no physical gamepad test claimed.

Final native SVC calls=99837; missing SVC calls=0; filesystem writes=0.
Audio outputs genuine nonzero PCM: native host monitor capture peak=-12.25dB,
RMS=-30.54dB. Final PCM produced=1001920 frames, nonzero=880833.
Audio underruns remain: matched short smoke reduced 66→22 after bounded
handoff adjustment; longer final menu/resize smoke reported35.
GPU/producer stalls and weak-host pacing still cause audible rough edges;
no underrun logging was hidden. Guest timing was not sped up to disguise it.
Optional ptm:u service probing receives an explicit unsupported/offline result;
it does not block the exercised offline field path or invoke a reference service.
No claim of complete compatibility with untested services/scenes.

## Evidence / reproduction

`evidence/final-nebby-plan.json`: exact production launch executable/args/env.
`evidence/final-nebby-run.log`: native startup, IPC, rendering, output and clean teardown.
`evidence/moon-nebby-final-before.png`, `moon-nebby-final-after.png`: field/movement.
`evidence/moon-nebby-final-menu.png`, `moon-nebby-final-resize.png`: menu/resize.
`evidence/moon-native-host-audio.wav`, `moon-host-audio-analysis.log`: real host output.
54 independent runtime unit tests pass with audio/input/gamepad features.
Nebby core tests and release UI build pass.

Build: `CARGO_TARGET_DIR="$PWD/static-recomp-work/native-renderer/moon-target" cargo build --offline --release -j2 --manifest-path static-recomp-work/nativeization/remove-zakuro/moon-native/Cargo.toml`
Native diagnostic launch: `bash static-recomp-work/nativeization/remove-zakuro/moon-native/run-native.sh`
Gate: `bash static-recomp-work/nativeization/remove-zakuro/moon-native/audit.sh`
Normal user launch remains Nebby; no terminal workflow is required.

Commits: native root fd22253; link gate a2b25af; Nebby profile1da041e.
Additional host handoff/gamepad checkpoint is recorded by repository log.
Original authoritative save SHA256 remains
`621c321006b2c1cf69f098571e85fbff415ec5325eaea435d9175a2900078060`.
All generated retail-derived archives/evidence remain local/ignored.
