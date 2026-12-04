#!/usr/bin/env python3
r"""stall_run.py - run a launched game past N days and watch for a date stall, from OUTSIDE the game (stream mpstall,
2026-12-04). No Frida: ReadProcessMemory (popslow_meter.Meter) for the clock, posted keys (sc3io) for speed.

  py -3.12 stall_run.py --pid N --days 400 [--speed-key 4] [--stall-s 90] [--timeout 1500] [--log out.jsonl]

Every --every seconds it logs one JSON line: day offset from the first sample, clock speed, clock pause count (+0x54),
user pause (city+0x140), UI hold (+0x144), month bracket (+0x148), and the 4 busiest threads' CPU % since the last line.
Stops (and leaves the game running) when the day offset reaches --days, when the date has not moved for --stall-s
seconds with the clock speed not paused (verdict STALL, or FIRED when that is the stock "Quedas despedido!" game-over
dialog: UI hold 2 and funds under -100,000), or at --timeout.
--speed-key posts that digit once the city is loaded (sc3resize speed keys 1-4) and P if the user pause is set
(--unpause). Both need sc3resize; a stock game ignores them (use the game's own speed setting in the save).
"""
import argparse
import json
import os
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import popslow_meter  # noqa: E402
import budget_peek  # noqa: E402
import sc3io  # noqa: E402


def funds(m):
    """cISC3BudgetLayer::GetTotalFunds = *(int64 *)(layer + 0x38), layer = *(city + 0xc4) [CONFIRMED @ SIMMISC 0x10005204,
    SIMCITY 0x10007a6d]. None when not readable."""
    try:
        lay = m.u(m.city + 0xc4)
        b = m.rd(lay + 0x38, 8) if lay else None
        return struct.unpack("<q", b)[0] if b else None
    except Exception:
        return None


def _budget(m):
    try:
        b = budget_peek.peek(m)
        return {k: b[k] for k in ("inc_total", "exp_total", "tax_r", "tax_c", "tax_i", "inc_400", "inc_330", "inc_4d0", "inc_548", "inc_398",
                                  "exp_departments", "exp_2c8", "exp_468", "exp_588")}
    except Exception as e:
        return str(e)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, required=True)
    ap.add_argument("--days", type=int, default=400)
    ap.add_argument("--speed-key", default="4")
    ap.add_argument("--unpause", action="store_true")
    ap.add_argument("--play-at", help="x,y of the bar's play button: a posted click there when the user pause is still set"
                                      " 15 s after load (stock games ignore the sc3resize keys)")
    ap.add_argument("--stall-s", type=float, default=90)
    ap.add_argument("--timeout", type=float, default=1500)
    ap.add_argument("--every", type=float, default=5)
    ap.add_argument("--log")
    a = ap.parse_args(argv)
    out = open(a.log, "a", encoding="utf-8") if a.log else None

    def emit(d):
        s = json.dumps(d)
        print(s, flush=True)
        if out:
            out.write(s + "\n")
            out.flush()

    m = popslow_meter.Meter(a.pid)
    t0 = time.time()
    s = None
    while s is None:
        if time.time() - t0 > 600:
            emit({"verdict": "NO_CITY"})
            return 2
        s = m.sample()
        if s is None:
            time.sleep(1)
    time.sleep(5)
    hwnd = sc3io.game_hwnd(a.pid)
    s = m.sample()
    d0 = s["days"]
    emit({"ev": "city", "d0": d0, "funds": funds(m), **{k: s[k] for k in ("speed", "cpause", "upause", "hold", "bracket")}})
    if a.speed_key:
        sc3io.key(hwnd, ord(a.speed_key))
    if a.unpause and s["upause"] > 0:
        sc3io.key(hwnd, ord("P"))
    if a.play_at:
        time.sleep(15)
        if m.sample()["upause"] > 0:
            x, y = (int(v) for v in a.play_at.split(","))
            sc3io.click(hwnd, x, y)
            emit({"ev": "play_click", "at": [x, y]})
    th = m.threads()
    tl = time.time()
    last_day, last_move = d0, time.time()
    last_p, n_p = time.time(), 0
    last_k, n_k, speed0 = time.time(), 0, s["speed"]
    verdict = "TIMEOUT"
    while time.time() - t0 < a.timeout:
        time.sleep(a.every)
        s = m.sample()
        if s is None:
            emit({"ev": "nosample"})
            continue
        now = time.time()
        th1 = m.threads()
        cpu = sorted(((t, 100.0 * (c - th.get(t, 0.0)) / (now - tl)) for t, c in th1.items()), key=lambda kv: -kv[1])
        th, tl = th1, now
        if s["days"] != last_day:
            last_day, last_move = s["days"], now
        if a.unpause and s["upause"] > 0 and now - last_p > 20 and n_p < 15:
            # a P posted while the city is still settling is dropped (memory project-ports-demand-cap): resend
            # every 20 s while the user pause holds (stream bigtax 2026-12-04)
            sc3io.key(hwnd, ord("P"))
            last_p, n_p = now, n_p + 1
            emit({"ev": "unpause_retry", "n": n_p})
        if a.speed_key and s["speed"] == speed0 and now - last_k > 20 and n_k < 15:
            sc3io.key(hwnd, ord(a.speed_key))           # the speed key can be dropped the same way
            last_k, n_k = now, n_k + 1
            emit({"ev": "speed_retry", "n": n_k})
        emit({"t": round(now - t0, 1), "day": s["days"] - d0, "speed": s["speed"], "cpause": s["cpause"],
              "upause": s["upause"], "hold": s["hold"], "bracket": s["bracket"], "funds": funds(m), "budget": _budget(m),
              "cpu": [[t, round(c, 1)] for t, c in cpu[:4]], "ui": m.tid_ui})
        if s["days"] - d0 >= a.days:
            verdict = "PASSED"
            break
        if now - last_move > a.stall_s and s["upause"] <= 0:
            # the stock finance advisor's game-over dialog (SIMADV 0x10005052 -> msg 0x724a82e3 -> SIMUI 0x10004077)
            # holds SimHiddenPause twice (city+0x144 = 2) while the treasury is deep in debt
            f = funds(m)
            verdict = "FIRED" if (s["hold"] >= 2 and f is not None and f < -100000) else "STALL"
            break
    emit({"verdict": verdict, "day": last_day - d0, "d0": d0, "t": round(time.time() - t0, 1), "funds": funds(m)})
    return 0 if verdict == "PASSED" else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
