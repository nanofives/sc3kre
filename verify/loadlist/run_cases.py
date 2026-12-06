#!/usr/bin/env python3
r"""run_cases.py - game checks of sc3mods.dll's EXTRA LOAD LIST (child loadlist, 2026-12-06).

Each case writes <inst>\sc3mods.d\*.ini (and sc3mods.ini when the case needs it), starts dev\loadlist\tree\Apps\SC3U.exe
with SC3MODS_DIR=<inst> and the built-in list (no SC3MODS_LIST, no SC3MODS_ANYLOAD: the guard is the real one), waits
for "city HUD became visible" in sc3resize.log, checks the game is still alive 5 s later, copies the logs to
verify/loadlist/cases/<case>/ and stops that PID (only the PID it started). Posted input only (mtpages_shots.py).

  py -3.12 -u verify/loadlist/run_cases.py [case ...]      cases: none listed missing badpath failload off pkgoff
"""
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
MAIN = os.path.normpath(os.path.join(HERE, "..", ".."))
DEV = os.path.join(MAIN, "dev", "loadlist")
INST, TREE, WT = os.path.join(DEV, "inst"), os.path.join(DEV, "tree"), os.path.join(DEV, "wt")
TOOLS = os.path.join(WT, "re", "tools")
sys.path.insert(0, TOOLS)
import sc3wait  # noqa: E402

CITY = os.path.join(TREE, "Cities", "Europolis.sc3")
DROP = os.path.join(INST, "sc3mods.d")
LISTED = {"a_first.ini": "[load]\r\n; the package's own comment\r\nsc3loadtest.dll\r\nltsub/sc3loadtest_b.dll=1\r\n",
          "z_last.ini": "[load]\r\nsc3loadtest_c.dll\r\n"}
CASES = {
    "none": ({}, None),
    "listed": (LISTED, None),
    "missing": ({"a_pkg.ini": "[load]\r\nnot_there.dll\r\nltsub\\not_there_either.dll\r\nsc3loadtest.dll\r\n"}, None),
    "badpath": ({"a_pkg.ini": "[load]\r\n..\\sc3loadtest.dll\r\nC:\\Windows\\System32\\version.dll\r\n\\sc3loadtest.dll\r\n"
                 "ltsub\\..\\sc3loadtest.dll\r\n.\\sc3loadtest.dll\r\nltsub\\\\sc3loadtest_b.dll\r\nsc3loadtest*.dll\r\n"
                 "sc3loadtest.log\r\nsc3perf.dll\r\nsc3mods.dll\r\nkernel32.dll\r\nsc3loadtest.dll\r\n"}, None),
    "failload": ({"a_pkg.ini": "[load]\r\nltbad.dll\r\nsc3loadtest.dll\r\n"}, None),
    "off": (LISTED, "[env]\r\nSC3MODS_EXTRA=0\r\n"),
    "pkgoff": (dict(LISTED, **{"b_two.ini": "[load]\r\nnot_there.dll\r\n", "b_three.ini": "[load]\r\nsc3loadtest_d.dll=0\r\n"}),
               "[extra]\r\na_first=0\r\n"),
}
SHOTS = {"listed", "pkgoff"}
LOGS = ["sc3mods.log", "sc3loadtest.log", os.path.join("ltsub", "sc3loadtest.log"), "sc3resize.log", "sc3mods.ini"]


def prepare():
    src = os.path.join(INST, "sc3loadtest.dll")
    os.makedirs(os.path.join(INST, "ltsub"), exist_ok=True)
    for d in (os.path.join(INST, "ltsub", "sc3loadtest_b.dll"), os.path.join(INST, "sc3loadtest_c.dll")):
        shutil.copyfile(src, d)
    with open(os.path.join(INST, "ltbad.dll"), "wb") as f:
        f.write(b"not a PE file, sc3loadtest failload case\r\n" * 64)


def reset(files, ini):
    shutil.rmtree(DROP, ignore_errors=True)
    for n in LOGS:
        p = os.path.join(INST, n)
        if os.path.exists(p):
            os.remove(p)
    if files:
        os.makedirs(DROP)
        for n, t in files.items():
            with open(os.path.join(DROP, n), "w", newline="") as f:
                f.write(t)
    if ini:
        with open(os.path.join(INST, "sc3mods.ini"), "w", newline="") as f:
            f.write(ini)


def run_case(name):
    files, ini = CASES[name]
    out = os.path.join(HERE, "cases", name)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    reset(files, ini)
    env = dict(os.environ)
    for k in ("SC3MODS_LIST", "SC3MODS_ANYLOAD", "SC3MODS_OFF", "SC3MODS_EXTRA", "SC3MODS_INI"):
        env.pop(k, None)
    env.update(SC3MODS_DIR=INST, SC3MODS_MULTI="1", SC3RESIZE_WINMEM="0")
    fd = os.path.join(out, "fd_")
    if name in SHOTS:
        env["SC3RESIZE_FRAMEDUMP"] = fd
    apps = os.path.join(TREE, "Apps")
    t0 = time.time()
    p = subprocess.Popen([os.path.join(apps, "SC3U.exe"), CITY], cwd=apps, env=env)
    print("[%s] SC3U pid %d" % (name, p.pid), flush=True)
    ok, _ = sc3wait.wait_log(os.path.join(INST, "sc3resize.log"), sc3wait.CITY_UP, 180, since=t0,
                             alive=lambda: p.poll() is None)
    up = time.time() - t0
    time.sleep(5)
    alive = p.poll() is None
    if ok and alive and name in SHOTS:
        e2 = dict(env, SC3_PID=str(p.pid))
        if name == "listed":   # open page C, picture, untick the first package row, picture, OK -> [extra] a_first=0
            cli, rd = os.path.join(TOOLS, "sc3io_cli.py"), os.path.join(TOOLS, "roadover_drive.py")
            steps = [("click", (765, 380), 1), ("click", (717, 140), 2), ("click", (240, 514), 1.5),
                     ("click", (540, 114), 1.5), ("shot", "listed_page1", 0), ("click", (197, 371), 1),
                     ("shot", "listed_unticked", 0), ("click", (606, 513), 2), ("shot", "listed_after_ok", 0)]
            for verb, arg, w in steps:
                if verb == "click":
                    subprocess.run([sys.executable, cli, "click", str(arg[0]), str(arg[1])], env=e2, capture_output=True)
                else:
                    r = subprocess.run([sys.executable, rd, "shot", os.path.join(out, arg + ".png")], env=e2,
                                       capture_output=True, text=True)
                    print((r.stdout.strip().splitlines() or [""])[-1], flush=True)
                time.sleep(w)
        else:
            r = subprocess.run([sys.executable, os.path.join(TOOLS, "mtpages_shots.py"), out, name], env=e2,
                               capture_output=True, text=True, timeout=120)
            print(r.stdout.strip(), r.stderr.strip()[-400:], flush=True)
        alive = p.poll() is None
    for n in LOGS:
        s = os.path.join(INST, n)
        if os.path.exists(s):
            shutil.copyfile(s, os.path.join(out, n.replace(os.sep, "_")))
    if p.poll() is None:
        subprocess.run(["taskkill", "/PID", str(p.pid), "/F"], capture_output=True)
    try:
        p.wait(30)
    except subprocess.TimeoutExpired:
        pass
    time.sleep(1)
    for f in os.listdir(out):
        if f.endswith(".bmp"):
            os.remove(os.path.join(out, f))
    verdict = "PASS" if ok and alive else "FAIL"
    print("[%s] city up: %s after %.0f s, alive after +5 s: %s -> %s" % (name, ok, up, alive, verdict), flush=True)
    return verdict


def main(argv):
    names = argv[1:] or list(CASES)
    prepare()
    res = {}
    for i, n in enumerate(names, 1):
        res[n] = run_case(n)
        print("[%d/%d] %s %s" % (i, len(names), n, res[n]), flush=True)
    reset({}, None)
    return 0 if all(v == "PASS" for v in res.values()) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
