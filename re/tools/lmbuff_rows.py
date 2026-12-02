"""lmbuff_rows.py - lab probe (child lmbuff, round 2026-12-01b): add per-type rows to a TEST TREE's netmod overlay SYS.PAK.

The rows go through netpack's own SYS.PAK writer (apply_ini, [section] key add), so they are read by the stock
loaders exactly like shipped rows (SC3LandValue / SC3Aura / SC3Crime / SC3Pollution / SC3ValveLayer ...). The overlay
file is hard-linked from the stage: it is never edited in place. The original goes to <overlay>.lmbuff_orig once, a new
file is written in its place, and --restore puts the original back.

  py -3.12 lmbuff_rows.py --tree <dev tree> --type 18002 --set quigley     # Quigley Castle's stock rows on that type
  py -3.12 lmbuff_rows.py --tree <dev tree> --restore

Lab only: never point it at MAIN or the stage.
"""
import argparse, os, shutil, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "netmod"))
import netpack  # noqa: E402

# Quigley Castle 19999 rows, copied from the stock inis by key (SC3LandValue/SC3Aura/SC3Crime/SC3Pollution
# [AgentIDModifiers]) plus a valve row: residential cap capacity 2000 a cell and commercial demand 20 a cell.
SETS = {
    "quigley": [
        ("SC3LandValue.ini", "AgentIDModifiers", "100:R,100:C,100:I,100:A"),
        ("SC3Aura.ini", "AgentIDModifiers", "30,30"),
        ("SC3Crime.ini", "AgentIDModifiers", "40,-80"),
        ("SC3Pollution.ini", "AgentIDModifiers", "-6000:30,-5000:25,0"),
        ("SC3ValveLayer.ini", "AgentValveEffects", "3001:2000:0+5000:0:20"),
    ],
}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", required=True)
    ap.add_argument("--type", type=int)
    ap.add_argument("--set", choices=sorted(SETS))
    ap.add_argument("--restore", action="store_true")
    a = ap.parse_args(argv)
    tree = os.path.abspath(a.tree)
    if os.sep + "dev" + os.sep not in tree:
        raise SystemExit("refusing: --tree must be a dev\\<name>\\tree")
    pak = os.path.join(tree, "mods", "netmod", "overlay", "Apps", "Sys", "SYS.PAK")
    orig = pak + ".lmbuff_orig"
    if a.restore:
        if os.path.exists(orig):
            os.remove(pak)
            os.replace(orig, pak)
            print("restored", pak)
        else:
            print("nothing to restore")
        return 0
    if not os.path.exists(orig):
        shutil.copy2(pak, orig)          # a real copy: the overlay file itself stays a link until removed below
    data = open(orig, "rb").read()
    edits = [{"file": f, "section": s, "key": str(a.type), "op": "add", "value": v, "_pack": "lmbuff_probe"}
             for f, s, v in SETS[a.set]]
    out = netpack.apply_ini(data, edits)
    os.remove(pak)                       # break the hard link, never write through it
    with open(pak, "wb") as fh:
        fh.write(out)
    for e in edits:
        print("row %s [%s] %s=%s" % (e["file"], e["section"], e["key"], e["value"]))
    print("wrote", pak, len(out), "bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
