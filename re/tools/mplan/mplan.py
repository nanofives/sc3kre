"""mplan.py - one side of a two-PC sc3mp session (stream mplan 2026-12-03, mplan2 2026-12-04).

Each PC runs ONE game and this script for its own role; the two sides meet only through the real session (TCP).
Built on mptest.py's Game / Ctx (one mods-folder copy per game, status + ctl files) and mpturn_test.py's 60-day script.

  host (LIVING-PC):  py -3.12 mplan.py --role host  --tree <tree> --inst <inst> --out <dir> [--mode stock|allmods] two60
  guest (MARIANO-PA): py -3.12 mplan.py --role guest --peer <host IPv4> --tree <tree> --inst <inst> --out <dir> \
                          [--mode stock|allmods] [--join ctl|window] two60

tests (both sides run the same test name, the host first):
  two60   host hosts, guest joins, host starts when the guest is in the lobby; both mayors run their half of mpturn's
          SCRIPT60 (A = host, B = guest) through the game's own tools; both save at boundary 60 to <out>/<test>_<role>.sc3.
          The host compares every boundary hash (hash_ok / hash_bad in its status). The saves are compared afterwards
          with cmpsec.py once the guest's file is on the host PC.
  pause   pause from the guest at day 8, one command from each mayor while paused, resume, save at 30
  resync  the guest pokes its funds at day 12: mismatch, RESYNC, epoch 2 to 40
  rejoin  (mplan2) the guest's game is killed at day 20, a fresh guest game rejoins under the same name (gets its id
          back), epoch 2, both save at session day 60
  third   (mplan2) the guest PC runs a second game "Caro" that joins at day 8: three players, save at 30 of the last epoch
  undo    (mplan2, allmods) mpundo's 12 paused steps, each by one mayor on its own PC, incl. the refused undo / redo
  modcmd  (mplan2, allmods) TAB rotation by both mayors, Mover of A's building by B
  budget  (mplan2) A holds Budget 16 s at day 6, B waits; B holds at day 16, A waits; save at 40
  gameover (mplan2) host --city "Europolis 1024 old.sc3" (the pre-repair copy from stage/backup_cities, copied into the
          host tree: its first year end leaves about -3.3M and the advisor fires at +367); fired on both, the guest picks
          Cargar (leaves), the host picks Cargar (ends); the 1024 hash cost (hash_ms_avg). --debt-at k: fundsat too
The cross-PC compare of saves, APPLY lines and probe tables runs on the host afterwards: mplan_cmp.py.

--mode stock    SC3MODS_LIST=sc3winonly.dll;sc3perf.dll;sc3mp.dll (windowed stock + sc3mp; sessions require sc3perf)
--mode allmods  every mod in <inst> (SC3MODS_LIST unset), SC3RESIZE_CIVDLG=0 (as mpturn's all-mods run)
Both: SC3MODS_LOCKSTEP=1, SC3MP_TEST=1 (the same SC3* switches on both sides, or the host refuses the guest by name).
--join ctl      the guest joins through its control file (sc3mp_ctl_<pid>.txt "join <ip> <port> <name>")
--join window   the guest opens the Multiplayer window at start (SC3MP_UI_OPEN=1, address/port/name prefilled in
                sc3mp.ini [ui]) and joins with one POSTED click on its Join button (sc3io: PostMessage, no cursor, no
                focus). If the click does not register within 10 s the run says so and falls back to the ctl join.
--bind-loopback (dry runs on one PC only) spawns the game under Frida and rewrites sc3mp's listen bind from 0.0.0.0 to
                127.0.0.1, so a one-PC rehearsal raises no Windows Firewall prompt. Never use it for the real LAN run.

Output: <out>/<test>_<role>.log (transcript, local paths scrubbed), <out>/<test>_<role>.json (summary: status at each
step, ping, hold_ms_max, days/s, save SHA-256), <out>/<test>_<role>.sc3 (save, not for git), sc3mp.log copy.
Prints "[N/M] step STATUS" lines. Only the PID this script started is ever stopped.
"""
import argparse
import ctypes
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TOOLS, "sc3mp"))
sys.path.insert(0, TOOLS)
import mptest as T  # noqa: E402
import mpturn_test as M  # noqa: E402

CITY = "Frankfurt, Germany.sc3"
CITY2 = "Farmsville.sc3"       # the fresh game that rejoins / joins third has another city loaded: the session's replaces it
NAMES = {"host": "Ana", "guest": "Beto"}
TAGS = {"host": "A", "guest": "B"}


def sha(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


class Proc:
    """poll()/wait()/returncode for a PID this script spawned through Frida (no Popen object there)"""
    def __init__(self, pid):
        self.pid, self.returncode = pid, None
        self.h = ctypes.windll.kernel32.OpenProcess(0x00100000 | 0x1000, False, pid)   # SYNCHRONIZE | QUERY_LIMITED

    def poll(self):
        if self.returncode is None and self.h:
            if ctypes.windll.kernel32.WaitForSingleObject(self.h, 0) == 0:
                code = ctypes.c_ulong()
                ctypes.windll.kernel32.GetExitCodeProcess(self.h, ctypes.byref(code))
                self.returncode = code.value
        return self.returncode

    def wait(self, timeout=None):
        t0 = time.time()
        while self.poll() is None:
            if timeout is not None and time.time() - t0 > timeout:
                raise subprocess.TimeoutExpired("pid %d" % self.pid, timeout)
            time.sleep(0.2)
        return self.returncode


BIND_JS = r"""
function caller(ctx) {
  const r = Thread.backtrace(ctx, Backtracer.ACCURATE).slice(0, 4).map(a => {
    const m = Process.findModuleByAddress(a);
    return m ? m.name + '+0x' + a.sub(m.base).toString(16) : a.toString();
  });
  return r.join(' < ');
}
function hook() {
  const m = Process.findModuleByName('ws2_32.dll');
  if (!m) return false;
  Interceptor.attach(m.getExportByName('bind'), { onEnter(args) {
    const sa = args[1];
    if (sa.readU16() === 2 && sa.add(4).readU32() === 0) {
      sa.add(4).writeU32(0x0100007f);
      send('bind socket ' + args[0] + ' 0.0.0.0:' + ((sa.add(2).readU8() << 8) | sa.add(3).readU8()) +
           ' rewritten to 127.0.0.1, from ' + caller(this.context));
    }
  }});
  Interceptor.attach(m.getExportByName('listen'), { onEnter(args) {
    send('listen socket ' + args[0] + ' from ' + caller(this.context));
  }});
  send('bind + listen hooks on ws2_32 ' + m.base);
  return true;
}
if (!hook()) { const t = setInterval(() => { if (hook()) clearInterval(t); }, 100); }
"""


class LoopbackGame(T.Game):
    """mptest.Game, but spawned under Frida with the listen bind rewritten to 127.0.0.1 (one-PC rehearsal only)"""
    def __init__(self, ctx, tag, city=CITY, env=None, inst=None):
        import frida
        self.ctx, self.tag = ctx, tag
        self.inst = inst or ctx.clone(tag)
        apps = os.path.join(ctx.tree, "Apps")
        e = dict(os.environ)
        e.update({"SC3MODS_DIR": self.inst, "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0"})
        for k in [k for k in e if k.upper().startswith("SC3MP_") or k.upper() in ("SC3MODS_OFF", "SC3MODS_LIST")]:
            e.pop(k)
        if env:
            e.update(env)
        e = {k: v for k, v in e.items() if v != ""}
        args = [os.path.join(apps, "SC3U.exe")] + ([os.path.join(ctx.tree, "Cities", city)] if city else [])
        self.pid = frida.spawn(args, cwd=apps, env=e)
        self.p = Proc(self.pid)
        self.session = frida.attach(self.pid)
        self.script = self.session.create_script(BIND_JS)
        self.script.on("message", lambda m, d: ctx.say("%s frida: %s" % (tag, m.get("payload", m))))
        self.script.load()
        frida.resume(self.pid)
        ctx.say("%s: pid %d (Frida spawn, bind -> loopback), mods %s, city %s, env %s" % (tag, self.pid, os.path.basename(self.inst), city, env or {}))
        ctx.started.append(self)


def make_env(a):
    env = dict(M.ENV)
    env.pop("SC3MP_HASHDUMP", None)
    if a.mode == "stock":
        env["SC3MODS_LIST"] = "sc3winonly.dll;sc3perf.dll;sc3mp.dll"   # sessions require sc3perf (mprejoin, owner)
    else:
        env["SC3RESIZE_CIVDLG"] = "0"
    for kv in a.env:
        k, v = kv.split("=", 1)
        env[k] = v
    if a.role == "guest" and a.join == "window":
        env["SC3MP_UI_OPEN"] = "1"
    if a.shots:   # pictures of this mayor's screen (sc3resize FRAMEDUMP, allmods) with the Multiplayer window open
        os.makedirs(os.path.abspath(a.shots), exist_ok=True)
        env["SC3RESIZE_FRAMEDUMP"] = os.path.join(os.path.abspath(a.shots), TAGS[a.role] + "_")
        env["SC3MP_UI_OPEN"] = "1"
    return env


def prefill_ui(peer, port, name):
    def mutate(dst):
        p = os.path.join(dst, "sc3mp.ini")
        lines = []
        if os.path.exists(p):
            lines = [l for l in open(p, encoding="latin-1").read().splitlines()]
        out, skip = [], False
        for l in lines:                       # drop an old [ui] section, keep the rest
            if l.strip().lower().startswith("["):
                skip = l.strip().lower() == "[ui]"
            if not skip:
                out.append(l)
        out += ["[ui]", "host=%s" % peer, "port=%d" % port, "name=%s" % name]
        open(p, "w", encoding="latin-1").write("\r\n".join(out) + "\r\n")
    return mutate


def window_join(ctx, g, timeout=10.0):
    """one posted click on the window's Join button, located from the window rect sc3mp_ui logs"""
    import sc3io
    m = g.wait_log(r"UI> window built: 0x[0-9A-F]+ at \[(-?\d+) (-?\d+) (-?\d+) (-?\d+)\]", 120, "window built")
    if not m:
        return False, "the window was not built"
    l, t, r, b = (int(v) for v in m.groups())
    # sc3mp_ui.c build(): window centred in the root (layout_rect), Join button at local (128, g_top + 54), 100 x 26,
    # g_top = FRAME 8 + TITLE_H 30 + 10. Root (virtual) width = 2 * l + UI_W 420.
    vw = 2 * l + (r - l)
    jx, jy = l + 128 + 50, t + 8 + 30 + 10 + 54 + 13
    sc3io._make_dpi_aware()
    hwnd = sc3io.game_hwnd(g.pid)
    from ctypes import wintypes
    rc = wintypes.RECT()
    ctypes.windll.user32.GetClientRect(wintypes.HWND(hwnd), ctypes.byref(rc))
    s = (rc.right - rc.left) / float(vw)
    ctx.say("%s: window [%d %d %d %d], root width %d, client %dx%d, scale %.3f, Join at virtual (%d, %d) -> posted (%d, %d)"
            % (g.tag, l, t, r, b, vw, rc.right - rc.left, rc.bottom - rc.top, s, jx, jy, round(jx * s), round(jy * s)))
    sc3io.click(hwnd, round(jx * s), round(jy * s))
    ok = g.wait_log(r"UI> Join clicked[^\r\n]*", timeout, "Join click")
    g.ui_geom = (hwnd, s, l, t)
    return bool(ok), (ok.group(0) if ok else "no 'UI> Join clicked' line")


def window_close(ctx, g):
    """one posted click on the window's Close button (local (UI_W 420 - 120, g_top + 54), 100 x 26)"""
    import sc3io
    geom = getattr(g, "ui_geom", None)
    if not geom:
        return "no window geometry"
    hwnd, s, l, t = geom
    cx, cy = l + 420 - 120 + 50, t + 8 + 30 + 10 + 54 + 13
    # LAN run 2 (2026-12-03): on MARIANO-PA one posted Close click in the lobby did not register, so the click is
    # repeated up to 3 times. Cause (mpchat 2026-12-04, verify/mpchat/RESULTS.md): that click landed inside the guest's
    # city load (the host had already pressed Start); a click posted during the load is lost on any PC
    # (re/tools/mplan/mpchat_closeload.py), the next one after the load works.
    for i in range(3):
        sc3io.click(hwnd, round(cx * s), round(cy * s))
        if g.wait_log(r"UI> window closed", 4, "Close click %d" % (i + 1)):
            return "closed (click %d)" % (i + 1)
    return "the Close click did not register (3 clicks)"


def session_up(ctx, a, res, say):
    role, tag, name = a.role, TAGS[a.role], NAMES[a.role]
    env = make_env(a)
    inst = None
    if role == "guest" and a.join == "window":
        inst = ctx.clone(tag, prefill_ui(a.peer, a.port, name))
    cls = LoopbackGame if a.bind_loopback else T.Game
    g = cls(ctx, tag, city=a.city, env=env, inst=inst)
    res["pid"] = g.pid
    res["_game"] = g
    if not g.wait(lambda st: st.get("city"), 400, "city loaded"):
        say("game up", "FAIL (no city loaded)"); return g, False
    say("game up", "OK pid %d" % g.pid)
    t_sess = time.time()
    if role == "host":
        g.ctl("host %d %s" % (a.port, name))
        if not g.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 30, "hosting"):
            say("session", "FAIL (not hosting: %s)" % g.status().get("error", "?")); return g, False
        ctx.say("A: hosting on port %d; waiting up to %d s for the guest" % (a.port, a.wait_peer))
        if not g.wait(T.nplayers(2), a.wait_peer, "guest in the lobby"):
            say("session", "FAIL (no guest within %d s)" % a.wait_peer); return g, False
        time.sleep(3)
        st = g.status()
        res["lobby_players"] = st.get("players_list")
        say("session", "OK guest in the lobby: %s" % st.get("players_list"))
        g.ctl("start")
    else:
        joined = False
        t0 = time.time()
        attempt = 0
        while time.time() - t0 < a.wait_peer and not joined:
            attempt += 1
            if a.join == "window" and attempt == 1:
                ok, why = window_join(ctx, g)
                res["window_click"] = why
                if not ok:
                    ctx.say("B: window Join click did not register (%s): falling back to the ctl join" % why)
                    g.ctl("join %s %d %s" % (a.peer, a.port, name))
            else:
                g.ctl("join %s %d %s" % (a.peer, a.port, name))
            time.sleep(2.0)                   # the ctl file is read every 250 ms: do not judge the old status
            st = g.wait(lambda st: (st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1")
                        or st.get("state") in ("ERROR", "IDLE") and st.get("error"), 30, "welcomed or refused")
            if st and st.get("state") == "JOINING":
                joined = True
                break
            ctx.say("B: attempt %d not welcomed (state %s, error %s); retry in 10 s"
                    % (attempt, (st or g.status()).get("state"), (st or g.status()).get("error")))
            g.ctl("leave")
            time.sleep(10)
        res["join_attempts"] = attempt
        if not joined:
            say("session", "FAIL (not welcomed after %d attempts: %s)" % (attempt, g.status().get("error"))); return g, False
        time.sleep(3)
        res["lobby_players"] = g.status().get("players_list")
        if a.join == "window" and a.close_window == "lobby":
            res["window_close"] = window_close(ctx, g)
            ctx.say("B: window close in the lobby (before the city transfer): %s" % res["window_close"])
        say("session", "OK welcomed after %d attempt(s): %s" % (attempt, res["lobby_players"]))
    res["t_session_s"] = round(time.time() - t_sess, 1)
    t_run = time.time()
    if not g.wait(lambda st: st.get("state") == "RUNNING" and st.get("turn_state") not in (None, "OFF"), 600, "running + turns"):
        say("running", "FAIL (%s)" % g.status()); return g, False
    res["t_start_to_running_s"] = round(time.time() - t_run, 1)
    say("running", "OK after %.1f s" % res["t_start_to_running_s"])
    if role == "guest" and a.join == "window" and a.close_window == "running":
        res["window_close"] = window_close(ctx, g)
        ctx.say("B: window close: %s" % res["window_close"])
    return g, True


def save_path(a, test):
    p = os.path.join(os.path.abspath(a.out), "%s_%s.sc3" % (test, a.role))
    if os.path.exists(p):
        os.remove(p)
    return p


def finish(ctx, a, res, say, g, save, min_ok, label="saved"):
    """wait for the save at the saveat boundary, record status + save hash; host: no mismatch since the last start"""
    if not g.wait(lambda st: st.get("turn_state") == "STOPPED", 240, "saved"):
        say(label, "FAIL (no save)"); return False
    time.sleep(2)
    st = M.say_status(ctx, g)
    res["final_status"] = {k: v for k, v in st.items()}
    res["save"] = {"path_name": os.path.basename(save), "bytes": os.path.getsize(save) if os.path.exists(save) else 0,
                   "sha256": sha(save) if os.path.exists(save) else None}
    hok, hbad = int(st.get("hash_ok", "0") or 0), int(st.get("hash_bad", "0") or 0)
    if a.role == "host" and (hbad or hok < min_ok):
        say(label, "FAIL hash_ok %d hash_bad %d (want >= %d and 0)" % (hok, hbad, min_ok)); return False
    say(label, "OK %s %s, hash_ok %s hash_bad %s" % (res["save"]["bytes"], (res["save"]["sha256"] or "")[:16],
                                                  st.get("hash_ok"), st.get("hash_bad")))
    return True


def wait_day(g, day, timeout):
    return g.wait(lambda st: M.tday(st) >= day or st.get("turn_state") == "STOPPED", timeout, "turn day %d" % day)


def t_two60(ctx, a, res, say, g):
    tag = TAGS[a.role]
    save = save_path(a, "two60")
    g.ctl("saveat 60 %s" % save)
    script = [s for s in M.SCRIPT60 if s[0] == tag]
    t0 = time.time()
    ok = M.run_script(ctx, {tag: g}, script, 60, a.timeout)
    res["script_s"] = round(time.time() - t0, 1)
    say("script to 60", ("OK" if ok else "FAIL") + " in %.0f s (%d of my lines)" % (res["script_s"], len(script)))
    r = finish(ctx, a, res, say, g, save, 55)
    res["days_per_s"] = round(60.0 / max(1e-3, time.time() - t0), 2)
    return r


def t_pause(ctx, a, res, say, g):
    """pause as a command from the guest at day 8, one command from each mayor while paused (sub-turns), the host
    resumes once both are applied, save at 30 (mpturn t_pause across two PCs)"""
    save = save_path(a, "pause")
    g.ctl("saveat 30 %s" % save)
    if a.role == "host":
        wait_day(g, 2, 300); g.ctl("speed 4")
    else:
        wait_day(g, 8, 300); g.ctl("pause")
    st = g.wait(lambda st: st.get("turn_state") == "PAUSED", 180, "paused")
    if not st:
        say("paused", "FAIL (never paused: %s)" % g.status().get("turn_state")); return False
    res["paused_at"] = {"boundary": st.get("boundary"), "turn_day": st.get("turn_day")}
    say("paused", "OK at boundary %s" % st.get("boundary"))
    g.ctl("tool SIMRCI.DLL b7d0 10003101 166 5 171 9" if a.role == "host" else "road 1 166 10 171 10")
    st = g.wait(lambda st: int(st.get("cmds_applied", "0") or 0) >= 4, 90, "4 commands applied while paused")
    day_now = g.status().get("turn_day")
    res["paused_cmds"] = {"cmds_applied": (st or g.status()).get("cmds_applied"), "turn_day_before": res["paused_at"]["turn_day"],
                          "turn_day_after": day_now}
    ok = bool(st) and day_now == res["paused_at"]["turn_day"]
    say("commands while paused", ("OK" if ok else "FAIL") + " %s" % res["paused_cmds"])
    if a.role == "host":
        time.sleep(3)
        g.ctl("resume")
    if not g.wait(lambda st: st.get("turn_state") != "PAUSED", 300, "resumed"):
        say("resumed", "FAIL"); return False
    say("resumed", "OK")
    return finish(ctx, a, res, say, g, save, 25) and ok


def t_resync(ctx, a, res, say, g):
    """the guest pokes its own funds at day 12; the host sees the mismatch, RESYNC (save, send, both reload), epoch 2
    runs on with commands from both and saves at 40 (mpturn t_resync across two PCs)"""
    tag = TAGS[a.role]
    script1 = [s for s in [("A", 2, "speed 4"), ("A", 4, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"),
                           ("B", 6, "road 1 166 10 171 10"), ("B", 12, "poke")] if s[0] == tag]
    # saveat before the poke: sc3mp keeps g_saveat across the epoch change and the ctl file is not read while the game
    # thread reloads, so a saveat sent after the RESYNC landed 8.6 s into epoch 2 on the LAN host (saved at 42, guest
    # at 40). Epoch 1 never reaches 40 (the poke at 12 resyncs it around boundary 20).
    save = save_path(a, "resync")
    g.ctl("saveat 40 %s" % save)
    M.run_script(ctx, {tag: g}, script1, 12, 600)
    if a.role == "host":
        m1 = g.wait_log(r"HASH> MISMATCH [^\r\n]*", 120, "mismatch")
        m2 = g.wait_log(r"TURN> RESYNC at boundary [^\r\n]*", 120, "resync")
        res["mismatch"] = m1.group(0) if m1 else None
        res["resync"] = m2.group(0) if m2 else None
        say("mismatch + resync", ("OK " if m1 and m2 else "FAIL ") + str(res["resync"] or res["mismatch"]))
    else:
        m = g.wait_log(r"TURN> RESYNC from the host[^\r\n]*", 180, "guest resync")
        res["resync"] = m.group(0) if m else None
        say("mismatch + resync", ("OK " if m else "FAIL ") + str(res["resync"]))
    t0 = time.time()
    if not g.wait(lambda st: st.get("epoch") == "2" and st.get("turn_state") not in ("OFF", "PRESTART", None), 300, "epoch 2"):
        say("epoch 2", "FAIL (%s)" % g.status().get("epoch")); return False
    res["t_resync_to_epoch2_s"] = round(time.time() - t0, 1)
    say("epoch 2", "OK running after %.1f s" % res["t_resync_to_epoch2_s"])
    script2 = [s for s in [("A", 2, "speed 4"), ("B", 5, "tool SIMGEOM.DLL 970f 10006201 131 7"),
                           ("A", 8, "road 1 172 5 172 20"), ("B", 15, "funding a2963983 80"),
                           ("A", 20, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28")] if s[0] == tag]
    M.run_script(ctx, {tag: g}, script2, 40, 900)
    return finish(ctx, a, res, say, g, save, 35)


def absday(st):
    try:
        return int(st.get("day", "-1"))
    except ValueError:
        return -1


def epoch_start(st):
    """absolute game day the current epoch started at (status day - turn_day)"""
    return absday(st) - M.tday(st)


def running_epoch_ge(e):
    def f(st):
        try:
            ep = int(st.get("epoch", "0"))
        except ValueError:
            ep = 0
        return st.get("state") == "RUNNING" and ep >= e and st.get("turn_state") not in (None, "OFF", "PRESTART")
    return f


def applied(g):
    return [l.split("APPLY> ", 1)[1] for l in g.log().splitlines() if "APPLY> " in l]


def notices(g):
    return [l.split("NOTICE> ", 1)[1] for l in g.log().splitlines() if "NOTICE> " in l]


def fresh_game(ctx, a, tag, city):
    """a second game on this PC (rejoin / third player): mods folder copy <inst>_<tag>, 16 s after the last start"""
    time.sleep(T.START_GAP)
    cls = LoopbackGame if a.bind_loopback else T.Game
    return cls(ctx, tag, city=city, env=make_env(a))


def join_ctl(ctx, a, g, name, timeout=120):
    """join through the control file, retried every 10 s like session_up; returns once welcomed (my_id set)"""
    t0 = time.time()
    while time.time() - t0 < timeout:
        g.ctl("join %s %d %s" % (a.peer, a.port, name))
        time.sleep(2.0)
        st = g.wait(lambda st: st.get("my_id", "-1") not in ("-1", None) or st.get("state") in ("ERROR", "IDLE") and st.get("error"),
                    30, "welcomed or refused")
        if st and st.get("my_id", "-1") not in ("-1", None):
            return st
        ctx.say("%s: not welcomed (%s); retry in 10 s" % (g.tag, (st or g.status()).get("error")))
        g.ctl("leave")
        time.sleep(10)
    return None


def shot(ctx, a, who, tag):
    """the frame the game presents next (sc3resize FRAMEDUMP, --shots), as PNG + a 1400 px JPEG; BMP deleted"""
    if not a.shots:
        return
    pre = os.path.join(os.path.abspath(a.shots), who + "_")
    with open(pre + "req", "w") as f:
        f.write(tag + "\n")
    bmp = pre + tag + ".bmp"
    t0 = time.time()
    while time.time() - t0 < 15 and not os.path.exists(bmp):
        time.sleep(0.3)
    time.sleep(0.5)
    if not os.path.exists(bmp):
        ctx.say("picture %s %s: not written" % (who, tag))
        return
    try:
        from PIL import Image
        im = Image.open(bmp).convert("RGB")
        im.save(pre + tag + ".png")
        w = min(1400, im.width)
        im.resize((w, im.height * w // im.width)).save(pre + tag + ".jpg", quality=85)
        os.remove(bmp)
        ctx.say("picture %s%s.png / .jpg" % (os.path.basename(pre), tag))
    except Exception as e:   # no PIL: keep the BMP
        ctx.say("picture %s kept as BMP (%r)" % (bmp, e))


def t_rejoin(ctx, a, res, say, g):
    """drop + REJOIN (mprejoin rejoin60 across two PCs): both build to day 20, the guest's game is killed, the host plays
    on alone and pauses; a fresh guest game (Farmsville loaded) joins under the same name, gets id 1 back, everyone reloads
    the host's city at the next boundary (epoch 2), the pause is kept, the guest resumes, both build and save at session
    day 60. The guest computes the save boundary from the epoch starts it saw (same formula as the host)."""
    tag = TAGS[a.role]
    script1 = [s for s in [("A", 2, "speed 4"), ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"),
                           ("B", 5, "road 1 166 10 171 10"), ("B", 8, "tool SIMGEOM.DLL 970f 10006201 131 7"),
                           ("A", 12, "funding a2963983 80"), ("B", 14, "tool SIMRCI.DLL b7d0 10003301 144 24 148 28")]
               if s[0] == tag]
    script2 = [("A", 2, "speed 4"), ("B", 4, "road 1 172 5 172 20"), ("A", 6, "tool SIMGEOM.DLL 970f 10006601 214 66"),
               ("B", 8, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28"), ("B", 10, "ordinance a0d07129 1")]
    s1 = epoch_start(g.status())
    res["epoch1_start_day"] = s1
    ok1 = M.run_script(ctx, {tag: g}, script1, 20, 600)
    say("epoch 1 to day 20", ("OK" if ok1 else "FAIL") + " (epoch started at absolute day %d)" % s1)
    if a.role == "host":
        t0 = time.time()
        m = g.wait_log(r"PLAYER> 1 \"Beto\" left: connection lost[^\r\n]*", 300, "drop seen")
        res["drop_seen_s"], res["drop_line"] = round(time.time() - t0, 1), (m.group(0) if m else None)
        d0 = M.tday(g.status()); time.sleep(1.5); d1 = M.tday(g.status())
        say("guest drop seen", ("OK %s; host plays on alone (day %d -> %d)" % (res["drop_line"], d0, d1)) if m and d1 > d0 else "FAIL %s" % res["drop_line"])
        g.ctl("pause")
        st = g.wait(lambda st: st.get("turn_state") == "PAUSED", 30, "host paused alone")
        res["host_paused_alone_day"] = M.tday(st or g.status())
        m = g.wait_log(r"HELLO> \"Beto\"[^\r\n]*returning, same id[^\r\n]*late[^\r\n]*", a.wait_peer, "returning late hello")
        res["rejoin_hello"] = m.group(0) if m else None
        m2 = g.wait_log(r"TURN> RESYNC at boundary [^\r\n]*join\tBeto[^\r\n]*", 120, "join resync")
        st = g.wait(running_epoch_ge(2), 300, "epoch 2")
        res["join_resync"] = m2.group(0) if m2 else None
        say("rejoin", ("OK " if m and m2 and st else "FAIL ") + "%s | %s" % (res["rejoin_hello"], res["join_resync"]))
        if not st:
            return False
        pk = g.wait_log(r"START> the session was paused before the resync: pause queued again", 20, "pause kept")
        stp = g.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "paused again")
        say("pause kept", ("OK at boundary %s" % stp.get("boundary")) if pk and stp else "FAIL")
    else:
        sb = g.status()
        res["dropped_at"] = {"turn_day": sb.get("turn_day"), "boundary": sb.get("boundary"), "my_id": sb.get("my_id")}
        g.kill()
        say("guest drop", "OK game killed at turn day %s (id %s)" % (sb.get("turn_day"), sb.get("my_id")))
        g = fresh_game(ctx, a, "C", CITY2)
        res["_game2"] = g
        if not g.wait(lambda st: st.get("city"), 400, "city loaded"):
            say("rejoin", "FAIL (no city loaded)"); return False
        st = join_ctl(ctx, a, g, NAMES[a.role])
        late = g.wait_log(r"NOTICE> The session is running: the host sends the city at the next turn", 30, "late notice")
        st2 = g.wait(running_epoch_ge(2), 300, "epoch 2")
        res["rejoin"] = {"my_id": (st or {}).get("my_id"), "late_notice": bool(late)}
        say("rejoin", ("OK " if st and st.get("my_id") == "1" and st2 else "FAIL ") + str(res["rejoin"]))
        if not st2:
            return False
        stp = g.wait(lambda st: st.get("turn_state") == "PAUSED", 60, "paused again")
        say("pause kept", ("OK at boundary %s" % stp.get("boundary")) if stp else "FAIL")
    st = g.status()
    s2 = epoch_start(st)
    k2 = s1 + 60 - s2
    res["epoch2_start_day"], res["save_boundary"] = s2, k2
    res["players_epoch2"] = st.get("players_list")
    ctx.say("%s: epoch 1 at absolute day %d, epoch 2 at %d: session day 60 = boundary %d" % (tag, s1, s2, k2))
    save = save_path(a, "rejoin")
    g.ctl("saveat %d %s" % (k2, save))
    g.ctl("chat hola desde %s" % NAMES[a.role])
    if a.role == "guest":
        time.sleep(2)
        g.ctl("resume")
    ok2 = M.run_script(ctx, {tag: g}, [s for s in script2 if s[0] == tag], k2, 900)
    say("epoch 2 to session day 60", ("OK" if ok2 and k2 > 10 else "FAIL") + " (boundary %d)" % k2)
    other = NAMES["guest" if a.role == "host" else "host"]
    chat = re.search(r"CHAT> \d \"%s\": hola desde %s" % (other, other), g.log())
    res["chat_from_other"] = chat.group(0) if chat else None
    res["players_end"] = g.status().get("players_list")
    r = finish(ctx, a, res, say, g, save, k2 - 2)
    if a.role == "host":
        r = r and g.status().get("epoch") == "2"
    return r and ok1 and ok2 and bool(chat)


def t_third(ctx, a, res, say, g):
    """a third player joins a running two-player session (mprejoin third across two PCs): the host's game on this PC, the
    guest PC runs B and, at day 8, a third game D "Caro" (Farmsville loaded). Everyone reloads the host's city at the
    next boundary; all three build; all three save at boundary 30 of the last epoch (automatic resyncs after a join into
    a played session are known: mprejoin "residual resyncs")."""
    tag = TAGS[a.role]
    pre, post = 8, 30
    script1 = [s for s in [("A", 2, "speed 4"), ("A", 3, "tool SIMRCI.DLL b7d0 10003101 166 5 171 9"),
                           ("B", 5, "road 1 166 10 171 10")] if s[0] == tag]
    script2 = [("A", 2, "speed 4"), ("D", 4, "tool SIMGEOM.DLL 970f 10006201 131 7"), ("B", 6, "funding a2963983 80"),
               ("D", 9, "road 1 144 23 150 23"), ("A", 12, "tool SIMRCI.DLL b7d0 10003201 174 24 178 28")]
    ok1 = M.run_script(ctx, {tag: g}, script1, pre, 600)
    say("two players to day %d" % pre, "OK" if ok1 else "FAIL")
    games = {tag: g}
    if a.role == "guest":
        d = fresh_game(ctx, a, "D", CITY2)
        res["_game2"] = d
        if not d.wait(lambda st: st.get("city"), 400, "D city loaded"):
            say("third joins", "FAIL (D: no city loaded)"); return False
        st = join_ctl(ctx, a, d, "Caro")
        nb = g.wait_log(r"NOTICE> Caro is joining: reloading the host's city", 120, "B told")
        say("third joins", ("OK " if st and nb else "FAIL ") + "D id %s, B notice %s" % ((st or {}).get("my_id"), bool(nb)))
        games["D"] = d
    else:
        st = g.wait(lambda st: len(st.get("players_list", [])) >= 3, a.wait_peer, "3 players")
        say("third joins", ("OK " if st else "FAIL ") + str((st or g.status()).get("players_list")))
    for t, x in games.items():
        if not x.wait(running_epoch_ge(2), 300, "%s epoch >= 2" % t):
            say("join epoch", "FAIL (%s)" % t); return False
    sts = {t: x.status() for t, x in games.items()}
    res["epoch_starts"] = {t: epoch_start(s) for t, s in sts.items()}
    res["players_lists"] = {t: s.get("players_list") for t, s in sts.items()}
    n3 = all(len(s.get("players_list", [])) == 3 for s in sts.values())
    say("join epoch", ("OK " if n3 and len(set(res["epoch_starts"].values())) == 1 else "FAIL ") + "starts %s, 3 players in every list: %s" % (res["epoch_starts"], n3))
    saves = {}
    for t, x in games.items():
        saves[t] = save_path(a, "third" if t == tag else "third_" + t)
        x.ctl("saveat %d %s" % (post, saves[t]))
    ok2 = M.run_script(ctx, games, [s for s in script2 if s[0] in games], post, 900)
    say("all three build to %d" % post, "OK" if ok2 else "FAIL")
    r = finish(ctx, a, res, say, g, saves[tag], 2 * (post - 2) if a.role == "host" else 0)
    if "D" in games:
        d = games["D"]
        d.wait(lambda st: st.get("turn_state") == "STOPPED", 240, "D saved")
        time.sleep(2)
        sd = M.say_status(ctx, d)
        res["status_D"] = dict(sd)
        res["save_D"] = {"path_name": os.path.basename(saves["D"]), "bytes": os.path.getsize(saves["D"]) if os.path.exists(saves["D"]) else 0,
                         "sha256": sha(saves["D"]) if os.path.exists(saves["D"]) else None}
        same = res["save_D"]["sha256"] == res["save"]["sha256"]
        ctx.say("D save %s, B save %s: %s" % ((res["save_D"]["sha256"] or "")[:16], (res["save"]["sha256"] or "")[:16], "same bytes" if same else "differ (cmpsec on the host)"))
        r = r and bool(res["save_D"]["sha256"]) and sd.get("hash_last") == res["final_status"].get("hash_last")
    res["epochs"] = res["final_status"].get("epoch")
    return r and ok1 and ok2 and n3


PARK = "SIMGEOM.DLL 970f 10006601"       # small park, 1x1
POLICE = "SIMGEOM.DLL 970f 10006201"     # police station, 3x3
UPA, UPB = (140, 30), (214, 66)           # mpundo: A's park, B's park (Frankfurt)
URA, URB = "road 1 166 10 171 10", "road 1 169 6 169 14"
UCELLS = [UPA, UPB, (166, 10), (169, 10), (171, 10), (169, 7), (169, 13)]
UNDO_STEPS = [("A", "tool %s %d %d" % ((PARK,) + UPA), "1 A park"), ("B", "tool %s %d %d" % ((PARK,) + UPB), "2 B park"),
              ("A", "undo", "3 A undo"), ("A", "redo", "4 A redo"), ("A", URA, "5 A road"), ("B", URB, "6 B road across"),
              ("A", "undo", "7 A undo refused"), ("B", "undo", "8 B undo"), ("A", "undo", "9 A undo allowed"),
              ("B", "redo", "10 B redo refused"), ("A", "redo", "11 A redo"), ("B", "redo", "12 B redo")]


def probe(ctx, g, cells):
    rx = r"TEST> cell \((\d+),(\d+)\): ([^\r\n]*)"
    n0 = len(re.findall(rx, g.log()))
    for (x, z) in cells:
        g.ctl("occ %d %d" % (x, z))
    t0 = time.time()
    while time.time() - t0 < 20 and len(re.findall(rx, g.log())) < n0 + len(cells):
        time.sleep(0.3)
    return {"%d,%d" % (int(x), int(z)): t for x, z, t in re.findall(rx, g.log())[n0:n0 + len(cells)]}


def otype(cells, c):
    m = re.match(r"occupant type (\d+)", cells.get("%d,%d" % c, ""))
    return int(m.group(1)) if m else 0


def t_undo(ctx, a, res, say, g):
    """undo of own actions + refused undo (mpundo across two PCs): B pauses at day 4; while paused the 12 steps of
    mpundo_test, each made by ONE mayor on its own PC; a side issues its step once its own game applied the step before
    and 4 s passed (the other PC probes its cells meanwhile); after every step each side probes the 7 test cells; the
    host compares the two sides' probe tables and APPLY lines afterwards (mplan_cmp.py). Then resume, A's undo while
    running is refused (pause first), save at 40. Needs sc3undo (allmods)."""
    tag = TAGS[a.role]
    save = save_path(a, "undo")
    g.ctl("saveat 40 %s" % save)
    M.run_script(ctx, {tag: g}, [s for s in [("A", 2, "speed 4"), ("B", 4, "pause")] if s[0] == tag], 4, 300)
    st = g.wait(lambda st: st.get("turn_state") == "PAUSED", 120, "paused")
    say("paused", ("OK at boundary %s" % st.get("boundary")) if st else "FAIL")
    if not st:
        return False
    time.sleep(3)
    n0 = len(applied(g))
    res["probes"] = {"0 before": probe(ctx, g, UCELLS)}
    checks = []
    for i, (who, line, label) in enumerate(UNDO_STEPS, 1):
        nn = len(notices(g))
        if who == tag:
            time.sleep(4.0)                    # the other PC probes the step before meanwhile (LAN latency is ms)
            g.ctl(line)
        t0 = time.time()
        while time.time() - t0 < 120 and len(applied(g)) < n0 + i:
            time.sleep(0.3)
        if len(applied(g)) < n0 + i:
            say("undo steps", "FAIL step %s not applied within 120 s" % label); return False
        time.sleep(1.5)                        # deferred work after an apply (retiles, traffic bytes)
        c = probe(ctx, g, UCELLS)
        res["probes"][label] = c
        new = notices(g)[nn:]
        if label.startswith("7"):
            checks.append(("step 7 refusal on A only", (any("Cannot undo" in x for x in new)) == (tag == "A")))
            shot(ctx, a, tag, "step7_" + ("undo_refused" if tag == "A" else "no_message"))
        if label.startswith("10"):
            checks.append(("step 10 refusal on B only", (any("Cannot redo" in x for x in new)) == (tag == "B")))
            if tag == "B":
                shot(ctx, a, tag, "step10_redo_refused")
    p = res["probes"]
    has = lambda lab, c: otype(p[lab], c) == 14311
    road = lambda lab, c: otype(p[lab], c) == 16000
    checks += [("1 A park", has("1 A park", UPA)), ("2 B park", has("2 B park", UPB)),
               ("3 A undo", not has("3 A undo", UPA) and has("3 A undo", UPB)), ("4 A redo", has("4 A redo", UPA)),
               ("5 A road", road("5 A road", (166, 10))), ("7 unchanged", p["7 A undo refused"] == p["6 B road across"]),
               ("8 = 5", p["8 B undo"] == p["5 A road"]), ("9 = 4", p["9 A undo allowed"] == p["4 A redo"]),
               ("10 unchanged", p["10 B redo refused"] == p["9 A undo allowed"]), ("11 = 5", p["11 A redo"] == p["5 A road"]),
               ("12 = 6", p["12 B redo"] == p["6 B road across"])]
    res["undo_checks"] = checks
    bad = [n for n, okc in checks if not okc]
    say("undo steps", ("OK all %d checks" % len(checks)) if not bad else "FAIL %s" % bad)
    if a.role == "host":
        time.sleep(4)
        g.ctl("resume")
    if not g.wait(lambda st: st.get("turn_state") != "PAUSED", 120, "resumed"):
        say("running undo refused", "FAIL (not resumed)"); return False
    M.run_script(ctx, {tag: g}, [], 30, 600)
    okr = True
    if a.role == "host":
        nn = len(notices(g))
        g.ctl("undo")
        time.sleep(3)
        okr = any("Pause the game" in x for x in notices(g)[nn:])
    say("running undo refused", ("OK" if okr else "FAIL") + (" (A pressed undo at day 30)" if a.role == "host" else " (A's side checks)"))
    res["applied"] = applied(g)
    res["notices"] = notices(g)
    return finish(ctx, a, res, say, g, save, 35) and not bad and okr


MODCMD = [("A", 2, "speed 4"), ("A", 3, "rottool %s 131 7 1" % POLICE), ("B", 5, "rottool %s 131 11 2" % POLICE),
          ("B", 12, "move 131 7 134 11")]
MCELLS = [(131, 7), (134, 11), (131, 11), (133, 13), (136, 13)]


def t_modcmd(ctx, a, res, say, g):
    """mod actions as session commands (mpmodcmd across two PCs): A places a police station with one TAB (rotation 1),
    B one with two TABs (rotation 2), B moves A's station with the Mover; save at 30; APPLY lines and cells compared."""
    tag = TAGS[a.role]
    save = save_path(a, "modcmd")
    g.ctl("saveat 30 %s" % save)
    ok = M.run_script(ctx, {tag: g}, [s for s in MODCMD if s[0] == tag], 30, 900)
    la = applied(g)
    want = [("TAB rotation 1 (A)", r"building .* ret 1 .*\(tool: rotation 1"), ("TAB rotation 2 (B)", r"building .* ret 1 .*\(tool: rotation 2"),
            ("Mover of A's station by B", r"building .* ret 1 .*Mover\)")]
    found = {n: next((l for l in la if re.search(rx, l)), None) for n, rx in want}
    res["mod_actions"] = found
    miss = [n for n, l in found.items() if not l]
    say("mod actions applied", ("OK " if ok and not miss else "FAIL missing %s " % miss) + "; ".join("%s: %s" % (n, (l or "")[:90]) for n, l in found.items()))
    r = finish(ctx, a, res, say, g, save, 25)
    res["cells"] = probe(ctx, g, MCELLS)
    res["applied"] = la
    return r and ok and not miss


def hold_side(ctx, a, res, say, g, holder, day_open):
    """one budget round: the holder opens Budget at its session day day_open, keeps it 16 s, closes it; the waiter sees
    the hold, stops at a boundary, gets the lines, goes on once it closes"""
    tag = TAGS[a.role]
    hname = NAMES["host" if holder == "A" else "guest"]
    want = "%s:Budget" % ("0" if holder == "A" else "1")
    nn = len(notices(g))
    if tag == holder:
        M.run_script(ctx, {tag: g}, [], day_open, 600)
        g.ctl("dialog budget")
        st = g.wait(lambda st: st.get("hold_local") == "Budget", 20, "budget open")
        t0 = time.time()
        time.sleep(4)
        line = any("The others wait while you have Budget open" in x for x in notices(g)[nn:])
        shot(ctx, a, tag, "%s_has_budget_open" % hname.lower())
        time.sleep(max(0, 16 - (time.time() - t0)))
        g.ctl("endmodal 1")
        cl = g.wait(lambda st: st.get("hold_local") == "none", 20, "budget closed")
        okh = bool(st) and line and bool(cl)
        say("%s holds Budget" % hname, ("OK" if okh else "FAIL") + " (open %s, line %s, closed %s)" % (bool(st), line, bool(cl)))
        return okh
    st = g.wait(lambda st: want in st.get("holds", ""), 600, "the hold relayed")
    if not st:
        say("%s holds Budget" % hname, "FAIL (no hold seen)"); return False
    time.sleep(3)
    d0 = M.tday(g.status())
    time.sleep(6)
    s1 = g.status()
    waited = M.tday(s1) == d0 and s1.get("turn_state") == "WAIT"
    line = any(x.startswith("%s: Budget (everyone waits)" % hname) for x in notices(g)[nn:])
    res.setdefault("waits", []).append({"holder": hname, "day": d0, "turn_state": s1.get("turn_state"), "status_holds": s1.get("holds")})
    shot(ctx, a, tag, "%s_waits_for_%s_budget" % (NAMES[a.role].lower(), hname.lower()))
    cl = g.wait(lambda st: st.get("holds", "") == "", 60, "hold list empty")
    on = g.wait(lambda st: M.tday(st) >= d0 + 5, 60, "goes on")
    closed = any(x.startswith("%s closed Budget" % hname) for x in notices(g)[nn:])
    okw = waited and line and bool(cl) and bool(on) and closed
    say("%s holds Budget" % hname, ("OK" if okw else "FAIL") + " (waited at day %d: %s, line %s, cleared %s, went on %s, closed line %s)"
        % (d0, waited, line, bool(cl), bool(on), closed))
    return okw


def t_budget(ctx, a, res, say, g):
    """holding dialog (mpmodal budget across two PCs): A opens Budget at day 6 for 16 s, B waits; B opens Budget at day
    16, A waits; both run on to 40 and save"""
    tag = TAGS[a.role]
    save = save_path(a, "budget")
    g.ctl("saveat 40 %s" % save)
    # speed after PRESTART: a speed posted during the prestart hold is lost
    M.run_script(ctx, {tag: g}, [("A", 1, "speed 4")] if tag == "A" else [], 1, 300)
    r1 = hold_side(ctx, a, res, say, g, "A", 6)
    r2 = hold_side(ctx, a, res, say, g, "B", 16)
    M.run_script(ctx, {tag: g}, [], 40, 600)
    res["notices"] = notices(g)
    return finish(ctx, a, res, say, g, save, 35) and r1 and r2


def t_gameover(ctx, a, res, say, g):
    """debt game over on Europolis 1024 (mpmodal gameover across two PCs; the host runs --city "Europolis 1024 old.sc3",
    the guest any city: the host's is sent at START). --debt-at k: both PCs also set the treasury at boundary k. The stock finance advisor fires both mayors on the same game day; the guest
    picks Cargar (leaves), then the host picks Cargar (ends). Also the 1024 hash cost (hash_ms_avg)."""
    tag = TAGS[a.role]
    # speed after PRESTART: a speed posted during the prestart hold is lost (Europolis 1024 is saved at the slow speed,
    # 8.6 s per day: the first rehearsal ran 173 days in 1500 s)
    M.run_script(ctx, {tag: g}, [("A", 1, "speed 4")] if tag == "A" else [], 1, 300)
    if a.debt_at > 0:
        g.ctl("fundsat %d %d" % (a.debt_at, a.debt))
    fired = lambda st: st.get("hold_local") == "You're fired!"
    t0 = time.time()
    st = g.wait(fired, a.timeout, "fired")
    res["t_to_fired_s"] = round(time.time() - t0, 1)
    if not st:
        say("fired", "FAIL (not fired in %d s; day %s)" % (a.timeout, M.tday(g.status()))); return False
    res["fired"] = {k: st.get(k) for k in ("gameover_day", "gameover_k", "turn_day", "hash_ok", "hash_bad", "hash_ms_avg", "hold_ms_max")}
    say("fired", "OK city day %s session day +%s after %.0f s, hash_ok %s hash_bad %s, hash_ms_avg %s"
        % (st.get("gameover_day"), st.get("gameover_k"), res["t_to_fired_s"], st.get("hash_ok"), st.get("hash_bad"), st.get("hash_ms_avg")))
    both = g.wait(lambda st: "1:You're fired!" in st.get("holds", "") and "0:You're fired!" in st.get("holds", ""), 30, "both listed")
    other = NAMES["guest" if a.role == "host" else "host"]
    time.sleep(1.5)
    line = any(x.startswith("%s: You're fired!" % other) for x in notices(g))
    say("both fired", ("OK" if both and line else "FAIL") + " (both listed %s, line \"%s: You're fired!\" %s)" % (bool(both), other, line))
    shot(ctx, a, tag, "gameover_%s_fired" % NAMES[a.role].lower())
    okp = False
    if a.role == "guest":
        time.sleep(5)
        g.ctl("endmodal 1")
        okp = bool(g.wait(lambda st: st.get("state") == "IDLE", 30, "left"))
        say("guest picks Cargar", ("OK left the session" if okp else "FAIL"))
        time.sleep(2)
        shot(ctx, a, tag, "gameover_beto_picked_cargar")
    else:
        alone = g.wait(lambda st: len(st.get("players_list", [])) == 1, 120, "guest left")
        time.sleep(1.0)
        told = any("Beto was fired and left the session" in x for x in notices(g))
        shot(ctx, a, tag, "gameover_ana_after_beto_left")
        g.ctl("endmodal 1")
        ended = g.wait(lambda st: st.get("state") == "IDLE", 30, "session ended")
        okp = bool(alone) and told and bool(ended)
        say("guest leaves, host ends", ("OK" if okp else "FAIL") + " (guest gone %s, line %s, host ended %s)" % (bool(alone), told, bool(ended)))
    res["notices"] = notices(g)
    res["final_status"] = dict(g.status())
    return bool(both) and line and okp


TESTS = {"two60": (t_two60, ["game up", "session", "running", "script to 60", "saved"]),
         "pause": (t_pause, ["game up", "session", "running", "paused", "commands while paused", "resumed", "saved"]),
         "resync": (t_resync, ["game up", "session", "running", "mismatch + resync", "epoch 2", "saved"]),
         "rejoin": (t_rejoin, ["game up", "session", "running", "epoch 1 to day 20", "drop", "rejoin", "pause kept",
                               "epoch 2 to session day 60", "saved"]),
         "third": (t_third, ["game up", "session", "running", "two players", "third joins", "join epoch", "all three build", "saved"]),
         "undo": (t_undo, ["game up", "session", "running", "paused", "undo steps", "running undo refused", "saved"]),
         "modcmd": (t_modcmd, ["game up", "session", "running", "mod actions applied", "saved"]),
         "budget": (t_budget, ["game up", "session", "running", "Ana holds Budget", "Beto holds Budget", "saved"]),
         "gameover": (t_gameover, ["game up", "session", "running", "fired", "both fired", "pick"])}


def run_test(ctx, a, res):
    fn, steps = TESTS[a.test]
    n = len(steps) + 1
    step = [0]

    def say(what, status):
        step[0] += 1
        print("[%d/%d] %s %s" % (step[0], n, what, status), flush=True)
        ctx.say("STEP %s %s" % (what, status))
        res["steps"].append([what, status])

    res["n_steps"] = n
    g, ok = session_up(ctx, a, res, say)
    if ok:
        res["done"] = bool(fn(ctx, a, res, say, g))
    return g


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--role", choices=["host", "guest"], required=True)
    ap.add_argument("--peer", default="127.0.0.1", help="guest: the host's IPv4 address")
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--mode", choices=["stock", "allmods"], default="stock")
    ap.add_argument("--join", choices=["ctl", "window"], default="ctl")
    ap.add_argument("--close-window", choices=["lobby", "running", "never"], default="lobby",
                    help="--join window: when to close the window. Stock mode has no sc3perf, so no sysmem: a city load "
                         "under the open window took 81-86 s against 4 s (dry run 2026-12-03); lobby = before the transfer")
    ap.add_argument("--env", action="append", default=[], help="extra K=V for the game (must match on both sides)")
    ap.add_argument("--wait-peer", type=int, default=1800, help="seconds to wait for the other side (lobby / host up)")
    ap.add_argument("--timeout", type=int, default=1500, help="seconds for the 60-day script")
    ap.add_argument("--linger", type=int, default=30, help="host: seconds to keep the game after saving (guest saves too)")
    ap.add_argument("--keep", action="store_true", help="leave the game running at the end")
    ap.add_argument("--bind-loopback", action="store_true", help="one-PC rehearsal only: listen on 127.0.0.1 via Frida")
    ap.add_argument("--city", default=CITY, help="city the game starts with (the host's is the session city)")
    ap.add_argument("--shots", default="", help="folder for pictures of this mayor's screen (needs sc3resize: allmods)")
    ap.add_argument("--debt", type=int, default=-50000000, help="gameover: treasury set at boundary --debt-at on both PCs")
    ap.add_argument("--debt-at", type=int, default=0,
                    help="0 = no fundsat (rehearsal 2026-12-04: fundsat writes budget +0x38 only and the advisor never fired "
                         "in 13 game years on the repaired copy at -50M; the pre-repair Europolis 1024 fires at +367)")
    ap.add_argument("test", choices=sorted(TESTS))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    name = "%s_%s" % (a.test, a.role)
    ctx = T.Ctx(a, name)
    res = {"role": a.role, "mode": a.mode, "join": a.join, "close_window": a.close_window, "peer": a.peer if a.role == "guest" else None, "port": a.port,
           "host": os.environ.get("COMPUTERNAME"), "started": time.strftime("%Y-%m-%d %H:%M:%S"), "steps": []}
    ctx.say("mplan %s: role %s, mode %s, join %s, port %d%s" % (a.test, a.role, a.mode, a.join, a.port,
                                                              ", bind-loopback" if a.bind_loopback else ""))
    g = None
    try:
        g = run_test(ctx, a, res)
    except Exception as e:
        import traceback
        ctx.check(False, "harness error: %r %s" % (e, traceback.format_exc()))
    g = g or res.get("_game")
    g2 = res.pop("_game2", None)
    res.pop("_game", None)
    ok = bool(res.get("done")) and all(s[1].startswith("OK") for s in res["steps"])
    if g is not None:
        try:
            txt = open(os.path.join(g.inst, "sc3mp.log"), encoding="latin-1").read()
            open(os.path.join(a.out, name + "_sc3mp.log"), "w", encoding="latin-1").write(ctx.scrub(txt))   # public repo
            if g2 is not None:
                txt = open(os.path.join(g2.inst, "sc3mp.log"), encoding="latin-1").read()
                open(os.path.join(a.out, name + "_rejoin_sc3mp.log"), "w", encoding="latin-1").write(ctx.scrub(txt))
        except OSError:
            pass
        if a.role == "host" and not a.keep and g.alive():
            ctx.say("host: keeping the game %d s so the guest can finish its save" % a.linger)
            time.sleep(a.linger)
    res["result"] = "PASS" if ok else "FAIL"
    json.dump(res, open(os.path.join(a.out, name + ".json"), "w", encoding="utf-8"), indent=1)
    n = res.get("n_steps", len(res["steps"]) + 1)
    print("[%d/%d] summary %s (%s)" % (n, n, res["result"], os.path.join(a.out, name + ".json")), flush=True)
    ctx.checks.append((ok, "all steps OK"))
    if a.keep:
        ctx.started = []
    ctx.finish()
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
