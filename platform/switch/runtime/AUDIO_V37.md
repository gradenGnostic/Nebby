# v37: native DSP PCM to Switch audio output

## USER-ACCEPTED AUDIO BUILD — 2026-11-15

User physically confirms: "yep sound plays and no black screen, record that ver
too just in case." Preserve exact v37 as a working audio+graphics fallback.
This supersedes earlier pending physical-status statements below. It is a user
report, not a measured latency, glitch-free-all-scenes or sustained-FPS claim.
The following camera request is a separate v38 candidate, not a v37 overwrite.
Private freeze: `preserved/switch/moon-v37-audio-accepted-20261115/`, with checked
tar.gz and SHA256SUMS. The v36 final archive remains independently preserved.

Freeze completed and independently read back: 3,755 regular archive members
verified, 914596987-byte tar.gz, SHA-256
`a8019be75be4c6717a5c974553a784048568718b330eb806318ab140ca5375d4`.
The snapshot includes exact NRO/ELF/map/NACP, audio/source/build-tool snapshots,
runtime/link inputs, dependency archives, tests and successful deployment
readback evidence. It references the retained v36 SDK/donor/base-source freeze.
Fresh accepted-run log collection failed with `No route to host`; acceptance is
the explicit physical user report. Both archives are private, same-storage
copies, not an off-device backup. Do not overwrite either accepted NRO.

Separate candidate; accepted v36 NRO/renderer/pack and private freeze untouched.
Not yet physically verified audible. Do not claim correct sound from host tests.

## Deployment completed after FTP restart

The subsequent retry succeeded. v37 was uploaded inactive, full-file readback
verified, then activated at
`/switch/Pokemon_Moon_Audio_v37/Pokemon_Moon_Audio_v37.nro`.
Active NRO readback again matches the 156058112-byte SHA-256 recorded below.
Accepted v36 is preserved as its original `.nro.disabled` fallback; its full
readback hash still matches the accepted artifact. The shared 69-stage shader
pack was readback-verified unchanged before and after deployment. No game was
launched. Physical audio and unchanged graphics still require the user's test.
`build/switch/logs/audio-v37/ftp-deployment.json` records the successful attempt;
earlier failure text below is historical, not the current deployment status.

## Built candidate / current deployment blocker

Renewed FTP deployment attempt: service connected, but reading the existing
accepted v36 returned `426 Connection closed; transfer aborted, I/O error`.
A fresh connection with smaller read blocks failed identically before returning
any bytes. Directory listing and SIZE still work (156049920 bytes). The safety
preflight therefore stopped before creating/uploading/renaming any files; v36
remains active and v37 is NOT deployed. Evidence: `ftp-deployment.json` and
`ftp-read-retry.json` in `build/switch/logs/audio-v37/`. This is a server-side
file-read failure, not proof that the NRO itself is corrupt. Restarting FTP or
direct SD access is required before a verified deployment can proceed.

- `build/switch/Pokemon_Moon_Audio_v37.nro`, 156058112 bytes.
- SHA-256: `c29cd0cb72ed277919aefa7d0f22fdf8b7423c63310bf4bbdef5059198d1a753`.
- All 50 Python tests pass; actual queue/sink tests pass ASan/UBSan.
- NRO/AArch64 validation passes; zero unresolved ELF symbols.
- Hash comparison confirms all six renderer/frontend/ImGui/native-service
  archives, guest O2 archive, original v36 NRO and accepted pack are unchanged.
- Deployment has NOT occurred: SD is not mounted and FTP connection to
  `192.168.1.73:5000` timed out. No remote files modified; no application launched.
- User must make FTP or SD access available for verified deployment, then
  physically test whether sound is audible and correctly paced. The missing
  PCM handoff is fixed in code, not yet a verified complete physical audio fix.

## Demonstrated missing link

`DspSession::frame` returns owned stereo i16 PCM after the native CTR DSP mixer
and kernel signals run. The Switch composition previously checked only Err and
discarded the Ok PCM vector. No Switch audout/audren output sink was attached.
The guest audio service and native DSP were already present; this change does
not introduce a 3DS CPU emulator or replace the native runtime architecture.

## Changes

- Rust composition passes each owned PCM frame synchronously to
  `nebby_switch_audio_push`, before dropping the vector. No borrowed sample
  pointer is retained; guest DSP cadence/signaling remains unchanged.
- New C adapter opens libnx `audout:u`, checks 48kHz/stereo/s16, starts output,
  and keeps four static page-aligned output buffers (480 stereo frames each).
- Buffer contents/descriptors remain untouched while the service owns them.
  Reuse occurs only after `audoutGetReleasedAudioOutBuffer` returns that exact
  buffer. Cache flush precedes append. Errors disable only host audio, retaining
  in-flight backing memory until service cleanup; graphics/native DSP continue.
- Fixed-capacity queue owns up to 16384 native stereo frames (~0.5 s), with a
  2048-frame (~62.6 ms) startup/recovery reservoir. Input copied immediately.
  Integer-phase linear resampling converts exact 268111856/8192 Hz guest DSP
  cadence to 48kHz, preserving phase across buffers and stereo channels.
- No audio worker, blocking playback completion wait, GPU call, guest frame
  skipping, global volume manipulation, sound assets replacement or timing hack.
- Underruns output silence and are counted; overflow discards oldest queued
  samples within the fixed bound and is counted. Sustained below-real-time
  execution can still cause gaps; no unverified claim of seamless audio.
- First nonzero PCM plus five-second counters distinguish service initialization,
  actual nonzero mixed samples, output submissions/releases and starvation.
  Successful audout initialization alone is NOT evidence of audible game sound.

Audio defaults OFF unless `--audio` is supplied. No runtime library changes for
desktop, Android or Alpha Sapphire. Accepted v36 is not rebuilt. v37 uses the
exact existing generated O2 archive, native service libraries, PICA renderer,
frontend, ImGui and shader pack from accepted v36. Canonical depth stays ON,
both conversion caches stay ON, quarantine/captures/probes stay OFF, 2x/720p
and deko3d validation remain. No shader expansion is activated.

## Verification

Host tests compile the actual queue and C audout adapter against a mocked
service. Cover rational resampling consumption/chunk invariance, channel order,
int16 extrema, copied spans, buffer alignment/cache flush, release-only reuse,
bounded overflow, underrun recovery and init/format/start/append/release failure.
ASan/UBSan covers the queue and all sink scenarios. Structural tests prohibit
blocking playback waits/GPU calls and confirm the Rust PCM handoff. A build-tool
guard prevents accidental overwrite of the accepted v36 name.

Build command:

```
python3 tools/switch/build_switch_runtime.py --archive librecomp_moon_switch_o2.a \
  --output Pokemon_Moon_Audio_v37.nro --performance --rust-profile release \
  --deko-validation --canonical-moon-depth --audio
```

No renderer rebuild is necessary or performed. Evidence and dependency/hash
comparison: `build/switch/logs/audio-v37/`.

Check title/gameplay audio manually at normal system volume; also verify the
same room remains correctly lit. Logs should show `AUDIO_INIT`,
`AUDIO_FIRST_NONZERO`, increasing output submitted/released counters and no
`AUDIO_ERROR`. If PCM remains zero or the DSP rejects frames, investigate those
specific native audio-service/mixer inputs rather than add a fake test tone to
gameplay or alter the accepted renderer.
