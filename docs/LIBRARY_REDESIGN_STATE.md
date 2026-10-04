# Library redesign checkpoint

Visual reference: user attachment image-1.png (2026-10-04). Native egui stack retained. Use original abstract cosmic graphics; do not import unlicensed Pokémon art into public assets.

Existing dirty core/desktop/UI edits and unpublished Android/single-screen work preserved. Private transfer ZIP remains separate; never include its ROM or generated game executable in public repository packaging.

Added core/library.rs: explicit NativeRecomp/Zakuro metadata, eight-title catalog, persistent import representation, native region/revision checks, build-state enum. New unit tests cover native-only Moon policy and serialization.

Desktop import.rs now bounds-checks decrypted NCCH/NCSD metadata, ExeFS/RomFS spans, title ID and executable SHA256. Real local Moon inspected successfully: EUR v1.0 code hash fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1. Source container hash is different; compatibility is executable hash, not whole-ROM hash. Compressed native Moon and CIA imports are not supported yet. Experimental region/revision currently explicitly unknown (no filename guesses). Import records stored atomically in configs/library.json.

UI work in progress: eight-title separated sidebar, dim not-imported entries, Import Game actions, experimental detail view with explicit Zakuro launch (no native fallback). Development Zakuro lookup not yet replaced by managed packaging. Moon default workflow retained. Current cargo check process is session 54805, log /tmp/nebby-library-ui-check.log; poll rather than restart. Native UI visual polish/build integration/public audit remain incomplete.

Managed worker implemented in desktop/recomp.rs. UI Build invokes own executable --build-worker (not legacy scripts), validates owned input, invokes real 3dsrecomp analyze, reuses verified existing Moon archive, generates via real port + native overrides if archive absent, then cargo builds independent native runtime. Real worker log /tmp/nebby-managed-worker.log reached STAGE Ready; existing runtime compiled incrementally in 0.17s. Fresh archive generation path has not yet been executed/tested; does not establish clean-machine packaging completeness. Imported compressed Moon remains unsupported.

UI now has original procedural cosmic hero, separated title library, Play & Build and Graphics panels, collapsed Mods and controls, log viewer. Source logo permission question asked asynchronously; no answer yet. assets/ATTRIBUTION.md flags legacy character art provenance as unresolved. Keep it local; public asset audit must resolve this rather than pretending MIT grants character-art rights.

Next: managed relative resource/tool discovery, clean-source runtime packaging/generation verification, import robustness tests and metadata, UI screenshots/visual fixes, license/docs audit, final single-instance native Moon smoke.

Keep original known-working Moon entrypoint and native libraries untouched. Only one running Moon process. No automatic Zakuro fallback. Public distribution excludes all ROM/keys/retail-derived output.
