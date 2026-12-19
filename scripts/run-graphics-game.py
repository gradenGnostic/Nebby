#!/usr/bin/env python3
"""Supervise initial LSFG failures, retrying once without FG before gameplay.

No retry after 45 seconds or on user termination. This does not recover device
loss during gameplay, and never restarts a running game to change its settings.
"""
import argparse
import fnmatch
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time


def disabled_environment(environment):
    environment = dict(environment)
    environment.update(DISABLE_LSFG="1", DISABLE_LSFGVK="1", NEBBY_LSFG_TELEMETRY="0")
    for key, separator in (("VK_INSTANCE_LAYERS", ":"), ("VK_LOADER_LAYERS_ENABLE", ",")):
        if key in environment:
            environment[key] = separator.join(n for n in environment[key].split(separator)
                if n.lower() not in ("~all~", "~implicit~") and not any(fnmatch.fnmatchcase(layer.lower(), n.lower())
                    for layer in ("VK_LAYER_LS_frame_generation", "VK_LAYER_LSFGVK_frame_generation")))
    return environment


def run(plan):
    environment = dict(os.environ)
    for key in plan["unset_environment"]:
        environment.pop(key, None)
    environment.update(plan["environment"])
    child = None
    terminated = False

    def forward(sig, _frame):
        nonlocal terminated
        terminated = True
        if child is not None and child.poll() is None:
            os.killpg(child.pid, sig)

    for sig in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        signal.signal(sig, forward)

    def attempt(env):
        nonlocal child
        error = False
        initialized = False
        started = time.monotonic()
        child = subprocess.Popen([plan["executable"], *plan["arguments"]], cwd=plan["working_directory"],
                                 env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 start_new_session=True)
        # Stream bytes without decoding or retaining game output/content in memory.
        for line in iter(child.stdout.readline, b""):
            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()
            if b"lsfg-vk:" in line and (b"An error" in line or b"Failed to" in line):
                error = True
            if b"lsfg-vk: Swapchain context created" in line or b"lsfg-vk: Swapchain context recreated" in line:
                initialized = True
        return child.wait(), error and not initialized, time.monotonic() - started

    code, backend_error, seconds = attempt(environment)
    if code and backend_error and seconds < 45 and not terminated and code not in (-signal.SIGTERM, -signal.SIGINT, -signal.SIGHUP):
        print("Nebby graphics: backend failed during initialization; retrying once with frame generation disabled.", flush=True)
        code, _, _ = attempt(disabled_environment(environment))
    return code if code >= 0 else 128 - code


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plan", required=True, type=Path)
    args = parser.parse_args()
    try:
        sys.exit(run(json.loads(args.plan.read_text())))
    except (OSError, KeyError, ValueError) as error:
        sys.exit(f"Nebby graphics launch failed: {error}")
