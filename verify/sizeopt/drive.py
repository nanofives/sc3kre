"""drive.py - posted-input steps for verify/sizeopt (no cursor, no focus, no foreground).

  py -3.12 drive.py <pid> <bigcity.log> <outdir> <step> [<step> ...]

steps:  intro            Escape past the intro, wait for the main menu
        newcity          click New City on the 800x600 main menu (280,310)
        id:<hex>         click the centre of a dialog child, position read from the last `abs` line for that id
        esc              post Escape
        wait:<s>         sleep
        grab:<name>      PrintWindow of the game window -> <outdir>/<name>.png
        cmd:<hex>        fire a menu command in a loaded city (np_drive.py cmd)
        size:<w>,<h>     resize the client area (posted, sc3io.resize_client)
        key:<hexvk>      post one key
        at:<x>,<y>       click a client point as is
        map:<s>,<ox>,<oy>  later menu/dialog clicks are 800x600 frame points mapped as x*s+ox, y*s+oy (scaled menu)
"""
import os
import re
import subprocess
import sys
import time

M = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(M, "re", "tools"))
import sc3io  # noqa: E402

pid, log, out = int(sys.argv[1]), sys.argv[2], sys.argv[3]
os.makedirs(out, exist_ok=True)
h = None
S, OX, OY = 1.0, 0, 0


def mp(x, y):
    return int(x * S + OX), int(y * S + OY)


for _ in range(60):
    try:
        h = sc3io.game_hwnd(pid)
        break
    except Exception:
        time.sleep(2)
if not h:
    print("no window"); sys.exit(1)


def abs_of(idhex):
    want = int(idhex, 16)
    best = None
    with open(log, "r", errors="replace") as f:
        for line in f:
            m = re.search(r"id 0x([0-9A-F]{8}) local [-\d,]+\s+abs (-?\d+),(-?\d+),(-?\d+),(-?\d+)", line)
            if m and int(m.group(1), 16) == want:
                best = tuple(int(m.group(i)) for i in range(2, 6))
    return best


for step in sys.argv[4:]:
    if step == "intro":
        sc3io.key(h, 0x1B); time.sleep(5); sc3io.move(h, 400, 300)
    elif step == "newcity":
        x, y = mp(280, 310)
        sc3io.move(h, x, y); sc3io.click(h, x, y); time.sleep(4)
    elif step.startswith("id:"):
        r = abs_of(step[3:])
        if not r:
            print(f"{step}: no abs line in the log"); continue
        x, y = (r[0] + r[2]) // 2, (r[1] + r[3]) // 2
        # radios: click the button at the left, not the caption centre
        if step[3:].upper().startswith("2552485") or step[3:].upper() in ("2552484F", "25524850", "25524851", "25524852"):
            x = r[0] + 7
        x, y = mp(x, y)
        sc3io.move(h, x, y); sc3io.click(h, x, y); time.sleep(2)
        print(f"{step}: clicked ({x},{y}) from abs {r}")
    elif step.startswith("size:"):
        w, hh = (int(v) for v in step[5:].split(","))
        print(step, "->", sc3io.resize_client(h, w, hh)); time.sleep(4)
    elif step.startswith("map:"):
        S, OX, OY = (float(v) for v in step[4:].split(","))
    elif step.startswith("at:"):
        x, y = (int(v) for v in step[3:].split(","))
        for k in range(6):
            sc3io.move(h, x + (k % 2), y); time.sleep(0.3)
        sc3io.click(h, x, y); time.sleep(3)
    elif step.startswith("key:"):
        sc3io.key(h, int(step[4:], 16)); time.sleep(2)
    elif step == "esc":
        sc3io.key(h, 0x1B); time.sleep(2)
    elif step.startswith("wait:"):
        time.sleep(float(step[5:]))
    elif step.startswith("grab:"):
        r = subprocess.run([sys.executable, os.path.join(M, "verify", "steamfix", "pwgrab.py"), str(pid),
                            os.path.join(out, step[5:])], capture_output=True, text=True)
        print(step, (r.stdout.strip().splitlines() or ["?"])[-1])
    elif step.startswith("cmd:"):
        # np_drive refuses a Frida attach while the game is paused: post P (sc3resize pause toggle) and retry once
        env = dict(os.environ, SC3_PID=str(pid))
        for attempt in range(2):
            r = subprocess.run([sys.executable, os.path.join(M, "re", "tools", "netmod", "np_drive.py"), "cmd", step[4:]],
                               capture_output=True, text=True, env=env, cwd=M)
            txt = (r.stdout + r.stderr).strip()
            print(step, txt[-200:])
            if "paused" not in txt:
                break
            sc3io.key(h, 0x50); time.sleep(2)
        time.sleep(3)
    else:
        print("unknown step", step)
    sys.stdout.flush()
