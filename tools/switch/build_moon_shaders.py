#!/usr/bin/env python3
"""Capture local Moon canonical shaders and compile offline with pinned donor/uam.

All captures, translated sources, DKSH and manifests stay in ignored build/switch.
Coverage is limited to draws reached during capture, never a gameplay-complete pack.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build/switch"
PIN = "80ca0c240b41e432b2c815459fd1d1aa48727aa8"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def text_key(stage, data):
    # Donor ShaderTextKey uses this (nonstandard) FNV offset basis.
    value = 1469598103934665603
    for byte in bytes([stage]) + data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return f"{value:016x}"


def capture(plan_path, source_dir, log_dir):
    plan = json.loads(plan_path.read_text())
    env = dict(os.environ)
    env.update(plan["environment"])
    for name in plan.get("unset_environment", []):
        env.pop(name, None)
    original = Path(env["POKEMOON_NATIVE_FS_ROOT"])
    profile = OUT / "desktop-profile"
    if not profile.exists():
        shutil.copytree(original, profile)
    env.update(POKEMOON_NATIVE_FS_ROOT=str(profile),
               POKEMOON_TRIAEVUM_SHADER_DUMP=str(source_dir),
               TRIAEVUM_PICA_RESOLUTION_SCALE="1")
    icd = Path("/usr/share/vulkan/icd.d/intel_hasvk_icd.json")
    if icd.is_file():
        env.update(VK_ICD_FILENAMES=str(icd), VK_DRIVER_FILES=str(icd))
    command = [plan["executable"], *plan["arguments"]]
    record = {"command": command, "working_directory": plan["working_directory"],
              "environment": env, "timeout_seconds": 35,
              "coverage": "partial boot/title only; frontend caps capture at 128 fragment state keys"}
    with (log_dir / "moon-shader-capture.log").open("wb") as log:
        try:
            process = subprocess.Popen(command, cwd=plan["working_directory"], env=env,
                                       stdout=log, stderr=subprocess.STDOUT)
            try:
                process.wait(timeout=35)
                record["timed_out"] = False
            except subprocess.TimeoutExpired:
                record["timed_out"] = True
                process.terminate()  # Only the child we started, never process-name matching.
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
            record["returncode"] = process.returncode
        except OSError as exc:
            record["blocker"] = str(exc)
    # Record only plan variables/overrides, not unrelated inherited secrets.
    record["environment"] = {k: v for k, v in env.items()
                             if k in plan["environment"] or k in
                             ("VK_ICD_FILENAMES", "VK_DRIVER_FILES", "POKEMOON_TRIAEVUM_SHADER_DUMP")}
    (log_dir / "moon-shader-capture.json").write_text(json.dumps(record, indent=2) + "\n")
    return record


def run_logged(command, log_path):
    try:
        result = subprocess.run([str(x) for x in command], capture_output=True, timeout=35)
        log_path.write_bytes(result.stdout + result.stderr)
        return result.returncode == 0
    except (OSError, subprocess.TimeoutExpired) as exc:
        log_path.write_text(str(exc) + "\n")
        return False


def write_pack(path, entries):
    """Write only locally compiled Moon entries in the donor's DKP1 format."""
    table = bytearray()
    blobs = bytearray()
    start = 16 + 24 * len(entries)
    for key, (stage, blob) in sorted(entries.items()):
        blobs.extend(b"\0" * (-(start + len(blobs)) % 256))
        table.extend(struct.pack("<QIIII", key, start + len(blobs), len(blob), stage, 0))
        blobs.extend(blob)
    temporary = path.with_suffix(".pack.tmp")
    temporary.write_bytes(struct.pack("<IIII", 0x31504b44, 1, len(entries), 0) + table + blobs)
    temporary.replace(path)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input-dir", type=Path, help="Use existing canonical *.vert/*.frag dumps; skip launch")
    p.add_argument("--plan", type=Path, default=OUT / "logs/desktop-launch-plan.json")
    p.add_argument("--donor", type=Path, default=Path(os.environ.get("NEBBY_PICA_DONOR", "/tmp/nebby-switch-refs/TriAevum-Switch")))
    p.add_argument("--uam", type=Path, default=Path("/tmp/opencode/nebby-devkitpro/tools/bin/uam"))
    a = p.parse_args()
    source_dir = (a.input_dir or OUT / "moon-shader-sources").resolve()
    destination = OUT / "moon-shaders"
    logs = OUT / "logs/moon-shaders"
    destination.mkdir(parents=True, exist_ok=True)
    logs.mkdir(parents=True, exist_ok=True)
    manifest = {"schema": 1, "game": "moon", "donor_commit": PIN,
                "coverage": "partial captured draws only; gameplay coverage unverified",
                "uniform_lowering": "Pinned ResolvePicaStage translates dialect only; no additional uniform rewrite in ShaderStore",
                "runtime_uniform_abi": "unverified: DKSH compilation does not validate Switch uniform uploads",
                "input_dir": str(source_dir), "stages": []}
    entries = {}
    manifest_path = destination / "manifest.json"
    try:
        revision = subprocess.check_output(["git", "-C", str(a.donor), "rev-parse", "HEAD"], text=True).strip()
        if revision != PIN:
            raise RuntimeError(f"donor pin mismatch: expected {PIN}, got {revision}")
        if not a.uam.is_file():
            raise RuntimeError(f"uam missing: {a.uam}")
        donor_runtime = a.donor / "runtime/three_ds_recomp"
        converter = destination / "moon-shader-convert"
        if not run_logged([os.environ.get("CXX", "c++"), "-std=c++20", "-O1",
                           "-I" + str(donor_runtime / "include"), ROOT / "platform/switch/shaders/convert.cpp",
                           donor_runtime / "src/fast/renderer3ds/pica_gl_shader_dialect.cpp", "-o", converter],
                          logs / "converter-build.log"):
            raise RuntimeError(f"converter build failed: {logs / 'converter-build.log'}")
        manifest["uam_sha256"] = sha(a.uam.read_bytes())
        manifest["dialect_sha256"] = sha((donor_runtime / "src/fast/renderer3ds/pica_gl_shader_dialect.cpp").read_bytes())
        if a.input_dir is None:
            source_dir.mkdir(parents=True, exist_ok=True)
            if any(source_dir.iterdir()):
                raise RuntimeError("capture directory is nonempty; use --input-dir or move previous capture")
            manifest["capture"] = capture(a.plan, source_dir, logs)
        sources = sorted(source_dir.glob("*.vert")) + sorted(source_dir.glob("*.frag"))
        if not sources:
            raise RuntimeError(f"No captured stages in {source_dir}; inspect capture log; --input-dir accepts explicit dumps")
        seen = {}
        for source in sources:
            stage = source.suffix[1:]
            data = source.read_bytes()
            digest = sha(data)
            entry = {"source": str(source), "stage": stage, "canonical_sha256": digest}
            manifest["stages"].append(entry)
            identity = (stage, digest)
            if identity in seen:
                entry["duplicate_of"] = seen[identity]
                continue
            seen[identity] = source.name
            translated = destination / f"{source.name}.glsl"
            log = logs / f"{source.name}.translate.log"
            if not run_logged([converter, source, translated, stage], log):
                entry.update(status="translation_failed", log=str(log))
                continue
            text = translated.read_bytes()
            entry.update(translated_sha256=sha(text), donor_text_key=text_key(0 if stage == "vert" else 1, text))
            entry["donor_cpp_text_key"] = log.read_text().strip()
            if entry["donor_cpp_text_key"] != entry["donor_text_key"]:
                entry.update(status="key_mismatch_failed", log=str(log))
                continue
            for suffix in (".regs", ".fragment-uniforms", ".vertex-uniforms"):
                sidecar = source.with_suffix(suffix)
                if sidecar.is_file():
                    entry.setdefault("sidecars", {})[suffix] = {
                        "bytes": sidecar.stat().st_size, "sha256": sha(sidecar.read_bytes())}
            binary = destination / f"{source.name}.dksh"
            binary.unlink(missing_ok=True)
            log = logs / f"{source.name}.uam.log"
            ok = run_logged([a.uam, "-s", stage, "-o", binary, translated], log)
            ok = ok and binary.is_file() and binary.read_bytes()[:4] == b"DKSH"
            entry.update(status="compiled" if ok else "compile_failed", log=str(log))
            if ok:
                blob = binary.read_bytes()
                entry.update(dksh_sha256=sha(blob), dksh_bytes=len(blob))
                try:
                    programs_offset, programs = struct.unpack_from("<II", blob, 16)
                    scratch = struct.unpack_from("<I", blob, programs_offset + 20)[0]
                    entry.update(per_warp_scratch_bytes=scratch, donor_scratch_limit_bytes=8192)
                    if programs == 0 or scratch > 8192:
                        entry["runtime_mismatch"] = "Invalid program count or scratch exceeds pinned donor queue"
                except struct.error:
                    entry["runtime_mismatch"] = "Malformed DKSH program header"
                key = int(entry["donor_text_key"], 16)
                if key in entries and entries[key] != (0 if stage == "vert" else 1, blob):
                    raise RuntimeError(f"Donor shader key collision: {key:016x}")
                if "runtime_mismatch" not in entry:
                    entries[key] = (0 if stage == "vert" else 1, blob)
        pack = destination / "moon.partial.pack"
        write_pack(pack, entries)
        manifest["pack"] = {"path": str(pack), "entries": len(entries), "sha256": sha(pack.read_bytes())}
        pack_log = logs / "pack-validation.log"
        if not run_logged([converter, "--check-pack", pack], pack_log):
            raise RuntimeError(f"Pinned donor rejected Moon pack; see {pack_log}")
        manifest["pack"]["donor_validated_entries"] = int(pack_log.read_text().strip())
    except (OSError, RuntimeError, subprocess.SubprocessError, KeyError) as exc:
        manifest["blocker"] = str(exc)
    stages = manifest["stages"]
    manifest["compiled_unique_stages"] = sum(s.get("status") == "compiled" for s in stages)
    manifest["failed_unique_stages"] = sum(s.get("status", "").endswith("failed") for s in stages)
    manifest["runtime_mismatches"] = sum("runtime_mismatch" in s for s in stages)
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"Moon: {manifest['compiled_unique_stages']} unique stages compiled, "
          f"{manifest['failed_unique_stages']} failed; manifest: {manifest_path}")
    if "blocker" in manifest:
        print(manifest["blocker"], file=sys.stderr)
    return int("blocker" in manifest or manifest["failed_unique_stages"] != 0 or manifest["runtime_mismatches"] != 0)


if __name__ == "__main__":
    sys.exit(main())
