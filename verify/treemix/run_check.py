r"""run_check.py - the treemix in-game check (task treemix 2026-12-17). Drives a game started by
`sc3dev.ps1 run treemix` through sc3mp test lines (sc3mp_ctl_<pid>.txt) and posted clicks only (sc3io): no real mouse,
keyboard or foreground.

  py -3.12 -u verify/treemix/run_check.py mix    <pid>   # Roadless Paradise: Jungle only, then Jungle + Desert, save
  py -3.12 -u verify/treemix/run_check.py reload <pid>   # treemix_check.sc3: the styles come back
  py -3.12 -u verify/treemix/run_check.py old    <pid>   # Roadless Paradise again: stock trees, nothing changed

Patches: P1 = cells x 19..24, z 97..104 (planted with Jungle ticked), P2 = x 25..30, z 97..104 (Jungle + Desert).
Each patch gets the tree tool three times per cell (density 3). Prints one "[N/M] name PASS|FAIL" line per check.
"""
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
INST = os.path.join(ROOT, "dev", "treemix", "inst")
TREE = os.path.join(ROOT, "dev", "treemix", "tree")
OUT = os.path.join(ROOT, "verify", "treemix", "work")
SAVE = os.path.join(TREE, "Cities", "treemix_check.sc3")
JUNGLE, DESERT = "79ef435a", "c55a6d62"
P1, P2 = (19, 97, 24, 104), (25, 97, 30, 104)
results = []


def log(name):
    p = os.path.join(INST, name)
    if not os.path.exists(p):
        return ""
    with open(p, "rb") as f:
        return f.read().decode("latin-1")


def ctl(pid, *lines):
    path = os.path.join(INST, "sc3mp_ctl_%d.txt" % pid)
    for _ in range(50):
        if not os.path.exists(path):
            break
        time.sleep(0.1)
    with open(path, "a", encoding="latin-1") as f:
        for ln in lines:
            f.write(ln + "\n")
    print("ctl: " + " | ".join(lines), flush=True)


def wait_for(fn, what, timeout=240):
    t0 = time.time()
    while time.time() - t0 < timeout:
        r = fn()
        if r:
            return r
        time.sleep(1)
        if int(time.time() - t0) % 15 == 0:
            print("[wait] %ds for %s" % (time.time() - t0, what), flush=True)
    return None


def check(ok, name):
    results.append((name, bool(ok)))
    print("[%d/?] %s %s" % (len(results), name, "PASS" if ok else "FAIL"), flush=True)


def count(pid, rect):
    mark = "TEST> treecount [%d,%d]-[%d,%d]" % rect
    before = log("sc3mp.log").count(mark)
    ctl(pid, "treecount %d %d %d %d" % rect)
    ln = wait_for(lambda: [l for l in log("sc3mp.log").splitlines() if mark in l][before:], mark, 30)
    ln = ln[-1] if ln else ""
    print("   " + ln[ln.find("TEST>"):], flush=True)
    m = re.search(r"stock ids (\d+), base (\d+), NW (\d+), jungle (\d+), desert (\d+), black forest (\d+), other (\d+)", ln)
    return [int(x) for x in m.groups()] if m else None


def io(pid, *a):
    env = dict(os.environ, SC3_PID=str(pid), PYTHONDONTWRITEBYTECODE="1")
    subprocess.run([sys.executable, os.path.join(ROOT, "re", "tools", "sc3io_cli.py")] + list(a), env=env, check=False,
                   stdout=subprocess.DEVNULL)


def view(pid, shot):
    ctl(pid, "camto 25 101")
    time.sleep(1)
    io(pid, "click", "666", "545")             # navigator zoom-in (posted), twice
    time.sleep(1)
    io(pid, "click", "666", "545")
    time.sleep(1.5)
    io(pid, "grab", os.path.join(OUT, shot), "--settle", "1")
    print("picture " + shot, flush=True)


def loaded():
    return "treemix: load:" in log("sc3netmod.log")


def main():
    phase, pid = sys.argv[1], int(sys.argv[2])
    os.makedirs(OUT, exist_ok=True)
    check(wait_for(loaded, "the city load"), "%s: city loaded (treemix: load line)" % phase)
    time.sleep(3)
    ln = [l for l in log("sc3netmod.log").splitlines() if "treemix: load:" in l][-1]
    print("   " + ln[ln.find("treemix:"):], flush=True)
    if phase == "mix":
        check("no tree styles" in ln, "mix: an old city loads with no tree styles (stock)")
        allc = count(pid, (0, 0, 255, 255))
        check(allc and sum(allc[1:]) == 0, "mix: every tree of the old city has a stock id")
        ctl(pid, "trees " + JUNGLE, *(["plant %d %d %d %d" % P1] * 3))
        time.sleep(4)
        c1 = count(pid, P1)
        check(c1 and c1[3] > 0 and c1[1] + c1[2] + c1[4] + c1[5] + c1[6] == 0,
              "mix: Jungle only -> new trees in P1 are Jungle copies (stock ids = cells that already had a tree)")
        ctl(pid, "trees %s %s" % (JUNGLE, DESERT), *(["plant %d %d %d %d" % P2] * 3))
        time.sleep(4)
        c2 = count(pid, P2)
        check(c2 and c2[3] > 0 and c2[4] > 0 and c2[1] + c2[2] + c2[5] + c2[6] == 0,
              "mix: Jungle + Desert -> P2 holds both, nothing else")
        c1b = count(pid, P1)
        check(c1b == c1, "mix: P1 unchanged after the second pick (standing trees keep their look)")
        view(pid, "m1_mixed_patches.png")
        if os.path.exists(SAVE):
            os.remove(SAVE)
        ctl(pid, "savecity " + SAVE)
        ok = wait_for(lambda: re.findall(r"treemix: save:[^\r\n]*", log("sc3netmod.log")), "the save", 120)
        if ok:
            print("   " + ok[-1], flush=True)
        check(ok and "written" in ok[-1] and "### NOT" not in ok[-1], "mix: save writes the tree record")
        with open(os.path.join(OUT, "mix_counts.txt"), "w") as f:
            f.write("P1 %s\nP2 %s\n" % (c1, c2))
    elif phase == "reload":
        check("the city has tree styles" in ln and "MISMATCH" not in ln, "reload: the tree record is read, counts match")
        with open(os.path.join(OUT, "mix_counts.txt")) as f:
            want = dict(l.split(" ", 1) for l in f.read().splitlines())
        c1, c2 = count(pid, P1), count(pid, P2)
        check(str(c1) == want["P1"].strip() and str(c2) == want["P2"].strip(),
              "reload: P1 %s and P2 %s equal the counts before the save" % (c1, c2))
        view(pid, "r1_reloaded_patches.png")
    elif phase == "old":
        check("no tree styles" in ln, "old: Roadless Paradise loads with no tree styles")
        allc = count(pid, (0, 0, 255, 255))
        check(allc and sum(allc[1:]) == 0, "old: every tree has a stock id (%s)" % allc)
        view(pid, "o1_old_city_same_view.png")
    n_ok = sum(1 for _, ok in results if ok)
    print("%s: %d of %d checks pass" % (phase, n_ok, len(results)), flush=True)
    return 0 if n_ok == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
