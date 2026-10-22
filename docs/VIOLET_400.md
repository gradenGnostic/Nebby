# Violet 4.0.0 on Nemo

The update is prepared separately at `/mnt/samsung/nemo-violet-400/`.
Launch with `python3 scripts/run-violet-update.py`. Normal Nebby launches still
use the preserved base runtime and original save. The update uses its own
copied user directory; progression there does not replace the original save.

## Verified input and architecture

The supplied Downloads RAR contains an NSP patch for `01008F6008C5E800`,
CNMT version `786432`, application `01008F6008C5E000`; the extracted control
metadata reads `4.0.0`. No games or keys were downloaded.

Nemo loads plaintext ExeFS modules into its existing Horizon runtime, executes
guarded AOT code with explicit Dynarmic fallback, and uses its existing Vulkan
GPU implementation. Extracted RomFS directories are packed virtually by the
existing read-only VFS. Nebby's existing importer handles base containers but
does not combine a patch NCA with a base; this experiment prepares the complete
updated plaintext title before using that same runtime.

The existing hactool bootstrap was reused. Two legacy BKTR assumptions needed
compatibility fixes: tables may leave trailing section space, and the subsection
tree's payload extent can end at the relocation table. Bounds checks remain.
The base was available as extracted files rather than an original NCA. Their
sorted, 16-byte-aligned offsets, with an inferred 13,139,968-byte IVFC prefix,
reconstructed the needed sparse base data section. This was accepted only after
the updated superblock and **all six IVFC levels verified GOOD**, covering the
complete patched file data. No guessed reconstruction was launched unchecked.

Updated ExeFS and 9.925 GB virtual RomFS were extracted separately. Fresh ABI6
rtld and bounded main AOT images were generated from these NSOs. The selected
conservative runtime links **rtld only**; main, SDK and subsdk0 use the existing
JIT. The base version's AOT images and address mods are not reused. Monolithic pipelines, GPU ASTC and audio remain enabled as before.

The extracted-title loader now implements `ReadControlData` for a complete
`control.nacp`. Real service requests log `NEMO_CONTROL version=4.0.0`.
The prepared launch manifest pins the host executable and every ExeFS hash;
full RomFS verification is available through `--check --verify-resources`.

## Switch 2 investigation

[Nintendo confirms enhanced image quality and frame rate on Switch 2](https://www.nintendo.com/en-gb/Support/Nintendo-Switch/Game-Updates/How-to-Update-Pokemon-Scarlet-and-Pokemon-Violet-2299678.html).
That announcement does not specify an executable selection mechanism.

An important binary comparison: all four NSOs supplied in 4.0.0 are **byte
identical to the locally available 3.0.1 update**, including main build ID
`709BFD66115298640155FCC4979DBA151C7CC79A`. The complete RomFS IVFC descriptors
and root hash also match 3.0.1. These are different from the existing base install.
The NPDM differences versus 3.0.1 are confined to ACID signature/modulus bytes;
the program flags and capabilities match. Control and content metadata differ.
This does not establish that the update is counterfeit or that enhancements
cannot be provided by console software outside these NSOs.

Targeted NSO dynamic symbols, import relocations, PLT references and AArch64
disassembly locate these ordinary Switch paths (module-relative addresses):

| Module/location | Observed function |
| --- | --- |
| main `0x92BED8`, `0x92BEE4` | `SetPerformanceConfiguration`, mode 0 / `0x20004`, mode 1 / `0x10001` |
| main `0xDFA84C`, `0x206BE9C` | `GetPerformanceMode` |
| main `0x16D2714` | `GetOperationMode` |
| sdk `0x36E060` | `nn::oe::GetOperationMode` wrapper |
| sdk `0x36E0C0` | `nn::oe::GetPerformanceMode` wrapper |

Read-only `NEMO_TRACE_PLATFORM=1` confirms normal AM/APM queries and performance
configuration requests. Existing AM operation-mode handling selects handheld or
docked; APM returns the ordinary performance mode. No Switch 2-specific hardware
query or enhanced-profile branch has been established by this trace. String
candidates include `dynamicResolution`, `baseFrameRate`, `shadowResolution` and
`backGroundResolutionRaito`; these are reconnaissance, not verified selectors.

The helper at main `0x206BE9C` returns whether the performance mode equals 1.
At `0xDFA850`, the same comparison produces a two-entry index before reads
from structure offsets `0x430` and `0x438`. Those fields have not been proven
as resolution settings. Neither comparison establishes a Switch 2 mode;
returning an invented mode value 2 would take the non-1 path.
The current GPU-characteristics implementation still advertises architecture
`0x120`, implementation `0xB`, chip name `gm20b`, and shader model `0x503`.
These were inspected, not overridden. Spoofing them without a verified consumer
would not establish enhanced-profile activation.

The NACP platform-specific 0x400-byte region is zero. Its changed display version,
error-code prefix and certificate data are not evidence of enhanced graphics.
Field definitions were checked against the
[libnx NACP header](https://github.com/switchbrew/libnx/blob/master/nx/include/switch/nacp.h).

**Native Switch 2 graphics are not activated.** No hardware spoof, FPS unlock,
address patch, or misleading `--violet-switch2-profile` flag was added.
The smallest useful next investigation is to identify the console-side
compatibility/driver or content-metadata mechanism, then compare its actual
graphics initialization with the ordinary AM/APM path. A capability override
needs evidence of its consumer before being implemented.

## Evidence and limitations

Private evidence stays in the preparation directory: `patch-verify-extract.log`,
`launch-manifest.json`, `older-code-comparison.json`, `older-compare.log`,
`platform-symbols.json`, `platform-xrefs.json`, `platform-trace.log`, and gameplay
logs/screenshots. No decrypted retail content, generated game code or keys are
committed. Launcher identity/isolation guards have seven authored-input tests.

Initial testing booted, continued the copied existing save into the real beach,
rendered at 1280×720 output / 1× scale and exited normally. First load took over
100 seconds. Output dimensions do not establish internal dynamic resolution.
No whole-game, battle, DLC or native Switch 2 compatibility claim is made.

The initial bounded-main profile reached gameplay twice but another repeated
run remained loading. A debug forced-miss control was rejected because it
bounced between JIT and a still-covered AOT PC before boot. It is not enabled.
The selected rtld-only profile instead removes main AOT from the link entirely.
It reached the copied save, demonstrated movement, opened the menu, advanced
the Auto Heal tutorial and returned to the field. Nine actual-beach samples
between visually verified field screenshots give **29.993 FPS median**, 1×,
1280×720 output, normal audio. No build, input or profiler ran in that window;
service diagnostic logging was on. This does not prove the root cause of the
initial profile's loading variation. Evidence: `rtld-only-benchmark.json`,
`rtld-only-load.png`, `rtld-only-benchmark-end.png`, `rtld-only-menu.png`,
`rtld-only-return.png`, `rtld-only-process.json` (normal exit 0).

| Configuration | Saved-beach FPS | Graphics |
| --- | --- | --- |
| Preserved base, previous matched test | 29.995 median | Standard Switch, 1× / 720p output |
| Supplied 4.0.0, selected rtld-only profile | 29.893 median | Standard Switch, 1× / 720p output |
| Native Switch 2 profile | Not measured | Not activated |

Loading/menu samples from earlier timed scripts are explicitly excluded from
this comparison. These results cover the beach checkpoint, not battles or DLC.
Original save fingerprints and the known-good base executable remain unchanged.

A second launch through `scripts/run-violet-update.py` also reached the same
save. Its production measurement, with diagnostics off and screenshots bracketing
actual gameplay, gives **29.8932 FPS median** (nine samples, 29.4938–29.9958).
See `production-benchmark.json`, `production-field.png`, and
`production-benchmark-end.png`. Both selected-profile runs closed normally.
The production screenshot still shows a distant cliff with a green texture/LOD
artifact; rendering is functional, not claimed perfect. The initial bounded-main
loading variation is recorded rather than claimed conclusively fixed.
