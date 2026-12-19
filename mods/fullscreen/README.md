# Borderless Fullscreen

This mod sets `POKEMOON_START_FULLSCREEN=1` for the Moon native renderer.

The host now creates a borderless window at the monitor origin and monitor size
instead of relying on the compositor's SDL fullscreen transition. It also
ignores later presentation-settings windowed sizes while that fullscreen
surface is active, so a 1920x1080 window can no longer remain anchored at the
top-right of a larger desktop.

Disable this mod in Nebby to return to the configured windowed size. F11 is
also handled by the frontend, but the startup path is deterministic.

The installed fixed frontend is:
`workspace/static-recomp-work/native-renderer/build-probe/libmoon_triaevum_frontend_native.so`

The previous accepted frontend is backed up beside it as
`libmoon_triaevum_frontend_native.so.before-fullscreen-fix` (hash `1f6567…`).
The accepted runtime executable was not replaced.
