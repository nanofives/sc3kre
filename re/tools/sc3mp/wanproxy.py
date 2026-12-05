"""wanproxy.py - a TCP proxy that makes a loopback or LAN link look like the internet (stream mpinet, 2026-12-05).

  py -3.12 re/tools/sc3mp/wanproxy.py --listen 30399 --target 127.0.0.1:30300 --delay 75 --jitter 15 --loss 1 --rate 10000

Every byte that goes through is held before it is passed on, separately per direction:
  --delay MS    one-way delay added to each direction (so the round trip grows by 2 x MS)
  --jitter MS   standard deviation of a normal extra delay per chunk (clipped at 0). TCP keeps order, so a chunk never
                leaves before the one ahead of it: late chunks hold up the ones behind (head-of-line blocking)
  --loss PCT    percent of chunks that are "lost": they and everything behind them wait one retransmission timeout
                more (--rto, default 300 ms = the Windows minimum RTO), which is what a lost segment costs a TCP stream
  --rate KBIT   bandwidth cap per direction in kbit/s (0 = none), e.g. a home upload of 10 Mbit/s = 10000
  --up-rate     a different cap for target -> client (the host's upload when the target is the host); default --rate
Prints one line per connection when it closes (bytes each way, chunks, lost chunks) and writes --stats JSON if given.
Only loopback / LAN addresses: it never contacts the internet by itself (the target is what you give it).
"""
import argparse
import asyncio
import json
import random
import sys
import time


class Pipe:
    def __init__(self, name, delay, jitter, loss, rto, rate_kbit):
        self.name, self.delay, self.jitter, self.loss, self.rto = name, delay / 1000.0, jitter / 1000.0, loss / 100.0, rto / 1000.0
        self.rate = rate_kbit * 1000.0 / 8.0 if rate_kbit else 0.0   # bytes per second
        self.bytes = self.chunks = self.lost = 0
        self.max_hold = 0.0

    async def run(self, reader, writer):
        q = asyncio.Queue()
        last = [0.0]

        async def sender():
            while True:
                item = await q.get()
                if item is None:
                    break
                at, data = item
                wait = at - time.perf_counter()
                if wait > 0:
                    await asyncio.sleep(wait)
                writer.write(data)
                await writer.drain()
            try:
                writer.write_eof()
            except (OSError, RuntimeError):
                pass

        task = asyncio.create_task(sender())
        try:
            while True:
                data = await reader.read(16384)
                if not data:
                    break
                now = time.perf_counter()
                extra = max(0.0, random.gauss(0.0, self.jitter)) if self.jitter else 0.0
                if self.loss and random.random() < self.loss:
                    extra += self.rto
                    self.lost += 1
                at = max(last[0], now + self.delay + extra)
                if self.rate:
                    at = max(at, last[0] + len(data) / self.rate)
                last[0] = at
                self.max_hold = max(self.max_hold, at - now)
                self.bytes += len(data)
                self.chunks += 1
                await q.put((at, data))
        except (ConnectionResetError, OSError):
            pass
        await q.put(None)
        try:
            await task
        except (ConnectionResetError, OSError):
            pass


STATS = []


async def handle(cr, cw, a):
    th, tp = a.target.rsplit(":", 1)
    peer = cw.get_extra_info("peername")
    try:
        tr, tw = await asyncio.open_connection(th, int(tp))
    except OSError as e:
        print("proxy: %s -> target %s failed: %s" % (peer, a.target, e), flush=True)
        cw.close()
        return
    up = Pipe("c->t", a.delay, a.jitter, a.loss, a.rto, a.rate)
    down = Pipe("t->c", a.delay, a.jitter, a.loss, a.rto, a.up_rate if a.up_rate is not None else a.rate)
    t0 = time.time()
    print("proxy: open %s -> %s (delay %d ms, jitter %d ms, loss %.1f%%, rate %s kbit/s)" % (peer, a.target, a.delay, a.jitter, a.loss, a.rate or "-"), flush=True)
    await asyncio.gather(up.run(cr, tw), down.run(tr, cw), return_exceptions=True)
    for w in (cw, tw):
        try:
            w.close()
        except OSError:
            pass
    st = {"peer": str(peer), "seconds": round(time.time() - t0, 1)}
    for p in (up, down):
        st[p.name] = {"bytes": p.bytes, "chunks": p.chunks, "lost": p.lost, "max_hold_ms": round(p.max_hold * 1000)}
    STATS.append(st)
    print("proxy: closed %s" % json.dumps(st), flush=True)
    if a.stats:
        with open(a.stats, "w", encoding="utf-8") as f:
            json.dump({"args": vars(a), "connections": STATS}, f, indent=1)


async def main_async(a):
    srv = await asyncio.start_server(lambda r, w: handle(r, w, a), a.bind, a.listen)
    print("proxy: listening on %s:%d -> %s" % (a.bind, a.listen, a.target), flush=True)
    async with srv:
        await srv.serve_forever()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--listen", type=int, required=True)
    ap.add_argument("--bind", default="127.0.0.1")
    ap.add_argument("--target", required=True)
    ap.add_argument("--delay", type=int, default=0)
    ap.add_argument("--jitter", type=int, default=0)
    ap.add_argument("--loss", type=float, default=0.0)
    ap.add_argument("--rto", type=int, default=300)
    ap.add_argument("--rate", type=int, default=0)
    ap.add_argument("--up-rate", type=int, default=None)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--stats", default=None)
    a = ap.parse_args()
    random.seed(a.seed)
    if sys.platform == "win32":   # 1 ms timer resolution: asyncio.sleep otherwise rounds up to the 15.6 ms tick
        import ctypes
        ctypes.WinDLL("winmm").timeBeginPeriod(1)
    try:
        asyncio.run(main_async(a))
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
