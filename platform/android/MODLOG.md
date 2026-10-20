# Android Moon mods

2026-10-19: Port the existing PC Modern Camera and Single Screen into the
working A25 build. Reuse the shared camera adapter, screen policy, native
battle UI hooks and renderer composition; add only Android input/configuration
bridges. Do not modify the desktop launcher's work.

Baseline: Android already links modern_camera_probe/core but never feeds their
host entry points. Its archive still contains ui_projection_probe rather than
the current ui_projection and battle_ui hooks. Single-screen renderer policy is
shared; touch input needs to use that policy rather than fixed dual-screen
coordinates. C/C++ mod enable flags cache per process, so each game session must
start in a fresh app-owned game process for settings changes to apply reliably.

Phone save/profile/preferences snapshot before work:
`data/android-backups/a25-20261019/mods/before-mods.tar`.
SHA-256 baseline: `mods/save-before.sha256` in that directory. Game archive
backup: `mods/librecomp-before.a`. No game data is committed or published.

Knowledge-base lookup: `um kb search 'Pokémon Moon'` returned no matches.
