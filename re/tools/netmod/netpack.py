#!/usr/bin/env python3
r"""netpack.py - network mod packages for SimCity 3000: new / validate / build / install / uninstall / list (2026-10-13).

A package is one folder with a manifest.json (schema: netpack.schema.json, guide: re/analysis/NETPACK.md) that declares
  variants   new piece ids that behave as a stock piece (base) and draw their own art
  reskins    new art for the frames of existing pieces
  rule_edits structured TilingRules edits (netpack_rules.py, format agreed with netrules), so the tiler places the variants
  names      piece names (per language), ini  key edits inside SYS.PAK members
Art is either derived from a stock piece (recolour) or authored as PNG, one file per frame. No game art is stored in a
package unless its author puts PNGs there.

Install merges EVERY installed package into one set of files, computed from the stock files each time, in package
NAME order (so install order does not change a byte):
  Apps\Res\Occupant\OccupantAttribs_Korea.IXF   variant exemplars        (SYS.PAK [DBSegments] 0x55908ADC, not shipped)
  Apps\Res\Sprites\CSAttrib_Korea.IXF           variant frame tables     (SYS.PAK [DBSegments] 0x55908ADB, not shipped)
  Apps\Res\Sprites\4E3D00nn_netpack.DAT         new pixel + anchor records (Res\Sprites\*.DAT is enumerated, SC3U 0x0040b761)
  Apps\Res\Sprites\<group>_netpack_set.DAT     style_sets: a building set's pixels, verbatim (netpack_stylesets.py)
  Apps\Res\BUILDFAM.IXF                        growables / style_sets: Key lines inserted into the families
  Apps\Res\Sprites\<group>_netpack_flora.DAT   flora_sets: a tree style's pixels, verbatim (netpack_florasets.py)
  Apps\Res\Sprites\CSATTRIB*.IXF                copy with reskinned pieces' frames pointed at the new records
  Apps\Res\SSimData\<lang>\TrBlkAtt.IXF         copy + the variants' traffic records (base records re-keyed)
  Apps\Res\TilingRules\*.txt                    copies with the variant ids in the Set and the packages' rule edits
  Apps\Res\Text\<lang>\SC3StringsNetpack.IXF    variant names (new file; the game lists Text\<lang>\*.* at startup)
  Apps\Sys\SYS.PAK                              copy with the ini edits
plus mods\netmod\tables\<package>.txt (variant -> base, read by sc3netmod.dll).

Two install modes (ledger: <root>\mods\netmod\ledger.json):
  overlay (default)  files go to <root>\mods\netmod\overlay\<same path>; NOTHING under Apps\ is written.
                     sc3netmod.dll serves them in place of the stock files (arm F, verify/netpack/RESULTS.md).
                     Without the DLL the game is exactly stock.
  direct             files are written into Apps\ (each replaced stock file backed up to mods\netmod\backup\ first,
                     the target deleted before writing so a hard-linked tree never writes through). For a game run
                     without sc3netmod.dll; variants then lose crossings and stock-safe saves (NEW_PIECE.md 4).
Uninstall re-merges what is left; when the last package goes, every file is restored byte-identical (hash-checked)
and mods\netmod is deleted.

  py -3.12 netpack.py new <dir> [--name N] [--id 20100] [--base 29]
  py -3.12 netpack.py validate <pack> [--stock <tree>] [--tree <install tree>]
  py -3.12 netpack.py build <pack> --out <dir> [--stock <tree>]
  py -3.12 netpack.py install <pack> --tree <game root> [--mode overlay|direct] [--allow-tree]
  py -3.12 netpack.py uninstall <name> --tree <game root> [--allow-tree]
  py -3.12 netpack.py remanifest <pack> [<pack> ...] --tree <game root>   # new manifest.json for installed packages,
                                                                           # one rebuild, installed art kept (task lmlang)
  py -3.12 netpack.py list --tree <game root>
  py -3.12 netpack.py export-art <piece id> <dir> [--stock <tree>]     # base frames as PNG, for authoring
  py -3.12 netpack.py selftest [--stock <tree>]                        # offline checks U1..U7 (verify/netpack/PRE.md; U7 rule lint)
--stock defaults to the game root found by paths.game_root() ($SC3_GAME_ROOT, walking up, or the main checkout).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, HERE)
import ixf_parse        # noqa: E402
import qfs              # noqa: E402
import qfs_encode       # noqa: E402
import sprite_encode    # noqa: E402
import sprite_patch     # noqa: E402
import syspak_parse     # noqa: E402
import ixf_insert       # noqa: E402
import newpiece as NP   # noqa: E402
import netnames as NN   # noqa: E402  task netnames: piece names in every language
import netpack_rules as NR  # noqa: E402
import netpack_bridges as NB  # noqa: E402  task netbridge: inheritance, replace_base, bridges, crossings
import netramp as RAMP  # noqa: E402  ramps / on-ramps / tunnels / slopes (NET_RAMPS.md)
from PIL import Image   # noqa: E402  png_dir art (any size with anchors.json, NET_ART.md)
import netpack_lanes as NL  # noqa: E402  task lanekit: lanes (TrBlkAtt) and connects (turn matrices), NET_LANES.md
import netpack_templates as TPL  # noqa: E402  task multitile: multi-cell templates (MULTITILE.md)
import netpack_growables as GROW  # noqa: E402  task growable: custom zoned buildings added to BUILDFAM families
import netpack_stylesets as STY  # noqa: E402  task stylemix: building-set styles grown side by side (new ids)
import netpack_florasets as FLO  # noqa: E402  task treemix: tree styles (flora sets) side by side (new ids)

SCHEMA_VERSION = 1
SCHEMA_FILE = os.path.join(HERE, "netpack.schema.json")
DBV_KIND_NO = {"jrow-both": 1, "jrow-A": 2, "jrow-stem": 3, "jcol-both": 4, "jcol-A": 5, "narrow-C": 6, "narrow-A": 7,
               "taper-0": 8, "taper-1": 9, "taper-2": 10, "cap-square": 11, "cap-part": 12, "taper-0s": 13,
               "taper-1s": 14, "taper-2s": 15, "cap-x4z3": 16, "cap-x4z4": 17,
               "bend135": 18, "bend135m": 19, "bendav": 20, "bendavm": 21, "bendbv": 22, "jbv-x": 23, "jbv-e": 24, "jbv-eo": 25, "bendbvm": 26}   # task diagfix DBVBEND135   # task diagbv: = diagbv.KIND_NO, sc3netmod_dbv.c

NETMOD = "mods/netmod"
LEDGER = NETMOD + "/ledger.json"
OVERLAY = NETMOD + "/overlay"
BACKUP = NETMOD + "/backup"
TABLES = NETMOD + "/tables"
PACKS = NETMOD + "/packs"

OCC_KOREA = NP.OCC_KOREA
CS_KOREA = NP.CS_KOREA
CROSS = NETMOD + "/cross"                      # task netbridge: <pack>.txt crossing tables for sc3netmod XCROSS
LEGACY_TABLE = NP.VARIANT_TABLE                 # newpiece.py's single-mod table
EX_TYPE, EX_GROUP, CS_TYPE = NP.EX_TYPE, NP.EX_GROUP, NP.CS_TYPE
KOREA_CS_GROUP = NP.KOREA_CS_GROUP
TRB_TYPE, TRB_GROUP = NP.TRB_TYPE, NP.TRB_GROUP
TEXT_TYPE, TEXT_GROUP = 0x2026960B, 0xA1096A4F  # exemplar prop 0x6D key {type, group, id} (netmod/exemplars.py)
ART_GROUP0 = 0x4E3D0001                         # first group of the merged art containers (newpiece's group)
ART_MAX_RECORDS = 1022                          # per container: the shipped 0x5000-byte index holds 1,024 slots
NAME_FILE = "SC3StringsNetpack.IXF"
TEXTS_FILE = "SC3StringsNetpack_%08X.IXF"   # task hwask: "texts" records of one group (one file per group and language)
# task lmlang 2026-12-01: language twins. The ENGLISH text folder holds English on a US game and Spanish on the owner's
# Spanish install (no install has a Spanish folder; ixf_parse.py notes, record 029541f4:334 = "Preferencias"). The folder
# itself takes the English text (owner 2026-11-17, _names). Each file netpack writes into Text\ENGLISH also gets a twin
# with the manifests' "ENGLISH" (Spanish) values at langtwin/<code>/<same path>; sc3netmod's overlay serves the twin
# when that folder's own text is in <code> (sc3netmod LANGTWIN, same probe as sc3mods_lang.c). Overlay mode only.
# Opt-in per package: manifest "lang_twin": true (orchestrator 2026-12-01: the 11-17 "English only" was the owner's
# call, so only landmark_petitions sets it; another package gets twins by adding the flag and reinstalling).
LANGTWIN = "langtwin"
LANG_CODE = {"FRENCH": "fr", "GERMAN": "de", "ITALIAN": "it", "DUTCH": "nl", "SWEDISH": "sv"}   # task netnames
TWINS = {"ENGLISH": "es"}                       # text folder -> language its manifest key is written in
SYSPAK = "Apps/Sys/SYS.PAK"
NETS = ("ROAD", "RAIL", "POWR", "HWAY", "PIPE", "SUBW")
RESERVED_IDS = range(15130, 15142)              # special-cased by the classifier FUN_1001a5f2 (NEW_PIECE.md 3)
PRESETS = {                                     # recolour presets on 8-bit channels: (mul r,g,b), (add r,g,b)
    "red": ((1.0, 0.35, 0.35), (60, 0, 0)),
    "gray": ((0.6, 0.6, 0.6), (40, 40, 40)),
    "yellow": ((1.0, 0.95, 0.35), (50, 45, 0)),
}
NAME_RE = re.compile(r"^[a-z0-9][a-z0-9_-]{0,47}$")


class NetpackError(Exception):
    pass


def stock_road(pid):
    """task diagx: a crossing may write stock road pieces (11204 on the straight avenue's plain cells)"""
    return pid in (29, 35, 39, 43, 11203, 11204, 18004, 1999)


def davx_lines(t):
    """task diagx: one crossing template as sc3netmod table lines (each under the readers' 256 characters)"""
    out = b"davx %d %d %d %d %d %d %d %d %d\r\n" % (t["id"], t["axis"], t["pax"], t["pdx"], t["pdz"], t["x0"], t["z0"],
                                                 t["w"], t["h"])
    out += b"".join(b"davxg %d %d %s\r\n" % (t["id"], r, t["grid"][r * t["w"]:(r + 1) * t["w"]].encode())
                    for r in range(t["h"]))
    return out + b"".join(b"davxw %d %d %d %d %d\r\n" % (t["id"], *cell) for cell in t["writes"])


def dbvx_lines(t):
    """task diagfix DBVX: one diagonal-boulevard crossing template as sc3netmod table lines"""
    out = b"dbvx %d %d %d %d %d\r\n" % (t["id"], t["x0"], t["z0"], t["w"], t["h"])
    out += b"".join(b"dbvxg %d %d %s\r\n" % (t["id"], r, t["grid"][r * t["w"]:(r + 1) * t["w"]].encode())
                    for r in range(t["h"]))
    return out + b"".join(b"dbvxw %d %d %d %d %d\r\n" % (t["id"], *cell) for cell in t["writes"])


def sha(b):
    return hashlib.sha256(b).hexdigest()


def rd(path):
    with open(path, "rb") as fh:
        return fh.read()


def norm(rel):
    return rel.replace("\\", "/")


# =================================================================== TKB1 (occupant exemplar) properties

def tkb1_props(buf):
    """-> [(prop, type, count, payload offset, payload length)]. Types 3 (u32 x n), 7 (u32 length + text), 8 (key
    triple x n) as newpiece.py; type 1 = n bytes, measured on pieces 11608/11636/11637 (prop 0x6e: 1 byte, then the
    next property header starts right after it)."""
    if buf[:4] != b"TKB1":
        raise NetpackError("not a TKB1 record")
    out, o = [], 4
    while o + 8 <= len(buf):
        prop, = struct.unpack_from("<I", buf, o)
        t, n = struct.unpack_from("<HH", buf, o + 4)
        o += 8
        if t == 7:
            ln = struct.unpack_from("<I", buf, o)[0] + 4
        elif t == 3:
            ln = 4 * n
        elif t == 8:
            ln = 12 * n
        elif t == 1:
            ln = n
        else:
            raise NetpackError("TKB1 prop 0x%x has unknown type %d at +0x%x" % (prop, t, o - 8))
        out.append((prop, t, n, o, ln))
        o += ln
    if o != len(buf):
        raise NetpackError("TKB1 walk ended at %d of %d bytes" % (o, len(buf)))
    return out


def tkb1_key(buf, prop):
    """-> the key triple of a type-8 single-key property, or None."""
    for p, t, n, off, ln in tkb1_props(buf):
        if p == prop and t == 8 and n == 1:
            return struct.unpack_from("<3I", buf, off)
    return None


def tkb1_set_key(buf, prop, key):
    b = bytearray(buf)
    for p, t, n, off, ln in tkb1_props(buf):
        if p == prop:
            if t != 8 or n != 1:
                raise NetpackError("prop 0x%x is type %d count %d, not one key" % (prop, t, n))
            struct.pack_into("<3I", b, off, *key)
            return bytes(b)
    raise NetpackError("prop 0x%x not present" % prop)


# =================================================================== stock view

class Stock:
    """Read-only view of the stock game files of one tree. In direct mode, files the ledger replaced are read from
    their backup, and files the ledger created read as absent."""

    def __init__(self, root, ledger=None):
        self.root = os.path.abspath(root)
        self.owned = {}
        if ledger and ledger.get("mode") == "direct":
            self.owned = ledger.get("files", {})
        if not os.path.isfile(os.path.join(self.root, "Apps", "SC3U.exe")):
            raise NetpackError("%s has no Apps\\SC3U.exe" % root)
        self._ex = None
        self._cs = None

    def path(self, rel):
        rel = norm(rel)
        o = self.owned.get(rel)
        if o is not None:
            return os.path.join(self.root, BACKUP, rel) if o.get("stock_sha256") else None
        p = os.path.join(self.root, rel)
        return p if os.path.isfile(p) else None

    def exists(self, rel):
        return self.path(rel) is not None

    def read(self, rel):
        p = self.path(rel)
        if p is None:
            raise NetpackError("stock file %s not found" % rel)
        return rd(p)

    def listdir(self, rel):
        d = os.path.join(self.root, rel)
        out = []
        for n in sorted(os.listdir(d)) if os.path.isdir(d) else []:
            r = norm(os.path.join(rel, n))
            if os.path.isfile(os.path.join(d, n)) and self.exists(r):
                out.append(n)
        return out

    def records(self, rel):
        p = self.path(rel)
        recs, d = ixf_parse.parse(p)
        return [(r["group"], r["instance"], r["type"], d[r["offset"]:r["offset"] + r["size"]]) for r in recs]

    def exemplars(self):
        """-> {id: (container rel, payload)} over every Occupant\\*.IXF (first container in name order wins)."""
        if self._ex is None:
            self._ex = {}
            for n in self.listdir("Apps/Res/Occupant"):
                if not n.lower().endswith(".ixf"):
                    continue
                rel = "Apps/Res/Occupant/" + n
                for g, i, t, p in self.records(rel):
                    if t == EX_TYPE and g == EX_GROUP:
                        self._ex.setdefault(i, (rel, p))
        return self._ex

    def frame_tables(self):
        """-> {(type, group, instance): (container rel, payload)} over every Sprites\\CSAttrib*.IXF."""
        if self._cs is None:
            self._cs = {}
            for n in self.listdir("Apps/Res/Sprites"):
                if not (n.lower().startswith("csattrib") and n.lower().endswith(".ixf")):
                    continue
                rel = "Apps/Res/Sprites/" + n
                for g, i, t, p in self.records(rel):
                    self._cs.setdefault((t, g, i), (rel, p))
        return self._cs

    def set_ids(self, net):
        return set(NR.braced_ids(self.read("Apps/Res/TilingRules/%s_GRND_Set.txt" % net)))

    def set_files_of(self, pid):
        """-> frozenset of the Set lists (6 networks + DIAG) that hold pid."""
        out = {n for n in NETS if pid in self.set_ids(n)}
        if self.exists("Apps/Res/TilingRules/DIAG_Set.txt") and \
                pid in set(NR.braced_ids(self.read("Apps/Res/TilingRules/DIAG_Set.txt"))):
            out.add("DIAG")
        return frozenset(out)

    def ramp_tables(self):
        """netramp.py's registry with the stock values read from this tree's SIMNTWRK.DLL."""
        if getattr(self, "_rt", None) is None:
            from netmod.pe_tables import Simntwrk
            from netmod import paths as _paths
            try:
                self._rt = RAMP.tables(Simntwrk(_paths.Game(self.root)))
            except ValueError as e:
                raise NetpackError("SIMNTWRK.DLL of %s: %s" % (self.root, e))
        return self._rt

    def lang_dirs(self, sub):
        d = os.path.join(self.root, "Apps/Res", sub)
        return sorted(n for n in os.listdir(d) if os.path.isdir(os.path.join(d, n))) if os.path.isdir(d) else []

    def sprite_records(self, wanted):
        """-> {(group, instance): {type: payload}} for the wanted keys, over every Sprites\\*.DAT."""
        out = {}
        groups = {g for g, _ in wanted}
        for n in self.listdir("Apps/Res/Sprites"):
            if not n.upper().endswith(".DAT"):
                continue
            try:
                pre = int(n.split("_")[0], 16)
            except ValueError:
                pre = None
            if pre is not None and pre not in groups:
                continue
            for g, i, t, p in self.records("Apps/Res/Sprites/" + n):
                if (g, i) in wanted:
                    out.setdefault((g, i), {})[t] = p
        return out


# =================================================================== manifest

def load_manifest(pack_dir):
    p = os.path.join(pack_dir, "manifest.json")
    if not os.path.isfile(p):
        raise NetpackError("%s has no manifest.json" % pack_dir)
    try:
        with open(p, encoding="utf-8") as fh:
            m = json.load(fh)
    except ValueError as e:
        raise NetpackError("manifest.json: %s" % e)
    schema_check(m)
    return m


def schema_check(m):
    """JSON Schema (netpack.schema.json) when jsonschema is installed, plus the checks it cannot express."""
    try:
        import jsonschema
    except ImportError:
        jsonschema = None
    if jsonschema is not None:
        with open(SCHEMA_FILE, encoding="utf-8") as fh:
            schema = json.load(fh)
        errs = sorted(jsonschema.Draft202012Validator(schema).iter_errors(m), key=lambda e: list(e.path))
        if errs:
            raise NetpackError("manifest.json does not match the schema:\n  " + "\n  ".join(
                "%s: %s" % ("/".join(str(x) for x in e.path) or "(top)", e.message) for e in errs[:12]))
    if m.get("netpack") != SCHEMA_VERSION:
        raise NetpackError("manifest \"netpack\" is %r; this tool reads version %d" % (m.get("netpack"), SCHEMA_VERSION))
    if not NAME_RE.match(str(m.get("name", ""))):
        raise NetpackError("manifest \"name\" must be lower case letters, digits, - or _ (max 48)")


# =================================================================== art

def _frames_of(stock, art_piece, exemplars=None):
    ex = (stock.exemplars() if exemplars is None else exemplars).get(art_piece)
    if ex is None:
        raise NetpackError("piece %d has no exemplar in Apps\\Res\\Occupant" % art_piece)
    key = tkb1_key(ex[1], 0x67)
    if not key or len(key) != 3:
        raise NetpackError("piece %d exemplar has no frame-table key (prop 0x67)" % art_piece)
    hit = stock.frame_tables().get(tuple(key))
    if hit is None:
        raise NetpackError("piece %d: frame table {0x%X,0x%X,%d} not in any CSAttrib*.IXF" % ((art_piece,) + tuple(key)))
    n, frames = NP.cs_frames(hit[1])
    return tuple(key), hit, frames


def frame_png_name(k):
    """frame position k -> PNG file name. Layout over all 380 pieces (netcat selftest): zoom (k % 20) // 4,
    rotation slot k % 4, layer k // 20."""
    z, r, layer = (k % 20) // 4, k % 4, k // 20
    return ("z%d_r%d.png" % (z, r)) if layer == 0 else ("l%d_z%d_r%d.png" % (layer, z, r))


def _recolor_fn(spec):
    if isinstance(spec, str) and spec in NP.TINTS:          # a {"mul", "add"} dict is not hashable
        return ("tint", spec)
    if isinstance(spec, str):
        if spec not in PRESETS:
            raise NetpackError("recolor %r: presets are %s, or {\"mul\": [r,g,b], \"add\": [r,g,b]}"
                               % (spec, ", ".join(sorted(list(NP.TINTS) + list(PRESETS)))))
        mul, add = PRESETS[spec]
    else:
        mul, add = tuple(spec.get("mul", (1, 1, 1))), tuple(spec.get("add", (0, 0, 0)))
    return ("muladd", (mul, add))


def recolor_payload(payload, spec):
    """-> new format-1 sprite payload. "blue"/"green" are newpiece's 5/6/5 tints (the game-proven 20029 art);
    everything else is mul/add on 8-bit channels. A pixel never lands on the colour key."""
    kind, arg = _recolor_fn(spec)
    if kind == "tint":
        return NP.tint_payload(payload, arg)
    mul, add = arg
    k, block, info = qfs.decode_record(payload)
    if k != "qfs" or info["format"] != 1:
        raise NetpackError("pixel record is not a format-1 sprite (kind %s)" % k)
    surf, m = sprite_encode.block_to_surface(block)
    key = m["key"]
    c = lambda v, i: max(0, min(255, int(v * mul[i] + add[i] + 0.5)))   # noqa: E731
    out = []
    for p in surf:
        if p == key:
            out.append(p)
            continue
        if key == 0x7C1F:                                   # RGB555
            r, g, b = ((p >> 10) & 31) << 3, ((p >> 5) & 31) << 3, (p & 31) << 3
            v = sprite_patch.quantize555(c(r, 0), c(g, 1), c(b, 2))
        else:                                               # RGB565
            r, g, b = ((p >> 11) & 31) << 3, ((p >> 5) & 63) << 2, (p & 31) << 3
            v = sprite_patch.quantize565(c(r, 0), c(g, 1), c(b, 2))
        if v == key:
            v ^= 1
        out.append(v)
    nb = sprite_encode.encode(out, m["w"], m["h"], key, m["b"], m["a"])
    return sprite_patch.pack_payload(info, qfs_encode.compress_stream(nb, quick=1))


def sprite_size(payload):
    k, block, info = qfs.decode_record(payload)
    if k != "qfs" or info["format"] != 1:
        return None
    _, m = sprite_encode.block_to_surface(block)
    return m["w"], m["h"]


DRAW_FLAGS_OFF = 0x12          # frame table header u32 after AnimFrames (+0x10), RegRects (+0x11); reader SIMSPR 0x10001c90
FIRST_PASS = 0x80             # -> view cell flag bit 0 (0x100192aa): drawn in the pass before every other occupant (0x1000dc17)
GROUND_UNDER = 0x40           # SIMSPR 0x100192aa: set -> FUN_1001a303 fetches the cell's terrain and the occupant draws it
                              # under itself (curve 11203 ships 0xC0, road 29 / T 39 0x80; task roundabout4)


def _finish_art(res, art, where):
    """art.first_pass: true / false sets / clears the frame table's first-pass draw bit (NET_ART.md 8). Road pieces
    ship it set (29, 39), so a sprite TALLER than its base frame is overdrawn above the ground by the second pass
    in some view rotations (arm D, verify/artkit). -> res with "cs" edited and "warnings"."""
    res["warnings"] = []
    cs = bytearray(res["cs"])
    flags, = struct.unpack_from("<I", cs, DRAW_FLAGS_OFF)
    if "ground_under" in art:
        flags = (flags | GROUND_UNDER) if art["ground_under"] else (flags & ~GROUND_UNDER)
        struct.pack_into("<I", cs, DRAW_FLAGS_OFF, flags)
        res["cs"] = bytes(cs)
    if "first_pass" in art:
        flags = (flags | FIRST_PASS) if art["first_pass"] else (flags & ~FIRST_PASS)
        struct.pack_into("<I", cs, DRAW_FLAGS_OFF, flags)
        res["cs"] = bytes(cs)
    elif flags & FIRST_PASS:
        src_t = res.get("src_T", {})
        taller = [k for k in res["keys"] if k in src_t and struct.unpack_from("<h", res["anchor"][k], 2)[0] > src_t[k]]
        if taller:
            res["warnings"].append("%s: %d frame(s) are taller than the source frames but the table keeps the "
                                   "first-pass draw bit (0x80): their top will be overdrawn in some rotations; "
                                   "set art.first_pass to false" % (where, len(taller)))
    return res


def compile_art(stock, pack_dir, art, default_piece, where, exemplars=None):
    """art spec -> {"from", "cs_key", "cs_rel", "cs", "frames", "keys", "pix", "anchor"}.
    keys = the distinct (group, instance) records of the source frames, in first-use order."""
    art = art or {}
    src = art.get("from", default_piece)
    cs_key, (cs_rel, cs), frames = _frames_of(stock, src, exemplars)   # task growable: building exemplars
    keys = []
    for _, _, g, i, _ in frames:
        if (g, i) not in keys:
            keys.append((g, i))
    recs = stock.sprite_records(set(keys))
    missing = [k for k in keys if 0 not in recs.get(k, {}) or 1 not in recs.get(k, {})]
    if missing:
        raise NetpackError("%s: art of piece %d: frames without pixel+anchor records %r" % (where, src, missing[:4]))
    pix = {k: recs[k][0] for k in keys}
    if art.get("recolor") is not None:
        for k in keys:
            try:
                pix[k] = recolor_payload(pix[k], art["recolor"])
            except Exception as e:  # format-0 masks and the like: say which record
                raise NetpackError("%s: recolor of record (0x%08X, 0x%08X): %s" % (where, k[0], k[1], e))
    if art.get("recipe"):
        if art.get("png_dir"):
            raise NetpackError("%s: art has both png_dir and recipe" % where)
        rp = os.path.join(pack_dir, art["recipe"])
        if not os.path.isfile(rp):
            raise NetpackError("%s: recipe %s does not exist" % (where, art["recipe"]))
        import netart                                   # artkit compositor (NET_ART.md 6), stock frames only
        d = tempfile.mkdtemp(prefix="netpack_recipe_")
        netart.set_game(stock.root)
        try:
            netart.compose(json.load(open(rp, encoding="utf-8")), d, src_dir=os.path.dirname(rp))
        except Exception as e:
            raise NetpackError("%s: recipe %s: %s" % (where, art["recipe"], e))
        art = dict(art, png_dir=d)
    if art.get("png_dir"):
        d = os.path.join(pack_dir, art["png_dir"])
        if not os.path.isdir(d):
            raise NetpackError("%s: png_dir %s does not exist" % (where, art["png_dir"]))
        anchors = _png_anchors(d, where)
        anc = {k: recs[k][1] for k in keys}
        pos_keys = [(g, i) for _, _, g, i, _ in frames]
        owner = {}                      # record key -> (png bytes, anchor) that claimed it
        for pos, (_, _, g, i, _) in enumerate(frames):
            name = frame_png_name(pos)
            f = os.path.join(d, name)
            if not os.path.isfile(f):
                continue
            data = rd(f)
            src_pix, src_anc = recs[(g, i)][0], recs[(g, i)][1]
            try:
                img = Image.open(f)
                img.load()
                if name in anchors:
                    # any size: the sidecar gives the registration point, R/B follow from the size (NET_ART.md 3)
                    rx, ry = anchors[name]
                    pix_new, (w, h), nudged = sprite_patch.record_from_image(src_pix, img)
                    anc_new = sprite_patch.anchor_payload(rx, ry, w, h)
                else:
                    pix_new, nudged = sprite_patch.replace_from_png(src_pix, f)
                    anc_new = src_anc
            except sprite_patch.SpritePatchError as e:
                raise NetpackError("%s: %s: %s (a PNG of another size needs its registration point in "
                                   "%s)" % (where, name, e, ANCHOR_FILE))
            k = (g, i)
            if k in owner and owner[k] != (data, anc_new):
                # the stock frames share one record but the new art differs: this frame gets its own record
                k = (g, i, pos)
                keys.append(k)
            elif k in owner:
                continue
            owner[k] = (data, anc_new)
            pix[k], anc[k] = pix_new, anc_new
            pos_keys[pos] = k
        extra = sorted(set(n for n in os.listdir(d) if n.lower().endswith(".png"))
                       - {frame_png_name(p) for p in range(len(frames))})
        if extra:
            raise NetpackError("%s: png_dir has files that name no frame of piece %d: %s" % (where, src, extra[:5]))
        stray = sorted(set(anchors) - {frame_png_name(p) for p in range(len(frames))})
        if stray:
            raise NetpackError("%s: %s names no frame of piece %d: %s" % (where, ANCHOR_FILE, src, stray[:5]))
        src_T = {k: struct.unpack_from("<h", recs[k[:2]][1], 2)[0] for k in keys}
        return _finish_art({"from": src, "cs_key": cs_key, "cs_rel": cs_rel, "cs": cs, "frames": frames,
                            "keys": keys, "pix": pix, "anchor": anc, "pos_keys": pos_keys, "src_T": src_T}, art, where)
    return _finish_art({"from": src, "cs_key": cs_key, "cs_rel": cs_rel, "cs": cs, "frames": frames, "keys": keys,
                        "pix": pix, "anchor": {k: recs[k][1] for k in keys},
                        "pos_keys": [(g, i) for _, _, g, i, _ in frames]}, art, where)


ANCHOR_FILE = "anchors.json"


def _png_anchors(d, where):
    """png_dir/anchors.json: {"z3_r0.png": [reg_x, reg_y], ...} -> {name: (x, y)}. Optional.
    A frame listed here may have any size; its anchor record is written as {x, y, w - x, h - y}."""
    p = os.path.join(d, ANCHOR_FILE)
    if not os.path.isfile(p):
        return {}
    try:
        raw = json.load(open(p, encoding="utf-8"))
    except ValueError as e:
        raise NetpackError("%s: %s: %s" % (where, ANCHOR_FILE, e))
    out = {}
    for n, v in raw.items():
        if n.startswith("_"):
            continue                    # comments
        if not (isinstance(v, list) and len(v) == 2 and all(isinstance(x, int) for x in v)):
            raise NetpackError("%s: %s: %s must be [reg_x, reg_y] integers" % (where, ANCHOR_FILE, n))
        out[n] = tuple(v)
    return out


def cs_retarget_pos(buf, pos_new):
    """Rewrite frame position k's (group, instance) to pos_new[k] -> new bytes (same size)."""
    b = bytearray(buf)
    for k, (o, fi, g, i, fl) in enumerate(NP.cs_frames(buf)[1]):
        struct.pack_into("<II", b, o + 2, pos_new[k][0], pos_new[k][1])
    return bytes(b)


# =================================================================== compile one package

def _names(v, langs):
    nm = v.get("name")
    if nm is None:
        return None
    if isinstance(nm, str):
        return {lang: nm for lang in langs}
    out = {}
    for lang in langs:
        # Owner 2026-11-17 ("English only"): the manifests' "ENGLISH" values are Spanish, written for the owner's
        # install, which keeps Spanish text in the ENGLISH folder. US-English games read that folder too, so it
        # takes the "*" (English) text. The other per-language keys still apply.
        # Task netnames 2026-12-06: a language the manifest does not give takes netnames.tr() of the "*" text (es for
        # the twin of ENGLISH, fr/de/it/nl/sv for their folders); a text without a row stays as the manifest wrote it.
        star = nm.get("*", nm.get("English-UK"))
        if lang.upper() == "ENGLISH":
            t = star
        else:
            t = nm.get(lang, nm.get(lang.upper()))
            if t is None:
                t = NN.tr(star, LANG_CODE[lang.upper()]) if lang.upper() in LANG_CODE and isinstance(star, str) else None
                if t is None:
                    t = star
        if t is not None:
            out[lang] = t
            # task lmlang: the folder's own key, when it differs, goes to the twin "@<code>/<folder>" (never a folder name)
            code = TWINS.get(lang.upper())
            tw = nm.get(lang, nm.get(lang.upper())) if code else None
            if code and tw is None and isinstance(star, str):
                tw = NN.tr(star, code)
            if tw is not None and tw != t:
                out["@%s/%s" % (code, lang)] = tw
    return out


def _twin_keys(langs):
    """-> [(twin key, text folder, overlay-relative directory)] for the folders that have a language twin."""
    return [("@%s/%s" % (TWINS[l.upper()], l), l, "%s/%s/Apps/Res/Text/%s" % (LANGTWIN, TWINS[l.upper()], l))
            for l in langs if l.upper() in TWINS]


def _text(t, langs, where):                        # task hwask: one free-standing string {0x2026960B, group, id}
    g, i = int(str(t["group"]), 0), int(str(t["id"]), 0)
    if not (0 < g <= 0xFFFFFFFF and 0 < i <= 0xFFFFFFFF):
        raise NetpackError("%s: group and id must be 1..0xFFFFFFFF" % where)
    tx = _names({"name": t["text"]}, langs)
    for lang, s in tx.items():
        try:
            s.encode("cp1252")
        except UnicodeEncodeError:
            raise NetpackError("%s: the %s text is not cp1252" % (where, lang))
    return {"group": g, "id": i, "text": tx}


def compile_pack(stock, pack_dir, man):
    """-> dict of everything this package contributes, checked against the stock files only."""
    pname = man["name"]
    stock_ex = stock.exemplars()
    langs_text = stock.lang_dirs("Text")
    out = {"name": pname, "variants": [], "reskins": [], "rule_edits": [], "ini": [], "warnings": [],
           "bridges": [dict(e, _pack=pname) for e in man.get("bridges", [])],              # task netbridge
           "crossings": list(man.get("crossings", [])),
           "templates": list(man.get("templates", [])),                                     # task multitile
           "auto_roundabouts": [],                                                          # task roundabout3
           "auto_diagonal_avenues": [],                                                     # task diagave
           "auto_avenue_junctions": [],                                                     # task avx
           "auto_boulevards": [],                                                           # task boulevard
           "auto_big_roundabouts": [],                                                      # task bigrbt
           "auto_boulevard_junctions": [],                                                  # task bvx
           "auto_diagonal_boulevards": [],                                                  # task diagbv
           "highway_lines": [],                                                             # task hwcore
           "avenue_lines": [],                                                              # task avcore
           "avenue_junction_lines": [],                                                     # task avjunc
           "road_end_lines": [],                                                            # task slopeend
           "boulevard_slope_lines": [],                                                     # task avslope
           "crossing_lines": [],                                                            # task diagxnet: DAVXN
           "onepiece_lines": [],                                                            # stream spbridge: SPB
           "underpass_lines": [],                                                           # task underbridge2: UNDER
           "tunnel_twin_lines": [],                                                         # stream avtunnel: TWT
           "texts": [_text(t, langs_text, "%s texts %d" % (pname, n + 1))                   # task hwask
                     for n, t in enumerate(man.get("texts", []))]}
    for n, v in enumerate(man.get("variants", [])):
        where = "%s variant %d (id %s)" % (pname, n + 1, v.get("id"))
        vid, base, net = v["id"], v["base"], v["network"]
        if not 0 < vid <= 0xFFFF:
            raise NetpackError("%s: id must fit 16 bits (save word1 & 0xffff, SIMNTWRK 0x1000c80b)" % where)
        if vid in RESERVED_IDS:
            raise NetpackError("%s: 15130..15141 are special-cased by the classifier FUN_1001a5f2" % where)
        if vid in stock_ex:
            raise NetpackError("%s: id %d already has a stock exemplar (%s)" % (where, vid, stock_ex[vid][0]))
        if base not in stock_ex:
            raise NetpackError("%s: base %d has no stock exemplar" % (where, base))
        if base not in stock.set_ids(net):
            raise NetpackError("%s: base %d is not in %s_GRND_Set.txt (network %s)" % (where, base, net, net))
        if vid in stock.set_ids(net):
            raise NetpackError("%s: id %d is already in %s_GRND_Set.txt" % (where, vid, net))
        art = compile_art(stock, pack_dir, v.get("art"), base, where)
        out["warnings"] += art.get("warnings", [])
        ex = tkb1_set_key(stock_ex[base][1], 0x67, (CS_TYPE, KOREA_CS_GROUP, vid))
        names = _names(v, langs_text)
        if names:
            if tkb1_key(ex, 0x6D) is None:
                raise NetpackError("%s: base %d exemplar has no name key (prop 0x6D)" % (where, base))
            ex = tkb1_set_key(ex, 0x6D, (TEXT_TYPE, TEXT_GROUP, vid))
        trb = {}
        if v.get("trblkatt", "copy_base") == "copy_base":
            for lang in stock.lang_dirs("SSimData"):
                rel = _trblk_rel(stock, lang)
                if rel is None:
                    continue
                recs = [(TRB_GROUP, vid * 0x100 + (i & 0xFF), TRB_TYPE, p)
                        for g, i, t, p in stock.records(rel) if t == TRB_TYPE and g == TRB_GROUP and i >> 8 == base]
                if not recs:
                    out["warnings"].append("%s: %s has no TrBlkAtt record for base %d, none copied" % (where, rel, base))
                trb[rel] = recs
        out["variants"].append({"id": vid, "base": base, "net": net, "art": art, "exemplar": ex, "names": names,
                                "trblk": trb, "where": where, "_pack": pname,
                                "inherit": v.get("inherit", True), "replace_base": v.get("replace_base", False)})
    for n, r in enumerate(man.get("reskins", [])):
        where = "%s reskin %d (piece %s)" % (pname, n + 1, r.get("piece"))
        piece = r["piece"]
        if piece not in stock_ex:
            raise NetpackError("%s: piece %d has no stock exemplar" % (where, piece))
        art = compile_art(stock, pack_dir, r.get("art"), piece, where)
        out["warnings"] += art.get("warnings", [])
        if art["from"] != piece:
            raise NetpackError("%s: a reskin draws over the piece's own frames; \"from\" must be omitted" % where)
        if not r.get("art", {}).get("recolor") and not r.get("art", {}).get("png_dir"):
            raise NetpackError("%s: art needs recolor and/or png_dir" % where)
        sharers = sorted(i for i, (_, p) in stock_ex.items()
                         if i != piece and tkb1_key(p, 0x67) == art["cs_key"])
        if sharers:
            out["warnings"].append("%s: pieces %s draw from the same frame table and change too" % (where, sharers))
        out["reskins"].append({"piece": piece, "art": art, "where": where, "sharers": sharers})
    for e in man.get("rule_edits", []):
        out["rule_edits"].append(dict(e, _pack=pname))
    vids = {v["id"]: v for v in out["variants"]}
    for n, a in enumerate(man.get("auto_roundabouts", [])):          # task roundabout3: sc3netmod RBT block
        where = "%s auto_roundabouts %d (piece %s)" % (pname, n + 1, a.get("piece"))
        v = vids.get(a.get("piece"))
        if v is None or v["base"] != 39 or v["net"] != "ROAD":
            raise NetpackError("%s: piece must be a ROAD variant of T 39 declared in this package" % where)
        mn = a.get("min_arms", 3)
        if not isinstance(mn, int) or not 1 <= mn <= 4:
            raise NetpackError("%s: min_arms must be 1..4" % where)
        cl = 0
        if a.get("closed_piece") is not None:            # task roundabout4: the quarter whose exit holds no road
            vc = vids.get(a["closed_piece"])
            if vc is None or vc["base"] != 39 or vc["net"] != "ROAD" or vc["id"] == v["id"]:
                raise NetpackError("%s: closed_piece must be another ROAD variant of T 39 declared in this package"
                                   % where)
            cl = vc["id"]
        out["auto_roundabouts"].append({"piece": v["id"], "min_arms": mn, "closed": cl, "where": where})
    if len(out["auto_roundabouts"]) > 1:
        raise NetpackError("%s: at most one auto_roundabouts entry (sc3netmod applies one piece)" % pname)
    for n, a in enumerate(man.get("auto_diagonal_avenues", [])):     # task diagave: sc3netmod DAV block
        where = "%s auto_diagonal_avenues %d" % (pname, n + 1)
        mids, seen = [], set()
        for m in a.get("middle", []):
            v = vids.get(m.get("piece"))
            key = (m.get("a"), m.get("b"), m.get("delta"))
            if key[0] not in (35, 18004, 1999) or key[1] not in (0, 35, 18004, 1999) or key[2] not in (0, 1, 2, 3) \
                    or (key[1] == 0 and (key[0] != 35 or key[2] != 0)):
                raise NetpackError("%s: middle %s: a and b must be 35, 18004 or 1999 and delta 0..3 (b 0 = the outer "
                                   "piece: a 35, delta 0)" % (where, m))
            if v is None or v["base"] != key[0] or v["net"] != "ROAD":
                raise NetpackError("%s: middle piece %s must be a ROAD variant of %d declared in this package"
                                   % (where, m.get("piece"), key[0]))
            if key in seen:
                raise NetpackError("%s: middle %s declared twice" % (where, key))
            seen.add(key)
            mids.append({"piece": v["id"], "a": key[0], "b": key[1], "delta": key[2]})
        if not mids:
            raise NetpackError("%s: no middle pieces" % where)
        juncs, jseen = [], set()
        for j in a.get("junction", []):                  # junction pieces: road 29 + the avenue's halves as asphalt
            v = vids.get(j.get("piece"))
            halves = sorted(j.get("halves", []))
            road, far = j.get("road"), j.get("far", -1)
            if v is None or v["net"] != "ROAD":
                raise NetpackError("%s: junction piece %s must be a ROAD variant declared in this package"
                                   % (where, j.get("piece")))
            if not 1 <= len(halves) <= 2 or any(h not in (0, 1, 2, 3) for h in halves) or road not in (0, 1) \
                    or far not in (-1, 0, 1, 2, 3):
                raise NetpackError("%s: junction %s: halves 1..2 states 0..3, road 0/1, far -1..3" % (where, j))
            key = (tuple(halves), road, far)
            if key in jseen:
                raise NetpackError("%s: junction %s declared twice" % (where, key))
            jseen.add(key)
            juncs.append({"piece": v["id"], "halves": halves, "road": road, "far": far})
        merges, mseen, mpieces = [], set(), set()
        for m in a.get("merge", []):                     # merges: one carriageway ends, the other goes on (davm lines)
            key = (m.get("axis"), m.get("end"), m.get("cont"))
            # end 2 / 3 (task diagfix DAVBEND135): the bottom / top end where a road meets the avenue at 135 degrees;
            # end 6 / 7: that bend set's stub cell (DAVBENDSTUB)
            if key[0] not in (0, 1) or key[1] not in range(10) or key[2] not in ("A", "B") or not m.get("cells"):
                raise NetpackError("%s: merge %s: axis 0/1, end 0..9, cont A/B and cells required" % (where, key))
            if key in mseen:
                raise NetpackError("%s: merge %s declared twice" % (where, key))
            mseen.add(key)
            cells = []
            for cell in m["cells"]:
                if len(cell) != 4 or not all(isinstance(t, int) for t in cell) or not -4 <= cell[0] <= 4 \
                        or not -4 <= cell[1] <= 4 or cell[3] not in (0, 1, 2, 3):
                    raise NetpackError("%s: merge %s cell %s: [dx -4..4, dz -4..4, piece, state 0..3]" % (where, key, cell))
                v = vids.get(cell[2])
                if v is None or v["net"] != "ROAD":
                    raise NetpackError("%s: merge piece %s must be a ROAD variant declared in this package" % (where, cell[2]))
                cells.append([cell[0], cell[1], v["id"], cell[3]])
                mpieces.add(v["id"])
            merges.append({"axis": key[0], "end": key[1], "cont": key[2], "cells": cells})
        xings, xpieces = [], set()                       # task diagx: crossing templates (davx / davxg / davxw lines)
        for t in a.get("crossing", []):
            w, h, grid = t.get("w"), t.get("h"), t.get("grid", "")
            pax, pdx, pdz = (t.get("partner") or [-1, 0, 0])[:3]
            if t.get("axis") not in (0, 1) or not isinstance(w, int) or not isinstance(h, int) or not 1 <= w <= 120 \
                    or w * h > 400 or len(grid) != w * h or set(grid) - set("r.-") or pax not in (-1, 0, 1):
                raise NetpackError("%s: crossing %s: axis 0/1, w x h <= 400, grid of w*h 'r' '.' '-', partner axis "
                                   "-1/0/1" % (where, t.get("id")))
            writes = []
            for cell in t.get("writes", []):
                v = vids.get(cell[2]) if len(cell) == 4 else None
                if len(cell) != 4 or cell[3] not in (0, 1, 2, 3) or (v is None and not stock_road(cell[2])):
                    raise NetpackError("%s: crossing %s cell %s: [dx, dz, piece of this package or stock road, state]"
                                       % (where, t.get("id"), cell))
                if v is not None:
                    xpieces.add(v["id"])
                writes.append(list(cell))
            xings.append({"id": t["id"], "axis": t["axis"], "pax": 255 if pax < 0 else pax, "pdx": pdx, "pdz": pdz,
                          "x0": t["x0"], "z0": t["z0"], "w": w, "h": h, "grid": grid, "writes": writes})
        s43 = []
        for p in a.get("save_43", []):
            if p not in mpieces and p not in xpieces:
                raise NetpackError("%s: save_43 piece %s is not a merge or crossing piece" % (where, p))
            s43.append(vids[p]["id"])
        ow = a.get("oneway") or {}                       # task avdiag: one-way lane roles (davu / davn / davt lines)
        for p in list(ow.get("uturn", [])) + list(ow.get("none", {}).values()) + list(ow.get("junction_t", {}).values()) + \
                list(ow.get("opening", {}).values()):                                             # task avdiag
            if vids.get(p) is None or vids[p]["net"] != "ROAD":                                  # task avdiag
                raise NetpackError("%s: oneway piece %s must be a ROAD variant of this package" % (where, p))  # task avdiag
        out["auto_diagonal_avenues"].append({"middle": mids, "junction": juncs, "merge": merges, "save_43": s43,
                                             "crossing": xings, "where": where, "oneway": ow})  # task avdiag: oneway
    if len(out["auto_diagonal_avenues"]) > 1:
        raise NetpackError("%s: at most one auto_diagonal_avenues entry (sc3netmod applies one set)" % pname)
    for n, a in enumerate(man.get("auto_avenue_junctions", [])):     # task avx: sc3netmod AVX block (avx.py)
        out["auto_avenue_junctions"].append(compile_avx(a, vids, "%s auto_avenue_junctions %d" % (pname, n + 1)))
    if len(out["auto_avenue_junctions"]) > 1:
        raise NetpackError("%s: at most one auto_avenue_junctions entry (sc3netmod applies one set)" % pname)
    for n, a in enumerate(man.get("auto_boulevards", [])):          # task boulevard: sc3netmod BV block
        where = "%s auto_boulevards %d" % (pname, n + 1)
        roles = ("outer", "middle", "nose", "nose2", "junction_entry", "junction_middle", "junction_far")
        ids = [a.get("pieces", {}).get(r) for r in roles] + list(a.get("cap", [])) + \
            [p for k in a.get("taper", {}) for p in a["taper"][k]] + \
            [p for k in a.get("avenue_narrow", {}) for p in a["avenue_narrow"][k]] + \
            list(a.get("junction_t", []))                               # task bvlanes: T entry / middle rows
        for p in ids:
            if p not in vids or vids[p]["net"] != "ROAD":
                raise NetpackError("%s: piece %s must be a ROAD variant declared in this package" % (where, p))
        if a.get("junction_t") and len(a["junction_t"]) != 2:
            raise NetpackError("%s: junction_t = [entry row, middle row] of a T" % where)      # task bvlanes
        out["auto_boulevards"].append({"pieces": [a["pieces"][r] for r in roles], "cap": list(a.get("cap", [])),
                                       "taper": {int(k): list(v) for k, v in a.get("taper", {}).items()},
                                       "avenue_narrow": {int(k): list(v) for k, v in a.get("avenue_narrow", {}).items()},
                                       "junction_t": list(a.get("junction_t", [])), "where": where})
    for n, a in enumerate(man.get("auto_big_roundabouts", [])):      # task bigrbt: sc3netmod RBT9 block
        where = "%s auto_big_roundabouts %d" % (pname, n + 1)
        if len(a.get("side", [])) != 4 or len(a.get("corner", [])) != 9:
            raise NetpackError("%s: side needs 4 pieces and corner 9" % where)
        roles = [("c", 0, a.get("centre"))] + [("s", k, p) for k, p in enumerate(a["side"])] + \
                [("k", k, p) for k, p in enumerate(a["corner"])]
        roles += [("o", i, p) for i, p in enumerate(a.get("side_oneway", []))]                         # task avmisc
        roles += [("w", int(k), p) for k, p in sorted(a.get("corner_oneway", {}).items(), key=lambda t: int(t[0]))]
        for role, k, p in roles:
            v = vids.get(p)
            if v is None or v["net"] != "ROAD":
                raise NetpackError("%s: piece %s must be a ROAD variant declared in this package" % (where, p))
        if len({p for _r, _k, p in roles}) != len(roles):
            raise NetpackError("%s: every role needs its own piece" % where)
        out["auto_big_roundabouts"].append({"roles": [(r, k, vids[p]["id"]) for r, k, p in roles], "where": where})
    if len(out["auto_big_roundabouts"]) > 1:
        raise NetpackError("%s: at most one auto_big_roundabouts entry (sc3netmod applies one set)" % pname)
    for n, a in enumerate(man.get("auto_boulevard_junctions", [])):  # task bvx: sc3netmod BVX (bvx.py), avx's shape
        out["auto_boulevard_junctions"].append(compile_avx(a, vids, "%s auto_boulevard_junctions %d" % (pname, n + 1)))
        cells = []                                                   # task bvlanes: `bvxc w h NESW i j piece state`
        for ln in a.get("cells", []):
            t = ln.split()
            if len(t) != 8 or t[0] != "bvxc" or int(t[6]) not in vids or vids[int(t[6])]["net"] != "ROAD":
                raise NetpackError("%s auto_boulevard_junctions: bad cell line '%s'" % (pname, ln))
            cells.append(ln)
        out["auto_boulevard_junctions"][-1]["cells"] = cells
    if len(out["auto_boulevard_junctions"]) > 1:
        raise NetpackError("%s: at most one auto_boulevard_junctions entry (sc3netmod applies one set)" % pname)
    for n, a in enumerate(man.get("auto_diagonal_boulevards", [])):  # task diagbv: sc3netmod DBV block (diagbv.py)
        where = "%s auto_diagonal_boulevards %d" % (pname, n + 1)
        for p in list(a["band"]) + [c[2] for cells in a["stamps"].values() for c in cells] + \
                [w[2] for t in a.get("crossing", []) for w in t["writes"]]:                 # task diagfix: DBVX
            if p not in (29, 35) and (p not in vids or vids[p]["net"] != "ROAD"):
                raise NetpackError("%s: piece %s must be a ROAD variant declared in this package (or 29 / 35)" % (where, p))
        for t in a.get("crossing", []):                                  # task diagfix: DBVX templates
            if len(t["grid"]) != t["w"] * t["h"] or set(t["grid"]) - set("rf.-") or t["w"] > 200:
                raise NetpackError("%s: crossing %s: grid must be w x h of r . -" % (where, t.get("id")))
        out["auto_diagonal_boulevards"].append({"band": list(a["band"]), "stamps": a["stamps"],
                                                "crossing": a.get("crossing", []), "where": where})
    for n, ln in enumerate(man.get("highway_lines", [])):            # task hwcore: sc3netmod HWY block (raw lines)
        tok = ln.split()
        if tok[0] == "hwyp" and (len(tok) < 3 or int(tok[1]) not in vids or vids[int(tok[1])]["net"] != "HWAY"):
            raise NetpackError("%s highway_lines %d: hwyp names a piece that is not a HWAY variant of this package" %
                               (pname, n + 1))
        out["highway_lines"].append(ln)
    for n, ln in enumerate(man.get("avenue_lines", [])):             # task avcore: sc3netmod AVL block (raw lines)
        tok = ln.split()                                             # avls / avlu / avlc <piece> ..., avlj <piece> <NESW>
        if tok[:1] in (["davx"], ["davxg"], ["davxw"], ["dbvx"], ["dbvxg"], ["dbvxw"], ["davxr"]):   # orthfix (11-15b): DAV / DBV templates; davxr: task diagfix 80 (DAVRAMPJ joints)
            if len(tok) < 3 or not all(t.lstrip("-").isdigit() for t in tok[1:3]) or \
                    (tok[0] in ("davxw", "dbvxw", "davxr") and (len(tok) != 6 or not tok[4].isdigit() or
                                            (int(tok[4]) not in vids and not stock_road(int(tok[4])) and int(tok[4]) < 20000))):
                raise NetpackError("%s avenue_lines %d: '%s' is not a davx / davxg / davxw / dbvx / dbvxg / dbvxw / davxr line" % (pname, n + 1, ln))
            out["avenue_lines"].append(ln)                           # (another package's piece in a davxw: checked
            continue                                                 #  against the composed set at install)
        if not tok or tok[0] not in ("avls", "avlu", "avlk", "avlc", "avlq", "avlj", "avlt", "avlp", "avlm", "avlb", "avla", "avlx", "davw", "davq") or \
                len(tok) < 2 or not tok[1].isdigit():                # avlt / avlp: task avpaint, davw: avrbtchain, avlq: orthfix AVXART, davq: avsweep DAVSQEND, avlm: avsweep AVMERGE, avlb: roadmenu AVB (bridge ends), avla: bridgelanes ABT
            raise NetpackError("%s avenue_lines %d: '%s' is not an avls / avlu / avlk / avlc / avlq / avlj / avlt / avlp / avlm / avlb / avla / avlx / davw / davq line" %
                               (pname, n + 1, ln))
        if tok[0] == "avlx" and (len(tok) != 5 or not all(t.isdigit() for t in tok[1:]) or int(tok[3]) > 3 or
                                 int(tok[1]) not in vids or vids[int(tok[1])]["base"] != int(tok[2])):
            # stream avunder: avlx <one-way twin> <its base> <side 0..3> <the two-way crossing (a variant of that base,
            # usually of another package: sc3netmod checks g_base[crossing] == base when it reads the line)>
            raise NetpackError("%s avenue_lines %d: '%s' is not `avlx <ROAD variant of this package> <its base> <0..3> "
                               "<crossing>`" % (pname, n + 1, ln))
        nets = ("ROAD", "HWAY") if tok[0] == "avlj" else ("ROAD",)     # avlj: hwave's ground row is HWAY (avmisc)
        if int(tok[1]) not in vids or vids[int(tok[1])]["net"] not in nets:
            raise NetpackError("%s avenue_lines %d: %s names a piece that is not a %s variant of this package" %
                               (pname, n + 1, tok[0], " / ".join(nets)))
        out["avenue_lines"].append(ln)
    for n, ln in enumerate(man.get("crossing_lines", [])):           # task diagxnet: sc3netmod DAVXN (raw lines)
        tok = ln.split()                                             # davxn <base> <base state> <band piece> <band state> <variant>
        if len(tok) != 6 or tok[0] != "davxn" or not all(t.isdigit() for t in tok[1:]) or \
                int(tok[1]) not in (69, 15098, 11258) or int(tok[2]) > 3 or int(tok[4]) > 3 or \
                int(tok[5]) not in vids or vids[int(tok[5])]["base"] != int(tok[1]):
            raise NetpackError("%s crossing_lines %d: '%s' is not `davxn <69|15098|11258> <0..3> <band piece> <0..3> "
                               "<variant of that crossing piece from this package>`" % (pname, n + 1, ln))
        out["crossing_lines"].append(ln)
    for n, ln in enumerate(man.get("tunnel_twin_lines", [])):        # stream avtunnel: sc3netmod TWT (raw lines)
        tok = ln.split()                                             # twt <portal 63|64> <a> <b> <ab> [<wide a> <wide b>] (avtunnel2)
        if len(tok) not in (5, 7) or tok[0] != "twt" or not all(t.isdigit() for t in tok[1:]) or int(tok[1]) not in (63, 64) or \
                any(int(t) not in vids or vids[int(t)]["net"] != "ROAD" or vids[int(t)]["base"] != int(tok[1])
                    for t in tok[2:]):
            raise NetpackError("%s tunnel_twin_lines %d: '%s' is not `twt <63|64> <a> <b> <ab> [<wide a> <wide b>]` with ROAD variants of "
                               "that portal from this package" % (pname, n + 1, ln))
        out["tunnel_twin_lines"].append(ln)
    for n, ln in enumerate(man.get("road_end_lines", [])):           # task slopeend: sc3netmod SLE block (raw lines)
        tok = ln.split()                                             # sle <slope piece> <up> <down> <both> at state 0, then 2
        if len(tok) != 8 or tok[0] != "sle" or not all(t.isdigit() for t in tok[1:]) or \
                int(tok[1]) not in (11202, 11201, 32, 31) or \
                any(int(t) not in vids or vids[int(t)]["net"] != "ROAD" or vids[int(t)]["base"] != int(tok[1]) for t in tok[2:]):
            raise NetpackError("%s road_end_lines %d: '%s' is not `sle <11202|11201|32|31> <up> <down> <both> (state 0) <up> <down> <both> (state 2)` with ROAD "
                               "variants of that slope piece from this package" % (pname, n + 1, ln))
        out["road_end_lines"].append(ln)
    for n, ln in enumerate(man.get("underpass_lines", [])):          # task underbridge2: sc3netmod UNDER (raw lines)
        tok = ln.split()                                             # ubx <crossing> <deck look> <deck state> <net> <drop>
        if len(tok) == 4 and tok[0] == "ubp":                        # underbridge3: ubp <trimmed pier> <pier look> <drop>
            if not all(t.isdigit() for t in tok[1:]) or int(tok[1]) not in vids or \
                    vids[int(tok[1])]["net"] not in ("ROAD", "RAIL") or not 1 <= int(tok[3]) <= 7 \
                    or not 0 < int(tok[2]) <= 0xFFFF:
                raise NetpackError("%s underpass_lines %d: '%s' is not `ubp <ROAD / RAIL variant of this package> "
                                   "<pier look id> <1..7>`" % (pname, n + 1, ln))
            out["underpass_lines"].append(ln)
            continue
        if len(tok) == 4 and tok[0] == "ubv":                        # stream avunder: ubv <twin> <two-way crossing> <t 0..4>
            if not all(t.isdigit() for t in tok[1:]) or int(tok[1]) not in vids or vids[int(tok[1])]["net"] != "ROAD"                     or int(tok[3]) > 4 or not 0 < int(tok[2]) <= 0xFFFF:
                raise NetpackError("%s underpass_lines %d: '%s' is not `ubv <ROAD variant of this package> <crossing id> "
                                   "<0..4>`" % (pname, n + 1, ln))
            out["underpass_lines"].append(ln)
            continue
        # underbridge3: a rail under a rail deck is a RAIL variant (of the rail deck piece)
        if len(tok) != 6 or tok[0] != "ubx" or not all(t.isdigit() for t in tok[1:]) or int(tok[1]) not in vids or \
                vids[int(tok[1])]["net"] not in ("ROAD", "RAIL") or int(tok[3]) > 3 or tok[4] not in ("1", "2") \
                or int(tok[5]) > 7 or not 0 < int(tok[2]) <= 0xFFFF:
            raise NetpackError("%s underpass_lines %d: '%s' is not `ubx <ROAD / RAIL variant of this package> <deck look id> "
                               "<0..3> <1|2> <0..7>`" % (pname, n + 1, ln))
        out["underpass_lines"].append(ln)
    for n, ln in enumerate(man.get("onepiece_lines", [])):           # stream spbridge: sc3netmod SPB block (raw lines)
        tok = ln.split()                                             # spb <variant> <base> <mask 1..3> <axis x|z>
        if len(tok) != 5 or tok[0] != "spb" or not tok[1].isdigit() or not tok[2].isdigit() or \
                tok[3] not in ("1", "2", "3", "4", "5", "6", "7", "8") or tok[4] not in ("x", "z") or int(tok[1]) not in vids or \
                vids[int(tok[1])]["net"] not in ("ROAD", "RAIL") or (vids[int(tok[1])]["base"] != int(tok[2]) and   # stream bridgemat:
                (int(tok[2]) not in vids or vids[int(tok[2])]["base"] != vids[int(tok[1])]["base"]) and  # look = a variant
                (int(tok[2]) in vids or not 20000 <= int(tok[2]) <= 0xFFFF)):
            # stream matunder: the look may be another package's variant (bridge_underpass_forms: forms of
            # bridge_underpass / avenue_underpass crossings); merge() checks its base once every package is known
            # stream hwrail1: RAIL variants too (the rail bridge pieces, package bridge_onepiece_rail)
            raise NetpackError("%s onepiece_lines %d: '%s' is not `spb <ROAD or RAIL variant of this package> <its base, or a "
                               "variant of this package with the same base (the look)> <1..8> <x|z>`" % (pname, n + 1, ln))
        out["onepiece_lines"].append(ln)
        if int(tok[2]) not in vids and int(tok[2]) >= 20000:          # stream matunder: checked by merge()
            out.setdefault("spb_foreign", []).append((int(tok[1]), vids[int(tok[1])]["base"], int(tok[2]), ln))
    for n, ln in enumerate(man.get("boulevard_slope_lines", [])):    # task avslope: sc3netmod BVS (BV) lines, raw
        tok = ln.split()                                             # bvs o <piece> <slope piece> <side>, bvs m <piece> <slope piece>
        if tok[:1] == ["bvo"]:                                       # task orthfix: bvo <0|1> <9 box pieces> (opening box)
            # (orthfix BVOBOXDB: bvo <2|3> <12 box pieces>, the diagonal boulevard's opening box)
            if len(tok) != (11 if tok[1:2] in (["0"], ["1"]) else 14) or tok[1] not in ("0", "1", "2", "3") or \
                    not all(t.isdigit() for t in tok[2:]) or \
                    any(int(t) not in vids or vids[int(t)]["net"] != "ROAD" for t in tok[2:]):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvo <0|1> <9 ROAD variants of this package>`"
                                   " or `bvo <2|3> <12 ...>`" % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if tok[:1] == ["bvbw"]:                                      # stream bvdeck: bvbw <twin> <slope piece> (OWB sloped middle)
            if len(tok) != 3 or not all(t.isdigit() for t in tok[1:]) or int(tok[2]) not in (31, 32, 11201, 11202) or                     int(tok[1]) not in vids or vids[int(tok[1])]["net"] != "ROAD" or vids[int(tok[1])]["base"] != int(tok[2]):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvbw <ROAD variant of this package> <its slope "
                                   "piece 31 / 32 / 11201 / 11202>`" % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if tok[:1] == ["bvu"]:                                       # stream avunder: bvu <twin> <base> <side 0..3 | 4> <crossing>
            if len(tok) != 5 or not all(t.isdigit() for t in tok[1:]) or int(tok[3]) > 4 or int(tok[1]) not in vids or                     vids[int(tok[1])]["net"] != "ROAD" or vids[int(tok[1])]["base"] != int(tok[2]):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvu <ROAD variant of this package> <its base> "
                                   "<side 0..3 | 4> <crossing>`" % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if tok[:1] in (["bvr"], ["bvq"]):                            # task orthfix BVXING: bvr <piece> <base> <side 0..3 | 4 middle>; BVXART: bvq (own art)
            if len(tok) != 4 or not all(t.isdigit() for t in tok[1:]) or int(tok[2]) not in (69, 67, 11258, 15098) or \
                    int(tok[3]) > 4 or int(tok[1]) not in vids or vids[int(tok[1])]["net"] != "ROAD" or \
                    vids[int(tok[1])]["base"] != int(tok[2]):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvr|bvq <piece> <69|67|11258|15098> <side 0..3 | 4>` "
                                   "with a ROAD variant of that crossing piece from this package" % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if tok[:1] == ["bvb"]:                                       # roadmenu round 4 BVB: bvb <outer merge> <outer split> <middle>
            want = (11204, 11204, 29)
            if len(tok) != 4 or not all(t.isdigit() for t in tok[1:]) or                     any(int(t) not in vids or vids[int(t)]["net"] != "ROAD" or vids[int(t)]["base"] != b
                        for t, b in zip(tok[1:], want)):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvb <merge> <split> <middle>` with ROAD "
                                   "variants of 11204, 11204 and 29 from this package" % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if tok[:1] == ["bvn"]:                                       # task avends F3: bvn <first kept row 0|1> <6 pieces>
            if len(tok) != 8 or tok[1] not in ("0", "1") or not all(t.isdigit() for t in tok[2:]) or \
                    any(int(t) not in vids or vids[int(t)]["net"] != "ROAD" for t in tok[2:]):
                raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvn <0|1> <6 ROAD variants of this package>`"
                                   % (pname, n + 1, ln))
            out["boulevard_slope_lines"].append(ln)
            continue
        if len(tok) != (5 if tok[1:2] == ["o"] else 4) or tok[0] != "bvs" or tok[1] not in ("o", "m") or \
                not all(t.isdigit() for t in tok[2:]) or int(tok[3]) not in (11202, 11201, 32, 31) or \
                (tok[1] == "o" and int(tok[4]) > 3) or int(tok[2]) not in vids or vids[int(tok[2])]["net"] != "ROAD" or \
                vids[int(tok[2])]["base"] != int(tok[3]):
            raise NetpackError("%s boulevard_slope_lines %d: '%s' is not `bvs o <piece> <11202|11201|32|31> <side 0..3>` or "
                               "`bvs m <piece> <slope piece>` with a ROAD variant of that slope piece from this package"
                               % (pname, n + 1, ln))
        out["boulevard_slope_lines"].append(ln)
    for n, ln in enumerate(man.get("avenue_junction_lines", [])):    # task avjunc: sc3netmod AVX block (raw lines)
        tok = ln.split()                                             # avxm <piece> <outline> <modes>, avxn <piece> <ends> <0|1>
        if not tok or tok[0] not in ("avxm", "avxn", "avxk") or len(tok) not in (4, 5) or not tok[1].isdigit():
            raise NetpackError("%s avenue_junction_lines %d: '%s' is not an avxm / avxn / avxk line" % (pname, n + 1, ln))
        if int(tok[1]) not in vids or vids[int(tok[1])]["net"] != "ROAD":
            raise NetpackError("%s avenue_junction_lines %d: %s names a piece that is not a ROAD variant of this package"
                               % (pname, n + 1, tok[0]))
        out["avenue_junction_lines"].append(ln)
    out["ramps"] = []
    if man.get("ramps"):                                 # hardcoded SIMNTWRK tables (netramp.py, NET_RAMPS.md)
        try:
            out["ramps"] = RAMP.compile_ramps(stock.ramp_tables(), man)
        except RAMP.RampError as e:
            raise NetpackError(str(e))
    for e in man.get("ini", []):
        out["ini"].append(dict(e, _pack=pname))
    out["lanekit"] = {"lanes": [], "connects": [], "warnings": [], "info": []}
    if man.get("lanes") or man.get("connects"):          # task lanekit (netpack_lanes.py, NET_LANES.md)
        try:
            out["lanekit"] = NL.compile_entries(stock.root, pack_dir, man)
        except NL.LanesError as e:
            raise NetpackError(str(e))
    try:                                                 # task growable (netpack_growables.py, BUILDING_PICK.md 6 C)
        out["growables"] = GROW.compile_entries(sys.modules[__name__], stock, pack_dir, man, _names, langs_text)
    except GROW.GrowError as e:
        raise NetpackError(str(e))
    for gr in out["growables"]:
        out["warnings"] += gr["art"].get("warnings", [])
        out["ini"] += gr["ini"]                          # task batslots: [ReplaceableBuildings] rows
    try:                                                 # task stylemix (netpack_stylesets.py, BUILDING_PICK.md 6 A)
        out["style_sets"] = STY.compile_entries(sys.modules[__name__], stock, man, GROW.BUILDFAM, GROW.buildings(stock))
    except STY.StyleError as e:
        raise NetpackError(str(e))
    try:                                                 # task treemix (netpack_florasets.py)
        out["flora_sets"] = FLO.compile_entries(sys.modules[__name__], stock, man)
    except FLO.FloraError as e:
        raise NetpackError(str(e))
    if not man.get("lang_twin"):                         # task lmlang: twins only for packages that ask for them
        for v in out["variants"] + out.get("growables", []):
            if v.get("names"):
                v["names"] = {k: t for k, t in v["names"].items() if not k.startswith("@")}
        for t in out.get("texts", []):
            t["text"] = {k: x for k, x in t["text"].items() if not k.startswith("@")}
    return out


def _trblk_rel(stock, lang):
    for n in stock.listdir("Apps/Res/SSimData/" + lang):
        if n.lower() == "trblkatt.ixf":
            return "Apps/Res/SSimData/%s/%s" % (lang, n)
    return None


# =================================================================== merge all packages

def merge(stock, packs):
    """packs: [(pack_dir, manifest)] -> (files {rel: bytes}, tables {name: bytes}, report).
    Packages are merged in NAME order; every container is rebuilt from the stock files."""
    packs = sorted(packs, key=lambda pm: pm[1]["name"])
    names = [m["name"] for _, m in packs]
    if len(set(names)) != len(names):
        raise NetpackError("two packages are named %r" % [n for n in names if names.count(n) > 1][0])
    comp = [compile_pack(stock, d, m) for d, m in packs]
    files, tables, report = {}, {}, {"warnings": [], "info": [], "variants": [], "reskins": []}
    for c in comp:
        report["warnings"] += c["warnings"]

    # ---- collisions between packages
    seen = {}
    for c in comp:
        for v in c["variants"]:
            if v["id"] in seen:
                raise NetpackError("variant id %d is declared by both %s and %s" % (v["id"], seen[v["id"]], c["name"]))
            seen[v["id"]] = c["name"]
    for c in comp:                          # task growable: frame-table, name and pixel keys share the variant id space
        for g in c["growables"]:
            if g["id"] in seen:
                raise NetpackError("id %d is declared by both %s and %s" % (g["id"], seen[g["id"]], c["name"]))
            seen[g["id"]] = c["name"]
    sets = {}                               # task stylemix: one package per set; its ids share the occupant key space
    for c in comp:
        for st in c["style_sets"]:
            if st["set"] in sets:
                raise NetpackError("building set %08x is mixed in by both %s and %s" % (st["set"], sets[st["set"]], c["name"]))
            sets[st["set"]] = c["name"]
            for nid, _ in st["exemplars"]:
                if nid in seen:
                    raise NetpackError("id %d is declared by both %s and %s" % (nid, seen[nid], c["name"]))
                seen[nid] = c["name"]
    floras = {}                             # task treemix: one package per tree style, ids in the flora key space
    fl_ids = {}
    for c in comp:
        for fs in c.get("flora_sets", []):
            if fs["set"] in floras:
                raise NetpackError("tree style %08x is mixed in by both %s and %s" % (fs["set"], floras[fs["set"]], c["name"]))
            floras[fs["set"]] = c["name"]
            for nid, _ in fs["exemplars"]:
                if nid in fl_ids:
                    raise NetpackError("tree id %d is declared by both %s and %s" % (nid, fl_ids[nid], c["name"]))
                fl_ids[nid] = c["name"]
    allbase = {v["id"]: v["base"] for c in comp for v in c["variants"]}   # stream matunder: spb looks of another package
    for c in comp:
        for vid, vb, look, ln in c.get("spb_foreign", []):
            if allbase.get(look) != vb:
                raise NetpackError("%s onepiece_lines: '%s': look %d is %s" % (
                    c["name"], ln, look, "not installed" if look not in allbase else
                    "a variant of %d, not of %d" % (allbase[look], vb)))
    rs = {}
    for c in comp:
        for r in c["reskins"]:
            k = r["art"]["cs_key"]
            if k in rs:
                raise NetpackError("frame table of piece %d is reskinned by both %s and %s" % (r["piece"], rs[k], c["name"]))
            rs[k] = c["name"]

    # ---- art: every record gets (group, (piece << 16) | ordinal), groups filled up to ART_MAX_RECORDS
    items = [("v", v["id"], v) for c in comp for v in c["variants"]] + \
            [("r", r["piece"], r) for c in comp for r in c["reskins"]] +             [("g", g["id"], g) for c in comp for g in c["growables"]]          # task growable
    dats, cur, group = [], [], ART_GROUP0
    for kind, piece, it in items:
        a = it["art"]
        if len(cur) + 2 * len(a["keys"]) > ART_MAX_RECORDS:
            dats.append((group, cur))
            cur, group = [], group + 1
        mp = {}
        for j, k in enumerate(a["keys"]):
            nk = (group, (piece << 16) | j)
            mp[k] = nk
            cur.append((nk[0], nk[1], 1, a["anchor"][k]))     # anchor first, as Roads_2.DAT orders them
            cur.append((nk[0], nk[1], 0, a["pix"][k]))
        it["table"] = cs_retarget_pos(a["cs"], [mp[k] for k in a["pos_keys"]])
    if cur:
        dats.append((group, cur))
    for g, recs in dats:
        files["Apps/Res/Sprites/%08X_netpack.DAT" % g] = ixf_insert.new_container(recs)

    variants = sorted((v for c in comp for v in c["variants"]), key=lambda v: v["id"])
    try:                                    # task lanekit: edits variant exemplars / records, writes stock copies
        NL.merge(stock, [(c["name"], c["lanekit"]) for c in comp], {v["id"]: v for v in variants}, files, report)
    except NL.LanesError as e:
        raise NetpackError(str(e))
    growables = sorted((g for c in comp for g in c["growables"]), key=lambda g: g["id"])   # task growable
    styles = [st for c in comp for st in c["style_sets"]]                                  # task stylemix
    flsets = [fs for c in comp for fs in c.get("flora_sets", [])]                         # task treemix
    if variants or growables or styles or flsets:
        files[OCC_KOREA] = ixf_insert.new_container([(EX_GROUP, v["id"], EX_TYPE, v["exemplar"]) for v in variants] +
                                                    [(GROW.BLD_GROUP, g["id"], GROW.BLD_TYPE, g["exemplar"])
                                                     for g in growables] +
                                                    [(STY.BLD_GROUP, nid, STY.BLD_TYPE, ex)
                                                     for st in styles for nid, ex in st["exemplars"]] +
                                                    [(FLO.FLORA_GROUP, nid, FLO.FLORA_TYPE, ex)
                                                     for fs in flsets for nid, ex in fs["exemplars"]])
        files[CS_KOREA] = ixf_insert.new_container([(KOREA_CS_GROUP, v["id"], CS_TYPE, v["table"]) for v in variants] +
                                                   [(KOREA_CS_GROUP, g["id"], CS_TYPE, g["table"]) for g in growables] +
                                                   [t for st in styles for t in st["tables"]] +
                                                   [t for fs in flsets for t in fs["tables"]])
    for st in styles:                       # task stylemix: the set's pixels, verbatim, one DAT per set pixel group
        if st["pix_group"] is not None:     # task stylepick: the North American copies ("00000000") add no pixels
            files[STY.PIX_FILE % st["pix_group"]] = ixf_insert.new_container(st["pixels"])
    for fs in flsets:                       # task treemix: the tree style's pixels, verbatim, one DAT per pixel group
        if fs["pix_group"] is not None:     # the base trees ("00000000") add no pixels
            files[FLO.PIX_FILE % fs["pix_group"]] = ixf_insert.new_container(fs["pixels"])
    if growables or styles:                 # task growable / stylemix: Key lines inserted into BUILDFAM families
        gl = [g for c in comp for g in sorted(c["growables"], key=lambda g: g["id"])]   # package name order, then id
        gl += [ln for c in comp for st in c["style_sets"] for ln in st["lines"]]
        files[GROW.BUILDFAM] = GROW.patch_buildfam(stock.read(GROW.BUILDFAM), gl, ixf_parse, NL.replace_records)

    # ---- reskins: same-size rewrite of the piece's frame-table payload inside a copy of its CSAttrib container
    by_cont = {}
    for c in comp:
        for r in c["reskins"]:
            by_cont.setdefault(r["art"]["cs_rel"], []).append(r)
    for rel, lst in sorted(by_cont.items()):
        data = bytearray(stock.read(rel))
        recs, d = ixf_parse.parse(stock.path(rel))
        idx = {(x["type"], x["group"], x["instance"]): x for x in recs}
        for r in lst:
            x = idx[r["art"]["cs_key"]]
            assert len(r["table"]) == x["size"]
            data[x["offset"]:x["offset"] + x["size"]] = r["table"]
        files[rel] = bytes(data)

    # ---- traffic records, per language
    trb = {}
    for v in variants:
        for rel, recs in v["trblk"].items():
            trb.setdefault(rel, []).extend(recs)
    for rel, recs in sorted(trb.items()):
        if not recs:
            continue
        old = files.get(rel) or stock.read(rel)          # task lanekit may have replaced stock records already
        recs = sorted(recs, key=lambda r: r[1])
        try:
            new = ixf_insert.append(old, recs)
        except ixf_insert.IxfInsertError as e:
            raise NetpackError("%s: %s" % (rel, e))
        probs = ixf_insert.check_append(old, new, recs)
        if probs:
            raise NetpackError("%s: %s" % (rel, probs))
        files[rel] = new

    # ---- names: one new string container per language folder
    langs = stock.lang_dirs("Text")
    for lang in langs:
        recs = []
        for v in variants + growables:      # task growable: building names share the container
            t = (v["names"] or {}).get(lang)
            if t is not None:
                b = t.encode("cp1252")
                recs.append((TEXT_GROUP, v["id"], TEXT_TYPE, struct.pack("<I", len(b)) + b))
        if recs:
            if stock.exists("Apps/Res/Text/%s/%s" % (lang, NAME_FILE)):
                raise NetpackError("Apps\\Res\\Text\\%s\\%s exists in the stock tree" % (lang, NAME_FILE))
            files["Apps/Res/Text/%s/%s" % (lang, NAME_FILE)] = ixf_insert.new_container(recs)
    for tk, lang, tdir in _twin_keys(langs):                # task lmlang: same records, the folder's own key where given
        recs, diff = [], 0
        for v in variants + growables:
            nm = v["names"] or {}
            t = nm.get(tk, nm.get(lang))
            diff += tk in nm
            if t is not None:
                b = t.encode("cp1252")
                recs.append((TEXT_GROUP, v["id"], TEXT_TYPE, struct.pack("<I", len(b)) + b))
        if recs and diff:
            files["%s/%s" % (tdir, NAME_FILE)] = ixf_insert.new_container(recs)
    # ---- task hwask: "texts" (free-standing strings, e.g. dialog texts of group 0x029541F4), one container per group
    texts = {}
    for c in comp:
        for t in c["texts"]:
            k = (t["group"], t["id"])
            if k in texts and texts[k][1] != t["text"]:
                raise NetpackError("text %08X:%d is declared differently by %s and %s" % (k + (texts[k][0], c["name"])))
            texts[k] = (c["name"], t["text"])
    text_groups = sorted({g for g, _ in texts})
    for g in text_groups:
        for lang in langs:
            recs = []
            for (tg, ti), (_, tx) in sorted(texts.items()):
                if tg == g and tx.get(lang) is not None:
                    b = tx[lang].encode("cp1252")
                    recs.append((g, ti, TEXT_TYPE, struct.pack("<I", len(b)) + b))
            rel = "Apps/Res/Text/%s/%s" % (lang, TEXTS_FILE % g)
            if recs:
                if stock.exists(rel):
                    raise NetpackError("%s exists in the stock tree" % rel.replace("/", "\\"))
                files[rel] = ixf_insert.new_container(recs)
        for tk, lang, tdir in _twin_keys(langs):            # task lmlang: twin of the ENGLISH file
            recs, diff = [], 0
            for (tg, ti), (_, tx) in sorted(texts.items()):
                t = tx.get(tk, tx.get(lang)) if tg == g else None
                diff += tg == g and tk in tx
                if t is not None:
                    b = t.encode("cp1252")
                    recs.append((g, ti, TEXT_TYPE, struct.pack("<I", len(b)) + b))
            if recs and diff:
                files["%s/%s" % (tdir, TEXTS_FILE % g)] = ixf_insert.new_container(recs)

    # ---- TilingRules: Set membership for every variant, then the packages' edits (one parse per file)
    edits = {}
    for net in NETS:
        ids = [v["id"] for v in variants if v["net"] == net]
        if ids:
            edits.setdefault("%s_GRND_Set.txt" % net, []).append({"op": "list_add", "ids": ids, "_pack": "(variants)"})
    # ---- task netbridge: variants inherit the base's Set / DIAG / Protected membership and Convert rows, and
    # "replace_base" retargets every rule RESULT that places the base (netpack_bridges.py, NETBRIDGE.md)
    for fname, el in sorted(NB.inherit_edits(stock, variants).items()):
        edits.setdefault(fname, []).extend(el)
    for v in variants:
        if v["replace_base"]:
            for fname, el in sorted(NB.replace_base_edits(stock, v).items()):
                edits.setdefault(fname, []).extend(el)
    # ---- task netramp: hardcoded piece tables (on-ramps, tunnels, slope pieces), netramp.py / NET_RAMPS.md
    try:
        ramps = RAMP.check_merged([(c["name"], c["ramps"]) for c in comp], {v["id"]: v for v in variants},
                                  stock.set_files_of, report["warnings"])
    except RAMP.RampError as e:
        raise NetpackError(str(e))
    # ---- task roundabout3: one automatic roundabout piece across all packages (sc3netmod RBT applies one)
    autos = [a for c in comp for a in c["auto_roundabouts"]]
    if len(autos) > 1:
        raise NetpackError("auto_roundabouts: %s and %s both declare one; sc3netmod applies a single piece" %
                           (autos[0]["where"], autos[1]["where"]))
    davs = [a for c in comp for a in c["auto_diagonal_avenues"]]                        # task diagave
    big9 = [a for c in comp for a in c.get("auto_big_roundabouts", [])]                  # task bigrbt
    if len(big9) > 1:
        raise NetpackError("auto_big_roundabouts: %s and %s both declare one" % (big9[0]["where"], big9[1]["where"]))
    if len(davs) > 1:
        raise NetpackError("auto_diagonal_avenues: %s and %s both declare one; sc3netmod applies a single set" %
                           (davs[0]["where"], davs[1]["where"]))
    dbvs = [a for c in comp for a in c.get("auto_diagonal_boulevards", [])]            # task diagbv
    if len(dbvs) > 1:
        raise NetpackError("auto_diagonal_boulevards: %s and %s both declare one; sc3netmod applies a single set" %
                           (dbvs[0]["where"], dbvs[1]["where"]))
    avxs = [a for c in comp for a in c.get("auto_avenue_junctions", [])]               # task avx
    if len(avxs) > 1:
        raise NetpackError("auto_avenue_junctions: %s and %s both declare one; sc3netmod applies a single set" %
                           (avxs[0]["where"], avxs[1]["where"]))
    bvxs = [a for c in comp for a in c.get("auto_boulevard_junctions", [])]            # task bvx
    if len(bvxs) > 1:
        raise NetpackError("auto_boulevard_junctions: %s and %s both declare one; sc3netmod applies a single set" %
                           (bvxs[0]["where"], bvxs[1]["where"]))
    # ---- task multitile: templates (netpack_templates.py, MULTITILE.md). Their cell pieces go into the Protected
    # list of their network so a later re-tile never replaces a template cell.
    try:
        inh = NB.inherit_edits(stock, variants)
        tdir = stock.listdir("Apps/Res/TilingRules")
        set_m, prot_m, prot_f = {}, {}, {}
        for n in NETS:
            set_m[n] = stock.set_ids(n) | {v["id"] for v in variants if v["net"] == n}
            for e in inh.get("%s_GRND_Set.txt" % n, []):
                set_m[n] |= set(e.get("ids", []))
            f = [x for x in tdir if x.lower() == ("%s_grnd_protected.txt" % n).lower()]
            prot_f[n] = f[0] if f else None
            prot_m[n] = {int(x) for x in NR.counted(stock.read("Apps/Res/TilingRules/" + f[0]))[0]
                         if x.strip().isdigit()} if f else set()
            for e in inh.get(prot_f[n] or "", []):
                prot_m[n] |= set(e.get("ids", []))
        templates, tprot = TPL.compile_all(stock, [(c["name"], c["templates"]) for c in comp], variants, set_m, prot_m,
                                           report["warnings"])
    except TPL.TemplateError as e:
        raise NetpackError(str(e))
    for n, ids in sorted(tprot.items()):
        if not prot_f[n]:
            raise NetpackError("templates: no %s_GRND_Protected.txt in the stock tree" % n)
        edits.setdefault(prot_f[n], []).append({"op": "list_add", "ids": ids, "_pack": "(templates)"})
    for c in comp:
        for e in c["rule_edits"]:
            edits.setdefault(e["file"], []).append(e)
    low = {}                                      # one entry per real file, whatever case each edit used
    for fname in list(edits):
        low.setdefault(fname.lower(), []).append(fname)
    for k, names_ in low.items():
        if len(names_) > 1:
            keep = names_[0]
            for o in names_[1:]:
                edits[keep].extend(edits.pop(o))
    tr = {}
    for fname, el in sorted(edits.items()):
        rel = "Apps/Res/TilingRules/" + fname
        real = [n for n in stock.listdir("Apps/Res/TilingRules") if n.lower() == fname.lower()]
        if not real:
            raise NetpackError("rule edit names %s, which is not in Apps\\Res\\TilingRules" % fname)
        rel = "Apps/Res/TilingRules/" + real[0]
        try:
            files[rel] = NR.apply(real[0], stock.read(rel), el)
        except NR.RuleEditError as e:
            raise NetpackError(str(e))
        tr[real[0]] = files[rel]
    # what the merged rules add to the stock findings, by the checks `netrules lint` runs (rulecheck.py): ERROR
    # refuses the merge, WARNING / INFO are reported (TILER_SIM.md section 11)
    if tr:
        stock_tr = {n: stock.read("Apps/Res/TilingRules/" + n) for n in stock.listdir("Apps/Res/TilingRules")}
        found = NR.check(stock_tr, tr)
        errs = [f for f in found if f.severity == NR.RC.ERROR]
        if errs:
            raise NetpackError("rule edits: " + "; ".join("%s: %s" % (f.kind, f.text()) for f in errs))
        for f in found:
            report["warnings" if f.severity == NR.RC.WARNING else "info"].append("%s: %s" % (f.kind, f.text()))

    # ---- task netbridge: Collapse.txt groups (removal of multi-tile pieces), Bridges records (ROAD / RAIL / HWAY /
    # POWR, the four files FUN_10017f98 loads) and crossings
    cfn = [n for n in stock.listdir("Apps/Res/TilingRules") if n.lower() == "collapse.txt"]
    if cfn and variants:
        try:
            cdata = NB.collapse_inherit(stock.read("Apps/Res/TilingRules/" + cfn[0]), variants, report["warnings"])
        except NB.BridgeError as e:
            raise NetpackError(str(e))
        if cdata is not None:
            files["Apps/Res/TilingRules/" + cfn[0]] = cdata
    # task multitile: one Collapse group per package holding its template pieces, so removing one template cell
    # removes the template (FUN_1001da5f: first group holding the id, 4-connected flood within +-8 cells plus the
    # straight walks from the clicked cell; MULTITILE.md)
    tgroups = TPL.collapse_groups(templates)
    if cfn and tgroups:
        rel = "Apps/Res/TilingRules/" + cfn[0]
        try:
            groups = NB.parse_collapse(files.get(rel) or stock.read(rel))
            TPL.add_collapse(groups, tgroups, NB.COLLAPSE_MAX)
        except (NB.BridgeError, TPL.TemplateError) as e:
            raise NetpackError(str(e))
        files[rel] = NB.render_collapse(groups)
    bed = {}
    for c in comp:
        for e in c["bridges"]:
            net = e.get("network")
            if net not in NB.BRIDGE_NETS:
                raise NetpackError("%s bridges: network %r; the game loads Bridges files for %s only (FUN_10017f98)"
                                   % (c["name"], net, sorted(NB.BRIDGE_NETS)))
            bed.setdefault(net, []).append(e)
    report["bridges"] = {}
    for net, el in sorted(bed.items()):
        fn = [n for n in stock.listdir("Apps/Res/TilingRules") if n.lower() == ("%s_grnd_bridges.txt" % net).lower()][0]
        setf = [n for n in stock.listdir("Apps/Res/TilingRules") if n.lower() == ("%s_grnd_set.txt" % net).lower()][0]
        set_ids = set(NR.braced_ids(tr.get(setf) or stock.read("Apps/Res/TilingRules/" + setf)))
        try:
            data = NB.apply_bridge_edits(net, stock.read("Apps/Res/TilingRules/" + fn), el, set_ids)
        except NB.BridgeError as e:
            raise NetpackError(str(e))
        files["Apps/Res/TilingRules/" + fn] = data
        recs = NB.parse_bridges(data)
        report["bridges"][net] = {"records": len(recs), "winners": NB.winners(recs, net)}
        if net == "HWAY":
            mine = {(e.get("record") or {}).get("axis") for e in el if e.get("op") == "insert"}
            for a, b in ((0, 2), (1, 3)):
                if (a in mine) != (b in mine):
                    report["warnings"].append("HWAY bridges: axis %d is replaced but its other lane (axis %d) is not; "
                                              "FUN_10002693 builds the two lanes from the two records" % ((a, b) if a in mine else (b, a)))
    vby = {v["id"]: v for v in variants}
    try:
        report["cross"] = NB.check_crossings(stock, [(c["name"], c["crossings"]) for c in comp], vby)
    except NB.BridgeError as e:
        raise NetpackError(str(e))

    # ---- ini edits inside SYS.PAK members. The names container is opened only if Default.ini [DBSegments] lists it
    # (arm O: GZResourceD opens Text\<lang>\*.IXF by the names listed there; a file merely present is not read).
    # The shipped list repeats key 0xa1096a4f for SC3StringsBuildings.IXF and SC3StringsBuildings_Holidays.IXF.
    ini = []
    if any(v["names"] for v in variants + growables):
        ini.append({"file": "Default.ini", "section": "DBSegments", "key": "0xa1096a4f", "op": "append",
                    "value": r"0x80c381d7;Res\Text\%%Language%%\%s" % NAME_FILE, "_pack": "(variant names)"})
    for g in text_groups:                                             # task hwask: one list line per texts group
        ini.append({"file": "Default.ini", "section": "DBSegments", "key": "0x%08x" % g, "op": "append",
                    "value": r"0x80c381d7;Res\Text\%%Language%%\%s" % (TEXTS_FILE % g), "_pack": "(texts)"})
    ini += [e for c in comp for e in c["ini"]]
    if ini:
        files[SYSPAK] = apply_ini(stock.read(SYSPAK), ini)

    # ---- variant tables for sc3netmod.dll, one per package
    for c in comp:
        mine = [t for t in templates if t["pack"] == c["name"]]
        if c["variants"] or c["ramps"] or mine or c["auto_roundabouts"] or c["auto_diagonal_avenues"] or \
                c.get("auto_avenue_junctions") or c.get("auto_boulevards") or c.get("auto_big_roundabouts") or \
                c.get("auto_boulevard_junctions") or c.get("auto_diagonal_boulevards") or \
                c.get("highway_lines") or c.get("avenue_lines") or \
                c.get("avenue_junction_lines") or c.get("road_end_lines") or \
                c.get("boulevard_slope_lines") or c.get("crossing_lines") or c.get("onepiece_lines") or \
                c.get("underpass_lines") or c.get("tunnel_twin_lines"):   # avtunnel; underbridge2; spbridge; task slopeend, avslope, diagxnet  # avx, bv, bigrbt, bvx, diagbv, hwcore, avcore, avjunc
            tables[c["name"]] = ("# netpack %s: <variant id> <base id>, read by sc3netmod.dll\r\n" % c["name"]).encode() + \
                b"".join(b"%d %d\r\n" % (v["id"], v["base"]) for v in sorted(c["variants"], key=lambda v: v["id"])) + \
                RAMP.table_lines(c["ramps"]) + TPL.table_lines(mine) + \
                b"".join((b"rbt %d %d %d\r\n" % (a["piece"], a["min_arms"], a["closed"]) if a.get("closed") else
                          b"rbt %d %d\r\n" % (a["piece"], a["min_arms"])) for a in c["auto_roundabouts"]) + \
                b"".join(b"dav %d %d %d %d\r\n" % (m["piece"], m["a"], m["b"], m["delta"])
                         for a in c["auto_diagonal_avenues"] for m in a["middle"]) + \
                b"".join(b"davj %d %d %d %d %d %d\r\n" % (j["piece"], len(j["halves"]), j["halves"][0],
                                                        j["halves"][-1] if len(j["halves"]) == 2 else 0, j["road"],
                                                        255 if j["far"] < 0 else j["far"])
                         for a in c["auto_diagonal_avenues"] for j in a.get("junction", [])) + \
                b"".join(b"davm %d %d %d %d %d %d %d\r\n" % (m["axis"], m["end"], 1 if m["cont"] == "A" else 2, *cell)
                         for a in c["auto_diagonal_avenues"] for m in a.get("merge", []) for cell in m["cells"]) + \
                b"".join(b"davs %d\r\n" % p for a in c["auto_diagonal_avenues"] for p in a.get("save_43", [])) + \
                b"".join((b"davu %d %d\r\n" % tuple(a["oneway"]["uturn"]) if a.get("oneway", {}).get("uturn") else b"") +  # task avdiag
                         b"".join(b"davn %s %d\r\n" % (k.encode(), v) for k, v in sorted(a.get("oneway", {}).get("none", {}).items())) +
                         b"".join(b"davt %s %d\r\n" % (k.encode(), v) for k, v in sorted(a.get("oneway", {}).get("junction_t", {}).items())) +
                         b"".join(b"davo %s %d\r\n" % (k.encode(), v) for k, v in sorted(a.get("oneway", {}).get("opening", {}).items()))  # task avdiag
                         for a in c["auto_diagonal_avenues"]) + \
                avx_table_lines(c.get("auto_avenue_junctions", [])) + \
                b"".join(b"bvp %d %d %d %d %d %d %d\r\n" % tuple(a["pieces"]) +
                         (b"bvc %d %d %d\r\n" % tuple(a["cap"]) if a["cap"] else b"") +
                         b"".join(b"bvt %d %s\r\n" % (k, b" ".join(b"%d" % q for q in v)) for k, v in sorted(a["taper"].items())) +
                         b"".join(b"bva %d %s\r\n" % (k, b" ".join(b"%d" % q for q in v)) for k, v in sorted(a.get("avenue_narrow", {}).items())) +
                         (b"bvj %d %d\r\n" % tuple(a["junction_t"]) if a.get("junction_t") else b"")   # task bvlanes
                         for a in c.get("auto_boulevards", [])) + \
                b"".join(b"rbt9 %s %d %d\r\n" % (r.encode(), k, p) for a in c.get("auto_big_roundabouts", [])
                         for r, k, p in a["roles"]) + \
                b"".join(davx_lines(t) for a in c["auto_diagonal_avenues"] for t in a.get("crossing", [])) + \
                bvx_table_lines(c.get("auto_boulevard_junctions", [])) + \
                b"".join(b"dbvb %d %d\r\n" % tuple(a["band"]) +
                         b"".join(b"dbvs %d %d %d %d %d\r\n" % ((DBV_KIND_NO[k],) + tuple(cell))
                                  for k, cells in sorted(a["stamps"].items(), key=lambda t: DBV_KIND_NO[t[0]])
                                  for cell in cells) +
                         b"".join(dbvx_lines(t) for t in a.get("crossing", []))       # task diagfix: DBVX
                         for a in c.get("auto_diagonal_boulevards", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("highway_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("avenue_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("avenue_junction_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("road_end_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("onepiece_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("underpass_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("boulevard_slope_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("tunnel_twin_lines", [])) + \
                b"".join(b"%s\r\n" % ln.encode() for ln in c.get("crossing_lines", []))   # task hwcore, avcore, avjunc, slopeend, avslope, diagxnet
                # task diagave, avx, boulevard, bigrbt, diagx, bvx, diagbv

    # ---- report + checks that need the merged result
    placed = set()
    for fn in stock.listdir("Apps/Res/TilingRules"):
        if NR.family(fn) == "RULES" and NR.stage_mode(fn):
            placed |= NR.result_ids(tr.get(fn) or stock.read("Apps/Res/TilingRules/" + fn))
    for rel, data in files.items():                     # task netbridge: bridge records and crossing pieces place too
        if rel.lower().endswith("_grnd_bridges.txt"):
            placed |= {val >> 8 for rec in NB.parse_bridges(data) for l in rec[2] for val in l}
    for c in comp:
        placed |= {e.get("piece") for e in c["crossings"]}
    placed |= {r["to"] >> 8 for r in ramps}                 # a table slot places it (netramp.py)
    placed |= {c[0] for t in templates for c in t["cells"].values()}   # a template places it (task multitile)
    placed |= {a["piece"] for a in autos}                    # sc3netmod RBT places it (task roundabout3)
    placed |= {a["closed"] for a in autos if a.get("closed")}   # and the arm-less quarter (task roundabout4)
    placed |= {int(t) for c in comp for ln in c.get("road_end_lines", []) for t in ln.split()[2:]}   # task slopeend: SLE
    placed |= {int(ln.split()[5]) for c in comp for ln in c.get("crossing_lines", [])}   # task diagxnet: DAVXN
    placed |= {int(t) for c in comp for ln in c.get("tunnel_twin_lines", []) for t in ln.split()[2:]}   # stream avtunnel: TWT
    placed |= {int(ln.split()[2]) for c in comp for ln in c.get("boulevard_slope_lines", [])}   # task avslope: BVS
    placed |= {int(t) for c in comp for ln in c.get("boulevard_slope_lines", []) if ln.startswith("bvn ")
               for t in ln.split()[2:]}                                                           # task avends F3
    placed |= {int(ln.split()[1]) for c in comp for ln in c.get("boulevard_slope_lines", []) if ln.startswith("bvr ")}   # task orthfix BVXING
    placed |= {int(t) for c in comp for ln in c.get("boulevard_slope_lines", []) if ln.startswith("bvo ") for t in ln.split()[2:]}   # task orthfix
    placed |= {m["piece"] for a in davs for m in a["middle"]}   # sc3netmod DAV places them (task diagave)
    placed |= {j["piece"] for a in davs for j in a.get("junction", [])}
    placed |= {cell[2] for a in davs for m in a.get("merge", []) for cell in m["cells"]}
    placed |= {b["piece"] for a in avxs for b in a["box"]} | {b["piece"] for a in avxs for b in a["arm"]}   # task avx
    placed |= {p for a in big9 for _r, _k, p in a["roles"]}     # sc3netmod RBT9 places them (task bigrbt)
    placed |= {cell[2] for a in davs for t in a.get("crossing", []) for cell in t["writes"]}   # task diagx
    placed |= {b["piece"] for a in bvxs for b in a["box"]} | {b["piece"] for a in bvxs for b in a["arm"]}   # task bvx
    placed |= {p for a in dbvs for p in a["band"]} | {c[2] for a in dbvs for cs in a["stamps"].values() for c in cs}  # task diagbv
    placed |= {w[2] for a in dbvs for t in a.get("crossing", []) for w in t["writes"]}   # task diagfix: DBVX
    for v in variants:
        if v["id"] not in placed:
            report["warnings"].append("%s: no rule RESULT places %d, so the tiler never builds it" % (v["where"], v["id"]))
        report["variants"].append({"id": v["id"], "base": v["base"], "net": v["net"], "art_from": v["art"]["from"],
                                   "frames": len(v["art"]["frames"]), "records": 2 * len(v["art"]["keys"])})
    for c in comp:
        for r in c["reskins"]:
            report["reskins"].append({"piece": r["piece"], "frames": len(r["art"]["frames"]), "sharers": r["sharers"]})
    report["growables"] = [{"id": g["id"], "base": g["base"], "family": g["families"], "landuse": g["landuse"],   # task growable
                            "weight": g["weight"], "art_from": g["art"]["from"], "records": 2 * len(g["art"]["keys"]),
                            "replaceable": bool(g["ini"])}                                                # task batslots
                           for g in growables]
    report["style_sets"] = [{"set": st["set"], "offset": st["offset"], "weight": st["weight"],            # task stylemix
                             "buildings": len(st["exemplars"]), "tables": len(st["tables"]),
                             "pixel_records": len(st["pixels"]), "lines": len(st["lines"]), "families": st["families"],
                             "civic": st.get("civic", []),                                       # task civicstyle
                             "rewards": st.get("rewards", []),                                   # task rewardlook
                             "lot_colour": st.get("lot_colour")}                                 # task stylepal
                            for st in styles]
    report["flora_sets"] = [{"set": fs["set"], "offset": fs["offset"], "trees": len(fs["exemplars"]),   # task treemix
                             "own": fs["own"], "tables": len(fs["tables"]), "pixel_records": len(fs["pixels"])}
                            for fs in flsets]
    report["ramps"] = [{"table": r["table"], "slot": r["slot"], "from": r["from"], "to": r["to"]} for r in ramps]
    report["auto_roundabouts"] = [{"piece": a["piece"], "min_arms": a["min_arms"], "closed": a.get("closed", 0)}
                                  for a in autos]
    report["auto_diagonal_avenues"] = [{"middle": a["middle"], "junction": a.get("junction", []),
                                        "merge": a.get("merge", []), "save_43": a.get("save_43", []),
                                        "crossing": len(a.get("crossing", []))} for a in davs]
    report["auto_avenue_junctions"] = [{"box": a["box"], "arm": a["arm"]} for a in avxs]            # task avx
    report["auto_big_roundabouts"] = [{"roles": a["roles"]} for a in big9]                # task bigrbt
    report["auto_boulevard_junctions"] = [{"box": a["box"], "arm": a["arm"]} for a in bvxs]         # task bvx
    report["templates"] = [{"name": t["name"], "pack": t["pack"], "orientations": len(t["orients"]), "cost": t["cost"],
                            "cells": len(t["cells"]), "protect_add": t["protect_add"],
                            "picture": [TPL.render(t, k) for k in range(len(t["orients"]))]} for t in templates]
    return files, tables, report


def compile_avx(a, vids, where):
    """task avx: one auto_avenue_junctions entry -> {"box": [...], "arm": [...], "where"} (sc3netmod_avx.c, avx.py)"""
    box, arm, pats = [], [], set()
    for b in a.get("box", []):
        v, e = vids.get(b.get("piece")), b.get("edges", "")
        if v is None or v["net"] != "ROAD":
            raise NetpackError("%s: box piece %s must be a ROAD variant declared in this package" % (where, b.get("piece")))
        if len(e) != 4 or any(ch not in "IAC" for ch in e):
            raise NetpackError("%s: box %s: edges = 4 letters N E S W, each I, A or C" % (where, b))
        if any(e[k:] + e[:k] in pats for k in range(4)):
            raise NetpackError("%s: box edges %s declared twice (as a rotation)" % (where, e))
        pats.add(e)
        if b.get("save_11204") and e[2] != "C":
            raise NetpackError("%s: box %s: save_11204 needs the closed edge on S (edges[2] == 'C')" % (where, b))
        box.append({"piece": v["id"], "edges": e, "save_11204": bool(b.get("save_11204"))})
    for b in a.get("arm", []):
        v = vids.get(b.get("piece"))
        if v is None or v["base"] != 11204 or v["net"] != "ROAD":
            raise NetpackError("%s: arm piece %s must be a ROAD variant of 11204 declared in this package"
                               % (where, b.get("piece")))
        if b.get("nose") not in ("E", "W") or any(x["nose"] == b["nose"] for x in arm):
            raise NetpackError("%s: arm %s: nose E or W, one piece each" % (where, b))
        arm.append({"piece": v["id"], "nose": b["nose"]})
    if not box or len(arm) != 2:
        raise NetpackError("%s: needs box pieces and both arm pieces (nose E and W)" % where)
    return {"box": box, "arm": arm, "where": where}


def avx_table_lines(entries):
    """task avx: `avxb <piece> <NESW> <save 11204>` and `avxa <piece> <1 E / 3 W>` lines"""
    return b"".join(b"avxb %d %s %d\r\n" % (b["piece"], b["edges"].encode(), 1 if b["save_11204"] else 0)
                    for a in entries for b in a["box"]) + \
        b"".join(b"avxa %d %d\r\n" % (b["piece"], 1 if b["nose"] == "E" else 3) for a in entries for b in a["arm"])


def bvx_table_lines(entries):
    """task bvx: `bvxb <piece> <NESW>` and `bvxa <piece> <1 E / 3 W>` lines (sc3netmod_bvx.c)"""
    return b"".join(b"bvxb %d %s\r\n" % (b["piece"], b["edges"].encode()) for a in entries for b in a["box"]) + \
        b"".join(b"bvxa %d %d\r\n" % (b["piece"], 1 if b["nose"] == "E" else 3) for a in entries for b in a["arm"]) + \
        b"".join(b"%s\r\n" % ln.encode() for a in entries for ln in a.get("cells", []))     # task bvlanes


def apply_ini(pak, edits):
    names, offs, toc_end, recs = syspak_parse.parse(pak)
    lines = [list(r["lines"]) for r in recs]
    for e in edits:
        where = "%s ini %s [%s] %s" % (e["_pack"], e["file"], e["section"], e["key"])
        hit = [i for i, n in enumerate(names) if n.lower() == e["file"].lower()]
        if len(hit) != 1:
            raise NetpackError("%s: SYS.PAK has %d members named %s" % (where, len(hit), e["file"]))
        L = lines[hit[0]]
        sec = [i for i, t in enumerate(L) if t.strip().lower() == "[%s]" % e["section"].lower()]
        if len(sec) != 1:
            raise NetpackError("%s: section found %d times" % (where, len(sec)))
        end = next((i for i in range(sec[0] + 1, len(L)) if L[i].strip().startswith("[")), len(L))
        keys = [i for i in range(sec[0] + 1, end) if "=" in L[i] and L[i].split("=", 1)[0].strip().lower() == e["key"].lower()]
        op = e.get("op", "set")
        if op == "set":
            if len(keys) != 1:
                raise NetpackError("%s: set needs the key exactly once, found %d" % (where, len(keys)))
            L[keys[0]] = "%s=%s" % (L[keys[0]].split("=", 1)[0], e["value"])
        elif op in ("add", "append"):
            if keys and op == "add":
                raise NetpackError("%s: add refuses an existing key (use append for list sections such as "
                                   "[DBSegments], where the shipped Default.ini repeats keys)" % where)
            if any(L[i].strip() == "%s=%s" % (e["key"], e["value"]) for i in range(sec[0] + 1, end)):
                continue
            k = end
            while k > sec[0] + 1 and not L[k - 1].strip():
                k -= 1
            L.insert(k, "%s=%s" % (e["key"], e["value"]))
        else:
            raise NetpackError("%s: op %r" % (where, op))
    out = syspak_parse.build(names, lines)
    n2, _, _, r2 = syspak_parse.parse(out)
    if n2 != names or [r["lines"] for r in r2] != lines:
        raise NetpackError("SYS.PAK rebuild did not read back")
    return out


# =================================================================== ledger + install

def ledger_path(tree):
    return os.path.join(tree, LEDGER)


def ledger_load(tree):
    p = ledger_path(tree)
    if not os.path.isfile(p):
        return None
    with open(p, encoding="utf-8") as fh:
        return json.load(fh)


def ledger_save(tree, led):
    p = ledger_path(tree)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p + ".tmp", "w", encoding="utf-8", newline="\n") as fh:
        json.dump(led, fh, indent=1, sort_keys=True)
    os.replace(p + ".tmp", p)


def guard_tree(tree, allow):
    t = os.path.normcase(os.path.abspath(tree))
    if not os.path.isfile(os.path.join(tree, "Apps", "SC3U.exe")):
        raise NetpackError("%s has no Apps\\SC3U.exe" % tree)
    if allow:
        return
    root = os.path.normcase(os.path.abspath(os.path.join(HERE, "..", "..", "..")))
    for bad in (r"C:\Users\maria\Desktop\Proyectos\Simcity", r"C:\Users\maria\Desktop\Proyectos\Simcity_stock", root):
        if t == os.path.normcase(bad):
            raise NetpackError("refusing %s (dev install or stock reference); pass --allow-tree for a real install" % tree)


def _write_new(path, data):
    """Delete then write: never opens an existing file for writing, so a hard link is never written through."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.lexists(path):
        os.remove(path)
    with open(path, "wb") as fh:
        fh.write(data)
    if sha(rd(path)) != sha(data):
        raise NetpackError("write of %s did not read back" % path)


def _prune(d, stop):
    d = os.path.abspath(d)
    stop = os.path.abspath(stop)
    while d.startswith(stop) and d != stop and os.path.isdir(d) and not os.listdir(d):
        os.rmdir(d)
        d = os.path.dirname(d)


def installed_packs(tree, led):
    return [(os.path.join(tree, PACKS, p["name"]), load_manifest(os.path.join(tree, PACKS, p["name"])))
            for p in led.get("packs", [])]


def apply_outputs(tree, led, files, tables, cross=None):
    """Make the tree hold exactly `files` (+ tables, + crossing tables) for led["mode"]; restore whatever is no longer
    produced."""
    mode = led["mode"]
    old = led.get("files", {})
    new_led = {}
    if mode == "overlay":
        for rel, data in sorted(files.items()):
            dst = os.path.join(tree, OVERLAY, rel)
            if not (os.path.isfile(dst) and sha(rd(dst)) == sha(data)):
                _write_new(dst, data)
            new_led[rel] = {"sha256": sha(data)}
        for rel in sorted(set(old) - set(files)):
            dst = os.path.join(tree, OVERLAY, rel)
            if os.path.lexists(dst):
                os.remove(dst)
            _prune(os.path.dirname(dst), os.path.join(tree, NETMOD))
        # task overlaymerge 2026-11-21: the stock hashes sc3netmod OVMERGE needs to merge other mods' edits of the
        # files the overlay shadows (overlay_base.py), beside overlay\, rebuilt whenever the overlay changes
        base = os.path.join(tree, NETMOD, "overlay_base.txt")
        if files:
            import overlay_base
            print(overlay_base.write_auto(tree))
        elif os.path.lexists(base):
            os.remove(base)
    else:
        files = {r: d for r, d in files.items() if not r.startswith(LANGTWIN + "/")}   # task lmlang: twins need the overlay
        for rel, data in sorted(files.items()):
            dst = os.path.join(tree, rel)
            ent = dict(old.get(rel, {}))
            if rel not in old:
                if os.path.isfile(dst):
                    b = rd(dst)
                    _write_new(os.path.join(tree, BACKUP, rel), b)
                    ent["stock_sha256"] = sha(b)
                else:
                    ent["stock_sha256"] = None
            if not (os.path.isfile(dst) and sha(rd(dst)) == sha(data)):
                _write_new(dst, data)
            ent["sha256"] = sha(data)
            new_led[rel] = ent
        for rel in sorted(set(old) - set(files)):
            restore_one(tree, rel, old[rel])
    led["files"] = new_led
    tdir = os.path.join(tree, TABLES)
    want = {"%s.txt" % n: b for n, b in tables.items()}
    for n, b in sorted(want.items()):
        p = os.path.join(tdir, n)
        if not (os.path.isfile(p) and rd(p) == b):
            _write_new(p, b)
    if os.path.isdir(tdir):
        for n in sorted(os.listdir(tdir)):
            if n not in want:
                os.remove(os.path.join(tdir, n))
        _prune(tdir, os.path.join(tree, NETMOD))
    # task netbridge: crossing tables, mods\netmod\cross\<package>.txt (sc3netmod.dll XCROSS), same rules as tables
    xdir = os.path.join(tree, CROSS)
    xwant = {"%s.txt" % n: b for n, b in (cross or {}).items()}
    for n, b in sorted(xwant.items()):
        p = os.path.join(xdir, n)
        if not (os.path.isfile(p) and rd(p) == b):
            _write_new(p, b)
    if os.path.isdir(xdir):
        for n in sorted(os.listdir(xdir)):
            if n not in xwant:
                os.remove(os.path.join(xdir, n))
        _prune(xdir, os.path.join(tree, NETMOD))


def restore_one(tree, rel, ent):
    dst = os.path.join(tree, rel)
    if os.path.lexists(dst):
        os.remove(dst)
    if ent.get("stock_sha256"):
        bk = os.path.join(tree, BACKUP, rel)
        b = rd(bk)
        if sha(b) != ent["stock_sha256"]:
            raise NetpackError("backup of %s does not match the ledger hash; NOT restored, backup kept" % rel)
        _write_new(dst, b)
        os.remove(bk)
        _prune(os.path.dirname(bk), os.path.join(tree, NETMOD))


def _check_legacy(stock, led):
    """A newpiece.py install in Apps\\Res would be read as 'stock' and merged over: refuse it."""
    if led and led.get("mode") == "direct" and led.get("files"):
        return
    for rel in (OCC_KOREA, CS_KOREA, LEGACY_TABLE):
        if os.path.isfile(os.path.join(stock.root, rel)) and not (led and rel in led.get("files", {})):
            raise NetpackError("%s exists but no netpack ledger owns it (a newpiece.py install?). Remove it first "
                               "(newpiece.py uninstall), then install packages with netpack." % rel)


def _copy_pack(src, dst):
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    for dp, dns, fns in os.walk(src):
        dns[:] = sorted(n for n in dns if n not in ("build", ".git") and not n.startswith("."))
        for fn in sorted(fns):
            s = os.path.join(dp, fn)
            d = os.path.join(dst, os.path.relpath(s, src))
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copyfile(s, d)


def install(pack_dir, tree, mode=None, allow=False):
    guard_tree(tree, allow)
    led = ledger_load(tree) or {"netpack_ledger": 1, "mode": mode or "overlay", "packs": [], "files": {}}
    if mode and led["packs"] and mode != led["mode"]:
        raise NetpackError("this tree already holds packages in %s mode; uninstall them to switch" % led["mode"])
    if not led["packs"]:
        led["mode"] = mode or led.get("mode") or "overlay"
    man = load_manifest(pack_dir)
    if any(p["name"] == man["name"] for p in led["packs"]):
        raise NetpackError("package %s is already installed (uninstall it first)" % man["name"])
    if not led["packs"] and os.path.isdir(os.path.join(tree, NETMOD)) and not os.path.isfile(ledger_path(tree)):
        raise NetpackError("%s exists without a ledger (files not installed by netpack); move it away first"
                           % os.path.join(tree, NETMOD))
    stock = Stock(tree, led)
    _check_legacy(stock, led)
    check_anchors(stock, man)
    packs = installed_packs(tree, led) + [(pack_dir, man)]
    files, tables, report = merge(stock, packs)          # every refusal happens before anything is written
    _copy_pack(pack_dir, os.path.join(tree, PACKS, man["name"]))
    led["packs"].append({"name": man["name"], "version": man.get("version"),
                         "manifest_sha256": sha(rd(os.path.join(pack_dir, "manifest.json")))})
    apply_outputs(tree, led, files, tables, report.get("cross"))
    ledger_save(tree, led)
    return led, report


def remanifest(pack_dirs, tree, allow=False):
    r"""Task lmlang 2026-12-01: give installed packages the manifest.json of pack_dirs and rebuild the outputs ONCE.
    Only the manifest is copied: the installed copy keeps its art and every other file (package art is gitignored, so a
    worktree's examples\<pack> may not hold it). For manifest-only changes such as "lang_twin"; uninstall + install
    rebuilds twice per package."""
    guard_tree(tree, allow)
    led = ledger_load(tree)
    if not led or not led["packs"]:
        raise NetpackError("no netpack ledger with packages in %s" % tree)
    stock = Stock(tree, led)
    _check_legacy(stock, led)
    names = [p["name"] for p in led["packs"]]
    new = {}
    for d in pack_dirs:
        man = load_manifest(d)
        if man["name"] not in names:
            raise NetpackError("package %s is not installed in %s" % (man["name"], tree))
        if man["name"] in new:
            raise NetpackError("package %s given twice" % man["name"])
        check_anchors(stock, man)
        new[man["name"]] = (d, man)
    staged = {}
    for name, (d, man) in new.items():                   # the installed copy with the new manifest, in a temp folder
        inst = os.path.join(tree, PACKS, name)
        tmp = tempfile.mkdtemp(prefix="netpack_remanifest_")
        _copy_pack(inst, os.path.join(tmp, name))
        shutil.copyfile(os.path.join(d, "manifest.json"), os.path.join(tmp, name, "manifest.json"))
        staged[name] = (tmp, os.path.join(tmp, name), load_manifest(os.path.join(tmp, name)))
    try:
        packs = [(staged[n][1], staged[n][2]) if n in staged else (os.path.join(tree, PACKS, n),
                 load_manifest(os.path.join(tree, PACKS, n))) for n in names]
        files, tables, report = merge(stock, packs)      # every refusal happens before anything is written
        for name, (tmp, sdir, man) in staged.items():
            # stream bvdeck 2026-12-10: link-safe. copyfile writes INTO the existing file, so in a hard-linked tree
            # (link_tree.py, sc3dev) it rewrote stage\src's manifest and every tree linked to it; unlink first
            dst = os.path.join(tree, PACKS, name, "manifest.json")
            if os.path.exists(dst):
                os.remove(dst)
            shutil.copyfile(os.path.join(sdir, "manifest.json"), dst)
            for p in led["packs"]:
                if p["name"] == name:
                    p["version"] = man.get("version")
                    p["manifest_sha256"] = sha(rd(os.path.join(sdir, "manifest.json")))
        apply_outputs(tree, led, files, tables, report.get("cross"))
        ledger_save(tree, led)
    finally:
        for tmp, _, _ in staged.values():
            shutil.rmtree(tmp, ignore_errors=True)
    return led, report


def uninstall(name, tree, allow=False):
    guard_tree(tree, allow)
    led = ledger_load(tree)
    if not led or not any(p["name"] == name for p in led["packs"]):
        raise NetpackError("package %s is not installed in %s" % (name, tree))
    stock = Stock(tree, led)
    led["packs"] = [p for p in led["packs"] if p["name"] != name]
    if led["packs"]:
        files, tables, report = merge(stock, installed_packs(tree, led))
    else:
        files, tables, report = {}, {}, None
    apply_outputs(tree, led, files, tables, (report or {}).get("cross"))
    shutil.rmtree(os.path.join(tree, PACKS, name))
    if led["packs"]:
        ledger_save(tree, led)
    else:
        left = [os.path.relpath(os.path.join(dp, f), tree) for dp, _, fs in os.walk(os.path.join(tree, NETMOD))
                for f in fs if os.path.abspath(os.path.join(dp, f)) != os.path.abspath(ledger_path(tree))]
        if left:
            raise NetpackError("last package removed but these remain under mods\\netmod (kept): %s" % left[:5])
        shutil.rmtree(os.path.join(tree, NETMOD))
        _prune(os.path.join(tree, "mods"), tree)
    return led


def check_anchors(stock, man):
    for rel, want in sorted((man.get("game") or {}).items()):
        if not stock.exists(rel):
            raise NetpackError("game anchor %s: file not found" % rel)
        got = sha(stock.read(rel))
        if got.lower() != want.lower():
            raise NetpackError("game anchor %s: sha256 %s, package expects %s" % (rel, got[:16], want[:16]))


# =================================================================== CLI commands

def default_stock(a):
    if getattr(a, "stock", None):
        return a.stock
    import paths
    return paths.game_root()


def cmd_new(a):
    d = a.dir
    if os.path.exists(os.path.join(d, "manifest.json")):
        raise NetpackError("%s already has a manifest.json" % d)
    name = a.name or os.path.basename(os.path.abspath(d)).lower()
    if not NAME_RE.match(name):
        raise NetpackError("package name %r: lower case letters, digits, - or _" % name)
    stock = Stock(default_stock(a))
    net = next((n for n in NETS if a.base in stock.set_ids(n)), None)
    if net is None:
        raise NetpackError("base %d is in no network Set" % a.base)
    simple = [n for n in stock.listdir("Apps/Res/TilingRules") if n.lower() == ("%s_grnd_simplerules.txt" % net).lower()]
    edits = []
    if simple:
        rules, _ = NR.parse_rules(stock.read("Apps/Res/TilingRules/" + simple[0]))
        # the bare (no-condition) rules that place the base: retarget the two plain straight selectors when present
        # (mask 10 and 5, T2-proven for road 29), else the first bare rule, so the scaffold places the variant at once
        bare = [r for r in rules if not r.conds and len(r.results) == 1 and r.results[0][0] == 255
                and r.results[0][1] >> 8 == a.base]
        pick = [r for r in bare if r.sel in (10, 5)] or bare[:1]
        for r in pick:
            st = r.results[0][1] & 0xFF
            edits.append({"op": "set_results", "file": simple[0], "rule": r.stock_no, "expect": r.as_dict(),
                          "results": [[255, a.id, st]]})
    man = {
        "netpack": SCHEMA_VERSION, "name": name, "version": "0.1.0", "author": a.author or "",
        "description": "Describe the package in one line.",
        "game": {"Apps/SIMNTWRK.DLL": sha(stock.read("Apps/SIMNTWRK.DLL"))},
        "variants": [{
            "id": a.id, "base": a.base, "network": net, "name": "Variant of %d" % a.base,
            "art": {"from": a.base, "recolor": "green"}, "trblkatt": "copy_base"}],
        "reskins": [],
        "rule_edits": edits,
        "ini": []}
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "manifest.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump(man, fh, indent=2)
        fh.write("\n")
    print("new package %s in %s (variant %d of %d, green; edit manifest.json, then: netpack.py validate %s)"
          % (name, d, a.id, a.base, d))
    return 0


def _print_report(report):
    for v in report["variants"]:
        print("  variant %d  base %d  %s  art from %d, %d frames, %d records"
              % (v["id"], v["base"], v["net"], v["art_from"], v["frames"], v["records"]))
    for r in report["reskins"]:
        print("  reskin  %d  %d frames%s" % (r["piece"], r["frames"],
                                             ("  (also changes %s)" % r["sharers"]) if r["sharers"] else ""))
    for net, b in sorted(report.get("bridges", {}).items()):                    # task netbridge
        print("  bridges %s: %d record(s); record the builder picks per axis (road/rail/power: per crossing length):"
              % (net, b["records"]))
        for axis, runs in sorted(b["winners"].items()):
            print("    axis %d: %s" % (axis, ("record %s" % runs) if net == "HWAY" else
                                       ", ".join("L %d..%d: record %s" % (a, z, w) for a, z, w in runs)))
    for n, b in sorted(report.get("cross", {}).items()):
        print("  crossings %s: %s" % (n, b.decode().strip().splitlines()[1:]))
    for r in report.get("ramps", []):
        print("  ramp    %s slot %d  %d.%d -> %d.%d" % (r["table"], r["slot"], r["from"] >> 8, r["from"] & 0xFF,
                                                       r["to"] >> 8, r["to"] & 0xFF))
    for r in report.get("auto_diagonal_avenues", []):                           # task diagave
        print("  auto diagonal avenue (sc3netmod DAV), middle pieces: %s" % ", ".join(
            "%d = %d + %d (+%d)" % (m["piece"], m["a"], m["b"], m["delta"]) for m in r["middle"]))
        if r.get("junction"):
            print("  auto diagonal avenue junction pieces: %s" % ", ".join(
                "%d = road %d + 35 at %s%s" % (j["piece"], j["road"], j["halves"],
                                               "" if j["far"] < 0 else ", far curb %d" % j["far"]) for j in r["junction"]))
        if r.get("merge"):
            print("  auto diagonal avenue merges: %d case(s), pieces %s, saved as 43: %s" % (
                len(r["merge"]), sorted({cell[2] for m in r["merge"] for cell in m["cells"]}), r.get("save_43", [])))
        if r.get("crossing"):
            print("  auto diagonal avenue crossings: %d template(s) (task diagx)" % r["crossing"])
    for r in report.get("auto_avenue_junctions", []):                           # task avx
        print("  auto avenue junctions (sc3netmod AVX): box %s; arm %s" % (
            ", ".join("%d %s%s" % (b["piece"], b["edges"], " (saves as 11204)" if b["save_11204"] else "")
                      for b in r["box"]), ", ".join("%d nose %s" % (b["piece"], b["nose"]) for b in r["arm"])))
    for r in report.get("auto_big_roundabouts", []):                            # task bigrbt
        print("  auto 3x3 roundabout (sc3netmod RBT9): %d pieces, centre %d" % (len(r["roles"]), r["roles"][0][2]))
    for r in report.get("auto_boulevard_junctions", []):                        # task bvx
        print("  auto boulevard junctions (sc3netmod BV / bvx): box %s; arm %s" % (
            ", ".join("%d %s" % (b["piece"], b["edges"]) for b in r["box"]),
            ", ".join("%d nose %s" % (b["piece"], b["nose"]) for b in r["arm"])))
    for r in report.get("auto_roundabouts", []):                                # task roundabout3
        print("  auto roundabout: piece %d, 2x2 road blocks with >= %d arm(s) (sc3netmod RBT)%s"
              % (r["piece"], r["min_arms"], (", arm-less quarter %d" % r["closed"]) if r.get("closed") else ""))
    for t in report.get("templates", []):                                       # task multitile
        print("  template %s/%s  %d cell(s), %d orientation(s), cost %d, Protected += %s"
              % (t["pack"], t["name"], t["cells"], t["orientations"], t["cost"], t["protect_add"] or "-"))
        for pic in t["picture"]:
            print("    " + pic.replace("\n", "\n    "))
    for g in report.get("growables", []):                                       # task growable
        print("  growable %d  base %d  family %s (LandUse %d)  weight %d" % (g["id"], g["base"], g["family"],
                                                                             g["landuse"], g["weight"]))
    for st in report.get("style_sets", []):                                     # task stylemix
        print("  style set %08x  ids +%d  %d buildings, %d frame tables, %d pixel records, %d family lines in %s"
              % (st["set"], st["offset"], st["buildings"], st["tables"], st["pixel_records"], st["lines"],
                 st["families"]))
        if st.get("civic"):                                                     # task civicstyle
            print("    civic looks (no family line): %s" % ", ".join("%d+%d" % (b, st["offset"]) for b in st["civic"]))
        if st.get("rewards"):                                                   # task rewardlook
            print("    reward looks (no family line): %s" % ", ".join("%d+%d" % (b, st["offset"]) for b in st["rewards"]))
        lc = st.get("lot_colour")                                               # task stylepal
        if lc and lc.get("mode"):
            print("    lot colour %s: %d buildings, %d pixel records recoloured, %d already match, %d skipped %s"
                  % (lc["mode"], lc["buildings"], lc["records"], lc["unchanged"], len(lc["skipped"]), lc["skipped"][:12]))
    for fs in report.get("flora_sets", []):                                    # task treemix
        print("  tree style %08x  ids +%d  %d trees (%d the set's own art), %d frame tables, %d pixel records"
              % (fs["set"], fs["offset"], fs["trees"], fs["own"], fs["tables"], fs["pixel_records"]))
    for w in report["warnings"]:
        print("  WARNING " + w)
    for w in report.get("info", []):
        print("  INFO " + w)


def cmd_validate(a):
    man = load_manifest(a.pack)
    tree = a.tree or default_stock(a)
    led = ledger_load(tree) if a.tree else None
    stock = Stock(tree, led)
    check_anchors(stock, man)
    packs = [(d, m) for d, m in (installed_packs(tree, led) if led else []) if m["name"] != man["name"]]
    files, tables, report = merge(stock, packs + [(a.pack, man)])
    print("package %s %s: OK (%d file(s) after merge with %d installed package(s))"
          % (man["name"], man.get("version", ""), len(files), len(packs)))
    _print_report(report)
    return 0


def cmd_build(a):
    man = load_manifest(a.pack)
    stock = Stock(default_stock(a))
    check_anchors(stock, man)
    files, tables, report = merge(stock, [(a.pack, man)])
    out = os.path.abspath(a.out)
    if os.path.isdir(out):
        shutil.rmtree(out)
    listing = {}
    for rel, data in sorted(files.items()):
        _write_new(os.path.join(out, "files", rel), data)
        listing[rel] = {"sha256": sha(data), "bytes": len(data), "replaces_stock": stock.exists(rel)}
    for n, b in sorted(tables.items()):
        _write_new(os.path.join(out, "tables", n + ".txt"), b)
    for n, b in sorted(report.get("cross", {}).items()):                        # task netbridge
        _write_new(os.path.join(out, "cross", n + ".txt"), b)
    with open(os.path.join(out, "BUILD.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump({"package": man["name"], "version": man.get("version"), "files": listing,
                   "tables": {n: sha(b) for n, b in tables.items()}, "warnings": report["warnings"],
                   "cross": {n: sha(b) for n, b in report.get("cross", {}).items()}},
                  fh, indent=1, sort_keys=True)
    for rel, m in sorted(listing.items()):
        print("%-58s %9d  %s" % (rel, m["bytes"], "replaces stock" if m["replaces_stock"] else "new file"))
    _print_report(report)
    return 0


def cmd_install(a):
    led, report = install(a.pack, a.tree, a.mode, a.allow_tree)
    print("installed into %s (%s mode): %s" % (a.tree, led["mode"], ", ".join(p["name"] for p in led["packs"])))
    _print_report(report)
    print("%d file(s) %s" % (len(led["files"]), "in mods\\netmod\\overlay (needs sc3netmod.dll)" if led["mode"] == "overlay"
                             else "written into Apps (stock copies in mods\\netmod\\backup)"))
    return 0


def cmd_remanifest(a):                                   # task lmlang
    led, report = remanifest(a.packs, a.tree, a.allow_tree)
    print("new manifests for %s; installed: %s" % (", ".join(os.path.basename(os.path.normpath(d)) for d in a.packs),
                                                    ", ".join(p["name"] for p in led["packs"])))
    _print_report(report)
    print("%d file(s)" % len(led["files"]))
    return 0


def cmd_uninstall(a):
    led = uninstall(a.name, a.tree, a.allow_tree)
    if led["packs"]:
        print("removed %s; still installed: %s" % (a.name, ", ".join(p["name"] for p in led["packs"])))
    else:
        print("removed %s; no packages left, every file restored and mods\\netmod deleted" % a.name)
    return 0


def cmd_list(a):
    led = ledger_load(a.tree)
    if not led or not led.get("packs"):
        print("no netpack packages in %s" % a.tree)
        return 0
    print("%s mode, %d package(s):" % (led["mode"], len(led["packs"])))
    for p in led["packs"]:
        m = load_manifest(os.path.join(a.tree, PACKS, p["name"]))
        print("  %-24s %-8s variants %s  reskins %s  rule edits %d" % (
            p["name"], p.get("version") or "", [v["id"] for v in m.get("variants", [])],
            [r["piece"] for r in m.get("reskins", [])], len(m.get("rule_edits", []))))
    for rel in sorted(led["files"]):
        e = led["files"][rel]
        print("    %s%s" % (rel, "" if led["mode"] == "overlay" else
                            ("  (replaces stock)" if e.get("stock_sha256") else "  (new)")))
    return 0


def cmd_export_art(a):
    stock = Stock(default_stock(a))
    key, (rel, cs), frames = _frames_of(stock, a.piece)
    keys = {(g, i) for _, _, g, i, _ in frames}
    recs = stock.sprite_records(keys)
    os.makedirs(a.dir, exist_ok=True)
    n = 0
    for pos, (_, _, g, i, _) in enumerate(frames):
        p = recs.get((g, i), {}).get(0)
        if p is None:
            continue
        w, h = sprite_patch.export_png(p, os.path.join(a.dir, frame_png_name(pos)))
        n += 1
    print("piece %d: %d of %d frames written to %s (zN_rM.png; edit, keep the size, transparent = colour key)"
          % (a.piece, n, len(frames), a.dir))
    print("game art: keep these files out of any public repository")
    return 0


# =================================================================== selftest (offline U1..U10)

GAME_DIRS = ("Apps", "Buildings", "Cities", "Scripts", "mods")   # what the selftest links and hashes; not dev, stage, verify, .git, re


def tree_hashes(root, keep=GAME_DIRS):      # other sessions rewrite dev\, stage\, verify\ in place while the selftest runs
    out = {}
    for dp, dns, fns in os.walk(root):
        rel_dp = os.path.relpath(dp, root)
        if rel_dp == ".":
            dns[:] = [d for d in dns if d in keep]
            fns = []
        for fn in fns:
            p = os.path.join(dp, fn)
            out[norm(os.path.relpath(p, root))] = sha(rd(p))
    return out


def link_game(src, dst):
    import link_tree
    for d in GAME_DIRS:
        if os.path.isdir(os.path.join(src, d)):
            for dp, dns, fns in os.walk(os.path.join(src, d)):
                for fn in fns:
                    full = os.path.join(dp, fn)
                    rel = os.path.relpath(full, src)
                    if link_tree.skip(rel):
                        continue
                    out = os.path.join(dst, rel)
                    os.makedirs(os.path.dirname(out), exist_ok=True)
                    os.link(full, out)


def first_diffs(a, b, n=4):
    return sorted(set(a) ^ set(b))[:n] + sorted(k for k in a if k in b and a[k] != b[k])[:n]


def cmd_selftest(a):
    import link_tree
    stock_root = os.path.abspath(default_stock(a))
    ex_dir = os.path.join(HERE, "examples")
    A, B = os.path.join(ex_dir, "example_blue_road"), os.path.join(ex_dir, "example_reskin")
    fails = []

    def check(ok, what):
        print("  %-4s %s" % ("ok" if ok else "FAIL", what))
        if not ok:
            fails.append(what)

    tmp = tempfile.mkdtemp(prefix="netpack_selftest_")
    try:
        # U3: deterministic merge, order independent
        st = Stock(stock_root)
        f1, t1, _ = merge(st, [(A, load_manifest(A)), (B, load_manifest(B))])
        f2, t2, _ = merge(Stock(stock_root), [(B, load_manifest(B)), (A, load_manifest(A))])
        stock_ref = {rel: sha(rd(os.path.join(stock_root, rel))) for rel in f1
                     if os.path.isfile(os.path.join(stock_root, rel))}     # every stock file the packages replace
        check({k: sha(v) for k, v in f1.items()} == {k: sha(v) for k, v in f2.items()} and t1 == t2,
              "U3 merge A+B == B+A, %d files" % len(f1))
        check(NR.apply("ROAD_GRND_SimpleRules.txt", st.read("Apps/Res/TilingRules/ROAD_GRND_SimpleRules.txt"),
                       load_manifest(A)["rule_edits"]) == NP.rules_retarget(
                  st.read("Apps/Res/TilingRules/ROAD_GRND_SimpleRules.txt"), 29, 20029),
              "example_blue_road rules == newpiece.py rules_retarget (the game-proven 20029 edit)")
        # U5: validate refusals
        def refuses(mut, what):
            m = load_manifest(A)
            mut(m)
            d = os.path.join(tmp, "bad")
            if os.path.isdir(d):
                shutil.rmtree(d)
            shutil.copytree(A, d)
            with open(os.path.join(d, "manifest.json"), "w") as fh:
                json.dump(m, fh)
            try:
                merge(Stock(stock_root), [(d, load_manifest(d))])
                check(False, "U5 refuses " + what)
            except NetpackError as e:
                check(True, "U5 refuses %s: %s" % (what, str(e).splitlines()[0][:110]))
        refuses(lambda m: m["variants"][0].update(id=73), "an id with a stock exemplar")
        refuses(lambda m: m["variants"][0].update(base=44), "a base on another network")
        refuses(lambda m: m["rule_edits"][0]["expect"].update(selector=11), "an edit whose expect differs from the stock rule")
        refuses(lambda m: m["rule_edits"][1].update(rule=15), "two edits of one stock rule (the second sees the first's result)")
        refuses(lambda m: m["rule_edits"][0].update(rule=100000), "a rule index past the stock file")
        d = os.path.join(tmp, "badpng")
        shutil.copytree(A, d)
        os.makedirs(os.path.join(d, "art"))
        from PIL import Image
        Image.new("RGBA", (7, 5), (0, 0, 255, 255)).save(os.path.join(d, "art", "z0_r0.png"))
        m = load_manifest(d)
        m["variants"][0]["art"]["png_dir"] = "art"
        with open(os.path.join(d, "manifest.json"), "w") as fh:
            json.dump(m, fh)
        try:
            merge(Stock(stock_root), [(d, load_manifest(d))])
            check(False, "U5 refuses a PNG whose size differs from the base frame")
        except NetpackError as e:
            check("is 7x5" in str(e), "U5 refuses a PNG whose size differs from the base frame: %s" % str(e)[:110])

        # U7: rule edits are judged by rulecheck (the netrules lint checks), ERROR refuses, WARNING / INFO pass
        def with_edits(extra, tag):
            m = load_manifest(A)
            m["rule_edits"] = m["rule_edits"] + extra
            d = os.path.join(tmp, "u7_" + tag)
            shutil.copytree(A, d)
            with open(os.path.join(d, "manifest.json"), "w") as fh:
                json.dump(m, fh)
            return d

        def lint_of(extra, tag):
            """-> (error text or None, [(severity, kind, text)] the merge reports, same from netrules lint)."""
            from netmod import netrules as NRL
            d = with_edits(extra, tag)
            try:
                _, _, rep = merge(Stock(stock_root), [(d, load_manifest(d))])
            except NetpackError as e:
                return str(e), [], []
            got = [("WARNING",) + tuple(w.split(": ", 1)) for w in rep["warnings"] if ": " in w and " rule #" in w] + \
                  [("INFO",) + tuple(w.split(": ", 1)) for w in rep["info"]]
            edits, _ = NRL.load_edits([os.path.join(d, "manifest.json")])
            out = os.path.join(tmp, "u7_rules_" + tag)
            stock_tiling = os.path.join(stock_root, "Apps", "Res", "TilingRules")
            NRL.apply_edits(stock_tiling, out, edits)
            ref = [(f.severity, f.kind, f.text()) for f in NRL.lint_dir(out, stock_tiling)]
            return None, sorted(got), sorted(ref)

        def rule(sel, conds, results):
            return {"selector": sel, "conds": conds, "results": results}

        u7 = [
            ("final-stage result at a neighbour dir (2) and a Simple result at dir 16: FUN_10016327 never checks "
             "result dirs", "resdir",
             [{"op": "insert_rule", "file": "ROAD_GRND_final.txt", "at": 0,
               "rule": rule(1, [[255, 20029, 2]], [[2, 29, 0]])},
              {"op": "insert_rule", "file": "ROAD_GRND_SimpleRules.txt", "at": 0,
               "rule": rule(0x100, [[255, 20029, 2], [0, 29, 0]], [[16, 29, 0]])}], None, set()),
            ("final-stage condition at diagonal dir 5: the 3x3 collector reports it (FUN_1001a056)", "conddiag",
             [{"op": "insert_rule", "file": "ROAD_GRND_final.txt", "at": 0,
               "rule": rule(1, [[5, 20029, 1]], [[255, 29, 0]])}], None, set()),
            ("ComplexRules selector 5: WARNING never-matches, merge passes", "cxsel",
             [{"op": "insert_rule", "file": "ROAD_GRND_ComplexRules.txt", "at": 0,
               "rule": rule(5, [[255, 20029, 0], [12, 29, 0]], [[255, 29, 1]])}], None, {("WARNING", "never-matches")}),
            ("ComplexRules selector 0x100 and 0: no selector finding", "cxok",
             [{"op": "insert_rule", "file": "ROAD_GRND_ComplexRules.txt", "at": 0,
               "rule": rule(0x100, [[255, 20029, 3], [12, 20029, 3]], [[255, 29, 1]])},
              {"op": "insert_rule", "file": "ROAD_GRND_ComplexRules.txt", "at": 0,
               "rule": rule(0, [[255, 20029, 2], [12, 20029, 2]], [[255, 29, 1]])}], None, set()),
            ("a rule shadowed by stock rule 15 (bare, selector 10): WARNING shadowed, merge passes", "shadow",
             [{"op": "insert_rule", "file": "ROAD_GRND_SimpleRules.txt", "at": "end",
               "rule": rule(10, [], [[255, 29, 0]])}], None, {("WARNING", "shadowed")}),
            ("a result dir 24 (zero offsets at 0x10032164 in the FUN_1002205c table): ERROR, refused", "dir24",
             [{"op": "insert_rule", "file": "ROAD_GRND_final.txt", "at": "end",
               "rule": rule(1, [], [[24, 29, 0]])}], ("outside the 25-entry table", "rule/results/0/0: 24"), set()),
        ]
        for what, tag, extra, err, kinds in u7:
            e, got, ref = lint_of(extra, tag)
            if err:
                check(e is not None and any(x in e for x in err), "U7 %s (%s)" % (what, (e or "accepted")[:90]))
                continue
            seen = {(s, k) for s, k, _ in got}
            check(e is None and seen == kinds and got == ref,
                  "U7 %s: %s, netrules lint reports the same %d finding(s)%s"
                  % (what, "accepted" if e is None else "REFUSED " + e[:80], len(ref),
                     "" if got == ref else " MISMATCH netpack %s / netrules %s" % (got, ref)))
        try:
            NR.records([[24, 29, 0]], "U7")
            check(False, "U7 netpack_rules.records refuses dir 24 through rulecheck.record_problem")
        except NR.RuleEditError as e:
            check("outside the 25-entry table" in str(e), "U7 netpack_rules.records refuses dir 24: %s" % str(e)[:90])
        # the schema is the authors' contract; pin its record domain to rulecheck's so the two cannot drift
        try:
            import jsonschema
        except ImportError:
            jsonschema = None
        if jsonschema is None:
            print("  skip U7 schema vs rulecheck record domain (jsonschema not installed)")
        else:
            with open(SCHEMA_FILE, encoding="utf-8") as fh:
                sch = json.load(fh)["$defs"]
            ok_rec = jsonschema.Draft202012Validator(sch["record"]).is_valid
            ok_ps = jsonschema.Draft202012Validator(sch["piece_state"]).is_valid
            bad = [d for d in range(-2, 300) if ok_rec([d, 29, 0]) != (NR.RC.record_problem(d, 29, 0) is None)
                   and d != NR.RC.tiler.SELF]      # 31 reads as self like 255; the manifest form for self is 255
            bad += [(i, s) for i in (0, 1, 29, 65535, 65536) for s in range(-1, 7)
                    if NR.RC.record_problem(255, i, s) is None and not (ok_ps([i, s]) and ok_rec([255, i, s]))]
            check(not bad, "U7 every record rulecheck accepts the schema accepts, dirs both ways%s"
                  % (" MISMATCH %s" % bad[:6] if bad else ""))
        # U7 misparse: a rule declared `4,0` runs into the next one in FUN_10022676 -> ERROR (netrules lint exit 1)
        sname = "ROAD_GRND_SimpleRules.txt"
        stock_tr = {n: st.read("Apps/Res/TilingRules/" + n) for n in st.listdir("Apps/Res/TilingRules")}
        bad = stock_tr[sname].replace(b"\r\n4,1\r\n5,255,7425\r\n", b"\r\n4,0\r\n", 1)
        found = NR.check(stock_tr, {sname: bad})
        check(bad != stock_tr[sname] and [f.kind for f in found if f.severity == NR.RC.ERROR] == ["misparse"],
              "U7 a `4,0` rule is an ERROR misparse (%s)" % (found[0].text()[:90] if found else "no finding"))

        # U8..U10 (task netbridge): bridges, inheritance / replace_base, crossings
        HV, BS, XC = (os.path.join(ex_dir, n) for n in ("example_hway_variant", "example_bridge_style",
                                                         "example_blue_crossing"))
        raw = st.read("Apps/Res/TilingRules/Collapse.txt")
        check(NB.render_collapse(NB.parse_collapse(raw)) == raw,
              "U8 Collapse.txt parse + render == stock bytes (%d groups)" % len(NB.parse_collapse(raw)))
        for net in sorted(NB.BRIDGE_NETS):
            raw = st.read("Apps/Res/TilingRules/%s_GRND_Bridges.txt" % net)
            check(NB.render_bridges(NB.parse_bridges(raw)) == raw,
                  "U8 %s_GRND_Bridges.txt parse + render == stock bytes (%d records)" % (net, len(NB.parse_bridges(raw))))
        fb, _, rb = merge(Stock(stock_root), [(BS, load_manifest(BS))])
        recs = NB.parse_bridges(fb["Apps/Res/TilingRules/ROAD_GRND_Bridges.txt"])
        w = rb["bridges"]["ROAD"]["winners"]
        check(len(recs) == 10 and recs[6][2][2] == [20087 * 256, 20088 * 256] and w[0][0] == [1, 5, 6]
              and w[1][0] == [1, 5, 7] and w[0][1][2] == 4,
              "U8 example_bridge_style: 10 ROAD records, crossings of 1..5 cells pick the pack's records 6 / 7, 6..9 stock 4")

        def brefuses(mut, what):
            m = load_manifest(BS)
            mut(m)
            d = os.path.join(tmp, "badb")
            if os.path.isdir(d):
                shutil.rmtree(d)
            shutil.copytree(BS, d)
            with open(os.path.join(d, "manifest.json"), "w") as fh:
                json.dump(m, fh)
            try:
                merge(Stock(stock_root), [(d, load_manifest(d))])
                check(False, "U8 refuses " + what)
            except NetpackError as e:
                check(True, "U8 refuses %s: %s" % (what, str(e).splitlines()[0][:110]))
        cg = NB.parse_collapse(fb["Apps/Res/TilingRules/Collapse.txt"])
        check(20087 in cg[4] and 20088 in cg[1] and 20088 in cg[4] and 28051 in cg[1] and all(len(g) + 1 <= 0x1D for g in cg),
              "U8 example_bridge_style: the variants join their bases' Collapse.txt groups (20087 in group 4, 20088 in 1 and 4)")
        brefuses(lambda m: m["bridges"][0]["record"].update(span=[[20087, 0]] * 21), "a span of 21 (20-slot stack buffer)")
        brefuses(lambda m: m["bridges"][0]["record"].update(a=[[28051, 2]] * 6), "a ramp list of 6 (5-slot buffer)")
        brefuses(lambda m: m["bridges"][0]["record"].update(b=[]), "an empty pad list (B[0] is read)")
        brefuses(lambda m: m["bridges"][0]["record"].update(e=[[44, 0]]), "a piece that is not in ROAD_GRND_Set.txt")
        brefuses(lambda m: m["bridges"][0]["record"].update(axis=2), "axis 2 on a road (0..1)")
        brefuses(lambda m: m["bridges"][0].update(network="PIPE"), "a PIPE bridge (FUN_10017f98 loads 4 files)")
        brefuses(lambda m: m["bridges"].append({"op": "delete", "network": "ROAD", "record": 0,
                                                "expect": NB.rec_to_manifest(recs[1])}), "a delete whose expect differs")
        fh_, _, rh = merge(Stock(stock_root), [(HV, load_manifest(HV))])
        conv = NB.convert_table(fh_["Apps/Res/TilingRules/HWAY_GRND_Convert.txt"])
        left = set()
        for fn in ("HWAY_GRND_SIMPLERULES.txt", "HWAY_GRND_COMPLEXRULES.txt", "HWAY_GRND_final.txt"):
            left |= {i for i in NR.result_ids(fh_["Apps/Res/TilingRules/" + fn]) if i == 73}
        check(all(conv.get((20073, s)) == (73, s) for s in range(4)) and not left
              and 20073 in NR.braced_ids(fh_["Apps/Res/TilingRules/HWAY_GRND_Set.txt"]),
              "U9 example_hway_variant: Convert rows 20073/s -> 73/s, no stage rule places 73 any more, 20073 in the Set")
        fx, _, rx = merge(Stock(stock_root), [(A, load_manifest(A)), (XC, load_manifest(XC))])
        check(rx["cross"].get("example_blue_crossing", b"").endswith(b"20029 69 20069" + NB.CRLF)
              and 20069 in NR.braced_ids(fx["Apps/Res/TilingRules/RAIL_GRND_Set.txt"])
              and NB.CRLF + b"20069" + NB.CRLF in fx["Apps/Res/TilingRules/ROAD_GRND_Protected.txt"],
              "U10 blue crossing: table line 20029 69 20069, 20069 inherits 69's RAIL Set and ROAD Protected membership")
        try:
            merge(Stock(stock_root), [(XC, load_manifest(XC))])
            check(False, "U10 refuses a crossing over a piece no package declares")
        except NetpackError as e:
            check(True, "U10 refuses a crossing over a piece no package declares: %s" % str(e)[:90])
        m = load_manifest(XC)
        m["crossings"][0]["crossing"] = 67
        d = os.path.join(tmp, "badx")
        shutil.copytree(XC, d)
        with open(os.path.join(d, "manifest.json"), "w") as fh:
            json.dump(m, fh)
        try:
            merge(Stock(stock_root), [(A, load_manifest(A)), (d, load_manifest(d))])
            check(False, "U10 refuses a replacement that is not a variant of the crossing piece")
        except NetpackError as e:
            check(True, "U10 refuses a replacement that is not a variant of the crossing piece: %s" % str(e)[:90])

        # U6: authoring path. export-art writes the stock frames, png_dir re-imports them: same pixels as the source
        d = os.path.join(tmp, "pngpack")
        shutil.copytree(A, d)
        m = load_manifest(d)
        m["variants"][0]["art"] = {"from": 29, "png_dir": "art"}
        with open(os.path.join(d, "manifest.json"), "w") as fh:
            json.dump(m, fh)
        with open(os.devnull, "w") as dn:
            so = sys.stdout
            sys.stdout = dn
            try:
                cmd_export_art(argparse.Namespace(piece=29, dir=os.path.join(d, "art"), stock=stock_root))
            finally:
                sys.stdout = so
        art = compile_art(Stock(stock_root), d, m["variants"][0]["art"], 29, "U6")
        src = Stock(stock_root).sprite_records(set(art["keys"]))
        surf = lambda p: sprite_encode.block_to_surface(qfs.decode_record(p)[1])[0]   # noqa: E731
        same = all(surf(art["pix"][k]) == surf(src[k][0]) for k in art["keys"])
        check(same and len(os.listdir(os.path.join(d, "art"))) == len(art["frames"]),
              "U6 export-art -> png_dir re-import: %d frames, decoded pixels identical to the stock frames"
              % len(art["frames"]))

        # U11 (artkit): a frame of ANOTHER size with its registration point in anchors.json, and new art on a
        # frame whose stock record is shared with another frame (the frame gets its own record)
        shared = {}
        for pos, (_, _, g, i, _) in enumerate(art["frames"]):
            shared.setdefault((g, i), []).append(pos)
        twin = next((ps for ps in shared.values() if len(ps) > 1), None)
        big = Image.new("RGBA", (80, 50), (0, 0, 0, 0))
        big.paste(Image.new("RGBA", (70, 30), (0, 200, 0, 255)), (5, 15))
        big.save(os.path.join(d, "art", "z3_r1.png"))
        with open(os.path.join(d, "art", ANCHOR_FILE), "w") as fh:
            json.dump({"z3_r1.png": [8, 31]}, fh)
        if twin:
            Image.open(os.path.join(d, "art", frame_png_name(twin[1]))).convert("RGBA").transpose(
                Image.FLIP_LEFT_RIGHT).save(os.path.join(d, "art", frame_png_name(twin[1])))
        art2 = compile_art(Stock(stock_root), d, m["variants"][0]["art"], 29, "U11")
        k13 = art2["pos_keys"][13]
        a13 = struct.unpack("<4h", art2["anchor"][k13])
        ok_size = sprite_size(art2["pix"][k13]) == (80, 50) and a13 == (8, 31, 72, 19) \
            and qfs.record_header(art2["pix"][k13])["d2"] == 80
        ok_split = (twin is None) or (art2["pos_keys"][twin[0]] != art2["pos_keys"][twin[1]]
                                      and len(art2["keys"]) == len(art["keys"]) + 1)
        files_u11, _, _ = merge(Stock(stock_root), [(d, m)])
        check(ok_size and ok_split,
              "U11 80x50 frame + anchors.json -> record 80x50, anchor %r; shared-record split %s"
              % (a13, "checked on frames %r" % (twin,) if twin else "not exercised (road 29 shares no record)"))

        # U12 (artkit): art.first_pass clears / sets the frame table's first-pass draw bit (header +0x12, 0x80)
        m12 = dict(m["variants"][0]["art"])
        fp = {}
        for val in (False, True):
            a12 = compile_art(Stock(stock_root), d, dict(m12, first_pass=val), 29, "U12")
            fp[val] = struct.unpack_from("<I", a12["cs"], DRAW_FLAGS_OFF)[0]
        check(not fp[False] & FIRST_PASS and fp[True] & FIRST_PASS and art2.get("warnings"),
              "U12 first_pass false -> flags 0x%X, true -> 0x%X; taller frames with the bit kept warn: %s"
              % (fp[False], fp[True], (art2.get("warnings") or ["NO WARNING"])[0][:70]))

        # U1/U2/U4: round trips on a hard-linked copy of the stock tree, both modes
        for mode in ("overlay", "direct"):
            t = os.path.join(tmp, "tree_" + mode)
            with open(os.devnull, "w") as dn:
                so = sys.stdout
                sys.stdout = dn
                try:
                    link_game(stock_root, t)
                finally:
                    sys.stdout = so
            before = tree_hashes(t)
            install(A, t, mode)
            install(B, t, mode)
            mid = tree_hashes(t)
            apps_changed = sorted(k for k in mid if k.startswith("Apps/") and mid[k] != before.get(k))
            if mode == "overlay":
                check(not apps_changed, "U1 overlay: nothing under Apps changed after installing both")
            else:
                check(len(apps_changed) > 0, "direct: %d file(s) under Apps written" % len(apps_changed))
            # U4: id collision refused, tree unchanged
            c = os.path.join(tmp, "clash_" + mode)
            shutil.copytree(A, c)
            m = load_manifest(c)
            m["name"] = "clash"
            with open(os.path.join(c, "manifest.json"), "w") as fh:
                json.dump(m, fh)
            try:
                install(c, t, mode)
                check(False, "U4 %s: a second package with id 20029 is refused" % mode)
            except NetpackError as e:
                now = tree_hashes(t)
                check(now == mid, "U4 %s: id clash refused (%s), tree unchanged%s"
                      % (mode, str(e)[:60], "" if now == mid else " DIFF %s" % first_diffs(mid, now)))
            uninstall("example_reskin", t)
            uninstall("example_blue_road", t)
            after = tree_hashes(t)
            diff = sorted(set(before) ^ set(after)) + sorted(k for k in before if k in after and before[k] != after[k])
            check(not diff, "U1 %s: tree byte-identical after install A, B, uninstall B, A (%d files)%s"
                  % (mode, len(before), (" diff %s" % diff[:4]) if diff else ""))
            check(not os.path.exists(os.path.join(t, "mods")), "U1 %s: mods\\ removed with the last package" % mode)
        check(all(sha(rd(os.path.join(stock_root, r))) == h for r, h in stock_ref.items()),
              "U2 the %d stock files the packages replace are unchanged in the hard-link source" % len(stock_ref))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("netpack selftest: %d failure(s)" % len(fails))
    return 1 if fails else 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("new")
    s.add_argument("dir")
    s.add_argument("--name")
    s.add_argument("--author")
    s.add_argument("--id", type=int, default=20100)
    s.add_argument("--base", type=int, default=29)
    s.add_argument("--stock")
    s = sub.add_parser("validate")
    s.add_argument("pack")
    s.add_argument("--stock")
    s.add_argument("--tree", help="also merge with the packages installed in this tree")
    s = sub.add_parser("build")
    s.add_argument("pack")
    s.add_argument("--out", required=True)
    s.add_argument("--stock")
    s = sub.add_parser("install")
    s.add_argument("pack")
    s.add_argument("--tree", required=True)
    s.add_argument("--mode", choices=("overlay", "direct"))
    s.add_argument("--allow-tree", action="store_true")
    s = sub.add_parser("remanifest")                    # task lmlang: manifest-only update, one rebuild
    s.add_argument("packs", nargs="+")
    s.add_argument("--tree", required=True)
    s.add_argument("--allow-tree", action="store_true")
    s = sub.add_parser("uninstall")
    s.add_argument("name")
    s.add_argument("--tree", required=True)
    s.add_argument("--allow-tree", action="store_true")
    s = sub.add_parser("list")
    s.add_argument("--tree", required=True)
    s = sub.add_parser("export-art")
    s.add_argument("piece", type=int)
    s.add_argument("dir")
    s.add_argument("--stock")
    s = sub.add_parser("selftest")
    s.add_argument("--stock")
    a = ap.parse_args(argv[1:])
    try:
        return {"new": cmd_new, "validate": cmd_validate, "build": cmd_build, "install": cmd_install, "remanifest": cmd_remanifest,
                "uninstall": cmd_uninstall, "list": cmd_list, "export-art": cmd_export_art,
                "selftest": cmd_selftest}[a.cmd](a)
    except NetpackError as e:
        print("netpack: %s" % e, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
