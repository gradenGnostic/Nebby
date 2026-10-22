# Supplied Violet FPS mod

Run:

```
python3 scripts/run-violet-fps-mod.py
```

Disable for this isolated installation:

```
python3 scripts/run-violet-fps-mod.py --mode off
```

Nebby now exposes **Violet version & performance** in Pokémon Violet's settings:
Use4.0.0, dynamic60FPS, and enhanced graphics125% render scale. Enabling60FPS
also selects4.0.0; disabling60FPS retains that version and the same copied save.
Disabling4.0.0 returns to the preserved base installation. The125% checkbox
uses the same per-title setting as Graphics & display, so they stay synchronized.
Controller bindings and all advanced graphics settings reach the prepared
runtime. Base-only mouse-look addresses are disabled in update mode. Normal
launches have no automatic ten-minute timeout.

Local preparation paths are in data/configs/violet-update.json and
violet-fps.json. No ZIP/game data is bundled with Nebby. Prepared profile launches
reuse all existing identity/save-isolation guards. Rust tests cover mode routing,
old settings, incompatible backends, controller forwarding and125% arguments;
actual UI tests verified persistence, launch, and disablingFPS while retaining4.0.0.
The runtime launched from the UI with dynamicFPS plus125% scaling and presented
at about60FPS on the title screen. No new gameplay-performance claim is implied.

The launcher installs only Fl4sh9174's **Dynamic FPS Violet v4.0.0 ASM Final
Release** main.pchtxt from the supplied Downloads ZIP. It uses Nemo's existing
IPSwitch compiler and PatchManager; no new runtime or recompilation is needed.
The original patch bytes are preserved. The Exlaunch NSO/NPDM, shadows, graphics
and ultrawide mods are not installed. Exactly one FPS mod is selected.

The actual main Build ID matches
`709BFD66115298640155FCC4979DBA151C7CC79A`; the patch comment incorrectly lists
the Scarlet title ID, so the launcher verifies the actual executable and prepared
Violet manifest instead. The existing compiler correctly applies offset_shift
0x100 to its decompressed NSO-header image. Only rtld is AOT; the patched main
is JIT, so stale generated main code cannot bypass these patches.

Everything lives separately at `/mnt/samsung/nemo-violet-fps-lab/20261022/`:
pinned existing runtime, copied user/save, read-only hard-linked input tree and
`runtime/user/load/01008F6008C5E000/Nebby-Supplied-FPS/exefs/main.pchtxt`.
The normal update/base launcher, game files, binaries and original saves remain
unchanged. `--check` prepares/validates without launching. Other mods, escaping
mod paths, different Build IDs and alternate compiled runtimes are rejected.

Loader logs confirm the patch was applied. Eight gameplay QueueBuffer samples
show **swap_interval=1**, versus the prior unmodified interval2. Title rendering
reaches about60FPS. A visually verified beach benchmark gives **54.88655FPS
median**, range54.4841–55.2863 over18samples. Movement was demonstrated.
This is a working60Hz cap with dynamic timing, not a sustained60FPS guarantee.
The patch measures tick deltas, converts them using its19200000Hz constant and
adjusts simulation/animation timing. Full battle/menu/evolution timing is not
validated merely by this test. No native Switch2 claim is made.

The supplied static patch reached loading but triggered an emulated userspace
PANIC; it is not offered by the launcher. A one-instruction experiment kept the
dynamic mod's frame-budget store fixed at16666667ns instead of its measured
budget; it did not improve beach FPS and was reverted. The final launcher
installs the original dynamic patch byte-for-byte.

Stability limitation: a subsequent stock-dynamic launch reached the beach then
froze. All three guest CPU cores were blocked in RasterizerVulkan::OnCPUWrite;
the GPU thread waited in BufferCache readback -> Scheduler::Finish -> NVIDIA
driver, and the Vulkan recording worker was idle. This is not a successfully
completed frame or a valid0FPS performance sample. Normal window close could
not finish shutdown, so debugger_exit cleaned that disposable process. This
freeze is recorded, not claimed fixed or conclusively attributed to the mod.
Two stock-dynamic runs completed normally; the final retry demonstrated menu/
tutorial navigation, return to gameplay and movement. This does not erase the
intervening freeze.

Evidence in the private lab: dynamic-benchmark.json, dynamic-field.png,
dynamic-movement.png, queue-dynamic.log, dynamic-x11.log, patch-disassembly.json,
static-x11.log, freeze-stacks.log and fps-mod.json (patch hash/source member).
Seven authored-input FPS-launcher safety tests and seven existing update-launcher
guards pass. No full runtime rebuild was necessary.
