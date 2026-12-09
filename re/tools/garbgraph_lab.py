"""garbgraph lab (child garbgraph 2026-12-09, owner: the garbage graph's "Recycled" line showed garbage burnt for power).
Loads a city, optionally places buildings with the game's own placement call (place_direct.py batch, Frida on the game
thread), runs the sim for N closed months, pauses, then opens Ver datos > Graficas (Ambiente tab, Basura graph, both
preset in <inst>\\sc3resize.ini) and Cuadros (Basura tab) and dumps a frame of each (SC3RESIZE_FRAMEDUMP). Posted input
only, no focus, no z-order change. SC3RESIZE_GRAPHNEW_LOG=1: every month logs the graph's pushed values next to the game's
own "last month" getters (SIMECO iface slots 53..59), which is the check.

py -3.12 re/tools/garbgraph_lab.py --tag A --city "Berlin, Germany" [--place batch.json] [--months 3] [--lang en]
    [--keep] [--size 1600x900]"""
import argparse, os, pathlib, re, subprocess, sys, time
TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import sc3io, sc3wait, sc3pause
import vdscroll_io as vdio

DLG = r"DLGSCALE>   dialog \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] -> \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]"
GXD = r"GRAPHAXIS> dialog abs \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]"
GAME = r"GRAPHNEW> (\d+)-(\d+) game garbage last month: (.*)"
PUSH = r"GRAPHNEW> (\d+)-(\d+) pushed:((?: -?\d+)+)"
GARB = {0x2713: "incinerator", 0x272D: "waste-to-energy", 0x2714: "recycling"}
LINES = {24: "made", 25: "landfill", 26: "recycled", 27: "incinerated", 28: "exported", 31: "to-energy"}


def months(log):
    txt = log.read_text(errors="replace")
    game = {(int(y), int(m)): dict(re.findall(r"([a-z-]+) (\d+)", g)) for y, m, g in re.findall(GAME, txt)}
    push = {(int(y), int(m)): [int(v) for v in p.split()] for y, m, p in re.findall(PUSH, txt)}
    for k in push:   # an older sc3resize logs only the pushes: count those months too
        game.setdefault(k, {})
    return game, push


def open_vd(h, log):
    """Views flyout > Ver datos, flyout closed again; the dialog's client origin and factor (graphaxis_lab)."""
    _, _, cw, ch = sc3io.client_rect_on_screen(h)
    txt = log.read_text(errors="replace")
    m = re.findall(r"HUDSCALE> \d+ window\(s\) enlarged ([0-9.]+)x about \((\d+),(\d+)\)", txt)
    s = float(m[-1][0]) if m else 1.0
    cx, cy = (int(m[-1][1]), int(m[-1][2])) if m else (cw, ch)

    def q(nx, ny):
        return int(cx + s * (nx - cx)), int(cy + s * (ny - cy))
    sc3io.click(h, *q(cw - 35, ch - 257)); time.sleep(1.2)   # views category
    n1 = log.stat().st_size
    sc3io.click(h, *q(cw - 82, ch - 240))                    # Ver datos
    ok, _ = sc3wait.wait_log(log, DLG, 15 if s > 1.01 else 3, start=n1)
    if not ok:
        sc3wait.wait_log(log, GXD, 20, start=n1)
    time.sleep(1.5)
    sc3io.click(h, *q(cw - 35, ch - 257)); time.sleep(1.5)   # flyout closed
    txt = log.read_text(errors="replace")[n1:]
    dl = [d for d in re.findall(DLG, txt) if int(d[2]) - int(d[0]) >= 300]
    gx = re.findall(GXD, txt)
    if dl:
        x0, y0, x1, _ = (int(v) for v in dl[-1][4:8])
        return x0, y0, (x1 - x0) / (int(dl[-1][2]) - int(dl[-1][0]))
    if gx:
        return int(gx[-1][0]), int(gx[-1][1]), 1.0
    raise SystemExit("open Ver datos FAIL")


def main(argv):
    root = TOOLS.parents[1]   # the worktree
    ap = argparse.ArgumentParser()
    ap.add_argument("--tag", required=True); ap.add_argument("--city", default="Berlin, Germany")
    ap.add_argument("--place", default=""); ap.add_argument("--months", type=int, default=3)
    ap.add_argument("--lang", default=""); ap.add_argument("--size", default="1600x900")
    ap.add_argument("--keep", action="store_true")
    ap.add_argument("--tree", default=str(root.parents[0] / "tree")); ap.add_argument("--inst", default=str(root.parents[0] / "inst"))
    ap.add_argument("--out", default=str(root.parents[2] / "verify" / "garbgraph" / "runs"))
    a = ap.parse_args(argv)
    out = pathlib.Path(a.out) / a.tag
    out.mkdir(parents=True, exist_ok=True)
    fd = out / "fd"; fd.mkdir(exist_ok=True)
    vdio.FD = fd
    log = out / "resize.log"
    if log.exists():
        log.unlink()
    env = dict(os.environ)
    env.update({"SC3RESIZE_WINMEM": "0", "SC3RESIZE_LOG": str(log), "SC3RESIZE_FRAMEDUMP": str(fd) + "\\",
                "SC3RESIZE_GRAPHNEW_LOG": "1"})
    if a.lang:
        env["SC3MODS_LANG"] = a.lang
    city = pathlib.Path(a.tree) / "Cities" / f"{a.city}.sc3"
    p, t0 = sc3wait.launch_game(a.inst, str(city), env=env, tree=a.tree)
    os.environ["SC3_PID"] = str(p.pid)
    print(f"[1/6] launch pid {p.pid} {a.city} OK", flush=True)
    try:
        ok, _ = sc3wait.wait_log(log, r"city HUD became visible", 400)
        if not ok:
            print("[2/6] city up FAIL"); return 2
        time.sleep(5)
        h = sc3io.game_hwnd(p.pid)
        vdio.moveto(h, 60, 60); time.sleep(1)
        n0 = log.stat().st_size
        w, hh = (int(v) for v in a.size.split("x"))
        print("client", vdio.resize(h, w, hh), flush=True)
        sc3wait.wait_layout(log, n0, timeout=60)
        sc3wait.run_after_load(p.pid)
        print("[2/6] city up, running OK", flush=True)
        if a.place:
            r = subprocess.run([sys.executable, str(TOOLS / "place_direct.py"), "batch", a.place, "--free"],
                               capture_output=True, text=True, env=os.environ)
            (out / "place.txt").write_text(r.stdout + r.stderr)
            print("[3/6] placed:", (r.stdout + r.stderr).strip().splitlines()[-3:], flush=True)
        else:
            print("[3/6] nothing to place OK", flush=True)
        r = subprocess.run([sys.executable, str(TOOLS / "place_direct.py"), "dump", str(out / "occ.json")],
                           capture_output=True, text=True, env=os.environ)
        try:
            import json
            occ = json.loads((out / "occ.json").read_text())
            cnt = {}
            for o in occ:
                k = o.get("key") or []
                if len(k) == 3 and k[2] in GARB:
                    cnt[GARB[k[2]]] = cnt.get(GARB[k[2]], 0) + 1
            print(f"    garbage buildings: {cnt or 'none'} ({len(occ)} occupants)", flush=True)
        except Exception as e:
            print("    occupant dump failed", e, (r.stdout + r.stderr)[-300:], flush=True)
        x0, y0, f = open_vd(h, log)                 # the mod makes its lines (and records) once Graficas was shown
        sc3io.click(h, int(x0 + 21 * f), int(y0 + 413 * f)); time.sleep(2.5)
        txt = log.read_text(errors="replace")
        bx = re.findall(r"GRAPHNEW> boxes \S+\|(\d+)", txt)
        if not bx or bx[-1][11:12] != "1":
            sc3io.click(h, int(x0 + 303 * f), int(y0 + 279 * f)); time.sleep(1.5)   # the Basura checkbox (Ambiente tab)
        sc3io.click(h, int(x0 + 402 * f), int(y0 + 16 * f)); time.sleep(2.0)      # Ver datos closed
        game0, _ = months(log)
        sc3io.key(h, ord("4")); time.sleep(0.4)   # sc3resize: 1-4 speed
        want = len(game0) + a.months
        t1 = time.time()
        while time.time() - t1 < 900:
            g, _ = months(log)
            if len(g) >= want:
                break
            if p.poll() is not None:
                print("[4/6] game exited", p.returncode); return 3
            time.sleep(2)
        g, pu = months(log)
        print(f"[4/6] {len(g) - len(game0)} month(s) closed in {time.time() - t1:.0f} s {'OK' if len(g) >= want else 'TIMEOUT'}", flush=True)
        for k in sorted(g):
            row = pu.get(k, [])
            graph = " ".join(f"{n} {row[i]}" for i, n in LINES.items() if i < len(row))
            print(f"    {k[0]}-{k[1]:02d} game: {' '.join(f'{x} {v}' for x, v in g[k].items())}", flush=True)
            print(f"            graph: {graph}", flush=True)
        # pause (P toggles; the depth read is Frida-free) before any dialog, so the numbers hold still
        if sc3pause.pause_state(p.pid)[0] is False:
            sc3io.key(h, ord("P")); time.sleep(1.5)
        x0, y0, f = open_vd(h, log)
        print(f"[5/6] Ver datos at ({x0},{y0}) factor {f:.3f} OK", flush=True)
        shots = []
        for nm, vy, extra in (("graficas", 413, None), ("cuadros", 387, (283, 247))):
            sc3io.click(h, int(x0 + 21 * f), int(y0 + vy * f)); time.sleep(2.5)
            if extra:   # Cuadros: the Basura tab
                sc3io.click(h, int(x0 + extra[0] * f), int(y0 + extra[1] * f)); time.sleep(2.0)
            else:       # Graficas: a reopened page comes back with every group unticked (pre-existing, see RESULTS)
                bx = re.findall(r"GRAPHNEW> boxes \S+\|(\d+)", log.read_text(errors="replace"))
                if not bx or bx[-1][11:12] != "1":
                    sc3io.click(h, int(x0 + 303 * f), int(y0 + 279 * f)); time.sleep(2.0)
            vdio.dump("_pre"); time.sleep(1.0)
            pth = vdio.dump(nm)
            if pth:
                try:
                    from PIL import Image
                    im = Image.open(pth).crop((x0, y0, x0 + int(424 * f), y0 + int(440 * f)))
                    im.convert("RGB").save(out / f"{nm}.jpg", quality=88); shots.append(nm)
                except Exception as e:
                    print("crop failed", e)
        for b in list(fd.glob("*.bmp")) + list(fd.glob("_pre.png")):
            b.unlink()
        print(f"[6/6] shots {shots} {'OK' if len(shots) == 2 else 'MISSING'}", flush=True)
    finally:
        if not a.keep:
            subprocess.run(["taskkill", "/PID", str(p.pid), "/F"], capture_output=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
