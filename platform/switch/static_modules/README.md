# Static C-ABI module adaptation

The existing Rust runtime resolves memory/CTR/filesystem/frontend C entry points
through `dlopen`/`dlsym`. Horizon's application composition can retain those
wrappers without loading shared objects: register the **actual statically linked
implementations** and freeze the registry before worker startup. On Switch this
file exports the four POSIX loader names; build it as a static `libdl.a` to
satisfy the existing Unix/newlib wrappers if that runtime composition is used.

This is not a general dynamic loader. Unknown modules/symbols fail explicitly;
it cannot load game archives or turn absent services into successful calls.
Registered filenames match the basename of a requested path. Eight modules are
supported, no runtime allocation is used, and frozen lookups are read-only.
`dlclose` intentionally retains statically linked storage. Error text uses
thread-local storage. A final runtime composition still has to register every
required real service and frontend symbol. **This is not wired into Moon yet.**

The host test checks valid lookup, bad handles, missing symbols/modules,
duplicate/invalid registration, freeze and static-lifetime behavior. Cross
compilation also verifies compatibility with the devkitA64 headers/TLS ABI; an
on-device multithreaded check remains necessary with the full Rust runtime.
