# Desktop packaging contract

Launcher resources resolve relative to the installed executable or NEBBY_APP_ROOT. Managed tools are tools/3dsrecomp/3dsrecomp and runtimes/zakuro/zakuro. Development overrides remain optional. Library/config/save/build data are separate from bundled tools.

scripts/stage-desktop.sh creates a NEW staging directory and refuses overwrites. It stages the actual local launcher and both tools, title metadata and license notices. scripts/LaunchNebby.sh sets relative resource/data/workspace paths. It deliberately copies no retail dump, saves, console identity, generated C, game archive or game executable.

This is not yet a complete public release recipe: native SDK/runtime sources and frontend dependency libraries must be exported with complete corresponding donor sources and notices, then verified by importing and compiling a user's own Moon dump into the staged workspace. The current working development runtime must not be replaced to conceal missing packaged SDK pieces.

scripts/export-native-sdk.py mechanically exports native Rust/bootstrap sources, native overrides, generic C++ services/frontend source groups, donor notices and generic shared bridges, excluding game/archive/build outputs. scripts/stage-libraries.py collects dynamic ELF dependencies and uses a supplied patchelf executable to set relative `$ORIGIN` RUNPATHs in staged copies only. Original workspace libraries are never patched. Exported Rust bootstrap metadata resolves successfully; a full clean build and complete C++ source-build recipe are still required. Dependency license/source obligations must be audited, not assumed from ldd success.

Do not publish local managed binaries until component provenance/license notices are resolved (especially missing upstream 3dsrecomp license text). Source-only audit success is not a binary release license/dependency audit. Experimental retail runtime testing remains dependent on a user-supplied experimental title; fabricated import fixtures cannot prove gameplay compatibility.
# Compiled Rust dependency notice scope

`scripts/collect-rust-notices.py --dep-info-dir <cargo-target>/release/deps`
collects registry crate notices from actual compiled Cargo dependency files,
without resolving or modifying a donor's stale lockfile. Metadata collection
uses `--locked --offline`. This is a conservative build-directory inventory:
stale and build-only crates may be included, so it is not exact executable
linkage evidence and does not replace corresponding-source obligations.

2026-10-05 candidate v2 audit: 271 packages, no unresolved manifests/sources,
two missing code notices (`recomp3ds` and `recomp-abi`, both from 3dsrecomp).
Their manifests declare MIT but upstream license text/owner attribution is
still missing; do not invent it or consider the binary release cleared.
Candidate privacy/source/path audit remains zero errors. GPL/LGPL source
availability coverage remains a separate release gate.

Desktop dependency provenance now records staged ELF SHA256/build IDs and
installed binary/source package versions. Candidate v2 has 60 notice matches;
57 libraries match installed-package build IDs. The extracted donor versions
of fmt, spdlog and tinyxml2 still need exact package provenance. Referenced
`/usr/share/common-licenses` texts are copied alongside distro copyright files,
not left as paths unavailable on a recipient's system. A synthetic regression
test covers that behavior. These records explicitly mark corresponding source
as not supplied: installed source metadata is not a source offer or clearance.
