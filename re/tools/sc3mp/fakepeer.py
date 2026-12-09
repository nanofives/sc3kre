"""fakepeer.py - a small sc3mp protocol v1 peer in Python (stream mpnet, 2026-12-03).

Speaks the frames of re/harness/src/sc3mp_int.h, so the session layer of sc3mp.dll can be driven without a second
game. Frame: u32 payload length | u16 type | u16 flags | payload, little-endian.

  py -3.12 re/tools/sc3mp/fakepeer.py guest --port 30300 --name Bot --manifest <file> [behaviour options]
  py -3.12 re/tools/sc3mp/fakepeer.py host  --port 30300 --name Bot --city <file.sc3> [--manifest <file>]

guest behaviours:
  --manifest F       manifest text to send in HELLO (a game writes its own with the control line "manifest",
                     sc3mp_manifest_<pid>.txt). Without it the HELLO carries an empty manifest (the host rejects it).
  --edit "KEY=VAL"   change or add one manifest line before sending (e.g. "file SC3OVERSCROLL.DLL=00..").
  --drop "KEY"       remove one manifest line (e.g. "file SC3BIGCITY.DLL").
  --chat TEXT        send one chat line after WELCOME.
  --save PATH        write the received city there.
  --ready            answer READY(1) when the city has arrived (default on; --no-ready to stay silent).
  --die-after-bytes N  close the socket abruptly once N city bytes have arrived (killed mid-transfer).
  --no-pong          do not answer PINGs (the host's timeout should drop us).
  --stay S           seconds to stay connected after START (default 3), then send BYE.
  --proto N          protocol version in HELLO (default 2: sc3mp protocol 2 since stream mpforce, 2026-12-09).
Exit code: 0 = the flow ended as the options asked, 2 = rejected (reason printed), 1 = other failure.
Every event prints one line "[fakepeer +t] ...".
"""
import argparse
import hashlib
import os
import socket
import struct
import sys
import time

HELLO, WELCOME, REJECT, CITY_BEGIN, CITY_CHUNK, CITY_END, READY, START, CMD, TURN, HASH, RESYNC, CHAT, PING, PONG, BYE, PLAYERS = range(1, 18)
NAMES = {v: k for k, v in dict(HELLO=1, WELCOME=2, REJECT=3, CITY_BEGIN=4, CITY_CHUNK=5, CITY_END=6, READY=7, START=8, CMD=9,
                                    TURN=10, HASH=11, RESYNC=12, CHAT=13, PING=14, PONG=15, BYE=16, PLAYERS=17).items()}
T0 = time.time()


def log(msg):
    print("[fakepeer +%6.2f] %s" % (time.time() - T0, msg), flush=True)


class Conn:
    def __init__(self, sock):
        self.s = sock
        self.buf = b""

    def send(self, ftype, payload=b"", flags=0):
        self.s.sendall(struct.pack("<IHH", len(payload), ftype, flags) + payload)

    def recv(self, timeout):
        """One frame (type, flags, payload) or None on timeout. Raises EOFError when closed."""
        end = time.time() + timeout
        while True:
            if len(self.buf) >= 8:
                ln, ft, fl = struct.unpack_from("<IHH", self.buf)
                if len(self.buf) >= 8 + ln:
                    p = self.buf[8:8 + ln]
                    self.buf = self.buf[8 + ln:]
                    return ft, fl, p
            left = end - time.time()
            if left <= 0:
                return None
            self.s.settimeout(left)
            try:
                d = self.s.recv(1 << 16)
            except socket.timeout:
                return None
            if not d:
                raise EOFError("closed by the other side")
            self.buf += d


def players_text(p):
    n = struct.unpack_from("<I", p)[0]
    out = []
    for i in range(n):
        q = p[4 + i * 40: 4 + (i + 1) * 40]
        pid, ready, ishost, ping = struct.unpack_from("<IBBH", q)
        name = q[8:40].split(b"\0")[0].decode("latin-1")
        out.append("%d:%s%s%s ping=%s" % (pid, name, "(host)" if ishost else "", "+ready" if ready else "",
                                          "-" if ping == 0xFFFF else ping))
    return ", ".join(out)


def reject_text(payload):
    """REJECT payload (sc3mp_session.c manifest_compare / reject_text) -> the English text the game logs"""
    lines = [l for l in payload.rstrip("\0").split("\n") if l]
    out, total, shown = [], 0, 0
    for i, line in enumerate(lines):
        f = line.split("\t") + ["", "", ""]
        if i == 0:
            if f[0] == "proto":
                out.append("protocol version %s, the host runs version %s: use the same sc3mp.dll" % (f[1], f[2]))
            elif f[0] == "started":
                out.append("the session has already started (joining a running game is not supported yet)")
            elif f[0] == "full":
                out.append("the session is full (%s players)" % f[1])
            elif f[0] == "mismatch":
                total = int(f[1])
            else:
                out.append(line)
            continue
        shown += 1
        out.append({"fdiff": "%s differs from the host's (host %s, yours %s)" % tuple(f[1:4]),
                    "fhost": "%s: the host has it loaded, you do not" % f[1],
                    "fyou": "%s: you have it loaded, the host does not" % f[1],
                    "sdiff": "switch %s differs (host %s, yours %s)" % tuple(f[1:4]),
                    "shost": "switch %s: the host has %s, you do not set it" % (f[1], f[2]),
                    "syou": "switch %s: yours is %s, the host does not set it" % (f[1], f[2])}.get(f[0], line))
    if total > shown:
        out.append("and %d more (see sc3mp.log on the host)" % (total - shown))
    return "; ".join(out)


def load_manifest(a):
    text = ""
    if a.manifest:
        with open(a.manifest, "r", encoding="latin-1") as f:
            text = f.read()
    lines = [l for l in text.split("\n") if l]
    for d in a.drop or []:
        lines = [l for l in lines if not l.startswith(d + "=")]
    for e in a.edit or []:
        k = e.split("=", 1)[0]
        lines = [l for l in lines if not l.startswith(k + "=")] + [e]
    return "\n".join(lines) + ("\n" if lines else "")


def guest(a):
    s = socket.create_connection((a.addr, a.port), timeout=10)
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    c = Conn(s)
    mf = load_manifest(a)
    body = ("name=%s\n" % a.name + mf).encode("latin-1") + b"\0"
    c.send(HELLO, struct.pack("<HH", a.proto, 0) + body)
    log("connected to %s:%d, HELLO sent (%d manifest bytes)" % (a.addr, a.port, len(mf)))
    got = 0
    total = 0
    city = bytearray()
    started = None
    my_id = None
    try:
        while True:
            fr = c.recv(1.0)
            if started and time.time() - started >= a.stay:
                c.send(BYE, bytes([1]) + b"left")
                log("BYE sent after %.1f s running" % a.stay)
                time.sleep(0.3)
                return 0
            if fr is None:
                continue
            ft, fl, p = fr
            if ft == PING:
                if not a.no_pong:
                    c.send(PONG, p)
                continue
            if ft == PONG:
                continue
            if ft == WELCOME:
                my_id = struct.unpack_from("<I", p)[0]
                log("WELCOME: player id %d" % my_id)
                if a.chat:
                    c.send(CHAT, struct.pack("<I", 0) + a.chat.encode("latin-1"))
                    log("CHAT sent: %s" % a.chat)
            elif ft == REJECT:
                log("REJECT: %s" % reject_text(p.decode("latin-1")))
                return 2
            elif ft == PLAYERS:
                log("PLAYERS: %s" % players_text(p))
            elif ft == CHAT:
                pid = struct.unpack_from("<I", p)[0]
                log("CHAT from %d: %s" % (pid, p[4:].decode("latin-1")))
            elif ft == CITY_BEGIN:
                total, chunk = struct.unpack_from("<II", p)
                log("CITY_BEGIN: %d bytes, \"%s\"" % (total, p[8:].decode("latin-1")))
            elif ft == CITY_CHUNK:
                off = struct.unpack_from("<I", p)[0]
                if off != len(city):
                    log("CITY_CHUNK out of order: %d, have %d" % (off, len(city)))
                    return 1
                city += p[4:]
                got = len(city)
                if a.die_after_bytes and got >= a.die_after_bytes:
                    log("dying abruptly after %d of %d city bytes" % (got, total))
                    s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("<HH", 1, 0))
                    s.close()
                    return 0
            elif ft == CITY_END:
                ok = hashlib.sha256(city).digest() == p[:32] and len(city) == total
                log("CITY_END: %d bytes, SHA-256 %s" % (len(city), "matches" if ok else "DIFFERS"))
                if a.save:
                    with open(a.save, "wb") as f:
                        f.write(city)
                if a.ready:
                    c.send(READY, b"\x01" if ok else b"\x00damaged")
                    log("READY sent")
                if not ok:
                    return 1
            elif ft == START:
                seed, day, turn = struct.unpack_from("<IiI", p)
                log("START: seed 0x%08X day %d turn %d" % (seed, day, turn))
                started = time.time()
            elif ft == BYE:
                log("BYE from the host: reason %d %s" % (p[0] if p else -1, p[1:].decode("latin-1")))
                return 0
            else:
                log("frame %s (%d bytes)" % (NAMES.get(ft, ft), len(p)))
    except EOFError as e:
        log("connection closed: %s" % e)
        return 0 if started or a.expect_close else 1


def host(a):
    with open(a.city, "rb") as f:
        city = f.read()
    ls = socket.socket()
    ls.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
    ls.bind(("0.0.0.0", a.port))
    ls.listen(4)
    ls.settimeout(a.wait)
    log("fake host listening on %d, city %s (%d bytes)" % (a.port, a.city, len(city)))
    s, addr = ls.accept()
    c = Conn(s)
    log("accepted %s:%d" % addr)
    fr = c.recv(15)
    while fr and fr[0] in (PING, PONG):
        fr = c.recv(15)
    if not fr or fr[0] != HELLO:
        log("no HELLO")
        return 1
    p = fr[2]
    proto = struct.unpack_from("<H", p)[0]
    text = p[4:].split(b"\0")[0].decode("latin-1")
    log("HELLO proto %d, %d lines, name=%s" % (proto, text.count("\n"), text.split("\n")[0]))
    if a.reject:
        c.send(REJECT, a.reject.encode("latin-1"))
        time.sleep(0.5)
        return 0
    c.send(WELCOME, struct.pack("<III", 1, getattr(a, "proto", 2), 0))
    name = text.split("\n")[0].split("=", 1)[-1].encode("latin-1")[:31]
    rows = struct.pack("<IBBH", 0, 1, 1, 0) + a.name.encode("latin-1")[:31].ljust(32, b"\0")
    rows += struct.pack("<IBBH", 1, 0, 0, 0xFFFF) + name.ljust(32, b"\0")
    c.send(PLAYERS, struct.pack("<I", 2) + rows)
    time.sleep(a.lobby)
    c.send(CITY_BEGIN, struct.pack("<II", len(city), 65536) + os.path.splitext(os.path.basename(a.city))[0].encode("latin-1"))
    for off in range(0, len(city), 65536):
        c.send(CITY_CHUNK, struct.pack("<I", off) + city[off:off + 65536])
    c.send(CITY_END, hashlib.sha256(city).digest())
    log("city sent")
    t_end = time.time() + a.wait
    while time.time() < t_end:
        fr = c.recv(1.0)
        if fr is None:
            continue
        ft, fl, p = fr
        if ft == PING:
            c.send(PONG, p)
        elif ft == READY:
            log("READY %d %s" % (p[0], p[1:].decode("latin-1")))
            c.send(START, struct.pack("<IiI", 0x12345678, -1, 1))
            log("START sent")
            time.sleep(a.stay)
            c.send(BYE, bytes([2]) + b"the host ended the session")
            log("BYE sent")
            time.sleep(0.5)
            return 0
        elif ft != PONG:
            log("frame %s (%d bytes)" % (NAMES.get(ft, ft), len(p)))
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="mode", required=True)
    g = sub.add_parser("guest")
    g.add_argument("--addr", default="127.0.0.1")
    g.add_argument("--port", type=int, default=30300)
    g.add_argument("--name", default="Bot")
    g.add_argument("--manifest")
    g.add_argument("--edit", action="append")
    g.add_argument("--drop", action="append")
    g.add_argument("--chat")
    g.add_argument("--save")
    g.add_argument("--ready", action="store_true", default=True)
    g.add_argument("--no-ready", dest="ready", action="store_false")
    g.add_argument("--die-after-bytes", type=int, default=0)
    g.add_argument("--no-pong", action="store_true")
    g.add_argument("--stay", type=float, default=3.0)
    g.add_argument("--proto", type=int, default=2)
    g.add_argument("--expect-close", action="store_true", help="a close by the host is the expected end (exit 0)")
    h = sub.add_parser("host")
    h.add_argument("--port", type=int, default=30300)
    h.add_argument("--name", default="FakeHost")
    h.add_argument("--city", required=True)
    h.add_argument("--reject")
    h.add_argument("--lobby", type=float, default=1.0)
    h.add_argument("--stay", type=float, default=3.0)
    h.add_argument("--wait", type=float, default=120.0)
    a = ap.parse_args()
    try:
        sys.exit(guest(a) if a.mode == "guest" else host(a))
    except (OSError, EOFError) as e:
        log("error: %s" % e)
        sys.exit(1)


if __name__ == "__main__":
    main()
