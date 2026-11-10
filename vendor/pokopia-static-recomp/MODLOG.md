# Native runtime investigation

2026-11-02: Investigated the user's existing Pokopia static recompilation on the
RTX 2060 SUPER. Preserved guest sources, original objects, executable and saves.
Implemented and tested three Ampere encoding variants and corrected per-stage
inline-constant binding. All 78 newly supported captured stages validate as SPIR-V.
Actual runs still stop during startup. The busy worker, polling sites, evidence
paths, commands and limitations are recorded in [HANDOFF.md](HANDOFF.md), section
"RTX 2060 SUPER investigation". No publication or commits were performed.
