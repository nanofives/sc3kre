#!/usr/bin/env python3
"""menubtn_art.py - main-menu button art for SimCity 3000 (stream menubtn, 2026-12-06).

The stock main menu (cSC3MainMenu::Init SC3U 0x0043a8b9) draws each button as a cSC3WinMainMenuBtn whose buffer is a
4 x 2 frame sheet from Res\\UI\\Shared\\MAIN.IXF {group 0x82b9b75c, type 0x62b9da24, instance 0x22729930..38}
(get_main_menu_buffer_info 0x0043a31e), RGB565 with a hard magenta key (get_buffer 0x0043b31b colour 0xff00ff),
frames cut by tImageInfo::SetBuffer 0x0043a124 (w/4, h/2) and stepped by SetFrame 0x0043a252 (0..3 top row, 4..7
bottom row) every 101 ms while hovered (GZPaint 0x00439ca0). The text under it is a separate cSC3WinMainMenuLabel
drawn with a game font, so the art carries no text.

This tool never writes game art anywhere it can ship: `extract` and `sheet` write to the folder you pass (use a
scratch or gitignored folder). The game build composes its plates at run time from the game's own data.

Subcommands:
  extract <MAIN.IXF> <outdir>        every menu sheet + the 800x600 background as PNG (frames and full sheet)
  preview <MAIN.IXF> <newdir> <out> [frame]   stock menu + new sheets (menubtn_render.py output), full and 200% crops
  stats   <MAIN.IXF>                 per sheet: size, frame size, opaque px, frame-to-frame changes
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import qfs  # noqa: E402

MAGIC = 0x80C381D7
GROUP = 0x82B9B75C
TYPE_IMG = 0x62B9DA24
BG = 0x22729921
SHEETS = {  # instance -> (name, frame-0 position on the 800x600 menu, measured by menumask 2026-10-26)
    0x22729930: ("salir", 600, 427), 0x22729931: ("salir_door", 600, 427),
    0x22729932: ("cargar", 413, 216), 0x22729933: ("maxis", 90, 462),
    0x22729934: ("preferencias", 260, 373), 0x22729935: ("terreno", 399, 391),
    0x22729936: ("nueva", 111, 197), 0x22729937: ("inicial", 274, 133),
    0x22729938: ("escenario", 433, 70),
}
KEY = 0xF81F  # magenta in 565


def index(path):
    d = open(path, "rb").read()
    if struct.unpack_from("<I", d, 0)[0] != MAGIC:
        raise SystemExit("%s: bad magic" % path)
    recs, p = {}, 4
    while p + 20 <= len(d):
        g, i, t, off, size = struct.unpack_from("<5I", d, p)
        p += 20
        if not g and not i and not t:
            break
        if off == 0xFFFFFFFF or size == 0xFFFFFFFF:
            continue
        recs[(g, i, t)] = (off, size)
    return d, recs


def image(d, recs, inst):
    """-> (w, h, uint16 array h x w) for one {GROUP, inst, TYPE_IMG} record (payload: 6 dwords then QFS)."""
    off, size = recs[(GROUP, inst, TYPE_IMG)]
    pay = d[off:off + size]
    w, h, fmt = struct.unpack_from("<3I", pay, 8)
    if fmt != 7:
        raise SystemExit("0x%08x: format %d, expected 7 (RGB565)" % (inst, fmt))
    out, _, _ = qfs.decompress(pay[0x18:])
    a = np.frombuffer(bytes(out[:w * h * 2]), dtype="<u2").reshape(h, w)
    return w, h, a


def to_rgba(a, key=True):
    r = ((a >> 11) & 31).astype(np.uint16)
    g = ((a >> 5) & 63).astype(np.uint16)
    b = (a & 31).astype(np.uint16)
    rgb = np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], -1).astype(np.uint8)
    alpha = np.where(a == KEY, 0, 255).astype(np.uint8) if key else np.full(a.shape, 255, np.uint8)
    return np.dstack([rgb, alpha])


def frames(a):
    h, w = a.shape
    fw, fh = w // 4, h // 2
    return [a[(k // 4) * fh:(k // 4 + 1) * fh, (k % 4) * fw:(k % 4 + 1) * fw] for k in range(8)]


def cmd_extract(ixf, outdir):
    os.makedirs(outdir, exist_ok=True)
    d, recs = index(ixf)
    w, h, bg = image(d, recs, BG)
    Image.fromarray(to_rgba(bg, key=False)).save(os.path.join(outdir, "bg.png"))
    comp = to_rgba(bg, key=False).copy()
    for inst, (name, x, y) in SHEETS.items():
        w, h, a = image(d, recs, inst)
        Image.fromarray(to_rgba(a)).save(os.path.join(outdir, "%s_sheet.png" % name))
        f0 = to_rgba(frames(a)[0])
        if name != "salir_door":
            fh, fw = f0.shape[:2]
            reg = comp[y:y + fh, x:x + fw]
            m = f0[..., 3:] > 0
            reg[...] = np.where(m, f0, reg)
    Image.fromarray(comp).save(os.path.join(outdir, "menu_composite_f0.png"))
    print("wrote", outdir)


def cmd_stats(ixf):
    d, recs = index(ixf)
    for inst, (name, x, y) in SHEETS.items():
        w, h, a = image(d, recs, inst)
        fr = frames(a)
        op = [(f != KEY).sum() for f in fr]
        ch = [int((fr[k] != fr[k + 1]).sum()) for k in range(7)]
        ys, xs = np.nonzero(fr[0] != KEY)
        print("0x%08x %-12s sheet %4dx%-4d frame %3dx%-3d at (%3d,%3d) bbox x%d..%d y%d..%d opaque %s changes %s" % (
            inst, name, w, h, w // 4, h // 2, x, y, xs.min(), xs.max(), ys.min(), ys.max(), op, ch))




# ------------------------------------------------------------------ preview (scratch only: it holds stock pixels)
NEW_POS = {"mp": (568, 62), "styles": (84, 60)}   # frame top-left on the 800x600 menu (menubtn default layout)


def blend_over(dst, rgba, x, y):
    h, w = rgba.shape[:2]
    reg = dst[y:y + h, x:x + w].astype(np.float32)
    a = rgba[..., 3:4].astype(np.float32) / 255.0
    reg = reg * (1 - a) + rgba[..., :3].astype(np.float32) * a
    dst[y:y + h, x:x + w] = reg.round().astype(np.uint8)


def cmd_preview(ixf, newdir, out, frame=0):
    d, recs = index(ixf)
    _, _, bg = image(d, recs, BG)
    comp = to_rgba(bg, key=False)[..., :3].copy()
    for inst, (name, x, y) in SHEETS.items():
        if name == "salir_door":
            continue
        _, _, a = image(d, recs, inst)
        f = to_rgba(frames(a)[frame])
        m = f[..., 3:] > 0
        reg = comp[y:y + f.shape[0], x:x + f.shape[1]]
        reg[...] = np.where(m, f[..., :3], reg)
    news = {}
    for key, (x, y) in NEW_POS.items():
        sh = np.asarray(Image.open(os.path.join(newdir, "menubtn_%s.png" % key)).convert("RGBA"))
        fh, fw = sh.shape[0] // 2, sh.shape[1] // 4
        r, c = divmod(frame, 4)
        fr = sh[r * fh:(r + 1) * fh, c * fw:(c + 1) * fw]
        # the game path: blend the edge with the picture, key the rest; quantize to 565 as the game does
        blend_over(comp, fr, x, y)
        news[key] = (x, y, fw, fh)
    q = comp.astype(np.uint16)
    q = (((q[..., 0] >> 3) << 11) | ((q[..., 1] >> 2) << 5) | (q[..., 2] >> 3)).astype(np.uint16)
    comp = to_rgba(q, key=False)[..., :3]
    Image.fromarray(comp).save(os.path.join(out, "preview_full_f%d.png" % frame))
    # 200% crops: each new sheet next to two stock ones of similar size
    crops = [("new mp", news["mp"]), ("new styles", news["styles"]),
             ("stock terreno", (399, 391, 155, 122)), ("stock preferencias", (260, 373, 157, 135)),
             ("stock escenario", (433, 70, 135, 138)), ("stock inicial", (274, 133, 134, 99))]
    tiles = []
    for name, (x, y, w, h) in crops:
        x0, y0 = max(0, x - 8), max(0, y - 8)
        t = Image.fromarray(comp[y0:y + h + 8, x0:x + w + 8]).resize(((w + 16) * 2, (h + 16) * 2), Image.NEAREST)
        tiles.append(t)
    W = sum(t.width for t in tiles[:3]) + 20
    H = max(t.height for t in tiles[:3]) + max(t.height for t in tiles[3:]) + 10
    sheet = Image.new("RGB", (W, H), (20, 20, 20))
    x = 0
    for t in tiles[:3]:
        sheet.paste(t, (x, 0)); x += t.width + 10
    x = 0
    for t in tiles[3:]:
        sheet.paste(t, (x, max(tt.height for tt in tiles[:3]) + 10)); x += t.width + 10
    sheet.save(os.path.join(out, "preview_200_f%d.png" % frame))
    print("wrote previews to", out)



def main(argv):
    if len(argv) >= 3 and argv[0] == "extract":
        cmd_extract(argv[1], argv[2])
    elif len(argv) >= 4 and argv[0] == "preview":
        cmd_preview(argv[1], argv[2], argv[3], int(argv[4]) if len(argv) > 4 else 0)
    elif len(argv) >= 2 and argv[0] == "stats":
        cmd_stats(argv[1])
    else:
        print(__doc__)
        return 2
    return 0




if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
