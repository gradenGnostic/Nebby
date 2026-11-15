# libnx CTR services

Run from the repository root:

```sh
python3 tools/switch/build_services.py
```

The default SDK is `/tmp/opencode/nebby-devkitpro`; override with
`NEBBY_SWITCH_SDK` using a space-free SDK path. Builds always use one compiler
worker. The script uses pinned, hash-verified nlohmann JSON single headers
(including their license notices), reusing the PICA dependency cache when
available or downloading the same upstream revision.

Outputs in `build/switch/services/`:

* `libctr_native_gsp.a`: existing GSP, DSP/HLE audio, HID, configuration, APT,
  NDM, Y2R and offline service implementations and IPC router.
* `libctr_native_memory.a`: existing Moon memory ABI with real owned guest RAM.
* `libctr_native_filesystem.a`: existing filesystem ABI and rooted backend.
* `nebby_services_link_smoke.elf` / `.nro`: final libnx whole-archive link probe.
  Every archive object is retained with section collection disabled. This
  executable only initializes/exits the console; it is not a runtime service
  test or game kernel.
* Per-archive defined/undefined inventories, `external-symbols.txt` after
  resolving archive-internal references, and final executable inventories.
  `final-undefined-symbols.txt` must be empty.
* `source-manifest.txt` and `transformations.json`: compilation input hashes
  and audited generated-source transformations.

The complete command/build log is `build/switch/logs/services-build.log`.

## Isolated adaptations

Desktop donors remain unmodified, including their original notices. Three
generated files are produced only after exact SHA-256 checks:

1. The address-space copy retains `RangeEnd` and every
   `MappedGuestAddressSpace` implementation. It excludes OS mapping headers and
   the unused `DirectMappedGuestAddressSpace` implementation.
2. The GSP ABI copy uses `<switch.h>` and libnx `randomGet` for SSL local entropy
   under `__SWITCH__`.
3. The IPC router copy excludes direct-mapping alternatives to the owned-memory
   operations. Its donor native-stack `CreateThread` explicitly returns
   `UnhandledResult`; Moon's Rust scheduler must own guest thread execution.

`guest_svc_names.h` renames the donor's guest `svcSendSyncRequest`,
`svcCloseHandle`, and `getThreadCommandBuffer` aliases with a `nebby_ctr_`
prefix. Horizon SVC symbols remain libnx's real implementations. Integrators
using those donor aliases must use the prefixed names or the donor's existing
`oot3d_host_*` entry points.

The host-services donor references `ExitCurrentSourceThread`, so the original
execution-stack source is included. Its Windows-only stack initialization
continues to fail explicitly, invocation remains uninvoked, and thread exit
aborts on unsupported hosts. No native callback execution is substituted.
