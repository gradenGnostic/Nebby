#!/usr/bin/env python3
"""Nebby's private Pokopia static-recompilation workspace (Linux x86-64).

No game, generated code, keys or runtime binaries are distributed by this script.
prepare imports an existing owned workspace; generate/build then operate locally.
"""
import argparse
import concurrent.futures
import contextlib
import fcntl
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
TITLE_ID = '0400A3A01EE4C000'
DEFAULT = ROOT / 'workspace/pokopia'
ENV = {'TOTK_FPS_LIMIT': '60', 'TOTK_SHADOW': '0',
       'TOTK_AUDIO_OUT_LATENCY_MS': '30', 'TOTK_MIRROR_MB': 'auto'}


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for part in iter(lambda: f.read(4 << 20), b''): h.update(part)
    return h.hexdigest()


def write_json(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix(path.suffix + '.tmp')
    temp.write_text(json.dumps(obj, indent=2) + '\n')
    temp.replace(path)


def load(project):
    p = project / 'project.json'
    if not p.is_file(): raise RuntimeError('Import the existing Pokopia workspace first (prepare --from PATH).')
    meta = json.loads(p.read_text())
    if meta.get('format') != 1 or meta.get('title_id') != TITLE_ID or meta.get('platform') != 'linux-x86_64':
        raise RuntimeError('Unsupported Pokopia workspace identity or format')
    return meta


@contextlib.contextmanager
def lock(project):
    project.mkdir(parents=True, exist_ok=True)
    with (project / '.nebby.lock').open('a') as f:
        try: fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError: raise RuntimeError('Pokopia is already building or running in this workspace.')
        yield f


def verify(project, full=False):
    meta = load(project)
    for name, want in meta['exefs_sha256'].items():
        if digest(project / 'exefs' / name) != want:
            raise RuntimeError('Unsupported or changed ExeFS: ' + name)
    image = project / 'romfs/romfs.bin'
    if image.stat().st_size != meta['romfs_size']: raise RuntimeError('RomFS size mismatch')
    if full and digest(image) != meta['romfs_sha256']: raise RuntimeError('RomFS hash mismatch')
    return meta


def header_hash(project, generated=False):
    source = project / 'source/runtime'
    if generated:
        # Lifted chunks depend on the CPU ABI/helper closure, not unrelated GUI headers.
        pending = [source / 'cpu.h']; seen = set()
        while pending:
            p = pending.pop()
            if p in seen: continue
            seen.add(p)
            for inc in re.findall(r'#include\s+"([^"]+)"', p.read_text()):
                for q in [p.parent / inc, source / inc, project / 'generated' / inc]:
                    if q.is_file(): pending.append(q); break
        paths = sorted(seen)
    else:
        paths = sorted(source.rglob('*.h')) + sorted(source.rglob('*.hpp'))
        paths += list((project / 'build').glob('*.h'))
    h = hashlib.sha256()
    for p in paths:
        h.update(str(p.relative_to(project)).encode()); h.update(p.read_bytes())
    return h.hexdigest()


def flags(project, generated, cpp=False, source=None):
    r = project / 'source/runtime'
    opts = (['-O1', '-Wno-return-type', '-Wno-unused-label', '-fvisibility=hidden'] if generated
            else ['-O2', '-g', '-Wall', '-DRT_NATIVE_TILING=1'])
    opts += ['-fno-strict-aliasing', '-march=x86-64-v3', '-I' + str(r),
             '-I' + str(project / 'generated'), '-I' + str(project / 'build'),
             '-I' + str(project / 'source/toolchain/vma'), '-I' + str(r / 'third_party/imgui')]
    if generated and source is not None:
        from pokopia_optimizations import generated_optimization
        selected=generated_optimization(project,'linux',source)
        if selected: opts=[o for o in opts if o not in ('-O1','-O2','-O3','-Os')]+[selected]
    if cpp: opts += ['-std=c++20', '-I' + str(r / 'third_party/eglantine')]
    return opts


def signature(project, src, generated, headers):
    cpp = src.suffix == '.cpp'
    compiler = 'clang++' if cpp else 'clang'
    return hashlib.sha256(json.dumps([digest(src), headers, compiler,
        flags(project, generated, cpp, src), subprocess.check_output([compiler, '--version'], text=True)]).encode()).hexdigest()


def prepare(project, original):
    if (project / 'project.json').exists(): raise RuntimeError('Workspace already imported; existing files will not be overwritten.')
    original = original.resolve()
    build = original / 'build'
    expected = original / 'pokopia-static-recomp/tools/data/expected-pokopia.json'
    meta = json.loads(expected.read_text())
    if meta['title_id'] != TITLE_ID: raise RuntimeError('Source is not the pinned Pokopia project')
    for name, want in meta['exefs_sha256'].items():
        if digest(original / 'exefs' / name) != want: raise RuntimeError('Source ExeFS identity mismatch: ' + name)
    required = ['dkb-fps-v12', 'evidence/fps60/link.rsp', 'romfs_config.h', 'romfs-index.bin', 'totk_xlate']
    for p in required:
        if not (build / p).is_file(): raise RuntimeError('Missing tested v12 input: ' + p)
    print('Copying private sources, generated cache, game data and isolated profile into Nebby.', flush=True)
    shutil.copytree(original / 'pokopia-static-recomp', project / 'source',
                    ignore=shutil.ignore_patterns('.git', 'build', '.venv', '__pycache__'))
    # Consolidate every tested overlay, in precisely the original build priority.
    for overlay in ['audio-work', 'upstream-work', 'fps60']:
        for p in (build / 'evidence' / overlay / 'runtime').rglob('*'):
            if p.is_file():
                dst = project / 'source/runtime' / p.relative_to(build / 'evidence' / overlay / 'runtime')
                dst.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(p, dst)
    for name in ['exefs', 'romfs', 'generated']: shutil.copytree(original / name, project / name)
    shutil.copytree(build / 'profile-imported', project / 'profiles/default')
    shutil.copytree(build / 'evidence/opus-compat/opus-1.3.1', project / 'deps/opus-1.3.1')
    out = project / 'build'; out.mkdir()
    for name in ['modules.c', 'romfs_config.h', 'romfs-index.bin', 'totk_xlate', 'totk_xlate.id', 'libSDL3.so.0']:
        shutil.copy2(build / name, out / name)
    # Bake local paths into newly compiled module glue, never into the imported cache.
    glue = (out / 'modules.c').read_text()
    for key in ['exefs', 'romfs', 'profile']:
        value = str(project / ('profiles/default' if key == 'profile' else key))
        glue = re.sub(r'const char rt_default_' + key + r'\[\] = .*?;',
                      lambda m: 'const char rt_default_' + key + '[] = ' + json.dumps(value) + ';', glue)
    (out / 'modules.c').write_text(glue)
    if (build / 'shader-cache').is_dir(): shutil.copytree(build / 'shader-cache', out / 'shader-cache')
    recipes = []
    # The tested executable's link recipe identifies the exact runtime selection.
    for obj in map(Path, shlex.split((build / 'evidence/fps60/link.rsp').read_text())):
        if obj.parent.name in ['main', 'sdk', 'subsdk0']:
            rel = 'generated/' + obj.parent.name + '/' + obj.stem + '.c'
            dest = out / 'obj' / obj.parent.name / obj.name
            dest.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(obj, dest)
            recipes.append({'source': rel, 'object': str(dest.relative_to(project)), 'generated': True})
        else:
            name = obj.stem
            if name == 'modules': src = out / 'modules.c'
            elif name == 'linux': src = project / 'source/runtime/platform/linux.c'
            else:
                matches = [p for p in (project / 'source/runtime').rglob(name + '.*') if p.suffix in ['.c', '.cpp']]
                if len(matches) != 1: raise RuntimeError('Ambiguous runtime source: ' + name)
                src = matches[0]
            recipes.append({'source': str(src.relative_to(project)), 'object': 'build/obj/runtime/' + name + '.o', 'generated': False})
    index = json.loads((project / 'romfs/index.json').read_text())
    meta.update(romfs_size=index['romfs_size'], romfs_sha256=index['romfs_sha256'], recipes=recipes,
                format=1, runtime='Pokopia static v12', platform='linux-x86_64')
    write_json(project / 'project.json', meta)
    write_json(project / 'generation.json', {'generator_sha256': tree_hash(project / 'source/recomp'),
                                           'exefs_sha256': meta['exefs_sha256']})
    # Reuse only the known working generated-object cache; runtime is rebuilt locally.
    headers = header_hash(project, True)
    for recipe in recipes:
        if recipe['generated']:
            src = project / recipe['source']; obj = project / recipe['object']
            write_json(obj.with_suffix('.json'), {'signature': signature(project, src, True, headers),
                                                'sha256': digest(obj), 'provenance': 'imported tested v12 object'})
    verify(project, full=True)
    print('Imported owned Pokopia 2.0.1a; originals preserved. Build next.', flush=True)


def generate(project, jobs):
    verify(project)
    python = project / '.venv/bin/python'
    if not python.is_file(): raise RuntimeError('Create workspace .venv and install numpy + lz4; see docs/POKOPIA.md')
    subprocess.run([str(python), str(project / 'source/recomp/gen.py'), '--exefs', str(project / 'exefs'),
                    '--out', str(project / 'generated'), '--jobs', str(jobs)], cwd=project / 'source', check=True)
    write_json(project / 'generation.json', {'generator_sha256': tree_hash(project / 'source/recomp'),
                                           'exefs_sha256': load(project)['exefs_sha256']})


def tree_hash(root):
    h = hashlib.sha256()
    for p in sorted(root.rglob('*.py')):
        h.update(str(p.relative_to(root)).encode()); h.update(p.read_bytes())
    return h.hexdigest()


def build(project, jobs, full=False):
    meta = verify(project)
    if not (project / 'generated/layout.json').is_file(): generate(project, jobs)
    if (project / 'generation.json').is_file():
        old = json.loads((project / 'generation.json').read_text())
        if old['generator_sha256'] != tree_hash(project / 'source/recomp'): generate(project, jobs)
    opus = project / 'deps/opus-build'; lib = opus / '.libs/libopus.a'
    if not lib.is_file():
        opus.mkdir(parents=True, exist_ok=True)
        subprocess.run(['../opus-1.3.1/configure', '--disable-shared', '--enable-static',
                        '--disable-extra-programs', '--disable-doc'], cwd=opus, check=True)
        subprocess.run(['make', '-j' + str(jobs)], cwd=opus, check=True)
    gh, rh = header_hash(project, True), header_hash(project)
    recipes = [r for r in meta['recipes'] if not r['generated']]
    for module in json.loads((project / 'generated/layout.json').read_text()):
        for src in sorted((project / 'generated' / module['name']).glob('*.c')):
            recipes.append({'source': str(src.relative_to(project)),
                'object': 'build/obj/' + module['name'] + '/' + src.stem + '.o', 'generated': True})
    def compile_one(r):
        src, obj = project / r['source'], project / r['object']
        sig = signature(project, src, r['generated'], gh if r['generated'] else rh)
        stamp = obj.with_suffix('.json')
        prior = json.loads(stamp.read_text()) if stamp.is_file() else {}
        if not full and obj.is_file() and prior.get('signature') == sig and prior.get('sha256') == digest(obj): return False
        obj.parent.mkdir(parents=True, exist_ok=True)
        temp = obj.with_suffix('.tmp.o'); cpp = src.suffix == '.cpp'
        print('COMPILE ' + r['source'], flush=True)
        subprocess.run(['clang++' if cpp else 'clang', *flags(project, r['generated'], cpp, src),
                        '-c', str(src), '-o', str(temp)], cwd=project / 'source', check=True)
        temp.replace(obj); write_json(stamp, {'signature': sig, 'sha256': digest(obj)})
        return True
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        changed = sum(pool.map(compile_one, recipes))
    objects = [project / r['object'] for r in recipes]
    exe = project / 'build/pokopia'; rsp = project / 'build/link.rsp'
    rsp.write_text('\n'.join('"' + str(p) + '"' for p in objects))
    if changed or not exe.is_file() or lib.stat().st_mtime_ns > exe.stat().st_mtime_ns:
        temp = exe.with_suffix('.new')
        print('LINK Pokopia', flush=True)
        subprocess.run(['clang', '-no-pie', '-Wl,-z,noexecstack', '-Wl,-rpath,$ORIGIN', '@' + str(rsp),
                        '-lvulkan', '-lSDL3', str(lib), '-lzstd', '-l:libstdc++.a', '-lm', '-lpthread', '-ldl',
                        '-o', str(temp)], cwd=project / 'source', check=True)
        temp.replace(exe)
    print(f'Build ready: {exe} ({changed} objects compiled)', flush=True)


def register(project, data_root):
    meta = load(project)
    path = data_root / 'configs/library.json'
    library = json.loads(path.read_text()) if path.is_file() else {'games': {}}
    previous = library.setdefault('games', {}).get(TITLE_ID, {})
    library['games'][TITLE_ID] = {'title_id': TITLE_ID, 'content_path': str(project),
        'region': 'Switch 2', 'revision': meta['display_version'],
        'code_sha256': meta['exefs_sha256']['main'], 'last_played': previous.get('last_played')}
    write_json(path, library)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--project', type=Path, default=DEFAULT)
    p.add_argument('--jobs', type=int, default=2)
    p.add_argument('--data-root', type=Path, default=ROOT / 'data')
    p.add_argument('action', choices=['prepare', 'status', 'verify', 'generate', 'build', 'launch', 'report'])
    p.add_argument('--from', dest='original', type=Path)
    p.add_argument('--full', action='store_true')
    p.add_argument('--regenerate', action='store_true')
    p.add_argument('--low-end', action='store_true', help='apply the low-end performance profile')
    p.add_argument('--no-shadows', action='store_true', help='disable dynamic cast shadows')
    p.add_argument('--log', type=Path, help='runtime log for report export')
    p.add_argument('--report-out', type=Path)
    p.add_argument('--steady-after', type=float, default=30)
    args, extra = p.parse_known_args()
    if extra and args.action != 'launch': p.error('unexpected arguments: ' + ' '.join(extra))
    if args.action == 'report':
        if not args.log: p.error('report requires --log')
        from pokopia_perf import parse_report
        report=parse_report(args.log.read_text(),args.steady_after)
        if args.report_out: write_json(args.report_out,report)
        else: print(json.dumps(report,indent=2))
        return
    project = args.project.resolve()
    if args.jobs < 1: p.error('--jobs must be positive')
    if platform.system() != 'Linux' or platform.machine() != 'x86_64':
        p.error('Pokopia currently requires Linux x86_64; Android is not implemented.')
    with lock(project) as lock_file:
        if args.action == 'prepare':
            if not args.original: p.error('prepare needs --from OWNED_WORKSPACE')
            prepare(project, args.original)
            register(project, args.data_root)
        elif args.action in ['status', 'verify']:
            meta = verify(project, args.full)
            print(json.dumps({'title_id': TITLE_ID, 'version': meta['display_version'],
                'project': str(project), 'built': (project / 'build/pokopia').is_file()}, indent=2))
        elif args.action == 'generate': generate(project, args.jobs)
        elif args.action == 'build':
            if args.regenerate: generate(project, args.jobs)
            build(project, args.jobs, args.full)
            register(project, args.data_root)
        else:
            verify(project)
            exe = project / 'build/pokopia'
            if not exe.is_file(): raise RuntimeError('Build Pokopia before launching')
            env = dict(os.environ)
            # Never inherit Nebby's bundled C++/SDL libraries into this runtime.
            env['LD_LIBRARY_PATH'] = str(exe.parent)
            for key, value in ENV.items(): env.setdefault(key, value)
            if args.low_end:
                # The runtime owns the low-end defaults (mip bias, anisotropy,
                # pressure, 75% render scale, pad rate). Only force the profile
                # bit here, so an explicit totk.ini or environment sub-setting
                # still wins instead of being shadowed by a launcher env var.
                env['TOTK_LOW_END'] = '1'
            if args.no_shadows: env['TOTK_NO_SHADOWS'] = '1'
            extra = extra[1:] if extra[:1] == ['--'] else extra
            cmd = [str(exe), '--exefs', str(project / 'exefs'), '--romfs', str(project / 'romfs'),
                   '--profile', str(project / 'profiles/default'), *extra]
            # Keep the lock across exec: Nebby owns the actual game PID, so
            # termination and exit status propagate without an orphan wrapper.
            os.set_inheritable(lock_file.fileno(), True)
            os.chdir(exe.parent)
            os.execve(str(exe), cmd, env)


if __name__ == '__main__':
    try: main()
    except (RuntimeError, OSError, subprocess.CalledProcessError) as e:
        print('Pokopia: ' + str(e), file=sys.stderr); sys.exit(1)
