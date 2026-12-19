#!/usr/bin/env python3
"""Compose the real Rust CTR kernel with generated Moon code and CTR services.

Reuses the ABI-audited Switch libc/std staging, and generates a static registry
from the actual service archives so the runtime's C-ABI lookups resolve without
loading shared objects on Horizon.
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import argparse
from build_moon import ROOT, OUT, sdk_environment, run
from moon_branding import package_nro

NIGHTLY = "nightly-2026-08-21"
ABI = OUT / "rust-experiment/abi-port"
RUNTIME = ROOT / "workspace/static-recomp-work/nativeization/remove-zakuro/runtime"
CRATE = ROOT / "platform/switch/runtime"
SERVICES = OUT / "services"


def nm_symbols(nm, archive, log):
    result = subprocess.run([str(nm), "--defined-only", "-g", str(archive)],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    with log.open("ab") as f:
        f.write(("\n$ nm " + str(archive) + "\n").encode())
        f.write(result.stdout)
    if result.returncode:
        raise RuntimeError(f"nm failed for {archive}")
    names, seen = [], set()
    for line in result.stdout.decode(errors="replace").splitlines():
        parts = line.split()
        if len(parts) != 3 or parts[1] not in ("T", "W"):
            continue
        name = parts[2]
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name) or name in seen:
            continue
        seen.add(name)
        names.append(name)
    return names


def write_registry(groups, path):
    lines = ['#include "static_modules.h"', ""]
    for _, names in groups:
        for name in names:
            lines.append(f"extern void {name}(void);")
    for index, (module, names) in enumerate(groups):
        lines.append(f"static const NebbyStaticSymbol module_{index}[] = {{")
        for name in names:
            lines.append(f'    {{"{name}", (void *)&{name}}},')
        lines.append("};")
    lines.append("int nebby_switch_register_services(void) {")
    for index, (module, _) in enumerate(groups):
        lines.append(f'    if (nebby_static_module_register("{module}", module_{index}, '
                     f"sizeof(module_{index}) / sizeof(module_{index}[0])) != 0) return -1;")
    lines.append("    nebby_static_modules_freeze();")
    lines.append("    return 0;")
    lines.append("}")
    path.write_text("\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", default="librecomp_moon_switch.a",
                        help="Generated-code archive name under build/switch")
    parser.add_argument("--output", default="pokemon_moon.nro",
                        help="NRO filename under build/switch")
    parser.add_argument("--frontend", default="pica/libnebby_switch_moon_frontend.a",
                        help="Frontend archive under build/switch")
    parser.add_argument("--icon", type=Path, help="Local artwork for shared NRO/forwarder branding")
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--diagnostics", action="store_true",
                        help="Enable bounded hardware input/save/CFG/image diagnostics")
    modes.add_argument("--performance", action="store_true",
                       help="CPU/GPU timings, reduced logging, no image readbacks")
    parser.add_argument("--rust-profile", choices=["dev", "release"], default="release",
                         help="Rust optimization profile (default: release; dev retained for comparisons)")
    parser.add_argument("--render-probe", action="store_true",
                        help="Bounded in-memory CPU field draw probe; requires --performance; no GPU readbacks")
    parser.add_argument("--render-probe-output", action="store_true",
                        help="Write legacy bounded probe evidence files/text; requires --render-probe")
    parser.add_argument('--deep-trace', action='store_true',
                        help='Enable bounded every-top-draw/fill/transfer logging')
    parser.add_argument('--disable-shader-identity-cache', action='store_true',
                        help='Controlled v22 conversion comparison; retain optimized path in source')
    parser.add_argument('--disable-index-range-cache', action='store_true',
                        help='Controlled v22 index validation comparison')
    parser.add_argument('--render-stages', action='store_true',
                        help='GPU-only stage preview thumbnails; no CPU image readback')
    parser.add_argument('--disable-outlines', action='store_true',
                        help='Debug default MOON_DISABLE_OUTLINES=1; exact traced stencil-edge passes only')
    parser.add_argument('--gpu-capture', action='store_true',
                        help='Bounded synchronized GPU captures; diagnostic slowdown, not a performance measurement')
    parser.add_argument('--deko-validation', action='store_true',
                        help='Link libdeko3dd API validation instead of release libdeko3d')
    parser.add_argument('--gpu-resource-quarantine', action='store_true',
                        help='Bounded immutable descriptors and fence-deferred frees; no readbacks/waits')
    parser.add_argument('--gpu-resource-quarantine-frames', type=int, default=1,
                        help='Protected sequence length, 1..120 (default: one complete frame)')
    parser.add_argument('--canonical-moon-depth', action='store_true',
                        help='Known-range compatible shared-depth experiment; no waits')
    parser.add_argument('--audio', action='store_true',
                        help='Native DSP PCM to bounded nonblocking libnx audout; separate candidate only')
    parser.add_argument('--modern-camera', action='store_true',
                        help='Existing Moon semantic camera adapter with Joy-Con right-stick/R3 input')
    parser.add_argument('--single-screen', action='store_true',
                         help='Native single-screen menus/battle presentation, retaining audio and modern camera')
    parser.add_argument('--cpu-fast', action='store_true',
                        help='Isolated Switch runtime: batched interpreter, exact native lookup cache, allocation-free waits')
    parser.add_argument('--parallel-pica', action='store_true',
                        help='Bounded owned draw batches to an ordered planning/deko3d worker; synchronous transfers')
    parser.add_argument('--scheduler-fast', action='store_true',
                        help='v45 isolated exact timer-deadline cache and bounded detail profiling')
    parser.add_argument('--live-scheduler', action='store_true',
                        help='v46 active-ID traversal, single-pass ready selection and indexed timers')
    parser.add_argument('--capture-fast', action='store_true',
                        help='v47 scoped physical capture views, checked scalar access and resolved AOT handoff')
    parser.add_argument('--battle-audio-fix', action='store_true',
                        help='v48 fixed-rate audio without WSOLA; separate additive battle shader pack')
    args = parser.parse_args()
    accepted = OUT / 'Pokemon_Moon_Rendering_v36_CanonicalDepth.nro'
    if (OUT / args.output).resolve() == accepted.resolve() and accepted.exists():
        parser.error('v36 is the frozen user-accepted final renderer; use a NEW output name, never overwrite it')
    accepted_audio = OUT / 'Pokemon_Moon_Audio_v37.nro'
    if (OUT / args.output).resolve() == accepted_audio.resolve() and accepted_audio.exists():
        parser.error('v37 is the frozen user-accepted audio build; use a NEW output name, never overwrite it')
    if args.modern_camera and not (args.audio and args.performance and args.canonical_moon_depth and args.deko_validation):
        parser.error('--modern-camera requires accepted --audio --performance --canonical-moon-depth --deko-validation configuration')
    if args.single_screen and not args.modern_camera:
        parser.error('--single-screen requires --modern-camera and its accepted audio/renderer configuration')
    accepted_camera=OUT/'Pokemon_Moon_Camera_v38.nro'
    if (OUT/args.output).resolve()==accepted_camera.resolve() and accepted_camera.exists():
        parser.error('preserve the deployed v38 camera fallback; use a NEW output name')
    if args.output in ('Pokemon_Moon_SingleScreen_v39.nro','Pokemon_Moon_SingleScreen_v40.nro',
                       'Pokemon_Moon_CameraAudio_v41.nro','Pokemon_Moon_AudioSmooth_v42.nro',
                       'Pokemon_Moon_CPUFast_v43.nro','Pokemon_Moon_ParallelPica_v44.nro',
                        'Pokemon_Moon_SchedulerFast_v45.nro','Pokemon_Moon_LiveScheduler_v46.nro',
                        'Pokemon_Moon_CaptureFast_v47.nro') and (OUT/args.output).exists():
        parser.error('preserve deployed single-screen evidence; use a NEW output name')
    if args.canonical_moon_depth and not (args.performance and args.deko_validation):
        parser.error('--canonical-moon-depth requires --performance --deko-validation')
    if not 1 <= args.gpu_resource_quarantine_frames <= 120:
        parser.error('--gpu-resource-quarantine-frames must be 1..120')
    if args.gpu_resource_quarantine and not (args.performance and args.deko_validation):
        parser.error('--gpu-resource-quarantine requires --performance --deko-validation')
    if args.render_probe and not args.performance:
        parser.error("--render-probe requires --performance")
    if args.gpu_capture and not (args.performance and args.deko_validation):
        parser.error('--gpu-capture requires --performance and --deko-validation')
    if args.render_probe_output and not args.render_probe:
        parser.error("--render-probe-output requires --render-probe")
    if args.render_stages and not args.performance:
        parser.error("--render-stages requires --performance")
    if args.disable_outlines and not args.performance:
        parser.error('--disable-outlines requires --performance')
    if args.deep_trace and not args.performance:
        parser.error('--deep-trace requires --performance')
    if (args.disable_shader_identity_cache or args.disable_index_range_cache) and not args.performance:
        parser.error('conversion cache controls require --performance')
    if args.performance and (args.rust_profile != "release" or args.archive != "librecomp_moon_switch_o2.a"):
        parser.error("--performance requires --rust-profile release and --archive librecomp_moon_switch_o2.a")
    sdk, env = sdk_environment()
    if args.parallel_pica and not (args.cpu_fast and args.single_screen):
        parser.error('--parallel-pica requires --cpu-fast --single-screen and the preserved renderer/audio configuration')
    if args.scheduler_fast and not args.parallel_pica:
        parser.error('--scheduler-fast requires the preserved v44 --parallel-pica configuration')
    if args.live_scheduler and not args.scheduler_fast:
        parser.error('--live-scheduler requires --scheduler-fast and the preserved v45 configuration')
    if args.capture_fast and not args.live_scheduler:
        parser.error('--capture-fast requires --live-scheduler and the preserved v46 configuration')
    if args.battle_audio_fix and not args.capture_fast:
        parser.error('--battle-audio-fix requires the preserved v47 --capture-fast configuration')
    runtime=RUNTIME
    if args.cpu_fast:
        if not args.single_screen:
            parser.error('--cpu-fast requires the preserved --single-screen configuration')
        from stage_cpu_fast_runtime import stage
        runtime=stage()
    if args.scheduler_fast:
        from stage_scheduler_v45 import stage_v45
        runtime=stage_v45()
    if args.live_scheduler:
        from stage_live_v46 import stage_v46
        runtime=stage_v46()
    if args.capture_fast:
        from stage_capture_v47 import stage_v47
        runtime=stage_v47(OUT/'battle-runtime-v48' if args.battle_audio_fix else None)
    build = OUT / "runtime"
    build.mkdir(parents=True, exist_ok=True)
    log = OUT / "logs/switch-runtime-build.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    pica_archive=OUT/'pica/libnebby_switch_pica.a'
    if args.single_screen:
        from build_single_screen import build_graphics
        frontend_archive,pica_archive=build_graphics(sdk,env,log,parallel=args.parallel_pica,detail=args.scheduler_fast,live=args.live_scheduler,capture=args.capture_fast,battle=args.battle_audio_fix)
        args.frontend=str(frontend_archive.relative_to(OUT))
    cc = sdk / "devkitA64/bin/aarch64-none-elf-gcc"
    cxx = sdk / "devkitA64/bin/aarch64-none-elf-g++"
    nm = sdk / "devkitA64/bin/aarch64-none-elf-nm"
    ar = sdk / "devkitA64/bin/aarch64-none-elf-ar"
    for required in [ABI / "aarch64-nintendo-switch-libnx.json", ABI / "libc-0.2.189",
                     SERVICES / "libctr_native_gsp.a", SERVICES / "libctr_native_memory.a",
                     SERVICES / "libctr_native_filesystem.a", OUT / args.archive]:
        if not required.exists():
            raise RuntimeError(f"Missing prerequisite: {required}")

    # 1. Composition crate (sources stay in platform/switch/runtime).
    crate = build / "crate"
    (crate / "src").mkdir(parents=True, exist_ok=True)
    for source in (CRATE / "src").glob("*.rs"):
        shutil.copy2(source, crate / "src" / source.name)
    if args.scheduler_fast:
        from stage_scheduler_v45 import adapt_composition
        source=crate/'src/lib.rs'
        source.write_text(adapt_composition(source.read_text()))
        if args.live_scheduler:
            from stage_scheduler_v45 import replace_once
            source.write_text(replace_once(source.read_text(),
                'let (queries,scans,slots)=process.kernel.objects.timer_cache_stats();',
                '''emit(format_args!("SWITCH_MOON_ACTIVE_DETAIL traversal_ids={} historical_descriptors={} semantics=stable_identity_no_id_reuse",
                    process.kernel.active_traversal_count(),process.kernel.threads.len()));
            let (queries,scans,slots)=process.kernel.objects.timer_cache_stats();'''))
    (crate / "Cargo.toml").write_text(f'''[package]
name = "nebby-switch-moon"
version = "0.0.0"
edition = "2021"
[lib]
crate-type = ["staticlib"]
[dependencies]
pokemon3ds-runtime = {{ path = {json.dumps(str(runtime.resolve()))} }}
log = "0.4"
[profile.dev]
panic = "abort"
debug = 0
[profile.release]
panic = "abort"
opt-level = 3
debug = 0
lto = "thin"
codegen-units = 1
overflow-checks = true
[workspace]
''')
    # Reuse the audited libc/std staging; build in a dedicated target dir.
    rust_env = dict(env)
    rust_env["CARGO_TARGET_DIR"] = str(build / "target")
    rust_env["CARGO_BUILD_JOBS"] = "1"
    target = ABI / "aarch64-nintendo-switch-libnx.json"
    libc = ABI / "libc-0.2.189"
    profile_flags = ["--release"] if args.rust_profile == "release" else []
    run(["cargo", "+" + NIGHTLY, "build", *profile_flags, "--manifest-path", crate / "Cargo.toml",
         "--target", target, "-Z", "json-target-spec", "-Z", "build-std=std,panic_abort",
         "--config", f'patch.crates-io.libc.path="{libc}"', "-j1"], rust_env, log)
    rust_archive = build / "target" / target.stem / ("release" if args.rust_profile == "release" else "debug") / "libnebby_switch_moon.a"
    if not rust_archive.exists():
        raise RuntimeError(f"Rust composition archive missing: {rust_archive}")

    # 2. Static registry from the real service archives.
    gsp = nm_symbols(nm, SERVICES / "libctr_native_gsp.a", log)
    memory = nm_symbols(nm, SERVICES / "libctr_native_memory.a", log)
    filesystem = nm_symbols(nm, SERVICES / "libctr_native_filesystem.a", log)
    frontend_archive = OUT / args.frontend
    frontend = nm_symbols(nm, frontend_archive, log) if frontend_archive.exists() else []
    groups = [("libctr_native_gsp.so", gsp + [n for n in memory if n not in set(gsp)]),
              ("libctr_native_filesystem.so", filesystem)]
    if frontend:
        groups.append(("libmoon_deko_frontend.so", frontend))
    registry = build / "registry_generated.c"
    write_registry(groups, registry)
    (build / "registry-summary.json").write_text(json.dumps(
        {module: len(names) for module, names in groups}, indent=2))

    # 3. C entry and inputs.
    flags = ["-O2", "-ffp-contract=off", "-fno-math-errno", "-ffunction-sections", "-fdata-sections",
             "-fPIE", "-march=armv8-a+crc+crypto", "-mtune=cortex-a57", "-mtp=soft", "-D__SWITCH__",
             "-I" + str(sdk / "libnx/include"), "-I" + str(ROOT / "platform/switch/static_modules"),
              "-I" + str(ROOT / "platform/switch/moon")]
    if args.diagnostics:
        flags.append("-DNEBBY_MOON_DIAGNOSTICS=1")
    if args.performance:
        flags.append("-DNEBBY_MOON_PERFORMANCE=1")
    if args.gpu_resource_quarantine:
        flags.append('-DNEBBY_MOON_GPU_RESOURCE_QUARANTINE=1')
    if args.canonical_moon_depth:
        flags.append('-DNEBBY_MOON_CANONICAL_DEPTH=1')
    if args.audio:
        flags.append('-DNEBBY_MOON_AUDIO=1')
    if args.modern_camera:
        flags.append('-DNEBBY_MOON_MODERN_CAMERA=1')
    if args.single_screen:
        flags.append('-DNEBBY_MOON_SINGLE_SCREEN=1')
    if args.cpu_fast:
        flags.append('-DNEBBY_MOON_CPU_FAST=1')
    if args.parallel_pica:
        flags.append('-DNEBBY_MOON_PARALLEL_PICA=1')
    if args.scheduler_fast:
        flags.append('-DNEBBY_MOON_SCHEDULER_FAST=1')
    if args.live_scheduler:
        flags.append('-DNEBBY_MOON_LIVE_SCHEDULER=1')
    if args.capture_fast:
        flags.append('-DNEBBY_MOON_CAPTURE_FAST=1')
    if args.battle_audio_fix:
        flags.append('-DNEBBY_MOON_BATTLE_AUDIO_FIX=1')
    flags.append(f'-DNEBBY_MOON_GPU_RESOURCE_QUARANTINE_FRAMES={args.gpu_resource_quarantine_frames}')
    if args.gpu_capture:
        flags.append('-DNEBBY_MOON_GPU_CAPTURE=1')
    if args.render_probe:
        flags.append("-DNEBBY_MOON_RENDER_PROBE=1")
    if args.render_probe_output:
        flags.append("-DNEBBY_MOON_RENDER_PROBE_OUTPUT=1")
    if args.render_stages:
        flags.append('-DNEBBY_MOON_RENDER_STAGES=1')
    if args.disable_outlines:
        flags.append('-DNEBBY_MOON_DISABLE_OUTLINES=1')
    if args.deep_trace:
        flags.append('-DNEBBY_MOON_DEEP_TRACE=1')
    if args.disable_shader_identity_cache:
        flags.append('-DNEBBY_MOON_DISABLE_SHADER_IDENTITY_CACHE=1')
    if args.disable_index_range_cache:
        flags.append('-DNEBBY_MOON_DISABLE_INDEX_RANGE_CACHE=1')
    objects = []
    for name, source in [("main", CRATE / "main.c"), ("audio", CRATE / "audio.c"),
                         ("single_screen", CRATE / "single_screen.c"),
                         ("input", ROOT / "platform/switch/moon/input.c"),
                         ("static_modules", ROOT / "platform/switch/static_modules/static_modules.c"),
                         ("registry", registry)]:
        obj = build / (name + ".o")
        run([cc, *flags, "-Wall", "-c", source, "-o", obj], env, log)
        objects.append(obj)

    camera_link_flags = []
    if args.modern_camera:
        from build_modern_camera import build_camera_objects
        camera_objects, camera_link_flags = build_camera_objects(sdk, env, build, flags, log)
        objects.extend(camera_objects)
    ui_symbols=()
    if args.single_screen:
        from build_single_screen import build_ui_objects
        ui_objects,ui_link_flags,ui_symbols=build_ui_objects(sdk,env,build,flags,log)
        objects.extend(ui_objects)
        camera_link_flags.extend(ui_link_flags)

    elf = (OUT / args.output).with_suffix(".elf")
    nro = OUT / args.output
    run([cxx, "-specs=" + str(sdk / "libnx/switch.specs"), *flags, *objects, str(rust_archive),
         str(OUT / args.archive), *camera_link_flags,
         str(SERVICES / "libctr_native_gsp.a"), str(SERVICES / "libctr_native_memory.a"),
         str(SERVICES / "libctr_native_filesystem.a"),
         str(OUT / args.frontend), str(pica_archive),
         str(OUT / "pica/libnebby_switch_pica_imgui.a"),
         "-L" + str(sdk / "portlibs/switch/lib"), "-ldeko3dd" if args.deko_validation else "-ldeko3d", "-lz",
         "-L" + str(sdk / "libnx/lib"), "-Wl,--gc-sections",
         "-Wl,--start-group", "-lnx", "-lpthread", "-lm", "-lc", "-lstdc++", "-Wl,--end-group",
         "-Wl,-Map=" + str(elf.with_suffix(".map")), "-o", elf], env, log)
    package_nro(sdk, env, log, elf, nro, args.icon)
    if args.modern_camera:
        from verify_camera_link import verify
        (build/'modern-camera-dispatch-verification.json').write_text(
            json.dumps(verify(elf),indent=2)+'\n')
    if args.single_screen:
        (build/'single-screen-dispatch-verification.json').write_text(
            json.dumps(verify(elf,ui_symbols),indent=2)+'\n')
    run([sys.executable, ROOT / "tools/switch/validate_nro.py", nro, "--elf", elf], env, log)
    print(json.dumps(dict(nro=str(nro), bytes=nro.stat().st_size,
                           sha256=hashlib.sha256(nro.read_bytes()).hexdigest(),
                            rust_profile=args.rust_profile, performance=args.performance,
                             render_probe=args.render_probe, render_stages=args.render_stages,
                             render_probe_output=args.render_probe_output,
                             disable_outlines=args.disable_outlines, deep_trace=args.deep_trace,
                             shader_identity_cache=not args.disable_shader_identity_cache,
                             index_range_cache=not args.disable_index_range_cache,
                            diagnostics=args.diagnostics, generated_archive=args.archive,
                           gpu_capture=args.gpu_capture, deko_validation=args.deko_validation,
                           gpu_resource_quarantine=args.gpu_resource_quarantine,
                           gpu_resource_quarantine_frames=args.gpu_resource_quarantine_frames,
                           canonical_moon_depth=args.canonical_moon_depth,
                           audio=args.audio,
                           modern_camera=args.modern_camera,
                            single_screen=args.single_screen,
                            cpu_fast=args.cpu_fast,
                            parallel_pica=args.parallel_pica,
                            scheduler_fast=args.scheduler_fast,
                            live_scheduler=args.live_scheduler,
                            capture_fast=args.capture_fast,
                            battle_audio_fix=args.battle_audio_fix,
                           registry={m: len(n) for m, n in groups}), indent=2))


if __name__ == "__main__":
    main()
