#!/usr/bin/env python3
"""Validate the opt-in Moon outline trace from a collected runtime log.

The skip is capture-derived and intentionally narrow. This tool fails if a trace
line reports a guard mismatch, an unknown candidate, or a skip while disabled.
It also lists the exact state that was recognized, so a hardware run can prove
which passes were removed instead of assuming every dark draw is an outline.
"""
import argparse
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

PATTERN = re.compile(
    r"MOON_OUTLINE_TRACE pass=(?P<pass>\S+) count=(?P<count>\d+) match=(?P<match>[01]) "
    r"action=(?P<action>\S+) vs=(?P<vs>[0-9a-f]+) fs=(?P<fs>[0-9a-f]+) "
    r"target=(?P<target>[0-9a-f]+) depth=(?P<depth>[0-9a-f]+) "
    r"size=(?P<w>\d+)x(?P<h>\d+) fmt=(?P<cfmt>\d+)/(?P<dfmt>\d+) "
    r"topology=(?P<topology>\d+) indexed=(?P<indexed>\d+) vertices=(?P<vertices>\d+) "
    r"color_mask=(?P<mask>\d+) depth_test=(?P<depth_test>\d+) "
    r"depth_write=(?P<depth_write>\d+) stencil=(?P<stencil>\d+) "
    r"stencil_ref=(?P<ref>\d+) stencil_masks=(?P<smask>\d+)/(?P<wmask>\d+) "
    r"blend=(?P<blend>\d+) ops=(?P<rgbop>\d+)/(?P<aop>\d+) "
    r"factors=(?P<srcrgb>\d+)/(?P<dstrgb>\d+)/(?P<srca>\d+)/(?P<dsta>\d+) "
    r"textures=(?P<textures>\d+) stencil_textures=(?P<stencil_tex>[01]) "
    r"shader_edge=(?P<edge>[01])"
)

PASSES = {
    "edge-alpha-mask": {"fs": "cb5198a0bf887a70",
                        "factors": (0, 1, 1, 0), "role": "writes edge alpha mask"},
    "edge-composite": {"fs": "be7cf77078bb260c",
                       "factors": (0, 14, 8, 0), "role": "composites edge color/alpha"},
}


def analyze(text):
    config = None
    traces = defaultdict(list)
    for line in text.splitlines():
        if "MOON_OUTLINE_CONFIG" in line:
            m = re.search(r"MOON_DISABLE_OUTLINES=([01])", line)
            if m:
                config = int(m.group(1))
        if "MOON_OUTLINE_TRACE" not in line:
            continue
        m = PATTERN.search(line)
        if not m:
            return {"ok": False, "error": f"unparseable trace: {line[:240]}"}
        traces[m["pass"]].append(m.groupdict())

    if not traces:
        return {"ok": False, "error": "no MOON_OUTLINE_TRACE lines found",
                "config": config}

    problems = []
    state = {}
    for name, rows in traces.items():
        spec = PASSES.get(name)
        if spec is None:
            problems.append(f"unknown traced pass {name}")
            continue
        matches = [r for r in rows if r["match"] == "1"]
        if not matches:
            problems.append(f"{name}: candidate never matched; inspect guard fields")
            continue
        r = matches[0]
        if r["fs"] != spec["fs"]:
            problems.append(f"{name}: unexpected fragment key {r['fs']}")
        if tuple(int(r[k]) for k in ("srcrgb", "dstrgb", "srca", "dsta")) != spec["factors"]:
            problems.append(f"{name}: unexpected blend factors")
        for field, expected in {"vs": "60db53680ed914ad", "target": "18000000",
                                "depth": "18300000", "w": "256", "h": "512",
                                "cfmt": "0", "dfmt": "3",
                                "indexed": "1", "vertices": "6", "mask": "15",
                                "depth_test": "0", "depth_write": "0",
                                "stencil": "0", "blend": "1", "rgbop": "0",
                                "aop": "0", "textures": "3",
                                "stencil_tex": "1", "edge": "1"}.items():
            if r[field] != expected:
                problems.append(f"{name}: {field}={r[field]}, expected {expected}")
        # Topology is logged for evidence but is not an identity guard: the
        # captured passes report 3 while the backend maps them to triangles.
        if config == 1:
            skipped = [x for x in matches if x["action"] == "skip"]
            if not skipped:
                problems.append(f"{name}: matched but not skipped with toggle enabled")
        elif config == 0:
            if any(x["action"] != "keep" for x in rows):
                problems.append(f"{name}: skip recorded while toggle disabled")
        state[name] = {
            "role": spec["role"],
            "observed_count": len(rows),
            "matched_samples": len(matches),
            "action": sorted({x["action"] for x in matches}),
            "vertex": r["vs"], "fragment": r["fs"],
            "target": r["target"], "depth": r["depth"],
            "size": f"{r['w']}x{r['h']}", "color_format": int(r["cfmt"]),
            "depth_format": int(r["dfmt"]), "topology": int(r["topology"]),
            "vertices": int(r["vertices"]),
            "depth_test": int(r["depth_test"]), "depth_write": int(r["depth_write"]),
            "stencil_test": int(r["stencil"]),
            "stencil_masks_compare_write": [int(r["smask"]), int(r["wmask"])],
            "blend_factors_src_dst_srca_dsta": [int(r[k]) for k in
                                                 ("srcrgb", "dstrgb", "srca", "dsta")],
            "textures": int(r["textures"]), "all_textures_match_depth": bool(int(r["stencil_tex"])),
            "shader_is_edge_comparison": bool(int(r["edge"])),
        }
    return {
        "ok": not problems and len(state) == len(traces),
        "config_enabled": config,
        "passes": state,
        "trace_counts": {k: len(v) for k, v in traces.items()},
        "trace_actions": {k: dict(Counter(v["action"] for v in rows))
                          for k, rows in traces.items()},
        "problems": problems,
    }


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("log", type=Path)
    p.add_argument("--output", type=Path)
    a = p.parse_args()
    result = analyze(a.log.read_text(errors="replace"))
    text = json.dumps(result, indent=2) + "\n"
    if a.output:
        a.output.write_text(text)
    print(text, end="")
    raise SystemExit(0 if result["ok"] else 1)
