# Input reproduction, 2026-10-06

- User settings launch: render_scale2, modern-camera enabled, dual screen.
- Reproduced via current nebby-cli with default user data, no remote-input flag.
- Native process532702 reached draw2000 then stopped advancing.
- All X11 requests now time out: xdpyinfo, xdotool, xwininfo, including after
  terminating only the task-owned Moon process. No Moon instance remains.
- Xorg PID981 still exists; no logged i915 reset. No sudo/ptrace permission
  for stack inspection. Desktop restart could discard unrelated user work;
  do not restart blindly.
- Evidence: /tmp/moon-nebby-user-config-repro.log,
  data/logs/launch.log, /tmp/moon-xserver-check.log,
  /tmp/moon-input-stall-bt.log.
- Cannot yet claim an input fix. Resume actual reproduction when X11 responds;
  run at render_scale1 for comparison, using one instance only.
- Do not overwrite original user settings to claim a fix.

Recovered and fixed:
- X11 was blocked by task-owned ImageMagick import PID532807 holding a
  server grab after an invalid old window ID. Terminating that client restored
  X11 immediately; no desktop restart or user applications killed.
- Actual screenshot issue reproduced at user's render_scale2: bottom screen
  was overlaid on top because backend tested scaled height against320.
- Frontend now provides explicit normalized dual-screen regions before
  scaling; current native library rebuilt successfully.
- Nebby launch now enables existing bounded remote tap buffering by default.
- Normal default-profile Nebby launch (no special remote environment) loaded
  save, WASD moved, relative mouse rotated, C opened menu and Z closed.
- Evidence /tmp/moon-nebby-fixed-dual.png,
  /tmp/moon-nebby-fixed-walk-camera.png, /tmp/moon-nebby-fixed-menu.png.
- Test instance closed normally, save untouched.

Storage and next-title availability:
- cargo clean --profile dev removed only Nebby target/debug: 5190 generated
  files,1.1GiB. Release launcher/game binaries checked intact. Rebuildable
  from local source; no saves, retail data or unpublished source deleted.
- Available root storage now1.3GiB.
- Local search Downloads/Pictures/media depth6 found only Moon's decrypted
  CXI. No mounted USB dump; Alpha Sapphire input not available locally.
- Existing Nebby Alpha Sapphire entry TitleID000400000011C500 is experimental
  Zakuro, not a native title. Native migration cannot be validated without
  the user's actual dump. Retail ROM archive was not downloaded.
