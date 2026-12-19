# Nebby's embedded runtime support files

- `vk_mem_alloc.h`: Vulkan Memory Allocator header required by the vendored
  Switch runtime source. See `VMA-LICENSE.txt`.
- `nebby-window.patch`: small runtime patch so the game window uses Nebby's
  selected game title and per-game icon instead of the upstream runtime brand.
  `crates/nebby-ui/build.rs` applies it to the `vendor/pokev-recomp` submodule
  once, before compiling the runtime.

The patch only changes the SDL window title and icon lookup. It does not alter
emulation, rendering, save handling or game code.
- `nebby-network.patch`: the local BSD/LDN/NIFM/network integration patch
  captured from the working submodule. Both patches are applied idempotently
  by the UI and Tauri build scripts.

The submodule working tree also contains these two patches applied; the
tracked gitlink remains at the upstream commit.
