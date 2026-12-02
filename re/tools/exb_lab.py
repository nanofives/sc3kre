"""exb_lab.py - one in-game check for sc3resize EXCHBTN (child exchbtn 2026-12-02): the RCI globe button.
Posted input only (sc3io), pictures from SC3RESIZE_FRAMEDUMP, the UI tree read with Frida (read only, game running).
SC3RESIZE_EXCHBTN_TEST=1 is always set: a click logs the URL it would open and no browser starts.

py -3.12 re/tools/exb_lab.py --tag T [--city Craterville] [--size 1600x900] [--lang es|en] [--env K=V ...]
    [--click] [--hover] [--mods [--pick simtropolis|hide|stock]] [--keep]

Steps: city up, resize, dump hud.png + rci.png (crop round the RCI). --hover moves over the globe and dumps (tooltip).
--click clicks the globe and checks the log for the click line. --mods opens Options > Preferences > Opciones de mods
and dumps the page; --pick then clicks that radio, OK, and dumps the RCI again (live apply).
Output MAIN/verify/exchbtn/runs/<tag>/ (resize.log, fd/*.png, sc3mods.log). The game (own PID) is stopped unless --keep."""
import argparse, os, pathlib, re, shutil, subprocess, sys, time
TOOLS = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import sc3io, sc3wait
import vdscroll_io as vdio

ABS = r"EXCHBTN> ([^:]+): mode (\w+), button 0x7d1 abs \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] (\w+)"
DLG = "SIMUI.DLL+0xa4d64"; FLY = "SIMUI.DLL+0xa9a80"; SIDE = "SIMUI.DLL+0xa9834"; CAT = "SIMUI.DLL+0xa8f60"


def crop(png, box, out):
    from PIL import Image
    with Image.open(png) as im:
        l, t, r, b = (max(0, box[0]), max(0, box[1]), min(im.width, box[2]), min(im.height, box[3]))
        im.crop((l, t, r, b)).resize(((r - l) * 2, (b - t) * 2), Image.NEAREST).save(out)


def main(argv):
    root = TOOLS.parents[1]   # the worktree
    ap = argparse.ArgumentParser()
    ap.add_argument("--tag", required=True); ap.add_argument("--city", default="Craterville")
    ap.add_argument("--size", default="1600x900"); ap.add_argument("--lang", default="es")
    ap.add_argument("--env", action="append", default=[])
    ap.add_argument("--click", action="store_true"); ap.add_argument("--hover", action="store_true")
    ap.add_argument("--mods", action="store_true"); ap.add_argument("--pick", default="")
    ap.add_argument("--settle", type=float, default=6.0)
    ap.add_argument("--tree", default=str(root.parents[0] / "tree")); ap.add_argument("--inst", default=str(root.parents[0] / "inst"))
    ap.add_argument("--out", default=str(root.parents[2] / "verify" / "exchbtn" / "runs"))
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args(argv)
    out = pathlib.Path(a.out) / a.tag
    out.mkdir(parents=True, exist_ok=True)
    fd = out / "fd"; fd.mkdir(exist_ok=True)
    vdio.FD = fd
    log = out / "resize.log"
    if log.exists():
        log.unlink()
    ini = pathlib.Path(a.inst) / "sc3resize.ini"
    if a.lang == "en":   # LANGSEL: the game's English-UK text, the mods' English tables
        ini.write_text("[language]\nfolder=English-UK\n[hud]\nlang=en\n")
    elif ini.exists():
        ini.unlink()
    env = dict(os.environ)
    env.update({"SC3RESIZE_WINMEM": "0", "SC3RESIZE_LOG": str(log), "SC3RESIZE_FRAMEDUMP": str(fd) + "\\",
                "SC3RESIZE_EXCHBTN_TEST": "1", "SC3PERF_OVERLAY": "0"})
    if a.lang == "en":
        env["SC3MODS_LANG"] = "en"
    for kv in a.env:
        k, v = kv.split("=", 1); env[k] = v
    city = pathlib.Path(a.tree) / "Cities" / f"{a.city}.sc3"
    p, _ = sc3wait.launch_game(a.inst, str(city), env=env, tree=a.tree)
    os.environ["SC3_PID"] = str(p.pid)
    n = 3 + a.hover + a.click + a.mods + bool(a.pick)
    k = 1
    print(f"[{k}/{n}] launch pid {p.pid} city {city.name} lang {a.lang} env {a.env} OK", flush=True)
    rc = 0
    try:
        ok, _ = sc3wait.wait_log(log, r"city HUD became visible", 400)
        if not ok:
            print(f"[2/{n}] city up FAIL"); return 2
        time.sleep(a.settle)
        h = sc3io.game_hwnd()
        vdio.moveto(h, 60, 60); time.sleep(1)
        n0 = log.stat().st_size
        w, hh = (int(v) for v in a.size.split("x"))
        vdio.resize(h, w, hh)
        sc3wait.wait_layout(log, n0, timeout=60)
        time.sleep(3)
        _, _, cw, ch = sc3io.client_rect_on_screen(h)
        txt = log.read_text(errors="replace")
        m = re.findall(r"HUDSCALE> \d+ window\(s\) enlarged ([0-9.]+)x about \((\d+),(\d+)\)", txt)
        s = float(m[-1][0]) if m else 1.0
        cx, cy = (int(m[-1][1]), int(m[-1][2])) if m else (cw, ch)

        def q(nx, ny):
            return int(cx + s * (nx - cx)), int(cy + s * (ny - cy))
        sc3io.key(h, 0x50); time.sleep(2.0)   # P: unpause (sc3resize PAUSEKEY) - never attach Frida to a paused game
        import frida
        from uiwin_dump import JS as UIJS
        sess = frida.attach(p.pid)
        sc = sess.create_script(UIJS); sc.load()

        def vis():
            nodes = sc.exports_sync.d(4, False)["nodes"]
            byp = {x["p"]: x for x in nodes}
            res = []
            for x in nodes:
                ok2, y = bool(x.get("vis")), x
                while ok2 and y["parent"] in byp:
                    y = byp[y["parent"]]; ok2 = bool(y.get("vis"))
                if ok2:
                    res.append(x)
            return res

        def globe():   # the RCI's child whose local rect spans rows 0..30 (the tab); NATIVE abs rect
            nodes = sc.exports_sync.d(4, True)["nodes"]
            rci = [x for x in nodes if x.get("cls") == "SIMUI.DLL+0xab274"]
            if not rci:
                return None, None
            kid = [x for x in nodes if x["parent"] == rci[0]["p"] and x.get("loc") and x["loc"][1] == 0 and x["loc"][3] == 30]
            return rci[0], (kid[0] if kid else None)
        R0, G0 = globe()
        b = [("tree", "", *(G0["abs"] if G0 else (0, 0, 0, 0)), "visible" if G0 and G0.get("vis") else "hidden")] if R0 else []
        k = 2
        print(f"[{k}/{n}] city up, client {cw}x{ch} HUD {s} RCI {R0['abs'] if R0 else None} globe {G0['abs'] if G0 else None} "
              f"vis {G0.get('vis') if G0 else None} OK", flush=True)
        sc3io.move(h, cw // 3, ch // 3, repeat=1); time.sleep(1.5)
        vdio.dump("hud")
        if b:   # crop round the RCI: the button rect native -> shown, then a margin
            l, t, r, bb = (int(v) for v in b[-1][2:6])
            x0, y0 = q(l - 30, t - 20); x1, y1 = q(r + 50, bb + 80)
            crop(fd / "hud.png", (x0, y0, x1, y1), fd / "rci.png")
        k += 1; print(f"[{k}/{n}] hud dump OK", flush=True)
        if a.hover and b:
            l, t, r, bb = (int(v) for v in b[-1][2:6])
            gx, gy = q((l + r) // 2, (t + bb) // 2)
            for _ in range(6):
                sc3io.move(h, gx, gy, repeat=1); time.sleep(0.4)
            time.sleep(2.0)
            vdio.dump("hover")
            x0, y0 = q(l - 200, t - 60); x1, y1 = q(r + 60, bb + 80)
            crop(fd / "hover.png", (x0, y0, x1, y1), fd / "hover_crop.png")
            k += 1; print(f"[{k}/{n}] hover dump OK", flush=True)
        if a.click and b:
            l, t, r, bb = (int(v) for v in b[-1][2:6])
            gx, gy = q((l + r) // 2, (t + bb) // 2)
            n1 = log.stat().st_size
            sc3io.move(h, gx, gy, repeat=2); sc3io.click(h, gx, gy)
            ok, line = sc3wait.wait_log(log, r"EXCHBTN> (click: would open|globe button clicked|ShellExecute)", 8, start=n1)
            time.sleep(2.0)
            vdio.dump("after_click")
            new = log.read_text(errors="replace")[n1:]
            got = [x for x in new.splitlines() if "EXCHBTN>" in x]
            k += 1; print(f"[{k}/{n}] click at ({gx},{gy}): {' | '.join(got) or 'no EXCHBTN line'} {'OK' if got else 'FAIL'}", flush=True)
            if not got:
                rc = 1
        if a.mods:
            def ctr(r):
                return q((r[0] + r[2]) // 2, (r[1] + r[3]) // 2)
            v = vis()
            panel = [x for x in v if x.get("cls") == SIDE][0]
            side = sorted([x["abs"] for x in v if x["parent"] == panel["p"] and x.get("cls") == CAT], key=lambda r: r[1])
            sc3io.click(h, *ctr(side[8])); time.sleep(1.5)
            v = vis()
            fly = [x for x in v if x.get("cls") == FLY]
            items = sorted([x["abs"] for x in v if fly and x["parent"] == fly[0]["p"]], key=lambda r: r[1])
            if items:
                sc3io.click(h, *ctr(items[0])); time.sleep(2.5)
            n2 = log.stat().st_size
            ok, _ = sc3wait.wait_log(log, r"MODSPAGE> \d+ game controls", 10)
            txt = log.read_text(errors="replace")
            dl = re.findall(r"DLGSCALE>   dialog \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\] -> \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", txt)
            d = [x for x in vis() if x.get("cls") == DLG and x["abs"][2] - x["abs"][0] >= 400]
            if not d:
                print(f"[{k + 1}/{n}] Preferences not found FAIL"); return 2
            dr = d[0]["abs"]

            def dm(px, py):   # dialog-local native -> client (DLGSCALE about its own centre)
                X, Y = dr[0] + px, dr[1] + py
                if s == 1.0:
                    return X, Y
                ww, hh2 = dr[2] - dr[0], dr[3] - dr[1]
                f = min(s, cw / float(ww), ch / float(hh2))
                ccx, ccy = (dr[0] + dr[2]) / 2.0, (dr[1] + dr[3]) / 2.0
                return int(round(ccx + f * (X - ccx))), int(round(ccy + f * (Y - ccy)))
            sc3io.click(h, *dm(80, 448)); time.sleep(2.0)   # "Opciones de mods..."
            sc3io.move(h, *dm(240, 20), repeat=1); time.sleep(1.0)
            vdio.dump("modspage")
            r = [x for x in re.findall(r"EXCHBTN> page row .*", log.read_text(errors="replace"))]
            k += 1; print(f"[{k}/{n}] mods page dumped, dialog {dr} {r[-1] if r else ''} OK", flush=True)
            if a.pick:
                rows = re.findall(r"EXCHBTN> page radio (\w+) local \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", log.read_text(errors="replace"))
                want = [x for x in rows if x[0] == a.pick]
                if want:
                    l, t, rr, bb = (int(v2) for v2 in want[-1][1:])
                    sc3io.click(h, *dm(l + 8, (t + bb) // 2)); time.sleep(1.0)
                    vdio.dump("modspage_pick")
                    n3 = log.stat().st_size
                    sc3io.click(h, *dm(450, 448))   # the OK tick (x 432.., the LANGSEL note)
                    sc3wait.wait_log(log, r"MODSPAGE> OK", 10, start=n3); time.sleep(1.5)
                    sc3io.move(h, cw // 3, ch // 3, repeat=1); time.sleep(1.5)
                    vdio.dump("after_ok")
                    t2 = log.read_text(errors="replace")[n3:]
                    got = [x for x in t2.splitlines() if "EXCHBTN>" in x or "MODSPAGE> OK" in x]
                    _, G1 = globe()
                    print("   globe after OK:", G1["abs"] if G1 else None, "vis", G1.get("vis") if G1 else None, flush=True)
                    if b:
                        l, t, rr, bb = (int(v2) for v2 in b[-1][2:6])
                        x0, y0 = q(l - 30, t - 20); x1, y1 = q(rr + 50, bb + 80)
                        crop(fd / "after_ok.png", (x0, y0, x1, y1), fd / "rci_after_ok.png")
                    k += 1; print(f"[{k}/{n}] pick {a.pick}: {' | '.join(got)} {'OK' if got else 'FAIL'}", flush=True)
                else:
                    k += 1; print(f"[{k}/{n}] pick {a.pick}: no radio logged FAIL", flush=True); rc = 1
        for f in fd.glob("*.bmp"):
            f.unlink()
        sess.detach()
        time.sleep(4.0)   # the mod's log is buffered: read the verdicts from the whole log at the end
        full = log.read_text(errors="replace")
        ex = [x.split("] ", 1)[-1] for x in full.splitlines() if "EXCHBTN>" in x]
        (out / "exchbtn_lines.txt").write_text("\n".join(ex) + "\n")
        clicked = any("globe button clicked" in x for x in ex)
        picked = any(x.startswith("EXCHBTN> mods page:") for x in ex)
        verdict = []
        if a.click:
            verdict.append(f"click logged {'yes' if clicked else 'no'}")
        if a.pick:
            verdict.append(f"pick applied {'yes' if picked else 'no'}")
        for x in ex:
            print("   ", x, flush=True)
        k = n; print(f"[{k}/{n}] {a.tag} done: {', '.join(verdict) or 'no checks'} "
                     f"{'OK' if all('yes' in v for v in verdict) else 'FAIL'}", flush=True)
    finally:
        try:
            shutil.copy(pathlib.Path(a.inst) / "sc3mods.log", out / "sc3mods.log")
        except OSError:
            pass
        if not a.keep and p.poll() is None:
            subprocess.run(["taskkill", "/PID", str(p.pid), "/F"], capture_output=True)
        for f in fd.glob("*.bmp"):
            try:
                f.unlink()
            except OSError:
                pass
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
