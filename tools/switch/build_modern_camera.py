"""Link existing Moon EUR v1.0 semantic camera mod without editing guest code.

All generated calls use the ABI dispatcher; entries.o references these symbols
as undefined references. GNU --wrap redirects each entry/continuation to the
adapter, whose real_* call resumes the exact original generated body.
"""
from pathlib import Path
import hashlib
import json
from build_moon import ROOT, OUT, DEFAULT_CODE, run

CAMERA_SYMBOLS = (
    'f_0040D03C', 'f_004A3CF4', 'f_004A5674', 'f_0036C140',
    'm040_f_0006FC94', 'm040_f_0005BCD0', 'm040_f_00035DEC',
    'f_0040D2F8', 'm040_f_000338B0',
)


def build_camera_objects(sdk, env, build, flags, log):
    # Validate the archived header/source contract rather than choosing an
    # arbitrary title/revision's generated ABI. No guest source regeneration.
    manifest=json.loads((OUT/'moon-build-manifest.json').read_text())
    code=Path(manifest['generated_code_directory'])
    if code.resolve()!=DEFAULT_CODE.resolve() or manifest.get('abi')!=4:
        raise RuntimeError('Modern camera only supports the pinned Moon EUR v1.0 ABI-4 generated code')
    headers=hashlib.sha256()
    for header in sorted(code.glob('*.h')):headers.update(header.read_bytes())
    if headers.hexdigest()!=manifest['generated_headers_sha256']:
        raise RuntimeError('Generated camera ABI header differs from guest archive build')
    with (OUT/'librecomp_moon_switch_o2.a').open('rb') as archive:
        if hashlib.file_digest(archive,'sha256').hexdigest()!=manifest['archive_sha256']:
            raise RuntimeError('Pinned Moon guest O2 archive differs from its ABI/source manifest')
    sources=[ROOT/'mods/modern-camera/adapters/moon/camera_probe.c',
             ROOT/'mods/modern-camera/core/modern_camera.c']
    objects=[]
    for source in sources:
        obj=build/(source.stem+'.o')
        run([sdk/'devkitA64/bin/aarch64-none-elf-gcc',*flags,'-I'+str(code),
             '-Wall','-Wextra','-c',source,'-o',obj],env,log)
        objects.append(obj)
    (build/'modern-camera-manifest.json').write_text(json.dumps({
        'adapter':'existing Moon EUR v1.0 semantic adapter, unmodified',
        'symbols':list(CAMERA_SYMBOLS),'controls':{'right_stick':'orbit','stick_r':'recenter'},
        'sources':{str(s.relative_to(ROOT)):hashlib.sha256(s.read_bytes()).hexdigest() for s in sources},
        'guest_archive_sha256':manifest['archive_sha256'],
        'generated_headers_sha256':headers.hexdigest(),
    },indent=2)+'\n')
    return objects,['-Wl,--wrap='+symbol for symbol in CAMERA_SYMBOLS]
