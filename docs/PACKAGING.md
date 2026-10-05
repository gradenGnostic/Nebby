# Desktop packaging contract

Launcher resources resolve relative to the installed executable or NEBBY_APP_ROOT. Managed tools are tools/3dsrecomp/3dsrecomp and runtimes/zakuro/zakuro. Development overrides remain optional. Library/config/save/build data are separate from bundled tools.

scripts/stage-desktop.sh creates a NEW staging directory and refuses overwrites. It stages the actual local launcher and both tools, title metadata and license notices. scripts/LaunchNebby.sh sets relative resource/data/workspace paths. It deliberately copies no retail dump, saves, console identity, generated C, game archive or game executable.

The staged SDK and managed Build worker have been exercised with an imported compatible Moon dump: generated archive reuse, source builds of services/filesystem/renderer, Cargo build, native launch, existing-save load, walking, menu and normal quit. This is not yet a cleared public binary release: exact corresponding-source coverage and outstanding license notices remain gates. The current working development runtime must not be replaced to conceal missing packaged SDK pieces.

scripts/export-native-sdk.py mechanically exports native Rust/bootstrap sources, native overrides, generic C++ services/frontend source groups, donor notices and generic shared bridges, excluding game/archive/build outputs. scripts/stage-libraries.py collects dynamic ELF dependencies and uses a supplied patchelf executable to set relative `$ORIGIN` RUNPATHs in staged copies only. Original workspace libraries are never patched. The actual worker builds all three shared SDK components before Cargo; production CMake/NRI requires CMake 3.30 or newer. The verified recomp archive originated from the prior real port/recovery, not a falsely claimed fresh UI regeneration. Dependency license/source obligations must be audited, not assumed from ldd success.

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
57 libraries match installed-package build IDs. The remaining three now match
ELF build IDs extracted from the preserved donor .deb files: fmtlib
`9.1.0+ds1-2`, spdlog `1:1.12.0+ds-2build1`, tinyxml2 `10.0.0+dfsg-2`.
Archive SHA256 values are recorded: all 60 staged libraries have verified
binary/source package provenance, but corresponding sources are not supplied.
Referenced
`/usr/share/common-licenses` texts are copied alongside distro copyright files,
not left as paths unavailable on a recipient's system. A synthetic regression
test covers that behavior. These records explicitly mark corresponding source
as not supplied: installed source metadata is not a source offer or clearance.

## Patched renderer dependency sources

After native SDK export, run `scripts/export-sdk-dependencies.py <donor-workspace> <stage>`.
It preserves the actual NRI, Prism, ImGui, Monocypher, thread-pool, VMA and
Vulkan-Headers source trees, donor license files, local patches and per-tree
provenance hashes, excluding Git metadata and compiled binaries. Existing
component exports are refused; `--resume` accepts only byte-identical partial
exports. The SDK CMake recipe prefers these bundle-relative source trees.

Candidate v2 now contains all seven donor dependency trees. A fresh Ninja
configuration resolves them from the candidate, including patched NRI, without
the original fetched source directories. Configure succeeded using CMake
3.31.10 and the locally extracted development-package prefix (shaderc etc.);
this is configuration proof, not a new full compile or a claim that development
headers are bundled. Package audit passes with 2807 source files. The only
`profiles` source exception is the exact hashed Khronos roadmap API profile;
modified content is rejected by the synthetic audit test. System-library
corresponding-source coverage and upstream 3dsrecomp notices remain open.

SDK exports also record logical component Git revisions and tracked-dirty flags
in `workspace/SOURCE_PROVENANCE.json`, without developer paths/private file lists.
`export-native-sdk.py <workspace> <stage> --provenance-only` refreshes that record
without replacing any source or library. This identifies source origins, not a
claim that dirty exported trees are pristine upstream or that binaries match a
Git commit alone. Candidate v3 now audits 2808 SDK files including this record.

Clean packaged-vendor renderer compilation subsequently completed all 383
actions (incremental retry after disk-temporary exhaustion used RAM temporaries).
The resulting generic library was relinked with bundle-relative RUNPATH and
successfully loaded with `RTLD_NOW` against candidate v3 libraries. No missing
or developer-home dynamic dependencies were observed. The newly compiled RAM
artifact was not substituted for known-good staged/user renderer binaries;
this proves exported source build/link/load, not a new gameplay validation.
Library staging now refuses shared hardlinks before calling any patcher;
use independent copied stages for RUNPATH patching, not audit hardlink candidates.

## Exact distro source collection

`collect-distro-sources.py <desktop-inventory.json> <new-source-directory>
--package alsa-lib --package pulseaudio` retrieves exact source versions whose
staged ELF build IDs match package provenance. Descriptor identity, archive
SHA256 and sizes are checked; existing archives must match and cached descriptors
are compared against the official Ubuntu HTTPS archive before reuse. Source
versions/URLs/hashes are recorded without developer paths.

Candidate v3 now includes complete upstream+distribution source archive sets for
alsa-lib `1.2.11-1ubuntu0.3` (3 archives) and pulseaudio
`1:16.1+dfsg1-2ubuntu10.1` (2 archives), under
`licenses/corresponding-sources/`. Downloaded archives total about 2.6 MiB.
Uploader PGP public keys are not in the installed Ubuntu archive keyring:
`signature_verified` honestly remains false; HTTPS identity/hash verification
is not described as successful uploader signature verification. Use
`--require-signature` with an appropriate trusted uploader keyring when needed.
This source collection is not legal clearance, a source offer, or a claim that
all remaining dependency sources are supplied. Package manifests now hash the
license/source-notice tree in addition to SDK sources and managed ELF artifacts.

2026-10-05 expansion: 10 exact distro source sets / 23 archives now collected
for ALSA, PulseAudio, libasyncns, libdecor, libgcrypt, libgpg-error, SDL2,
libsndfile, mpg123 and systemd (about 29 MiB). A synthetic regression test proves
hash checking, identical cache reuse, tampered-descriptor/archive rejection,
no unchecked overwrite and honest missing-PGP-key reporting. No uploader
signature is claimed verified (0/10); hashes come from official HTTPS descriptors.

Independent RAM candidate `/dev/shm/nebby-public-candidate-20261005-v4` includes
those source sets and the newly clean-built renderer, without changing the
disk-backed working stages. Privacy/source/path audit passes; new renderer
loads with RTLD_NOW against v4's relative bundled libraries. RAM staging avoids
filling the disk, which has about 31 MiB left; this candidate is ephemeral across
reboot and is not a public release. Other source/license coverage remains open.

Exact distro source coverage is now complete for the staged library inventory:
60/60 ELF library origins map to 52/52 source package/version sets, with 117
hash/size-checked archives. `audit-distro-sources.py <stage>` verifies descriptor
and archive content plus the origin mapping; modified fixtures are rejected by
its regression test. Superseded AppArmor was recovered from Ubuntu Launchpad's
exact source publication, not replaced with a newer version. Collector
`--all-verified` conservatively gathers every package regardless of license;
this avoids pretending notice keyword matches determine legal obligations.

Independent RAM v4 includes the full source sets; privacy/source/path and
archive-coverage audits pass. Uploader PGP signatures remain unverified (0),
explicitly recorded. This closes the exact distro archive-availability check,
not license clearance for every composite component. The missing upstream
3dsrecomp notices remain unresolved; do not publish this candidate as cleared.

## GitHub history gate — unresolved

The final Git history audit found both unlicensed legacy Cosmog images still
reachable in commits, despite their absence from the current index. Pushing
the existing branch would publish them. `audit-public.py` now checks current
source AND reachable filename history by default; object-list deduplication
alone can hide a forbidden filename when two files share a blob. A synthetic
regression test exercises this case. Current-tree-only auditing is explicitly
named `--current-tree-only`, not equivalent to GitHub readiness.

Do not rewrite/reset the authoritative local history or delete preserved work.
Before publication the owner must choose a clean public source snapshot while
keeping this local history intact, or establish redistribution permission for
the historical assets. No history rewrite, new publication branch, push or
upstream maintainer message has been authorized/performed. Missing upstream
3dsrecomp license/copyright notices remain a separate external release gate.
