#!/usr/bin/env python3
r"""toolpanel_drive.py - posted-input checks of the tool panel's building / zone contexts (stream toolpanel, round
2026-12-09). No cursor, no focus. Same environment as roadpanel2_drive.py (SC3_PID, SC3RESIZE_FRAMEDUMP, RP2_LOG, RP2_OUT).

  py -3.12 toolpanel_drive.py cmd 0xHEX           a menu command (np_drive cmd, as roadover_drive.py tool)
  py -3.12 toolpanel_drive.py crop NAME [X0 Y0 X1 Y1]  frame dump -> NAME.png (full size, the bottom bar by default) in
                                                  TP_CROP (a scratch folder), BMP deleted
  py -3.12 toolpanel_drive.py hover X,Y           posted mouse move at client X,Y (the tool previews that cell)
  py -3.12 toolpanel_drive.py scan                post the style key (scan 0x29) down / up
"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "netmod"))
import sc3io  # noqa: E402


def dump(name):
    pre = os.environ["SC3RESIZE_FRAMEDUMP"]
    bmp = pre + name + ".bmp"
    if os.path.exists(bmp):
        os.remove(bmp)
    open(pre + "req", "w").write(name + "\n")
    for _ in range(150):
        if os.path.exists(bmp) and not os.path.exists(pre + "req"):
            break
        time.sleep(0.1)
    time.sleep(0.4)
    return bmp


def main(a):
    verb = a[1]
    h = sc3io.game_hwnd(sc3io.game_pid())
    if verb == "cmd":
        import rb_lab
        print(rb_lab.np("cmd", a[2]).strip())
        time.sleep(0.8)
    elif verb == "crop":
        from PIL import Image
        bmp = dump(a[2])
        im = Image.open(bmp).convert("RGB")
        box = tuple(map(int, a[3:7])) if len(a) >= 7 else (0, im.height - 110, min(im.width, 1100), im.height)
        out = os.path.join(os.environ.get("TP_CROP", "."), a[2] + ".png")
        im.crop(box).save(out)
        os.remove(bmp)
        print("crop", out)
    elif verb == "hover":
        x, y = map(int, a[2].split(","))
        sc3io.move(h, x, y)
        time.sleep(0.5)
        print("hover", (x, y))
    elif verb == "scan":
        sc3io._post(h, 0x100, 0xDC, 0x00290001)
        time.sleep(0.05)
        sc3io._post(h, 0x101, 0xDC, 0xC0290001)
        time.sleep(0.8)
        print("style key posted")
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
