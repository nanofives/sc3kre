"""mpinet_pics.py - the Multiplayer window's router row and the join messages, one game (stream mpinet, 2026-12-05).

  py -3.12 re/tools/sc3mp/mpinet_pics.py --tree <dev\\mpinet\\tree> --inst <dev\\mpinet\\inst> --out <dir> --lang es|en
         --dead-ip <an unused LAN address> [--router dry|real]

Steps (posted input only: sc3mp control lines; pictures from SC3RESIZE_FRAMEDUMP, PNG + JPEG 1400 px):
  01 no session: router row before hosting ("Amigos fuera de tu red", button "Abrir puerto")
  02 join a port where nobody listens (127.0.0.1:<port+7>): the "nobody is hosting" message
  03 join an unused LAN address (--dead-ip): the "the host does not answer" message after the 10 s connect timeout.
     The address must be on this LAN and unused (only ARP requests leave this PC)
  04 hosting with the option off: "Puerto cerrado en el router / En tu red: <LAN ip>"
  05 router option on: --router dry = SC3MP_UPNP=dry (discovery + external address only, nothing changed on the router);
     --router real = a real mapping (needs the owner's OK), read back, then removed by "router 0" and by leaving
     The public address is masked in the window (SC3MP_UPNP_MASK=1) and in the logs written here.
Prints "[N/M] step STATUS". Only the PID this script started is stopped.
"""
import argparse
import os
import re
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE), "mplan"))
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402
from mplan_pics import shot  # noqa: E402

STEPS = 6
n = [0]
RX_IP = re.compile(r"\b(\d{1,3}\.\d{1,3})\.\d{1,3}\.\d{1,3}\b")


def mask(text):
    def r(m):
        a = m.group(0)
        if a.startswith(("192.168.", "10.", "127.", "0.")) or re.match(r"172\.(1[6-9]|2\d|3[01])\.", a) or re.match(r"100\.(6[4-9]|[7-9]\d|1[01]\d|12[0-7])\.", a):
            return a
        return m.group(1) + ".x.x"
    return RX_IP.sub(r, text)


def say(ctx, what, ok):
    n[0] += 1
    print("[%d/%d] %s %s" % (n[0], STEPS, what, ok), flush=True)
    ctx.say("STEP %s %s" % (what, mask(str(ok))))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--lang", choices=["es", "en"], default="es")
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("--dead-ip", required=True)
    ap.add_argument("--router", choices=["dry", "real"], default="dry")
    a = ap.parse_args()
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    ctx = T.Ctx(a, "pics_%s_%s" % (a.lang, a.router))
    L = a.lang
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    env.update({"SC3RESIZE_CIVDLG": "0", "SC3MP_UI_OPEN": "1", "SC3PERF_OVERLAY": "0", "SC3MP_UPNP_MASK": "1",
                "SC3RESIZE_FRAMEDUMP": os.path.join(out, "A_")})
    if a.router == "dry":
        env["SC3MP_UPNP"] = "dry"
    else:   # the owner's terms for a real router test: 600 s lease, this description, no permanent fallback
        env["SC3MP_UPNP_LEASE"] = "600"
        env["SC3MP_UPNP_DESC"] = "SC3 multiplayer test"
    if L == "en":
        env["SC3MODS_LANG"] = "en"

    def ini(dst):
        p = os.path.join(dst, "sc3resize.ini")
        if L == "en":
            open(p, "w").write("[language]\nfolder=English-UK\n[hud]\nlang=en\n")
        elif os.path.exists(p):
            os.remove(p)
        open(os.path.join(dst, "sc3mp.ini"), "w").write("[ui]\nname=Ana\nport=%d\nhost=%s\n[net]\nupnp=0\n" % (a.port, a.dead_ip))

    ok = True
    res = {}
    try:
        A = T.Game(ctx, "A", city=M.CITY, env=env, inst=ctx.clone("A", ini))
        okA = A.wait(lambda st: st.get("city"), 400, "A city") and A.wait_log(r"UI> window built[^\r\n]*", 120, "A window")
        time.sleep(4)
        say(ctx, "no session", "OK" if okA and shot(ctx, out, "A", "01_%s_sin_sesion" % L) else "FAIL")

        A.ctl("join 127.0.0.1 %d Ana" % (a.port + 7))
        st = A.wait(lambda st: st.get("state") == "ERROR", 30, "refused")
        res["refused"] = st and st.get("error_en")
        time.sleep(2)
        okR = bool(st) and "Nobody is hosting" in st.get("error_en", "")
        say(ctx, "join refused: %s" % res["refused"], "OK" if okR and shot(ctx, out, "A", "02_%s_nadie_hospeda" % L) else "FAIL")
        A.ctl("leave")
        A.wait(lambda st: st.get("state") == "IDLE", 10, "idle")

        t0 = time.time()
        A.ctl("join %s %d Ana" % (a.dead_ip, a.port))
        st = A.wait(lambda st: st.get("state") == "ERROR", 40, "timeout")
        res["timeout"] = st and st.get("error_en")
        res["timeout_s"] = round(time.time() - t0, 1)
        time.sleep(2)
        okT = bool(st) and "does not answer" in st.get("error_en", "")
        say(ctx, "join timed out after %.1f s: %s" % (res["timeout_s"], res["timeout"]), "OK" if okT and shot(ctx, out, "A", "03_%s_no_contesta" % L) else "FAIL")
        A.ctl("leave")
        A.wait(lambda st: st.get("state") == "IDLE", 10, "idle")

        A.ctl("host %d Ana" % a.port)
        st = A.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting")
        time.sleep(3)
        st = A.status()
        res["closed_l1"], res["closed_l2"] = st.get("router_l1"), st.get("router_l2")
        say(ctx, "hosting, option off: %s / %s" % (res["closed_l1"], res["closed_l2"]), "OK" if shot(ctx, out, "A", "04_%s_hospedando_puerto_cerrado" % L) else "FAIL")

        A.ctl("router 1")
        st = A.wait(lambda st: st.get("router_state") in ("2", "3", "4", "5"), 30, "router answered")
        if a.router == "real" and st and st.get("router_state") == "2":
            A.wait(lambda st: st.get("router_check") in ("0", "1"), 15, "loopback check")
        time.sleep(3)
        st = A.status()
        for k in ("router_state", "router_class", "router_check", "router_model", "router_detail", "router_l1", "router_l2"):
            res[k] = mask(st.get(k, ""))
        tag = "05_%s_%s" % (L, "router_prueba" if a.router == "dry" else "puerto_abierto")
        say(ctx, "router: state %s, %s | %s | %s" % (res["router_state"], res["router_detail"], res["router_l1"], res["router_l2"]),
            "OK" if st and shot(ctx, out, "A", tag) else "FAIL")
        if a.router == "real":
            A.ctl("router 0")
            st = A.wait(lambda st: st.get("router_state") == "0", 30, "mapping removed")
            res["removed"] = bool(st)
            A.ctl("leave")
            time.sleep(2)
            say(ctx, "mapping removed: %s" % res["removed"], "OK" if st else "FAIL")
        else:
            A.ctl("leave")
            time.sleep(2)
            say(ctx, "left", "OK")
    except Exception as e:   # noqa: BLE001
        import traceback
        ctx.say("harness error %r %s" % (e, traceback.format_exc()))
        ok = False
    ctx.say("RESULT %s" % mask(repr(res)))
    ctx.checks.append((ok, "ran"))
    r = ctx.finish()
    for f in os.listdir(out):
        if f.endswith(".bmp") or f.endswith("_req"):
            try:
                os.remove(os.path.join(out, f))
            except OSError:
                pass
    # the log copies sc3mp.log: mask any public address in it
    lp = os.path.join(a.out, "pics_%s_%s.log" % (a.lang, a.router))
    try:
        t = open(lp, encoding="utf-8", errors="replace").read()
        open(lp, "w", encoding="utf-8").write(mask(t))
    except OSError:
        pass
    sys.exit(0 if r and ok else 1)


if __name__ == "__main__":
    main()
