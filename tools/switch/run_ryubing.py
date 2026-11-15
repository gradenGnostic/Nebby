#!/usr/bin/env python3
"""Stage a local NRO and run installed Flatpak Ryubing, OpenGL only.

Does not modify graphics settings or set GL version overrides. Refuses to launch
if another Ryujinx process is running. Copies logs back to the isolated build.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import threading
import time

from build_moon import ROOT, OUT
from validate_nro import validate_nro

APP = "io.github.ryubing.Ryujinx"
USER = Path.home() / ".var/app" / APP / "config/Ryujinx"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("nro", type=Path)
    p.add_argument("--seconds", type=int, default=65)
    p.add_argument("--assets", type=Path, help="Generated Moon asset directory, copied to this emulator's SD")
    p.add_argument("--input-test", action="store_true", help="Probe only: inject A/touch at 45s and Plus at 65s")
    p.add_argument("--auto-advance", action="store_true",
                   help="Press configured keyboard A periodically to attempt intro advance")
    p.add_argument("--extra-filesystem", action="append", default=[],
                   help="Additional narrowly scoped Flatpak filesystem grant, e.g. /path:ro")
    a = p.parse_args()
    validate_nro(a.nro)
    config = json.loads((USER / "Config.json").read_text())
    keyboard_a = None
    for controller in config.get("input_config", []):
        if controller.get("backend") == "WindowKeyboard" and controller.get("player_index") == "Player1":
            keyboard_a = controller.get("right_joycon", {}).get("button_a")
    if a.auto_advance and (not keyboard_a or len(keyboard_a) != 1 or not keyboard_a.isalpha()):
        p.error("auto-advance requires an explicitly configured single-letter keyboard A mapping")
    if str(config.get("graphics_backend", "")).lower() != "opengl":
        p.error("Ryubing must be configured to OpenGL before launch; Vulkan is forbidden for this test")
    if subprocess.run(["pgrep", "-x", "Ryujinx"], stdout=subprocess.DEVNULL).returncode == 0:
        p.error("Ryujinx is already running; close it before this isolated test")
    overrides = [k for k in os.environ if k in ("MESA_GL_VERSION_OVERRIDE", "MESA_GLSL_VERSION_OVERRIDE")]
    if overrides:
        p.error("Remove artificial OpenGL version overrides: " + ", ".join(overrides))
    name = a.nro.stem
    stamp = time.strftime("%Y%m%d-%H%M%S")
    dest = OUT / "logs" / (name + "-" + stamp)
    dest.mkdir(parents=True)
    stage = Path.home() / "Nebby-Switch" / name
    stage.mkdir(parents=True, exist_ok=True)
    nro = stage / a.nro.name
    shutil.copy2(a.nro, nro)
    (dest / "config-backend.json").write_text(json.dumps({k: config.get(k) for k in
        ("graphics_backend", "preferred_gpu", "res_scale", "memory_manager_mode")}, indent=2))
    if a.assets:
        target = USER / "sdcard/switch/nebby/pokemon_moon"
        # Deliberately no saves are copied or deleted. Staged files only.
        for name in ("code.bin", "segments.bin", "manifest.json"):
            file = a.assets / name
            if not file.is_file():
                p.error(f"Incomplete staged Moon assets: missing {file}")
            target.mkdir(parents=True, exist_ok=True)
            shutil.copy2(file, target / file.name)
    started = time.time()
    def running_instances():
        output = subprocess.run(["flatpak", "ps", "--columns=instance"], capture_output=True, text=True).stdout
        return {line.strip() for line in output.splitlines() if line.strip().isdigit()}
    existing_instances = running_instances()
    guest_dir = USER / "sdcard/switch/nebby"
    guest_offsets = {}
    if guest_dir.exists():
        guest_offsets = {file: file.stat().st_size for file in guest_dir.rglob("*.log") if file.is_file()}
    finished = threading.Event()

    def capture():
        previous = 0
        checkpoints = [15, 45, 65, 90] + list(range(300, max(a.seconds, 301), 300))
        for at in checkpoints:
            if finished.wait(at - previous):
                return
            previous = at
            result = subprocess.run(["xdotool", "search", "--onlyvisible", "--class", "Ryujinx"],
                                    capture_output=True, text=True)
            ids = result.stdout.split()
            if ids:
                def area(window):
                    geometry = subprocess.run(["xdotool", "getwindowgeometry", "--shell", window],
                                              capture_output=True, text=True).stdout
                    values = dict(line.split("=", 1) for line in geometry.splitlines() if "=" in line)
                    return int(values.get("WIDTH", 0)) * int(values.get("HEIGHT", 0))
                window = max(ids, key=area)
                subprocess.run(["import", "-window", window, str(dest / f"window-{at}.png")],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=15)
                if a.input_test and name == "nebby_switch_probe" and at in (45, 65):
                    with (dest / "input-injection.log").open("a") as input_log:
                        def action(*args):
                            input_log.write("xdotool " + " ".join(args) + "\n")
                            input_log.flush()
                            subprocess.run(["xdotool", *args], stdout=input_log, stderr=input_log, timeout=10)
                        action("windowactivate", "--sync", window)
                        if at == 45:
                            action("keydown", "z")  # saved Ryubing keyboard A mapping
                            finished.wait(0.3)
                            action("keyup", "z")
                            action("mousemove", "--window", window, "640", "400")
                            action("mousedown", "1")
                            finished.wait(0.3)
                            action("mouseup", "1")
                        else:
                            # Ryubing's saved Key.Plus denotes the physical
                            # equals/plus key; sending '+' synthesizes Shift.
                            action("key", "equal")

    thread = threading.Thread(target=capture, daemon=True)
    thread.start()

    def advance():
        deadline = time.time() + a.seconds
        while time.time() < deadline and not finished.is_set():
            if finished.wait(8):
                return
            result = subprocess.run(["xdotool", "search", "--onlyvisible", "--class", "Ryujinx"],
                                    capture_output=True, text=True)
            ids = result.stdout.split()
            if not ids:
                continue
            window = ids[-1]
            subprocess.run(["xdotool", "windowactivate", "--sync", window],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            # Guest HID is sampled at guest vblank. A default ~12ms X key
            # pulse is easily missed while this diagnostic build runs slowly.
            try:
                subprocess.run(["xdotool", "keydown", keyboard_a.lower()],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                finished.wait(2)
            finally:
                subprocess.run(["xdotool", "keyup", keyboard_a.lower()],
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    advance_thread = threading.Thread(target=advance, daemon=True) if a.auto_advance else None
    if advance_thread:
        advance_thread.start()
    print(f"Launching {nro} with saved OpenGL config; evidence: {dest}", flush=True)
    instance_path = dest / "flatpak-instance.txt"
    with (dest / "flatpak-output.log").open("wb") as log, instance_path.open("wb") as instance_fd:
        command = ["flatpak", "run", "--die-with-parent",
                   "--instance-id-fd=" + str(instance_fd.fileno()),
                   "--filesystem=" + str(stage) + ":rw", APP]
        for grant in a.extra_filesystem:
            command.append("--filesystem=" + grant)
        command.append(str(nro))
        (dest / "launch.json").write_text(json.dumps(dict(command=command,
            staged_nro=validate_nro(nro), timeout_seconds=a.seconds,
            graphics_backend=config["graphics_backend"], persistent_permissions_changed=False), indent=2))
        # Ryubing 1.3.3 uses FileStream(path, FileMode.Open), which requests RW
        # even for an NRO it only needs to read. home:ro otherwise throws EROFS.
        # Grant only this staged test directory, for this invocation, not all home.
        proc = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, pass_fds=(instance_fd.fileno(),),
                                start_new_session=True)
        try:
            result = proc.wait(timeout=a.seconds)
        except subprocess.TimeoutExpired:
            # Flatpak's application has a separate process group. Target the
            # exact new instance(s) started by this test, never an emulator the
            # user had already opened. Verify it actually terminated.
            instance = instance_path.read_text().strip()
            targets = {instance} if instance.isdecimal() else set()
            targets |= running_instances() - existing_instances
            for target in sorted(targets):
                subprocess.run(["flatpak", "kill", target], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            for _ in range(20):
                if not (running_instances() & targets):
                    break
                time.sleep(0.5)
            remaining = running_instances() & targets
            (dest / "termination.json").write_text(json.dumps(dict(
                instances=sorted(targets), remaining_after_kill=sorted(remaining)), indent=2))
            try:
                os.killpg(proc.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                result = proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(proc.pid, signal.SIGKILL)
                result = proc.wait()
        finally:
            finished.set()
            thread.join(timeout=16)
    for log in (USER / "Logs").glob("*.log"):
        if log.stat().st_mtime >= started:
            shutil.copy2(log, dest / log.name)
    guest = USER / "sdcard/switch/nebby/logs"
    if guest.exists():
        for log in guest.glob("*.log"):
            if log.stat().st_mtime >= started:
                offset = guest_offsets.get(log, 0)
                with log.open("rb") as f:
                    if log.stat().st_size >= offset:
                        f.seek(offset)
                    (dest / ("guest-" + log.name)).write_bytes(f.read())
    moon_log = USER / "sdcard/switch/nebby/moon-native.log"
    if moon_log.is_file() and moon_log.stat().st_mtime >= started:
        with moon_log.open("rb") as f:
            offset = guest_offsets.get(moon_log, 0)
            if moon_log.stat().st_size >= offset:
                f.seek(offset)
            (dest / "guest-moon-native.log").write_bytes(f.read())
    backend_logs = USER / "sdcard/switch/oot3dre/logs"
    if backend_logs.exists():
        for file in backend_logs.iterdir():
            if file.is_file() and file.stat().st_mtime >= started and (
                file.name == "deko3d.txt" or file.name.startswith("readback-")):
                shutil.copy2(file, dest / ("backend-" + file.name))
    print(f"Emulator process exit={result} (timeout shutdown is not a guest result); inspect {dest}")


if __name__ == "__main__":
    main()
