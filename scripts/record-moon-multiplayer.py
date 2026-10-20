#!/usr/bin/env python3
"""Launch two isolated Moon clients and a loopback presence relay for recording."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / 'workspace'
NATIVE = WORK / 'static-recomp-work'


def room_hash(room):
    value = 0xcbf29ce484222325
    for byte in room.encode():
        value = ((value ^ byte) * 0x100000001b3) & ((1 << 64) - 1)
    return value.to_bytes(8, 'little')


def relay(port, room):
    """Forward original packets between exactly two local clients."""
    expected = room_hash(room)
    peers = {}
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1', port))
        sock.settimeout(0.5)
        print(f'READY {sock.getsockname()[1]}', flush=True)
        while True:
            try:
                data, sender = sock.recvfrom(2048)
            except socket.timeout:
                continue
            if (len(data) < 32 or data[:5] != b'NBMP\x02'
                    or data[6:8] != b'\x04\x00' or data[5] >= 4
                    or data[8:16] != expected or data[28:32] != bytes(4)):
                continue
            now = time.monotonic()
            peers = {peer: seen for peer, seen in peers.items() if now - seen < 10}
            if sender not in peers and len(peers) >= 2:
                continue
            peers[sender] = now
            for peer in peers:
                if peer != sender:
                    sock.sendto(data, peer)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game', type=Path, default=ROOT / 'data/android-imports/moon-k01e.cxi')
    parser.add_argument('--runtime', type=Path, default=NATIVE / 'native-renderer/moon-presence-target/release/pokemoon-native')
    parser.add_argument('--save-root', type=Path, default=ROOT / 'data/profiles/alola/saves')
    parser.add_argument('--port', type=int, default=0, help='Relay UDP port; default chooses a free port')
    parser.add_argument('--room', default='moon-recording')
    parser.add_argument('--width', type=int, default=800)
    parser.add_argument('--height', type=int, default=480)
    parser.add_argument('--dry-run', action='store_true', help='Check prerequisites without launching or copying saves')
    parser.add_argument('--server-only', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    if not 0 <= args.port <= 65535 or min(args.width, args.height) < 1:
        parser.error('Invalid port or window size')
    if args.server_only:
        relay(args.port, args.room)
        return 0
    args.game = args.game.resolve()
    args.runtime = args.runtime.resolve()
    args.save_root = args.save_root.resolve()
    title = NATIVE / 'nativeization/remove-zakuro/titles/moon.json'
    gsp = NATIVE / 'nativeization/stage1-gsp/build/libctr_native_gsp.so'
    fs = NATIVE / 'native-filesystem/build-bridge/libctr_native_filesystem.so'
    frontend = NATIVE / 'native-renderer/build-sdk/libmoon_triaevum_frontend_native.so'
    save = args.save_root / 'savedata/0004000000175E00/main'
    for path in (args.runtime, args.game, title, gsp, fs, frontend, save):
        if not path.is_file():
            parser.error(f'Missing prerequisite: {path}')
    caps = subprocess.check_output([str(args.runtime), '--capabilities'], text=True, timeout=10).splitlines()
    if not {'presence=true', 'presence_protocol=2'}.issubset(caps):
        parser.error('Runtime needs Moon presence protocol 2')
    source_hash = hashlib.sha256(save.read_bytes()).hexdigest()
    if args.dry_run:
        print(f'Ready: two clients + relay. Save: {save}\nSHA256: {source_hash}')
        return 0
    stamp = datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    session = ROOT / 'data/multiplayer-recordings' / stamp
    session.mkdir(parents=True)
    children, logs = [], []
    metadata = {'source_save': str(save), 'source_sha256': source_hash, 'clients': []}
    try:
        # Copy before launching either client. Never pass the original save root to a game.
        for number in (1, 2):
            destination = session / f'player{number}/saves'
            shutil.copytree(args.save_root, destination)
            copied = destination / 'savedata/0004000000175E00/main'
            if hashlib.sha256(copied.read_bytes()).hexdigest() != source_hash:
                raise RuntimeError('Save changed during copy; close other Moon clients and retry')
        server_log = (session / 'server.log').open('w')
        logs.append(server_log)
        server = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), '--server-only',
                                   '--port', str(args.port), '--room', args.room],
                                  stdout=subprocess.PIPE, stderr=server_log, text=True)
        children.append(server)
        ready = server.stdout.readline().strip()
        if not ready.startswith('READY '):
            raise RuntimeError(f'Relay failed to start. See {session / "server.log"}')
        port = int(ready.split()[1])
        metadata['server_pid'] = server.pid
        metadata['relay'] = f'127.0.0.1:{port}'
        for number in (1, 2):
            env = os.environ.copy()
            env.update({
                'POKEMOON_RENDERER': 'triaevum', 'POKEMOON_FILESYSTEM': 'native-strict',
                'POKEMOON_NATIVE_FS_ROOT': str(session / f'player{number}/saves'),
                'POKEMOON_NATIVE_FS_LIB': str(fs), 'POKEMOON_TRIAEVUM_FRONTEND_LIB': str(frontend),
                'NEBBY_PRESENCE_ENABLED': '1', 'NEBBY_PRESENCE_ROLE': 'join',
                'NEBBY_PRESENCE_BIND': '127.0.0.1:0', 'NEBBY_PRESENCE_PEER': f'127.0.0.1:{port}',
                'NEBBY_PRESENCE_ROOM': args.room, 'NEBBY_TRAINER_ENABLED': '0',
                'NEBBY_MODERN_CAMERA_FOLLOW_PROBE': '0', 'NEBBY_REMOTE_INPUT': '0',
                'POKEMOON_WINDOW_WIDTH': str(args.width), 'POKEMOON_WINDOW_HEIGHT': str(args.height),
                'POKEMON3DS_WINDOW_TITLE': f'Nebby Moon - Player {number}',
                'TRIAEVUM_PICA_RESOLUTION_SCALE': '1', 'TRIAEVUM_NRI_SCANOUT': '0',
                'TRIAEVUM_DUAL_SCREEN_SCANOUT': '1', 'RUST_LOG': 'warn',
            })
            if env.get('DISPLAY'):
                env['SDL_VIDEODRIVER'] = 'x11'
            log = (session / f'player{number}.log').open('w')
            logs.append(log)
            process = subprocess.Popen([str(args.runtime), str(args.game), str(title), str(gsp)],
                                       cwd=WORK, env=env, stdout=log, stderr=subprocess.STDOUT)
            children.append(process)
            metadata['clients'].append({'player': number, 'pid': process.pid})
        (session / 'session.json').write_text(json.dumps(metadata, indent=2) + '\n')
        print(f'Two clients + server running. Saves/logs: {session}', flush=True)
        print('Click each window. X = A/Continue, Z = B, I/J/K/L = move. Load both into the same area.')
        print('Gamepads may control both clients. Ctrl-C here stops all three. Original save stays untouched.', flush=True)
        pending = {1, 2}
        deadline = time.monotonic() + 45
        while all(child.poll() is None for child in children):
            if pending and shutil.which('xdotool') and os.environ.get('DISPLAY') and time.monotonic() < deadline:
                for number in list(pending):
                    found = subprocess.run(['xdotool', 'search', '--onlyvisible', '--name',
                                            f'^Nebby Moon - Player {number}$'], capture_output=True, text=True)
                    for window in found.stdout.split():
                        subprocess.run(['xdotool', 'windowmove', window, str((number - 1) * (args.width + 10)), '50'],
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                        pending.discard(number)
            time.sleep(0.5)
        failed = [child.returncode for child in children if child.poll() not in (None, 0)]
        if failed:
            print(f'A process exited with {failed}; see logs in {session}', file=sys.stderr)
            return 1
        return 0
    finally:
        for child in reversed(children):
            if child.poll() is None:
                child.terminate()
        for child in reversed(children):
            try:
                child.wait(timeout=5)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()
        for log in logs:
            log.close()
        if children:
            metadata['stopped'] = datetime.datetime.now().isoformat()
            (session / 'session.json').write_text(json.dumps(metadata, indent=2) + '\n')


if __name__ == '__main__':
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print('\nStopped.')
        sys.exit(130)
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        print(f'Error: {error}', file=sys.stderr)
        sys.exit(1)
