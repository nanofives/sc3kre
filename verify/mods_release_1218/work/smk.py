r"""smk.py - rel1218 smoke tests on the staged files (owload's owl.py with rel1218 paths). Posted input / Frida game
calls only, windowed, own PIDs. Trees: dev\rel1218\<TREE> (TREE env, default tree_c), mods dir dev\rel1218\<INSTN>.

  py smk.py launch TAG CITY [ENV=VAL ...]   start TREE's game on Cities\CITY, netmod log = smk\TAG.log, prints pid
  py smk.py waitload TAG [N]                wait until the TAG log holds N (default 1) "spb: load pass" lines
  py smk.py dump PID OUT.jsonl              piece / state of every cell 0..191 x 0..191 (nb_drive cells)
  py smk.py ctl PID LINE                    sc3mp test line (load <path>)
  py smk.py diff A.jsonl B.jsonl            network cells that differ
  py smk.py kill PID                        taskkill one pid after checking it is SC3U.exe started from dev\rel1218
"""
import json, os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
MAIN = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
R = os.path.join(MAIN, "dev", "rel1218")
TREE = os.path.join(R, os.environ.get("TREE", "tree_c"))
INST = os.path.join(R, os.environ.get("INSTN", "inst_c"))
LOGD = os.path.join(HERE, "smk")
TOOLS = os.path.join(R, "wt", "re", "tools")
NB = os.path.join(TOOLS, "netmod", "nb_drive.py")


def launch(tag, city, extra):
    env = dict(os.environ)
    env.update({"SC3MODS_DIR": INST, "SC3MODS_MULTI": "1", "SC3RESIZE_WINMEM": "0", "SC3_SESSION": "rel1218",
                "SC3NETMOD_LOG": os.path.join(LOGD, tag + ".log")})
    for kv in extra:
        k, v = kv.split("=", 1)
        env[k] = v
    if os.path.exists(env["SC3NETMOD_LOG"]):
        os.remove(env["SC3NETMOD_LOG"])
    args = [os.path.join(TREE, "Apps", "SC3U.exe")] + ([] if city == "-" else [city if os.path.isabs(city) else os.path.join(TREE, "Cities", city)])
    p = subprocess.Popen(args,
                         cwd=os.path.join(TREE, "Apps"), env=env)
    print(p.pid, flush=True)


def waitload(tag, n):
    path = os.path.join(LOGD, tag + ".log")
    t0 = time.time()
    while time.time() - t0 < 600:
        try:
            k = sum(1 for l in open(path, encoding="latin-1") if "spb: load pass" in l)
        except OSError:
            k = 0
        if k >= n:
            time.sleep(8)
            print("[wait] %s load pass %d seen after %.0f s" % (tag, k, time.time() - t0), flush=True)
            return 0
        if int(time.time() - t0) % 30 == 0:
            print("[wait] %s %.0f s, %d of %d load passes" % (tag, time.time() - t0, k, n), flush=True)
        time.sleep(1)
    print("[wait] TIMEOUT", flush=True)
    return 1


def unpause(pid):
    sys.path.insert(0, TOOLS)
    import sc3io, sc3pause
    for _ in range(3):
        if not sc3pause.sim_paused(int(pid)):
            return
        sc3io.key(sc3io.game_hwnd(int(pid)), 0x50)       # sc3resize P, posted
        time.sleep(2.0)
    print("still paused:", sc3pause.pause_state(int(pid)), flush=True)


def dump(pid, out):
    unpause(pid)
    env = dict(os.environ, SC3_PID=str(pid))
    with open(out, "w") as f:
        r = subprocess.run([sys.executable, NB, "cells", "0,0,191,191"], env=env, stdout=f)
    n = sum(1 for _ in open(out))
    print("dump %s: %d lines (exit %d)" % (out, n, r.returncode), flush=True)
    return r.returncode


def load(path):
    d = {}
    for l in open(path):
        c = json.loads(l)
        if "piece" in c:
            d[(c["x"], c["y"])] = (c["piece"], c["state"])
    return d


def diff(a, b):
    A, B = load(a), load(b)
    keys = sorted(set(A) | set(B), key=lambda k: (k[1], k[0]))
    dd = [(k, A.get(k), B.get(k)) for k in keys if A.get(k) != B.get(k)]
    print("%s: %d network cells, %s: %d, %d differ" % (a, len(A), b, len(B), len(dd)))
    for k, x, y in dd[:400]:
        print("  (%d,%d) %s -> %s" % (k[0], k[1], x, y))
    return dd


def kill(pid):
    out = subprocess.run(["powershell", "-NoProfile", "-Command",
                          "(Get-CimInstance Win32_Process -Filter 'ProcessId=%d').ExecutablePath" % int(pid)],
                         capture_output=True, text=True).stdout.strip()
    if not out.lower().endswith("sc3u.exe") or "rel1218" not in out.lower():
        print("refusing: pid %s is %r" % (pid, out))
        return 1
    subprocess.run(["taskkill", "/PID", str(pid), "/F"])
    return 0


def main(a):
    os.makedirs(LOGD, exist_ok=True)
    if a[1] == "launch":
        launch(a[2], a[3], a[4:])
    elif a[1] == "waitload":
        return waitload(a[2], int(a[3]) if len(a) > 3 else 1)
    elif a[1] == "dump":
        return dump(a[2], a[3])
    elif a[1] == "ctl":
        path = os.path.join(INST, "sc3mp_ctl_%s.txt" % a[2])
        for _ in range(40):
            if not os.path.exists(path):
                break
            time.sleep(0.1)
        with open(path, "a", encoding="latin-1") as f:
            f.write(" ".join(a[3:]) + "\n")
    elif a[1] == "diff":
        diff(a[2], a[3])
    elif a[1] == "kill":
        return kill(a[2])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
