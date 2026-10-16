# Native generated system data

`shared_font.rs`, `font_glyphs.rs`, `system_archives.rs`, and
`romfs_build.rs` adapt standalone, title-neutral generators from local
fearkov/zakuro commit aae66a78dff56e02a1d0b2fd4f01e367180fd110.
MIT copyright/permission notice is preserved in `FONT_LICENSE`.
No Zakuro runtime crate, address-space implementation, or application is linked.
No Nintendo system archive or retail font was imported.

Font: generated printable ASCII atlas; not a full console font replacement.
Country manifest: generated minimal regional country/division tables;
not the complete worldwide console database.

`ptm.rs` is an independent desktop no-pedometer implementation. Wire-format
references (no code copied):
- https://github.com/devkitPro/libctru/blob/master/libctru/source/services/ptmu.c
- https://github.com/azahar-emu/azahar/blob/master/src/core/hle/service/ptm/ptm.cpp

Alpha Sapphire smoke: native-run-18.log, language/title/Birch screenshots;
56 native runtime unit tests passed including font and PTM descriptor tests.
