"""mplan.py - one side of a two-PC sc3mp session (stream mplan, 2026-12-03).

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

--mode stock    SC3MODS_LIST=sc3winonly.dll;sc3mp.dll (windowed stock + sc3mp)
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
        env["SC3MODS_LIST"] = "sc3winonly.dll;sc3mp.dll"
    else:
        env["SC3RESIZE_CIVDLG"] = "0"
    for kv in a.env:
        k, v = kv.split("=", 1)
        env[k] = v
    if a.role == "guest" and a.join == "window":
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
    # LAN run 2 (2026-12-03): on MARIANO-PA one posted Close click in the lobby did not register (cause not known),
    # so the click is repeated up to 3 times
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
    g = cls(ctx, tag, city=CITY, env=env, inst=inst)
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


def t_drop(ctx, a, res, say, g):
    """guest drop at day 20 (its game killed), the host plays on alone to 40; a fresh guest game then tries to join the
    running session: sc3mp v1 refuses it ("the session has already started")"""
    tag = TAGS[a.role]
    script = [s for s in M.SCRIPT60 if s[0] == tag and s[1] < 20]
    if a.role == "host":
        save = save_path(a, "drop")
        g.ctl("saveat 40 %s" % save)
        M.run_script(ctx, {tag: g}, script, 20, 600)
        t0 = time.time()
        st = g.wait(lambda st: st.get("players") == "1", 120, "guest gone")
        res["drop_seen_s"] = round(time.time() - t0, 1) if st else None
        m = g.wait_log(r"(PLAYER|DROP|LEAVE|NET)>[^\r\n]*(left|drop|lost|closed)[^\r\n]*", 5, "drop line")
        res["drop_line"] = m.group(0) if m else None
        say("guest drop seen", ("OK after %.1f s: %s" % (res["drop_seen_s"], res["drop_line"])) if st else "FAIL")
        r = finish(ctx, a, res, say, g, save, 15, "alone to 40")
        m = g.wait_log(r"[^\r\n]*already started[^\r\n]*", a.wait_peer, "late join refused")
        res["late_join"] = m.group(0) if m else None
        say("late join refused", ("OK " if m else "FAIL ") + str(res["late_join"]))
        return r and bool(m)
    M.run_script(ctx, {tag: g}, script, 20, 600)
    st = g.status()
    res["dropped_at"] = {"turn_day": st.get("turn_day"), "boundary": st.get("boundary")}
    g.kill()
    say("guest drop", "OK game killed at turn day %s" % st.get("turn_day"))
    time.sleep(T.START_GAP)
    g2 = T.Game(ctx, "B2", city=CITY, env=make_env(a))
    res["_game2"] = g2
    if not g2.wait(lambda st: st.get("city"), 400, "city loaded"):
        say("rejoin", "FAIL (no city loaded)"); return False
    g2.ctl("join %s %d %s" % (a.peer, a.port, NAMES[a.role]))
    time.sleep(2)
    st = g2.wait(lambda st: st.get("error") or st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 60, "refused or welcomed")
    res["rejoin"] = {"state": (st or {}).get("state"), "error": (st or {}).get("error"), "error_en": (st or {}).get("error_en")}
    refused = bool(st) and "already" in ((st.get("error_en") or "") + (st.get("error") or "")).lower()
    say("rejoin", ("OK refused as v1 says: " if refused else "FAIL ") + str(res["rejoin"]))
    return refused


TESTS = {"two60": (t_two60, ["game up", "session", "running", "script to 60", "saved"]),
         "pause": (t_pause, ["game up", "session", "running", "paused", "commands while paused", "resumed", "saved"]),
         "resync": (t_resync, ["game up", "session", "running", "mismatch + resync", "epoch 2", "saved"]),
         "drop": (t_drop, ["game up", "session", "running", "guest drop seen / guest drop", "alone to 40 / rejoin",
                           "late join refused"])}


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
