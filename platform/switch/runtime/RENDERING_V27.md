# v27: fresh offline shader pack, v26 configuration

Hardware result pending. This is not a claimed black-rendering fix.

Continue from v26, not v22: keep both conversion caches disabled for this
controlled comparison, full bounded diagnostic/probe output enabled, O2 guest
archive, release Rust and the same GPU backend, 2x scale and graphics settings.
Optimized cache implementations remain available, not deleted.

Rebuild every stage from captured translated GLSL on this PC with UAM 1.1.0.
No DKSH payload is copied from the old pack. Preserve all 61 old keys and add
four saved stages: fragment 2b6bcc1e5bf64452, fragment 4f1d509b53c58480,
vertex 7fc675aa057e69b7, fragment fc151e42661d4ff6. Total: 65 stages.

Rebuild findings: 60 old stages are byte-identical. Vertex b35a314cd535db34
differs by one byte at DKSH offset 834; recompiling it again reproduces the new
SHA-256. The reason for the previous byte difference has not been established.
Do not label it corruption or the visual root cause without hardware evidence.
Same compiler/source producing mostly identical shaders cannot rule out a
compiler or source-generation bug. Coverage beyond captured stages is unknown.

Pack: `build/switch/shader-rebuild-v27/recompiled/deko3d.pack`
443392 bytes, SHA-256:
`ba3ea219ef554fdc8de6684bdc80a458d414cf351f0f3bba2e1a354a6c0aab02`.
Per-stage source/compiler/binary hashes and compilation logs are retained in
that directory. Pack roundtrip and pinned donor parser validation pass.

Do not overwrite the local original cumulative pack. The installer defaults to
the versioned `platform/switch/shaders/deko3d_moon_v27.pack`. Install it at
the shared runtime path only after verifying upload, preserving the old
61-stage active pack as `deko3d.pack.pre-v27-61`. Earlier .bak/.59 backups remain.
v22-v26 executables remain disabled fallbacks. No app launch or injected input.

Manual test: ~30 seconds in the same dark indoor scene and ~30 outdoors,
then close Moon and reopen FTP. Expect v26-like conversion overhead until
graphics is resolved. No sustained-30-FPS claim. Re-enable performance caches
after this controlled shader comparison, not simultaneously.
