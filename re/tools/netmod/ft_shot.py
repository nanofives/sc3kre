#!/usr/bin/env python3
r"""ft_shot.py OUT.png [settle_s] - frame dump of SC3_PID's game with its window briefly on top of the NORMAL z-order
(HWND_TOP + SWP_NOACTIVATE: no focus, no foreground, not topmost), then back to the bottom (HWND_BOTTOM) so other
sessions' windows are not covered between shots. Needed when several test games share one desktop spot: windowed
DirectDraw only draws the visible part of the view, so an occluded game dumps a stale view (forcetunnel 2026-12-06).
Writes OUT.png (full size) and OUT.jpg (about 1400 px wide, owner review on a phone)."""
import ctypes
import os
import sys
import time
from ctypes import wintypes

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, ".."))
import sc3io  # noqa: E402
import np_drive  # noqa: E402

u = ctypes.windll.user32
SWP = 0x0001 | 0x0002 | 0x0010          # NOSIZE | NOMOVE | NOACTIVATE


def main(argv):
    out = argv[1]
    settle = float(argv[2]) if len(argv) > 2 else 3.0
    h = sc3io.game_hwnd()
    u.SetWindowPos(wintypes.HWND(h), wintypes.HWND(0), 0, 0, 0, 0, SWP)          # HWND_TOP
    try:
        u.RedrawWindow(wintypes.HWND(h), None, None, 0x0001 | 0x0004 | 0x0080)  # INVALIDATE | ERASE | ALLCHILDREN
        time.sleep(settle)
        np_drive.shot(out)
    finally:
        u.SetWindowPos(wintypes.HWND(h), wintypes.HWND(1), 0, 0, 0, 0, SWP)      # HWND_BOTTOM
    from PIL import Image
    im = Image.open(out).convert("RGB")
    w = 1400
    if im.width < w:
        im = im.resize((w, round(im.height * w / im.width)), Image.LANCZOS)
    im.save(os.path.splitext(out)[0] + ".jpg", quality=88)
    print("shot ->", out)


if __name__ == "__main__":
    main(sys.argv)
