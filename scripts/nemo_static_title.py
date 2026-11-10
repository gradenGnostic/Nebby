"""Validate an offline-built title bundle without loading code or compiling it."""
import hashlib
import json
from pathlib import Path
import platform
import struct

MODULES = ['rtld', 'main', *[f'subsdk{i}' for i in range(10)], 'sdk']


def native_cpu_features():
    try:
        rows=[set(line.split(':',1)[1].split()) for line in Path('/proc/cpuinfo').read_text().splitlines()
              if line.startswith('flags') and ':' in line]
    except OSError as error:
        raise ValueError('Cannot verify this build\'s required CPU features') from error
    if not rows:
        raise ValueError('Cannot verify this build\'s required CPU features')
    return set.intersection(*rows)


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def validate(manifest_path, exefs):
    manifest_path, exefs = Path(manifest_path).resolve(strict=True), Path(exefs).resolve(strict=True)
    manifest = json.loads(manifest_path.read_text())
    if (not isinstance(manifest, dict) or manifest.get('format') != 1
            or manifest.get('backend') != 'wonder-static'):
        raise ValueError('Expected an offline-built strict static title manifest')
    modules = manifest.get('modules', {})
    if not isinstance(modules, dict) or not isinstance(manifest.get('library'), str):
        raise ValueError('Invalid static title manifest fields')
    actual = {name for name in MODULES if (exefs / name).is_file()}
    if 'main' not in actual or set(modules) != actual:
        raise ValueError('Static bundle must match every executable module; rebuild offline')
    for name, identity in modules.items():
        if not isinstance(identity, dict) or any(
                not isinstance(identity.get(key), str) or len(identity[key]) != 64
                for key in ('build_id', 'sha256')):
            raise ValueError(f'Invalid static module identity: {name}')
        path = exefs / name
        if not path.resolve(strict=True).is_relative_to(exefs):
            raise ValueError('Static module input escapes ExeFS')
        with path.open('rb') as stream:
            header = stream.read(0x60)
        if (len(header) != 0x60 or header[:4] != b'NSO0'
                or header[64:96].hex() != identity['build_id']
                or digest(path) != identity['sha256']):
            raise ValueError(f'Static module changed: {name}; rebuild offline')
    library = Path(manifest['library']).resolve(strict=True)
    if not library.is_file() or digest(library) != manifest['library_sha256']:
        raise ValueError('Precompiled static library changed; rebuild offline')
    with library.open('rb') as stream:
        header = stream.read(20)
        if len(header) < 20 or header[:4] != b'\x7fELF':
            raise ValueError('Static library is not a native ELF artifact')
    machine = {'x86_64': 62, 'amd64': 62, 'aarch64': 183, 'arm64': 183}.get(platform.machine().lower())
    required=manifest.get('required_cpu_features',[])
    if not isinstance(required,list) or any(not isinstance(f,str) or f not in ('avx','fma') for f in required):
        raise ValueError('Invalid required CPU feature declaration')
    if required and (machine!=62 or not set(required)<=native_cpu_features()):
        raise ValueError('Host CPU lacks required native features; select the generic static build')
    if (header[4:6] != b'\x02\x01' or machine is None
            or struct.unpack_from('<H', header, 18)[0] != machine):
        raise ValueError('Static library architecture does not match this host')
    return library
