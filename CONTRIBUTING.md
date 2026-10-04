# Contributing

Use Rust edition 2024. Run `cargo test -p nebby-core -p nebby-desktop` and `cargo check -p nebby-ui`. Keep the egui desktop UI responsive; build jobs belong in child processes, with bounded logs.

Native support is a capability, not a label for emulator compatibility. Moon normal Play must use the independent native runtime, never an automatic Zakuro fallback. Mark other listed titles Experimental / Zakuro only until native execution is verified.

Do not contribute ROMs, keys, firmware, saves, console identity, generated retail-derived C or game archives. Do not add unlicensed Pokémon artwork. Preserve donor notices and document exact source provenance; review THIRD_PARTY_NOTICES.md.

Tests may use fabricated container headers but must not claim retail gameplay success. Record actual launch evidence separately. Never launch multiple Moon instances on low-memory test hosts. Android, Single Screen and gameplay changes are outside this library redesign.
