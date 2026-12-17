r"""netpack_florasets.py - task treemix (2026-12-17, Simtropolis NicoMT: "mix tree styles, much like you can already do
with building styles"): every tree style (flora set) gets its own tree ids, so one city can hold several tree looks.

Manifest key (netpack.schema.json $defs/flora_set):

  "flora_sets": [{"set": "00000000", "offset": 100000},
                 {"set": "39edf62b", "offset": 200000}, ...]

Why it is needed (re/sessions/STATUS_treemix.md, verify/treemix/RESULTS.md): a tree is a flora occupant
{type 0xFFD30C03, group 0x80F48961, id}, 29 ids in Apps/Res/Occupant/OccupantAttribs.IXF (6..12, 7000..7006, 7040..7046,
7052..7057, 9200, 9201). A flora set (Apps/Res/Sprites/FloraSets/<set>/*.dat) carries 27 of those exemplars at the SAME
keys, each pointing (prop 0x67) at the set's own frame table and pixels, and SetCityScheme (SIMINIT 0x10006589 ->
0x100068a7) registers the set FRONT, so a key answers with one tree style per city. Same pattern as building sets
(netpack_stylesets.py).

What one entry becomes, for each of the 29 tree ids:

  exemplar     the set's record of that id, verbatim, re-keyed {0xFFD30C03, 0x80F48961, id + offset}; an id the set does
               not carry (7054, 7055) copies the stock exemplar, which is what the game draws for it under that set.
               Set "00000000" (the base trees, 00000009_Landscape.DAT) copies the stock exemplars. Goes into
               OccupantAttribs_Korea.IXF ([OccAttribCache] Entry5, as the building copies).
  frame tables the set's 0x6300 records named by prop 0x67, verbatim (the set's own group, which no stock container
               uses), into CSAttrib_Korea.IXF. None for set 0 (the stock tables stay where they are).
  pixels       every pixel (type 0) and anchor (type 1) record those tables name, verbatim, in the set DAT's own index
               order, into Res\Sprites\<group>_netpack_flora.DAT (Res\Sprites\*.DAT is enumerated at startup).

Nothing grows or places these ids by itself: sc3netmod TREEMIX (sc3netmod_treemix.c) gives a new tree a copy id when
the city ticks more than its own tree style, and cSC3Flora::Init (SIMGEOM 0x1000c93e) is taught to read a copy id as its
base id (type and density come from the id through table 0x100303c8).
"""
import os
import struct

FLORA_TYPE, FLORA_GROUP = 0xFFD30C03, 0x80F48961
CS_TYPES = (0x6300, 0x6301)
PIX_TYPES = (0, 1)
SET_DIR = "Apps/Res/Sprites/FloraSets"
OCC_DIR = "Apps/Res/Occupant"
PIX_FILE = "Apps/Res/Sprites/%08X_netpack_flora.DAT"
TREE_IDS = (6, 7, 8, 9, 10, 11, 12, 7000, 7001, 7002, 7003, 7004, 7005, 7006, 7040, 7041, 7042, 7043, 7044, 7045, 7046,
            7052, 7053, 7054, 7055, 7056, 7057, 9200, 9201)
SPAN = 100000                       # sc3netmod TREEMIX: copy id = base + offset, offset a multiple of SPAN, base < SPAN


class FloraError(Exception):
    pass


def set_files(stock, set_id):
    """-> [rel] of the set's archives (the folder SetCityScheme scans, 0x100068a7: Res\\Sprites\\FloraSets\\%08lX\\)."""
    for d in ("%s/%08x" % (SET_DIR, set_id), "%s/%08X" % (SET_DIR, set_id)):
        try:
            names = [n for n in stock.listdir(d) if n.lower().endswith(".dat")]
        except Exception:
            names = []
        if names:
            return ["%s/%s" % (d, n) for n in sorted(names)]
    return []


def stock_trees(stock):
    """-> {id: exemplar} of the stock flora exemplars (Apps/Res/Occupant/*.IXF, first container in name order wins)."""
    out = {}
    for n in sorted(stock.listdir(OCC_DIR)):
        if not n.lower().endswith(".ixf"):
            continue
        try:
            recs = stock.records(OCC_DIR + "/" + n)
        except Exception:
            continue
        for g, i, t, p in recs:
            if t == FLORA_TYPE and g == FLORA_GROUP:
                out.setdefault(i, p)
    return out


def _frame_refs(buf, pix_idx):
    """(group, instance) of every frame of a BIN\\r table (15-byte entries from +0x18, as netpack_stylesets._frame_refs)."""
    if buf[:4] != b"BIN\r":
        raise FloraError("not a BIN\\r frame table")
    out = []
    for o in range(0x18, len(buf) - 14 + 1, 15):
        g, i = struct.unpack_from("<II", buf, o + 2)
        if (g, i) in pix_idx:
            out.append((g, i))
    return out


def compile_entries(np, stock, man):
    """-> [flora dict] for one package. np = the netpack module (TKB1 helpers)."""
    pname = man["name"]
    base = stock_trees(stock)
    missing = [i for i in TREE_IDS if i not in base]
    out, seen, offs = [], set(), set()
    for n, s in enumerate(man.get("flora_sets", [])):
        where = "%s flora_set %d (%s)" % (pname, n + 1, s.get("set"))
        if missing:
            raise FloraError("%s: stock tree exemplars %s not found in %s" % (where, missing, OCC_DIR))
        try:
            set_id = int(str(s["set"]), 16)
        except ValueError:
            raise FloraError("%s: set must be the set's folder name in hex, e.g. 39edf62b" % where)
        if set_id in seen:
            raise FloraError("%s: set listed twice" % where)
        seen.add(set_id)
        offset = s["offset"]
        if not isinstance(offset, int) or offset < SPAN or offset % SPAN:
            raise FloraError("%s: offset must be a positive multiple of %d" % (where, SPAN))
        if offset in offs:
            raise FloraError("%s: offset %d used twice" % (where, offset))
        offs.add(offset)
        exemplars, tables, pix_keys, pix_seen, own = [], {}, [], set(), 0
        idx, order = {}, []
        if set_id:
            files = set_files(stock, set_id)
            if not files:
                raise FloraError("%s: no *.dat in %s/%08x" % (where, SET_DIR, set_id))
            for rel in files:
                for g, i, t, p in stock.records(rel):
                    if (t, g, i) not in idx:
                        idx[(t, g, i)] = p
                        order.append((t, g, i))
        pix_idx = {(g, i) for (t, g, i) in idx if t == 0} & {(g, i) for (t, g, i) in idx if t == 1}
        for bid in TREE_IDS:
            nid = bid + offset
            if nid in base:
                raise FloraError("%s: id %d (%d + offset) already has a stock flora exemplar" % (where, nid, bid))
            ex = idx.get((FLORA_TYPE, FLORA_GROUP, bid))
            if ex is None:
                exemplars.append((nid, base[bid]))           # not in the set: the stock tree, as the game draws it
                continue
            own += 1
            np.tkb1_props(ex)                                # walk check
            key = np.tkb1_key(ex, 0x67)
            if not key or len(key) != 3 or key[0] not in CS_TYPES or tuple(key) not in idx:
                raise FloraError("%s: set tree %d: frame table %r not in the set archives" % (where, bid, key))
            k = tuple(key)
            if k not in tables:
                refs = _frame_refs(idx[k], pix_idx)
                if not refs:
                    raise FloraError("%s: frame table {0x%X,0x%X,%d} names no pixel record of the set" % ((where,) + k))
                tables[k] = idx[k]
                for r in refs:
                    if r not in pix_seen:
                        pix_seen.add(r)
                        pix_keys.append(r)
            exemplars.append((nid, ex))
        if set_id and not own:
            raise FloraError("%s: the set carries none of the stock tree ids" % where)
        pix_group, pix = None, []
        if pix_keys:
            groups = {g for g, _ in pix_keys}
            if len(groups) != 1:
                raise FloraError("%s: pixel records span groups %s (one DAT per group expected)" % (where, sorted(groups)))
            pix_group = groups.pop()
            pix = [(g, i, t, idx[(t, g, i)]) for (t, g, i) in order if t in PIX_TYPES and (g, i) in pix_seen]
        out.append({"set": set_id, "offset": offset, "where": where, "_pack": pname, "exemplars": exemplars,
                    "own": own, "tables": [(k[1], k[2], k[0], p) for k, p in sorted(tables.items())],
                    "pix_group": pix_group, "pixels": pix})
    return out
