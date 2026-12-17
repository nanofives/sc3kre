r"""install_overlay.py - test-tree install of the tree_mix copies (task treemix 2026-12-17).

A dev tree (sc3dev) has no netpack ledger: its packages come from the LAN stage as mods\netmod\overlay files. This
appends the tree_mix outputs (netpack_florasets.compile_entries) to the overlay's OccupantAttribs_Korea.IXF and
CSAttrib_Korea.IXF (fresh copies: the stage files are hard links) and writes the pixel DATs next to them. The release
path is `netpack.py install re/tools/netmod/examples/tree_mix <stage\src>` instead.

  py -3.12 verify/treemix/install_overlay.py <tree> <worktree>
"""
import os
import sys

tree, wt = sys.argv[1], sys.argv[2]
sys.path.insert(0, os.path.join(wt, "re", "tools", "netmod"))
sys.path.insert(0, os.path.join(wt, "re", "tools"))
import netpack as NP          # noqa: E402
import netpack_florasets as FLO  # noqa: E402
import ixf_insert             # noqa: E402

man = NP.load_manifest(os.path.join(wt, "re", "tools", "netmod", "examples", "tree_mix"))
stock = NP.Stock(tree, None)
ents = FLO.compile_entries(NP, stock, man)
ov = os.path.join(tree, "mods", "netmod", "overlay")


def put(rel, data):
    p = os.path.join(ov, rel.replace("/", os.sep))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    if os.path.exists(p):
        os.remove(p)                      # break the hard link to the stage file
    with open(p, "wb") as f:
        f.write(data)
    print("wrote %s (%d bytes)" % (rel, len(data)))


def add(rel, recs):
    p = os.path.join(ov, rel.replace("/", os.sep))
    with open(p, "rb") as f:
        old = f.read()
    have = {(g, i, t) for g, i, t, _ in [(r["group"], r["instance"], r["type"], 0) for r in NP.ixf_parse.parse(p)[0]]}
    recs = [r for r in recs if (r[0], r[1], r[2]) not in have]
    if not recs:
        print("%s: already holds the records" % rel)
        return
    new = ixf_insert.append(old, recs)
    probs = ixf_insert.check_append(old, new, recs)
    if probs:
        raise SystemExit("%s: %s" % (rel, probs))
    put(rel, new)


add("Apps/Res/Occupant/OccupantAttribs_Korea.IXF",
    [(FLO.FLORA_GROUP, nid, FLO.FLORA_TYPE, ex) for e in ents for nid, ex in e["exemplars"]])
add("Apps/Res/Sprites/CSAttrib_Korea.IXF", [t for e in ents for t in e["tables"]])
for e in ents:
    if e["pix_group"] is not None:
        put(FLO.PIX_FILE % e["pix_group"], ixf_insert.new_container(e["pixels"]))
print("tree styles:", ", ".join("%08x +%d (%d trees)" % (e["set"], e["offset"], len(e["exemplars"])) for e in ents))
