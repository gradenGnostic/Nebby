#!/usr/bin/env python3
"""Compare manual before/after outline screenshots without claiming causality.

Both images must show the same save/scene/camera and the same panel layout. This
tool reports black/detail fractions and saves crops; it does not treat a lower
black fraction as proof of correct rendering. Never edits the inputs.
"""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image

PANEL_LAYOUT = {
    # v4 investigation screenshots: red bottom-left, green bottom-right.
    "v4": [(7, 487, 419, 713), (861, 487, 1273, 713)],
    # Rendering v5 A/B has no diagnostic panels.
    "none": [],
}


def luma(rgb):
    return rgb[..., 0] * 0.2126 + rgb[..., 1] * 0.7152 + rgb[..., 2] * 0.0722


def region_stats(rgb, mask=None):
    if mask is not None:
        rgb = rgb[mask]
    y = luma(rgb)
    return {
        "pixels": int(y.size),
        "mean_luma": round(float(y.mean()), 4),
        "median_luma": round(float(np.median(y)), 4),
        "black_fraction_luma_le_8": round(float((y <= 8).mean()), 6),
        "near_black_fraction_luma_le_24": round(float((y <= 24).mean()), 6),
        "dark_fraction_luma_le_48": round(float((y <= 48).mean()), 6),
        "all_channels_le_8_fraction": round(float(((rgb <= 8).all(axis=-1)).mean()), 6),
        "detail_fraction_any_channel_ge_64": round(
            float(((rgb >= 64).any(axis=-1)).mean()), 6
        ),
        "colored_fraction_channel_spread_ge_24": round(
            float(((rgb.max(axis=-1).astype(np.int16) -
                    rgb.min(axis=-1)) >= 24).mean()), 6
        ),
    }


def masked(rgb, boxes):
    out = rgb.copy()
    for x0, y0, x1, y1 in boxes:
        out[y0:y1, x0:x1] = 0
    mask = np.ones(rgb.shape[:2], dtype=bool)
    for x0, y0, x1, y1 in boxes:
        mask[y0:y1, x0:x1] = False
    return out, mask


def load(path, panels):
    image = Image.open(path).convert("RGB")
    rgb = np.asarray(image)
    boxes = PANEL_LAYOUT[panels]
    for x0, y0, x1, y1 in boxes:
        assert x1 <= rgb.shape[1] and y1 <= rgb.shape[0], "panel box exceeds image"
    return image, rgb, boxes


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("before", type=Path)
    p.add_argument("after", type=Path)
    p.add_argument("--before-panels", choices=PANEL_LAYOUT, default="v4")
    p.add_argument("--after-panels", choices=PANEL_LAYOUT, default="none")
    p.add_argument("--output", type=Path, required=True)
    a = p.parse_args()
    a.output.mkdir(parents=True, exist_ok=True)
    image_b, rgb_b, boxes_b = load(a.before, a.before_panels)
    image_a, rgb_a, boxes_a = load(a.after, a.after_panels)
    assert rgb_b.shape == rgb_a.shape, "screenshots differ in resolution; crop first"

    result = {
        "kind": "manual screenshot appearance comparison; not a rendering-correctness proof",
        "before": str(a.before),
        "after": str(a.after),
        "resolution": [int(rgb_b.shape[1]), int(rgb_b.shape[0])],
        "panel_boxes_before": boxes_b,
        "panel_boxes_after": boxes_a,
        "same_panel_layout_required": boxes_b == boxes_a,
        "note": "Use identical save/scene/camera and identical panel layout for causal A/B.",
    }
    # Panels hide scene pixels. Compare the union of excluded regions for a fair
    # whole-frame number, and the central region which panels never cover.
    union = sorted(set(boxes_b) | set(boxes_a))
    clean_b, keep = masked(rgb_b, union)
    clean_a, _ = masked(rgb_a, union)
    h, w = rgb_b.shape[:2]
    center = (int(w * 0.20), int(h * 0.15), int(w * 0.80), int(h * 0.75))
    left = (int(w * 0.02), int(h * 0.45), int(w * 0.38), int(h * 0.95))

    def region_mask(box, base):
        out = np.zeros_like(base)
        x0, y0, x1, y1 = box
        out[y0:y1, x0:x1] = True
        return out & base

    result["regions"] = {
        "whole_frame_excluding_union_panels": {
            "before": region_stats(rgb_b, keep),
            "after": region_stats(rgb_a, keep),
        },
        "central_scene": {
            "before": region_stats(rgb_b, region_mask(center, keep)),
            "after": region_stats(rgb_a, region_mask(center, keep)),
        },
        "left_character_region": {
            "before": region_stats(rgb_b, region_mask(left, keep)),
            "after": region_stats(rgb_a, region_mask(left, keep)),
        },
    }
    for name, values in result["regions"].items():
        b, f = values["before"], values["after"]
        values["delta"] = {
            "black_fraction_luma_le_8": round(
                f["black_fraction_luma_le_8"] - b["black_fraction_luma_le_8"], 6),
            "detail_fraction_any_channel_ge_64": round(
                f["detail_fraction_any_channel_ge_64"] -
                b["detail_fraction_any_channel_ge_64"], 6),
            "mean_luma": round(f["mean_luma"] - b["mean_luma"], 4),
        }

    # Save the clean crops and a side-by-side, no tone mapping.
    Image.fromarray(clean_b).save(a.output / "before-clean.png")
    Image.fromarray(clean_a).save(a.output / "after-clean.png")
    side = Image.new("RGB", (w * 2, h))
    side.paste(image_b, (0, 0))
    side.paste(image_a, (w, 0))
    side.save(a.output / "side-by-side.png")
    x0, y0, x1, y1 = center
    Image.fromarray(rgb_b[y0:y1, x0:x1]).save(a.output / "before-center.png")
    Image.fromarray(rgb_a[y0:y1, x0:x1]).save(a.output / "after-center.png")
    (a.output / "comparison.json").write_text(json.dumps(result, indent=2) + "\n")

    whole = result["regions"]["whole_frame_excluding_union_panels"]
    print(json.dumps({
        "black_fraction_before": whole["before"]["black_fraction_luma_le_8"],
        "black_fraction_after": whole["after"]["black_fraction_luma_le_8"],
        "detail_fraction_before": whole["before"]["detail_fraction_any_channel_ge_64"],
        "detail_fraction_after": whole["after"]["detail_fraction_any_channel_ge_64"],
        "same_panel_layout": result["same_panel_layout_required"],
        "output": str(a.output),
    }, indent=2))


if __name__ == "__main__":
    main()
