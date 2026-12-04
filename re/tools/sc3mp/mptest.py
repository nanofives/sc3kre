"""mptest.py - live tests of sc3mp.dll with real games on one PC (stream mpnet, 2026-12-03).

Every game gets its own copy of the mods folder (<inst>_<tag>): mod logs are opened unshared, so two games cannot use
one folder (memory project-game-launch-is-serial). Games run windowed (-multi, SC3RESIZE_WINMEM=0) from one test tree,
are driven through sc3mp's control file (sc3mp_ctl_<pid>.txt) and read through its status file
(sc3mp_status_<pid>.txt). Only PIDs this script started are ever stopped.

  py -3.12 re/tools/sc3mp/mptest.py --tree <dev\\mpnet\\tree> --inst <dev\\mpnet\\inst> --out <verify\\mpnet> <test> [...]
tests: fake two three mismatch midxfer hostleave hostkill timeout menujoin menu all
(menu = the 3 Dec main-menu load probe, expected to fail since mp_join refuses there; menujoin checks that refusal)

Prints one "[N/M] name PASS|FAIL" line per test and writes <out>/<test>.log (status snapshots + sc3mp.log excerpts).
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
FAKEPEER = os.path.join(HERE, "fakepeer.py")
PY = sys.executable
CITY = "Farmsville.sc3"
START_GAP = 16.0          # games >= 15 s apart (the game's UpdateMutexName interlock)


class Game:
    def __init__(self, ctx, tag, city=CITY, env=None, inst=None):
        self.ctx, self.tag = ctx, tag
        self.inst = inst or ctx.clone(tag)
        apps = os.path.join(ctx.tree, "Apps")
        e = dict(os.environ)
        e.update({"SC3MODS_DIR": self.inst, "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0"})
        e.pop("SC3MODS_OFF", None)
        e.pop("SC3MODS_LIST", None)
        for k in [k for k in e if k.upper().startswith("SC3MP_")]:
            e.pop(k)
        if env:
            e.update(env)
        # sessions require sc3perf (mprejoin): a mod list without it is a stock control run, allowed for the tests
        lst = e.get("SC3MODS_LIST", "").lower()
        if lst and "sc3perf.dll" not in lst and "SC3MP_ALLOW_NOPERF" not in e:
            e["SC3MP_ALLOW_NOPERF"] = "1"
        args = [os.path.join(apps, "SC3U.exe")]
        if city:
            args.append(os.path.join(ctx.tree, "Cities", city))
        for f in os.listdir(self.inst):
            if f.startswith("sc3mp_status_") or f.startswith("sc3mp_ctl_") or f == "sc3mp.log":
                try:
                    os.remove(os.path.join(self.inst, f))
                except OSError:
                    pass
        self.p = subprocess.Popen(args, cwd=apps, env=e)
        self.pid = self.p.pid
        ctx.say("%s: pid %d, mods %s, city %s, env %s" % (tag, self.pid, os.path.basename(self.inst), city, env or {}))
        ctx.started.append(self)

    def ctl(self, line):
        path = os.path.join(self.inst, "sc3mp_ctl_%d.txt" % self.pid)
        for _ in range(40):           # the mod deletes the file when it reads it; append only when it is gone
            if not os.path.exists(path):
                break
            time.sleep(0.1)
        with open(path, "a", encoding="latin-1") as f:
            f.write(line + "\n")
        self.ctx.say("%s ctl: %s" % (self.tag, line))

    def status(self):
        path = os.path.join(self.inst, "sc3mp_status_%d.txt" % self.pid)
        d = {"players_list": []}
        try:
            with open(path, "r", encoding="latin-1") as f:
                for line in f:
                    line = line.rstrip("\r\n")
                    if "=" not in line:
                        continue
                    k, v = line.split("=", 1)
                    if k == "player":
                        d["players_list"].append(v)
                    else:
                        d[k] = v
        except OSError:
            pass
        return d

    def log(self):
        try:
            with open(os.path.join(self.inst, "sc3mp.log"), "r", encoding="latin-1") as f:
                return f.read()
        except OSError:
            return ""

    def alive(self):
        return self.p.poll() is None

    def wait(self, pred, timeout, what):
        t0 = time.time()
        while time.time() - t0 < timeout:
            st = self.status()
            if pred(st):
                self.ctx.say("%s: %s after %.1f s" % (self.tag, what, time.time() - t0))
                return st
            if not self.alive():
                self.ctx.say("%s: process exited (code %s) while waiting for %s" % (self.tag, self.p.returncode, what))
                return None
            time.sleep(0.5)
        self.ctx.say("%s: TIMEOUT %.0f s waiting for %s; status %s" % (self.tag, timeout, what, self.status()))
        return None

    def wait_log(self, rx, timeout, what):
        t0 = time.time()
        r = re.compile(rx)
        while time.time() - t0 < timeout:
            m = r.search(self.log())
            if m:
                self.ctx.say("%s: log '%s' after %.1f s" % (self.tag, m.group(0)[:160], time.time() - t0))
                return m
            if not self.alive():
                return None
            time.sleep(0.5)
        self.ctx.say("%s: TIMEOUT waiting for log %s (%s)" % (self.tag, rx, what))
        return None

    def kill(self):
        if self.alive():
            subprocess.run(["taskkill", "/PID", str(self.pid), "/F"], capture_output=True)
            self.ctx.say("%s: killed pid %d" % (self.tag, self.pid))
        try:
            self.p.wait(10)
        except subprocess.TimeoutExpired:
            pass


class Ctx:
    def __init__(self, a, name):
        self.a = a
        self.tree, self.inst = os.path.abspath(a.tree), os.path.abspath(a.inst)
        self.name = name
        self.started = []
        os.makedirs(a.out, exist_ok=True)
        self.lf = open(os.path.join(a.out, name + ".log"), "w", encoding="utf-8")
        self.checks = []

    def scrub(self, text):
        """the repo is public: local paths become <tree>, <dev>, <home> in everything written"""
        for path, tag in ((self.tree, "<tree>"), (os.path.dirname(self.inst), "<dev>"), (os.path.expanduser("~"), "<home>")):
            for form in (path.replace("\\", "\\\\"), path, path.replace("\\", "/")):   # repr form first
                text = re.sub(re.escape(form), tag, text, flags=re.I)
        return text

    def say(self, msg):
        line = self.scrub("[%s] %s" % (time.strftime("%H:%M:%S"), msg))
        print("    " + line, flush=True)
        self.lf.write(line + "\n")
        self.lf.flush()

    def clone(self, tag, mutate=None):
        dst = "%s_%s" % (self.inst, tag)
        for i in range(30):   # a game just killed can hold its DLLs for some seconds
            try:
                if os.path.isdir(dst):
                    shutil.rmtree(dst)
                break
            except PermissionError:
                time.sleep(1)
        os.makedirs(dst)
        for f in os.listdir(self.inst):
            s = os.path.join(self.inst, f)
            if os.path.isfile(s) and not f.endswith(".log") and not f.startswith("sc3mp_"):
                shutil.copy2(s, os.path.join(dst, f))
            elif os.path.isdir(s) and f == "sc3lang":
                shutil.copytree(s, os.path.join(dst, f))
        if mutate:
            mutate(dst)
        return dst

    def check(self, ok, what):
        self.checks.append((bool(ok), what))
        self.say(("ok   " if ok else "FAIL ") + what)
        return ok

    def gap(self):
        time.sleep(START_GAP)

    def finish(self):
        for g in self.started:
            self.lf.write(self.scrub("\n===== %s (pid %d) status %s\n" % (g.tag, g.pid, g.status())))
            self.lf.write(self.scrub("----- %s sc3mp.log\n%s\n" % (g.tag, g.log())))
        for g in self.started:
            g.kill()
        ok = all(c[0] for c in self.checks) and self.checks
        self.lf.write("\nRESULT %s\n" % ("PASS" if ok else "FAIL"))
        self.lf.close()
        return ok


def running(st):
    return st.get("state") == "RUNNING"


def nplayers(n):
    return lambda st: len(st.get("players_list", [])) >= n


def host_up(ctx, tag="A", env=None, city=CITY, port=None):
    g = Game(ctx, tag, city=city, env=env)
    port = port or ctx.a.port
    if not g.wait(lambda st: st.get("city"), 300, "city loaded"):
        return None
    g.ctl("host %d Ana" % port)
    if not g.wait(lambda st: st.get("state") == "HOSTING_LOBBY", 20, "hosting"):
        return None
    return g


def guest_up(ctx, tag, name, env=None, city=CITY, inst=None):
    g = Game(ctx, tag, city=city, env=env, inst=inst)
    if not g.wait(lambda st: st.get("city"), 300, "city loaded"):
        return None
    g.ctl("join 127.0.0.1 %d %s" % (ctx.a.port, name))
    return g


def same_bytes(p1, p2):
    try:
        with open(p1, "rb") as a, open(p2, "rb") as b:
            return a.read() == b.read()
    except OSError:
        return False


def mp_file(ctx, city_base, player):
    return os.path.join(ctx.tree, "Cities", "Multiplayer", "%s (mp %s).sc3" % (city_base, player))


# ------------------------------------------------------------------ tests
def t_two(ctx):
    """host + one guest: lobby, ping, chat both ways, city transfer, START, both RUNNING on the same bytes"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = guest_up(ctx, "B", "Beto", city="Madison, WI.sc3")
    st = b and b.wait(lambda st: st.get("state") == "JOINING" and st.get("my_id", "-1") != "-1", 30, "welcomed")
    ctx.check(st, "B welcomed")
    ctx.check(a.wait(nplayers(2), 10, "2 players"), "A lists 2 players")
    time.sleep(3)
    sa, sb = a.status(), b.status()
    ctx.check(any("Beto" in p and "ping=-1" not in p for p in sa["players_list"]), "A measured B's ping: %s" % sa["players_list"])
    ctx.check(any("Ana" in p for p in sb["players_list"]), "B lists the host Ana: %s" % sb["players_list"])
    b.ctl("chat hola desde B")
    a.ctl("chat hola desde A")
    ctx.check(a.wait_log(r'CHAT> 1 "Beto": hola desde B', 10, "chat B->A"), "A got B's chat")
    ctx.check(b.wait_log(r'CHAT> 0 "Ana": hola desde A', 10, "chat A->B"), "B got A's chat")
    ctx.check(b.wait_log(r'CHAT> 1 "Beto": hola desde B', 10, "echo"), "B got its own chat back in host order")
    a.ctl("start")
    ctx.check(a.wait(running, 200, "A running"), "A RUNNING")
    ctx.check(b.wait(running, 60, "B running"), "B RUNNING")
    fa, fb = mp_file(ctx, "Farmsville", "Ana"), mp_file(ctx, "Farmsville", "Beto")
    ctx.check(same_bytes(fa, fb), "the city file on A and B is byte-identical (%s)" % os.path.basename(fb))
    sa, sb = a.status(), b.status()
    ctx.check(sa.get("city", "").endswith("(mp Ana).sc3") and sb.get("city", "").endswith("(mp Beto).sc3"),
              "both run the session city: %s | %s" % (sa.get("city"), sb.get("city")))
    ctx.check(sa.get("day") == sb.get("day") or abs(int(sa.get("day", 0)) - int(sb.get("day", 0))) < 40,
              "game days close after START (no turn engine yet): A %s, B %s" % (sa.get("day"), sb.get("day")))
    time.sleep(8)
    sa2, sb2 = a.status(), b.status()
    ctx.check(int(sa2.get("day", 0)) > int(sa.get("day", 0)) and int(sb2.get("day", 0)) > int(sb.get("day", 0)),
              "both clocks run after START (A %s->%s, B %s->%s)" % (sa.get("day"), sa2.get("day"), sb.get("day"), sb2.get("day")))
    ctx.check(sa2.get("pause") == "0" and sb2.get("pause") == "0", "pause depth 0 on both")


def t_three(ctx):
    """host + two guests, all RUNNING"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = guest_up(ctx, "B", "Beto")
    ctx.gap()
    c = guest_up(ctx, "C", "Caro", city="Madison, WI.sc3")
    if not ctx.check(b and c, "both guests came up"):
        return
    ctx.check(a.wait(nplayers(3), 40, "3 players"), "A lists 3 players")
    ctx.check(b.wait(nplayers(3), 10, "3 players"), "B lists 3 players")
    ctx.check(c.wait(nplayers(3), 10, "3 players"), "C lists 3 players")
    c.ctl("chat soy C")
    ctx.check(b.wait_log(r'CHAT> 2 "Caro": soy C', 10, "C->B via host"), "B got C's chat through the host")
    a.ctl("start")
    for g in (a, b, c):
        ctx.check(g.wait(running, 200, "running"), "%s RUNNING" % g.tag)
    ctx.check(same_bytes(mp_file(ctx, "Farmsville", "Beto"), mp_file(ctx, "Farmsville", "Caro")), "B and C got identical files")


def t_mismatch(ctx):
    """a guest with one different mod DLL is refused with the file named; then a guest with an extra env switch"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()

    def poke(d):   # append bytes after the PE image: the DLL still loads, its SHA-256 changes
        with open(os.path.join(d, "sc3overscroll.dll"), "ab") as f:
            f.write(b"\0mpnet mismatch test\0")
    inst_bad = ctx.clone("bad", poke)
    b = guest_up(ctx, "B", "Malo", inst=inst_bad)
    st = b and b.wait(lambda st: st.get("state") == "ERROR", 30, "refused")
    ctx.check(st and "SC3OVERSCROLL.DLL differs" in st.get("error_en", ""), "B refused, reason names the file: %s" % (st or {}).get("error_en"))
    ctx.say("B's window shows (game language): %s" % (st or {}).get("error"))
    ctx.check(a.wait_log(r"REJECTED: SC3OVERSCROLL\.DLL differs", 5, "host log"), "host logged the refusal")
    ctx.check(len(a.status()["players_list"]) == 1, "host still alone in the lobby")
    b.kill()
    ctx.gap()
    c = guest_up(ctx, "C", "Switch", env={"SC3PERF_TRAFFIC_MT": "0"})
    st = c and c.wait(lambda st: st.get("state") == "ERROR", 30, "refused")
    ctx.check(st and "SC3PERF_TRAFFIC_MT" in st.get("error_en", ""), "C refused, reason names the switch: %s" % (st or {}).get("error_en"))
    # the manifest of a matching game, for the protocol-version case through the fake peer
    a.ctl("manifest")
    time.sleep(1.5)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    r = subprocess.run([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "OldVer", "--manifest", mf, "--proto", "0"],
                       capture_output=True, text=True, timeout=30)
    ctx.say(r.stdout.strip())
    ctx.check(r.returncode == 2 and "protocol version 0" in r.stdout, "fake peer with protocol 0 refused with the version named")
    r = subprocess.run([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "NoBig", "--manifest", mf,
                        "--drop", "file SC3BIGCITY.DLL"], capture_output=True, text=True, timeout=30)
    ctx.say(r.stdout.strip())
    ctx.check(r.returncode == 2 and "SC3BIGCITY.DLL: the host has it loaded, you do not" in r.stdout, "fake peer without sc3bigcity refused")


def t_midxfer(ctx):
    """2 games (orchestrator rule 2026-12-03): fake guest 'Corta' dies after 64 KB of the city, real guest B 'Muere' is
    killed while loading it, fake guest 'Vive' gets the whole city; the host starts with the survivor"""
    a = host_up(ctx, city="Europolis.sc3")
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = guest_up(ctx, "B", "Muere")
    ctx.check(b and b.wait(lambda st: st.get("my_id", "-1") != "-1", 30, "welcomed"), "B welcomed")
    a.ctl("manifest")
    time.sleep(1.5)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    fp = subprocess.Popen([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "Corta", "--manifest", mf,
                           "--die-after-bytes", "65536"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    fv = subprocess.Popen([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "Vive", "--manifest", mf, "--stay", "3"],
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    ctx.check(a.wait(nplayers(4), 15, "4 players"), "A lists 4 players (A, B, 2 fakes)")
    a.ctl("start")
    m = b.wait_log(r"LOAD> loading", 120, "B loading")
    b.kill()
    ctx.check(m, "B was killed during its load (after the transfer, before READY)")
    out = fp.communicate(timeout=60)[0]
    ctx.say(out.strip())
    ctx.check("dying abruptly after" in out, "fake peer Corta died mid-transfer")
    ctx.check(a.wait_log(r"Corta connection lost.*during the city transfer", 30, "fake dropped"), "host dropped Corta (mid-transfer)")
    ctx.check(a.wait_log(r"Muere connection lost.*during the city transfer", 40, "B dropped"), "host dropped B (during its load)")
    ctx.check(a.wait(running, 200, "A running"), "A RUNNING without the dropped two")
    ctx.check(len(a.status()["players_list"]) == 2, "host lists 2 players: %s" % a.status()["players_list"])
    out = fv.communicate(timeout=60)[0]
    ctx.say(out.strip())
    ctx.check("SHA-256 matches" in out and "START:" in out, "survivor Vive got the verified city and START")
    left = [f for f in os.listdir(os.path.join(ctx.tree, "Cities", "Multiplayer")) if f.endswith(".part")]
    ctx.say("leftover .part files in Cities\\Multiplayer: %s" % left)


def t_hostleave(ctx):
    """the host leaves (mp_leave) while running: the guest gets ERROR 'The host ended the session' and its city runs"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = guest_up(ctx, "B", "Beto")
    ctx.check(b and b.wait(lambda st: st.get("my_id", "-1") != "-1", 30, "welcomed"), "B welcomed")
    a.ctl("start")
    ctx.check(b.wait(running, 200, "B running"), "B RUNNING")
    a.ctl("leave")
    st = b.wait(lambda st: st.get("state") == "ERROR", 15, "B error")
    ctx.check(st and "The host ended the session" in st.get("error_en", ""), "B: %s" % (st or {}).get("error_en"))
    ctx.check(a.wait(lambda st: st.get("state") == "IDLE", 10, "A idle"), "A IDLE")
    d0 = int(b.status().get("day", 0))
    time.sleep(8)
    d1 = int(b.status().get("day", 0))
    ctx.check(d1 > d0 and b.alive(), "B's city keeps running alone (day %d -> %d)" % (d0, d1))


def t_hostkill(ctx):
    """the host process is killed in the lobby: the guest gets ERROR 'Lost the connection to the host'"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = guest_up(ctx, "B", "Beto")
    ctx.check(b and b.wait(lambda st: st.get("my_id", "-1") != "-1", 30, "welcomed"), "B welcomed")
    t0 = time.time()
    a.kill()
    st = b.wait(lambda st: st.get("state") == "ERROR", 30, "B error")
    ctx.check(st and "Lost the connection to the host" in st.get("error_en", ""),
              "B after %.1f s: %s" % (time.time() - t0, (st or {}).get("error_en")))
    ctx.check(b.alive(), "B still running")


def t_timeout(ctx):
    """a fake guest that stops answering PINGs is dropped after the timeout (SC3MP_TIMEOUT_MS=5000)"""
    a = host_up(ctx, env={"SC3MP_TIMEOUT_MS": "5000"})
    if not ctx.check(a, "host A is hosting"):
        return
    a.ctl("manifest")
    time.sleep(1.5)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    fp = subprocess.Popen([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "Mudo", "--manifest", mf, "--no-pong",
                           "--expect-close"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    ctx.check(a.wait(nplayers(2), 10, "2 players"), "fake guest joined")
    t0 = time.time()
    ctx.check(a.wait_log(r"Mudo connection lost: no answer for 5 s", 20, "dropped"), "host dropped the silent guest after %.1f s" % (time.time() - t0))
    out = fp.communicate(timeout=30)[0]
    ctx.say(out.strip())


def t_menu(ctx):
    """a guest that sits at the main menu (no city loaded) joins: does the game's Load command bring the city up?"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = Game(ctx, "B", city=None)
    ctx.check(b.wait_log(r"game window 0x[0-9A-F]+ subclassed", 120, "window"), "B window up (main menu)")
    time.sleep(25)                     # the intro / menu settle
    ctx.check(not b.status().get("city"), "B has no city loaded: %r" % b.status().get("city"))
    b.ctl("join 127.0.0.1 %d Menu" % ctx.a.port)
    ctx.check(b.wait(lambda st: st.get("my_id", "-1") != "-1", 30, "welcomed"), "B welcomed from the menu")
    a.ctl("start")
    ctx.check(a.wait(running, 200, "A running"), "A RUNNING")
    st = b.wait(running, 120, "B running")
    ctx.check(st and st.get("city", "").endswith("(mp Menu).sc3"), "B RUNNING with the session city: %s" % (st or b.status()).get("city"))
    if st:
        d0 = int(st.get("day", 0))
        time.sleep(8)
        ctx.check(int(b.status().get("day", 0)) > d0, "B's clock runs (day %s -> %s)" % (d0, b.status().get("day")))


def t_menujoin(ctx):
    """v1 rule after `menu` (the Load command did not return at the main menu): a guest at the main menu is refused
    with MP_E_NOCITY and a readable line, and stays idle; nothing reaches the host"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    ctx.gap()
    b = Game(ctx, "B", city=None)
    ctx.check(b.wait_log(r"game window 0x[0-9A-F]+ subclassed", 120, "window"), "B window up (main menu)")
    time.sleep(25)
    ctx.check(not b.status().get("city"), "B has no city loaded")
    b.ctl("join 127.0.0.1 %d Menu" % ctx.a.port)
    ctx.check(b.wait_log(r"CTL> join -> -4 ", 10, "refused"), "mp_join returned MP_E_NOCITY (-4)")
    st = b.wait(lambda st: "load or start a city first" in st.get("error_en", ""), 10, "error text")
    ctx.check(st and st.get("state") == "IDLE", "B stays IDLE: %s | shown: %s" % ((st or {}).get("error_en"), (st or {}).get("error")))
    time.sleep(2)
    ctx.check(len(a.status()["players_list"]) == 1 and "accepted conn" not in a.log(), "the host saw no connection")


def t_fake(ctx):
    """one game hosts, the fake peer joins, chats, receives the city (SHA-256 checked), READY, START, BYE"""
    a = host_up(ctx)
    if not ctx.check(a, "host A is hosting"):
        return
    a.ctl("manifest")
    time.sleep(1.5)
    mf = os.path.join(a.inst, "sc3mp_manifest_%d.txt" % a.pid)
    ctx.check(os.path.exists(mf), "manifest written (%d bytes)" % (os.path.getsize(mf) if os.path.exists(mf) else 0))
    save = os.path.join(ctx.inst + "_fake_received.sc3")   # outside verify/: no .sc3 in git
    fp = subprocess.Popen([PY, FAKEPEER, "guest", "--port", str(ctx.a.port), "--name", "Bot", "--manifest", mf,
                           "--chat", "hola bot", "--save", save, "--stay", "4"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    ctx.check(a.wait(nplayers(2), 15, "2 players"), "fake peer in the lobby")
    ctx.check(a.wait_log(r'CHAT> 1 "Bot": hola bot', 10, "chat"), "host got the fake peer's chat")
    a.ctl("start")
    ctx.check(a.wait(running, 200, "A running"), "A RUNNING")
    out = fp.communicate(timeout=60)[0]
    ctx.say(out.strip())
    ctx.check("SHA-256 matches" in out and "START:" in out, "fake peer got a verified city and START")
    ctx.check(same_bytes(save, mp_file(ctx, "Farmsville", "Ana")), "received bytes == the host's session file")
    ctx.check(a.wait_log(r'"Bot" left: left', 10, "bye"), "host removed the fake peer after its BYE")


TESTS = {"fake": t_fake, "two": t_two, "three": t_three, "mismatch": t_mismatch, "midxfer": t_midxfer, "hostleave": t_hostleave,
         "hostkill": t_hostkill, "timeout": t_timeout, "menu": t_menu, "menujoin": t_menujoin}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--inst", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--port", type=int, default=30300)
    ap.add_argument("tests", nargs="+")
    a = ap.parse_args()
    names = list(TESTS) if a.tests == ["all"] else a.tests
    res = []
    for i, n in enumerate(names, 1):
        ctx = Ctx(a, n)
        ctx.say("TEST %s: %s" % (n, TESTS[n].__doc__))
        try:
            TESTS[n](ctx)
        except Exception as e:   # a harness error is a failed test, never a hung one
            ctx.check(False, "harness error: %r" % e)
        ok = ctx.finish()
        res.append((n, ok))
        print("[%d/%d] %s %s" % (i, len(names), n, "PASS" if ok else "FAIL"), flush=True)
        time.sleep(START_GAP)   # the next game starts >= 15 s after the last one ended (UpdateMutexName interlock)
    sys.exit(0 if all(r[1] for r in res) else 1)


if __name__ == "__main__":
    main()
