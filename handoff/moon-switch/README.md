# Nebby Pokémon Moon Switch — computer migration

Branch: `nebby-pokemon-moon-switch` (Git does not allow spaces in branch names).

## Start here on the other computer

1. Check out this branch. Also copy the **private migration folder** on the
   old computer, `preserved/switch/moon-switch-computer-migration/`; Git alone
   does not contain the accepted NROs, generated guest code or toolchain.
2. Read `RENDERERFIXED.MD`, `FINAL_MOON_V36.md`,
   `platform/switch/runtime/AUDIO_V37.md` and
   `platform/switch/runtime/CAMERA_V38.md` before making changes.
3. Optionally import the portable chat snapshot using OpenCode V2:

   ```sh
   opencode session import --directory "$PWD" handoff/moon-switch/chat.json
   ```

   Use the session ID returned by import, **not the old machine's session ID**:

   ```sh
   opencode --session <imported-session-id>
   ```

   The JSON is a native V2 export based on `session export --sanitize`, with
   user/assistant visible text restored. Tool payloads, file attachments and
   internal reasoning are excluded/redacted. It is a snapshot before the final
   migration commit, not a live chat database or export of credentials/models.
   If import compatibility differs on the new version, the companion
   `conversation.md` and this handoff remain readable. Import has not been run
   into this live server (avoids duplicating or modifying the current chat).

## Verified state

- **v36:** user accepted no darkness and good-enough FPS, frozen exact binary.
  SHA-256 `316a8d0504fcb2d469fe657692282e24c8d7f3cb111cedd7ce3e690509f80de9`.
- **v37:** user physically confirmed sound plays and no black screen. Preserve
  as the accepted audio+graphics fallback. SHA-256
  `c29cd0cb72ed277919aefa7d0f22fdf8b7423c63310bf4bbdef5059198d1a753`.
- **v38:** modern camera built and uploaded/readback-verified, currently active
  on SD. **No physical camera/Joy-Con result yet.** SHA-256
  `a9fb5c9ca59993867e0056abfd794e3416b8dc5e3087235cf5facc3f4d3f24d1`.
- SD active: `/switch/Pokemon_Moon_Camera_v38/Pokemon_Moon_Camera_v38.nro`.
  v37 and v36 original executables are preserved with `.nro.disabled` suffixes.
- Accepted shared pack remains **69 stages**, SHA-256
  `2ecf888bebe6778b7ebc1a5eb5d60df02fc595836350bff8a153e9bce83e0561`.
  The 72-stage experimental pack was never installed.
- Last checks: 53 host/Python tests pass, camera adapter ASan/UBSan passes,
  AArch64/NRO validation and zero undefined symbols. Final dispatcher bytes prove
  all nine camera wrappers and continuations are routed. No renderer/service/
  guest-archive or accepted binary changes in the camera experiment.

## Next action

Ask for the user's physical v38 result in the Poké Center: right stick orbit,
vertical movement, R3 recenter, left-stick movement after orbit, dialogue/menu
ownership and continued sound/no darkness. No outdoor trip required. Do not
declare the camera accepted without that report.

No subagents, automatic game launches/restarts/focusing, controller injection,
firmware/system-module modification or overclocking. Keep 2x internal scale and
1280x720 presentation, strict culling correction and optimized conversions.
Do not alter saves/game files/protected Pokopia executables, other platforms,
O0/O2 baselines or fallback/evidence artifacts. Do not mask graphics defects by
skipping frames, changing guest timing, disabling depth/culling/effects or
filtering pixels. Do not push anything from the assistant session.

## Why v36 worked / v37 and v38 additions

v36 canonicalizes only compatible full-size D24S8 depth views of guest range
`[0x18300000,0x18380000)`, avoids synthetic alias clears and invalidates shared
depth/stencil writes across target versions. Incompatible 128x128/offset views
remain separate. Resource quarantine alone did not fix darkness.

v37 connects the already-existing native DSP PCM output to nonblocking Switch
audout with bounded ownership-safe buffers and exact-rate 48kHz resampling.
v38 links the existing Moon EUR v1.0 semantic modern-camera adapter without
changing generated guest code. Right Joy-Con stick orbits, R3 recenters; attached
handheld and detached paired Joy-Cons are supported by the tested input path.
Collision uses retail edge rays, not a full sphere sweep. Unknown/scripted
camera ownership retains retail control. Missing indoor cutaway geometry at
unusual orbit angles remains a known game/mod limitation.

## Build / restore precautions

Restore exact accepted bytes from the private archives, not fresh rebuilds.
The build tool rejects overwriting the accepted v36/v37 output names.
For a new, separately named camera experiment, the recorded command is:

```sh
python3 tools/switch/build_switch_runtime.py \
  --archive librecomp_moon_switch_o2.a --output Pokemon_Moon_Camera_v38.nro \
  --performance --rust-profile release --deko-validation \
  --canonical-moon-depth --audio --modern-camera
```

Do not rerun merely to migrate: current binaries are already preserved. SDK,
Rust ABI staging and donor paths contain old-machine absolute locations; archive
restoration is not a turnkey relocatable build environment. v36 freeze includes
SDK, guest generated source/O2 archive, donor source and manifests; v37 freeze
includes audio-era source/link inputs. This branch contains v38 changes. The
Rust nightly is `nightly-2026-08-21`; donor commit is
`80ca0c240b41e432b2c815459fd1d1aa48727aa8`. Follow `SWITCH_PORT.md` and the
archived manifests to restage prerequisites if a rebuild is later necessary.

Game installation/save data are deliberately not in Git or the migration pack;
retain the user's existing SD installation and saves. Do not publish the private
archives or chat. This transcript also contains earlier unrelated project
discussion; unrelated working-tree changes are intentionally not in this commit.

## Gitea / offline transfer

The configured remote is the user's local-network Gitea. No push was performed
by the assistant. To publish this branch yourself from the old computer:

```sh
git push -u origin nebby-pokemon-moon-switch
```

Alternatively, the private migration directory contains a standalone Git bundle:

```sh
git clone /path/to/moon-switch-computer-migration/nebby-pokemon-moon-switch.bundle nebby
cd nebby
git switch nebby-pokemon-moon-switch
```

The archive/bundle checksums are in the migration directory. Verify them before
restoring. Copies on the same disk are not an off-device disaster-recovery
backup: copy the directory to the new computer/external backup before wiping.
