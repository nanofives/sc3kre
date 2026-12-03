"""mpui_drive.py - drive the sc3mp Multiplayer window with posted input only (stream mpui, 2026-12-03).

No cursor, no focus, no SendInput: clicks and characters are PostMessage to the game window through sc3io.
Pictures are SC3RESIZE_FRAMEDUMP dumps (the game must run with SC3RESIZE_FRAMEDUMP=<prefix>), saved as PNG plus a
JPEG copy about 1400 px wide (the owner reviews on a phone).

  py -3.12 re/tools/mpui_drive.py --pid <pid> --prefix <abs dump prefix> --out <dir> \
      "click 253 179" "type hola" "key 13" "wait 1.5" "shot w2_host"

Coordinates are the game's VIRTUAL client pixels (the frame dump's pixels); they are scaled to physical for posting.
"""
import argparse
import ctypes
import os
import sys
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import sc3io  # noqa: E402

WM_CHAR = 0x0102
WM_KEYDOWN = 0x0100
WM_KEYUP = 0x0101


def scale(hwnd, vw):
    sc3io._make_dpi_aware()
    r = wintypes.RECT()
    ctypes.windll.user32.GetClientRect(wintypes.HWND(hwnd), ctypes.byref(r))
    return (r.right - r.left) / float(vw)


def shot(prefix, tag, out, timeout=30.0):
    from PIL import Image
    bmp = prefix + tag + '.bmp'
    if os.path.exists(bmp):
        os.remove(bmp)
    with open(prefix + 'req', 'w') as f:
        f.write(tag + '\n')
    t = time.time()
    while not os.path.exists(bmp) and time.time() - t < timeout:
        time.sleep(0.2)
    if not os.path.exists(bmp):
        raise SystemExit('no frame dump for ' + tag)
    time.sleep(0.3)
    im = Image.open(bmp).convert('RGB')
    png = os.path.join(out, tag + '.png')
    im.save(png)
    w = 1400
    jp = im.resize((w, round(im.height * w / im.width)), Image.LANCZOS) if im.width < w else im
    jp.save(os.path.join(out, tag + '.jpg'), quality=85)
    os.remove(bmp)
    print('shot', png, im.size)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pid', type=int, required=True)
    ap.add_argument('--prefix', required=True, help='SC3RESIZE_FRAMEDUMP prefix the game runs with')
    ap.add_argument('--out', required=True)
    ap.add_argument('--vw', type=int, default=800, help='virtual client width')
    ap.add_argument('steps', nargs='+')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    hwnd = sc3io.game_hwnd(a.pid)
    s = scale(hwnd, a.vw)
    print('hwnd 0x%08X scale %.3f' % (hwnd, s))
    for st in a.steps:
        p = st.split(' ', 1)
        cmd, arg = p[0], (p[1] if len(p) > 1 else '')
        if cmd == 'click':
            x, y = (int(v) for v in arg.split())
            sc3io.click(hwnd, round(x * s), round(y * s))
            time.sleep(0.3)
        elif cmd == 'type':
            for ch in arg:
                sc3io._post(hwnd, WM_CHAR, ord(ch), 1)
                time.sleep(0.04)
        elif cmd == 'key':
            sc3io.key(hwnd, int(arg, 0))
            time.sleep(0.2)
        elif cmd == 'bs':
            for _ in range(int(arg)):
                sc3io._post(hwnd, WM_KEYDOWN, 8, 1)
                sc3io._post(hwnd, WM_CHAR, 8, 1)
                sc3io._post(hwnd, WM_KEYUP, 8, 0xC0000001)
                time.sleep(0.04)
        elif cmd == 'wait':
            time.sleep(float(arg))
        elif cmd == 'shot':
            shot(a.prefix, arg, a.out)
        else:
            raise SystemExit('unknown step ' + st)


if __name__ == '__main__':
    main()
