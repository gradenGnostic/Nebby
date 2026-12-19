#!/usr/bin/env python3
"""Summarize runtime frame windows, never infer displayed FPS from a multiplier.

Only mark windows as gameplay after checking contemporaneous screenshots.
"""
import argparse
import json
import pathlib
import re

PATTERN = re.compile(r"frametime: (\d+) s: (\d+) frames in ([\d.]+) s, mean ([\d.]+) fps, 1% low ([\d.]+) fps")


def summarize(text, gameplay_from=None):
    windows = []
    for index, match in enumerate(PATTERN.finditer(text), 1):
        _, frames, seconds, mean, low = match.groups()
        windows.append(dict(window=index, frames=int(frames), seconds=float(seconds), real_fps=float(mean),
                            one_percent_low=float(low), phase="gameplay" if gameplay_from is not None and index >= gameplay_from else "unclassified"))
    gameplay = [w for w in windows if w["phase"] == "gameplay"]
    presentation = []
    for line in text.splitlines():
        if "[NEBBY_LSFG_TELEMETRY]" not in line:
            continue
        fields = dict(re.findall(r"(\w+)=([^\s]+)", line))
        try:
            seconds = float(fields["interval_s"])
            if seconds <= 0:
                continue
            presentation.append(dict(elapsed_seconds=float(fields["elapsed_s"]), seconds=seconds,
                                     real_success=int(fields["real_success"]), output_success=int(fields["output_success"]),
                                     real_present_fps=int(fields["real_success"]) / seconds,
                                     queued_output_fps=int(fields["output_success"]) / seconds,
                                     real_errors=int(fields["real_errors"]), output_errors=int(fields["output_errors"])))
        except (KeyError, ValueError):
            continue
    return dict(windows=windows, gameplay_real_fps=sum(w["frames"] for w in gameplay) / sum(w["seconds"] for w in gameplay) if gameplay else None,
                measured_presentation_intervals=presentation,
                displayed_fps=None, frame_generation_overhead=None,
                note="Displayed FPS requires independent presentation telemetry. Loading/title windows are not gameplay. Window lows cannot be combined into an aggregate 1% low.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=pathlib.Path)
    parser.add_argument("--gameplay-from-window", type=int, help="First complete, screenshot-confirmed gameplay window (1-based)")
    args = parser.parse_args()
    print(json.dumps(summarize(args.log.read_text(errors="replace"), args.gameplay_from_window), indent=2))
