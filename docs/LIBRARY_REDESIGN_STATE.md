# Library redesign checkpoint

Visual reference: user attachment image-1.png (2026-10-04). Native egui stack retained. Use original abstract cosmic graphics; do not import unlicensed Pokémon art into public assets.

Existing dirty core/desktop/UI edits and unpublished Android/single-screen work preserved. Private transfer ZIP remains separate; never include its ROM or generated game executable in public repository packaging.

Added core/library.rs: explicit NativeRecomp/Zakuro metadata, eight-title catalog, persistent import representation, native region/revision checks, build-state enum. New unit tests cover native-only Moon policy and serialization. Not yet wired into UI/import/backend workflows; no integration completion claimed.

Next: wire library storage and checked NCCH/NCSD identification; inspect actual 3dsrecomp CLI and native build scripts; implement managed backend lifecycle/jobs; redesign egui library/details; audit dependencies/licenses/public tracked assets; single-instance native Moon smoke.

Keep original known-working Moon entrypoint and native libraries untouched. Only one running Moon process. No automatic Zakuro fallback. Public distribution excludes all ROM/keys/retail-derived output.
