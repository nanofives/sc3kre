r"""placehints5 sweep: arm a building tool (caphint_drive.arm), post moves over a grid, read the last WATERHINT /
interchange log line after each move. Posted input only.  py sweep.py INST X0 Y0 X1 Y1 STEP LOG"""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import caphint_drive as cd, sc3io
inst, x0, y0, x1, y1, step, log = int(sys.argv[1], 16), *map(int, sys.argv[2:7]), sys.argv[7]
h = sc3io.game_hwnd(sc3io.game_pid())
if inst: cd.arm(h, inst); time.sleep(0.6)
def tail():
    with open(log, "rb") as f:
        f.seek(0, 2); n = f.tell(); f.seek(max(0, n - 4000))
        ls = [l for l in f.read().decode("latin-1").splitlines() if "water type" in l or "interchange [" in l]
    return ls[-1] if ls else ""
last = None
for y in range(y0, y1 + 1, step):
    for x in range(x0, x1 + 1, step):
        sc3io._post(h, 0x200, 0, sc3io._lp(x, y)); time.sleep(0.35)
        t = tail()
        if t != last: print(x, y, t.split("PLACEHINTS> ")[-1]); last = t
