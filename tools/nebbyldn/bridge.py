#!/usr/bin/env python3
"""NebbyLDN headless host bridge.

This is the process between the ESP32 radio and the recompiled game:
  * the ESP32 owns the access point and the 169.254.N.0/24 TAP data plane;
  * the game's ldn:u HLE owns the ldn_mitm control server on port 11452;
  * this bridge mirrors the game's session to the radio and seats retail stations in the game.

It deliberately does not implement Pia or any game protocol.  The game's own Pia packets cross
the TAP unchanged.  PokéLDN (AGPL-3.0) is the radio/firmware implementation; this file is Nebby's
small integration layer and is kept as a separate process so the launcher is not linked to it.
"""
from __future__ import annotations

import argparse
import json
import os
import socket
import struct
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent
POKELDN = ROOT.parent.parent / "research" / "nebbyldn" / "pokeldn"
LDN = POKELDN / "vendor" / "LDN"


def _paths():
    for p in (str(POKELDN), str(LDN)):
        if p not in sys.path:
            sys.path.insert(0, p)


MAGIC = 0x11451400
NETWORK_INFO_SIZE = 0x480
NODE_INFO_SIZE = 0x40
PORT = 11452
SCAN = 0
SCAN_RESP = 1
CONNECT = 2
SYNC = 3


def header(kind: int, payload: bytes) -> bytes:
    return struct.pack("<IBBHHH", MAGIC, kind, 0, len(payload), len(payload), 0) + payload


def parse_packet(data: bytes):
    if len(data) < 12:
        raise ValueError("short ldn_mitm packet")
    magic, kind, comp, length, declared, _ = struct.unpack_from("<IBBHHH", data)
    if magic != MAGIC or comp:
        raise ValueError("foreign or compressed ldn_mitm packet")
    if 12 + length > len(data):
        raise ValueError("truncated ldn_mitm packet")
    return kind, data[12:12 + length]


def parse_network(info: bytes) -> dict:
    if len(info) < NETWORK_INFO_SIZE:
        raise ValueError("short NetworkInfo")
    lcid = struct.unpack_from("<Q", info, 0x00)[0]
    scene = struct.unpack_from("<H", info, 0x0A)[0]
    session = bytes(info[0x10:0x20])
    count = info[0x67]
    max_count = info[0x66]
    adsize = struct.unpack_from("<H", info, 0x26A)[0]
    adv = bytes(info[0x26C:0x26C + min(adsize, 0x180)])
    nodes = []
    for i in range(min(count, 8)):
        off = 0x68 + i * NODE_INFO_SIZE
        if off + NODE_INFO_SIZE > len(info):
            break
        ip = socket.inet_ntoa(bytes(info[off:off + 4]))
        mac = bytes(info[off + 4:off + 10])
        name = bytes(info[off + 12:off + 45]).split(b"\0", 1)[0].decode("utf-8", "replace")
        version = struct.unpack_from("<h", info, off + 0x2E)[0]
        nodes.append({"index": i, "ip": ip, "mac": mac, "name": name, "version": version,
                      "connected": bool(info[off + 0x0B])})
    return {"lcid": lcid, "scene": scene, "session": session, "count": count,
            "max": max_count, "advertise": adv, "nodes": nodes}


def node_info(node: dict) -> bytes:
    out = bytearray(NODE_INFO_SIZE)
    out[0:4] = socket.inet_aton(node["ip"])
    out[4:10] = node["mac"]
    out[0x0A] = node["index"] & 0xFF
    out[0x0B] = 1
    name = node.get("name", "Switch").encode("utf-8", "replace")[:32]
    out[0x0C:0x0C + len(name)] = name
    struct.pack_into("<h", out, 0x2E, int(node.get("version", 88)) & 0x7FFF)
    return bytes(out)


def scan_game(ip: str, timeout: float = 1.0) -> dict | None:
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.bind(("127.0.0.1", 0))
            s.settimeout(timeout)
            s.sendto(header(SCAN, b""), (ip, PORT))
            while True:
                data, _ = s.recvfrom(4096)
                kind, payload = parse_packet(data)
                if kind == SCAN_RESP:
                    return parse_network(payload)
    except (OSError, ValueError):
        return None


class GameSeat:
    """One retail station held open against the game's ldn_mitm server."""
    def __init__(self, ip: str, node: dict, log=print):
        self.ip = ip
        self.node = node
        self.log = log
        self.sock: socket.socket | None = None
        self.thread: threading.Thread | None = None

    def start(self):
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def _run(self):
        try:
            s = socket.create_connection((self.ip, PORT), timeout=3)
            s.settimeout(None)
            s.sendall(header(CONNECT, node_info(self.node)))
            self.sock = s
            self.log(f"[ldn] seated {self.node['name']} {self.node['ip']} in the game")
            while s.recv(4096):
                pass
        except OSError as e:
            self.log(f"[ldn] seat {self.node.get('name')} failed: {e}")
        finally:
            if self.sock:
                try: self.sock.close()
                except OSError: pass
            self.sock = None
            self.log(f"[ldn] seat {self.node.get('name')} closed")

    def stop(self):
        if self.sock:
            try: self.sock.close()
            except OSError: pass


class Bridge:
    def __init__(self, args):
        self.args = args
        self.transport = None
        self.seats: dict[int, GameSeat] = {}
        self.session = None
        self.stop = threading.Event()
        self.ready = threading.Event()
        self.lock = threading.Lock()

    def log(self, message: str):
        print(message, flush=True)

    def start(self):
        os.environ["POKELDN_RADIO"] = f"esp32:{self.args.port}"
        os.environ["POKELDN_L2"] = "tap"
        from pokeldn.ldn import transport
        from pokeldn import sv
        self.transport = transport.HostTransport(
            app_data=b"", password=sv.PASSPHRASE, nickname="Nebby",
            keys_path=self.args.keys, local_comm_id=self.args.lcid,
            scene_id=self.args.scene, app_version=88, max_participants=4,
            ifname=self.args.ifname, ap_ifname="ldn", mon_ifname="ldn-mon",
            phyname="esp32", protocol=1, platform=sv.PLATFORM,
            log=self.log,
        )
        self.transport.start(timeout=self.args.start_timeout, attempts=1)
        # The kernel TAP is the data plane.  HostTransport also binds a Pia UDP socket on 12345
        # for its synthetic host applications; that socket conflicts with the recompiled game's
        # Pia bind and makes Union Circle fail immediately after CreateNetwork.  We do not use
        # HostTransport.send/recv here, so close those helpers and leave the port to the game.
        for attr in ("_tx", "_rx"):
            sock = getattr(self.transport, attr, None)
            if sock is not None:
                try: sock.close()
                except OSError: pass
                setattr(self.transport, attr, None)
        ip = self.transport.our_ip
        self.log(f"[ldn] AP ready at {ip} on {self.transport.iface}; game control port {PORT}; session {self.transport.ssid.hex() if self.transport.ssid else '?'}")
        self.ready.set()
        if self.args.ready_file:
            Path(self.args.ready_file).write_text(json.dumps({
                "ip": ip, "ifname": self.transport.iface, "port": PORT,
                "ssid": self.transport.ssid.hex() if self.transport.ssid else "",
            }))
        return ip

    def _apply_game(self, game: dict):
        """Copy the game's hosted session to the AP, exactly as LDN Bridge's publish()."""
        tr = self.transport
        if not tr or not getattr(tr, "_network", None):
            return
        net = tr._network
        info = net.info()
        # The game is given the bridge's initial session id in NEBBY_LDN_SESSION, so the AP's
        # beacon/SSID/keys never change mid-session.  Changing the SSID after the ESP32 AP is up
        # leaves retail consoles associating to the old beacon/keys; this was the discovery failure.
        if bytes(info.ssid) != game["session"]:
            self.log(f"[ldn] WARNING: game session {game['session'].hex()} != AP session {bytes(info.ssid).hex()}")
        info.scene_id = game["scene"]
        info.max_participants = game["max"]
        net.participant().name = game["nodes"][0].get("name", "Nebby").encode()[:32] if game["nodes"] else b"Nebby"
        net.participant().app_version = game["nodes"][0].get("version", 88) if game["nodes"] else 88
        tr.set_application_data(game["advertise"])
        if hasattr(net, "set_accept_policy"):
            import ldn
            net.set_accept_policy(ldn.ACCEPT_ALL)

    def _drop_game(self):
        tr = self.transport
        if not tr:
            return
        tr.set_application_data(b"")
        if getattr(tr, "_network", None) and hasattr(tr._network, "set_accept_policy"):
            import ldn
            tr._network.set_accept_policy(ldn.ACCEPT_NONE)

    def _sync_seats(self, game: dict):
        live = {n["index"]: n for n in game["nodes"] if n["index"] > 0 and n["connected"]}
        with self.lock:
            for index, seat in list(self.seats.items()):
                if index not in live:
                    seat.stop()
                    del self.seats[index]
            for index, n in live.items():
                if index not in self.seats:
                    seat = GameSeat(self.transport.our_ip, n, self.log)
                    self.seats[index] = seat
                    seat.start()

    def run(self):
        self.start()
        last_beat = time.monotonic()
        while not self.stop.is_set():
            if self.args.heartbeat:
                try:
                    mtime = Path(self.args.heartbeat).stat().st_mtime
                    if time.time() - mtime > 4.0:
                        self.log("[ldn] launcher heartbeat lost; stopping the radio")
                        break
                except OSError:
                    self.log("[ldn] launcher heartbeat removed; stopping the radio")
                    break
            game = scan_game(self.transport.our_ip, 0.8)
            if game:
                if game != self.session:
                    self.session = game
                    self.log(f"[ldn] game hosting: lcid=0x{game['lcid']:016x} scene={game['scene']} "
                             f"session={game['session'].hex()} adv={len(game['advertise'])}B")
                self._apply_game(game)
                self._sync_seats(game)
            else:
                if self.session is not None:
                    self.log("[ldn] game stopped hosting; hiding the radio session")
                    self.session = None
                    self._drop_game()
                for seat in self.seats.values():
                    seat.stop()
                self.seats.clear()
            self.stop.wait(0.25)

    def close(self):
        self.stop.set()
        for seat in self.seats.values():
            seat.stop()
        if self.transport:
            self.transport.stop()


def main(argv=None):
    p = argparse.ArgumentParser()
    p.add_argument("--port", default=os.environ.get("NEBBY_LDN_SERIAL", "/dev/ttyACM0"))
    p.add_argument("--keys", default=os.environ.get("NEBBY_LDN_KEYS", "/home/granddijay/.local/share/eden/keys/prod.keys"))
    p.add_argument("--game", choices=("violet", "scarlet"), default="violet")
    p.add_argument("--lcid", type=lambda x: int(x, 0), default=None)
    p.add_argument("--scene", type=lambda x: int(x, 0), default=5)
    p.add_argument("--ifname", default="ldn-tap")
    p.add_argument("--start-timeout", type=float, default=20)
    p.add_argument("--ready-file")
    p.add_argument("--heartbeat", help="exit if the launcher stops refreshing this file")
    args = p.parse_args(argv)
    _paths()
    from pokeldn import sv
    if args.lcid is None:
        # Both retail Scarlet and Violet advertise Scarlet's local communication id.  Keeping
        # Nebby's Violet title id here makes a retail Violet/Switch 2 invisible to the AP, even
        # though the Pia game data is correct.
        args.lcid = sv.COMM_ID_SCARLET
    bridge = Bridge(args)
    try:
        bridge.run()
    except KeyboardInterrupt:
        pass
    except Exception as e:
        print(f"[ldn] bridge failed: {type(e).__name__}: {e}", file=sys.stderr, flush=True)
        return 1
    finally:
        bridge.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
