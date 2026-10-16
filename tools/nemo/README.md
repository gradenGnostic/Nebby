# Nemo recompiler (Linux x86_64)

`nemo-recomp` is the generic source-generation tool, not a compiled Switch game
or the title runtime. Nebby's Build / Update Switch Recomp uses it with your
own imported executable files. No game, firmware, keys or generated game code
is included here.

Source, notices and build instructions: `../../runtimes/nemo/source/` (initialize
Nebby's Git submodules first). Original Nemo code is GPL-3.0-or-later; retain
`LICENSE` and the source checkout's component notices. Host requirements:
Linux x86_64 with compatible glibc/libstdc++/libgcc; rebuild `nemo-recomp` from
source if the bundled tool is incompatible with your distribution.

Bundled tool SHA256:
`5c92b33e51a6d0a028b8c64d11b94a0b8f909599d6bf9db0c7cda565b1ead052`.
