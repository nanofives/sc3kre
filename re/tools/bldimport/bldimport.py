#!/usr/bin/env python3
r"""bldimport.py - task bldrender (2026-11-18): 3D models (OBJ) become zoned buildings that grow next to stock ones.

One command from a folder of models with a models.json (the classifier page's format, sc3models 1):

  py -3.12 re/tools/bldimport/bldimport.py build   <folder> --game <game folder>   render (cached) + pack + install
  py -3.12 re/tools/bldimport/bldimport.py render  <folder>                        frames + preview sheets only
  py -3.12 re/tools/bldimport/bldimport.py pack    <folder> --game <g> [--out DIR] install (or write to DIR only)
  py -3.12 re/tools/bldimport/bldimport.py restore --game <g>                      take the buildings out again
  py -3.12 re/tools/bldimport/bldimport.py list    <folder> --game <g>              what each entry would become
  py -3.12 re/tools/bldimport/bldimport.py calibrate --game <g>                    ground diamond vs stock frames
  py -3.12 re/tools/bldimport/bldimport.py preview <folder> --game <g> --out x.jpg  models next to stock buildings
  py -3.12 re/tools/bldimport/bldimport.py scan    <folder>                        models.json entries for .bld files
  py -3.12 re/tools/bldimport/bldimport.py landmarks <folder> [--files F..] [--description T]  all of them landmarks

Building Architect .bld files (task bldfile, 2026-11-18c) go in the same folder as the models. A .bld with no
models.json entry gets defaults (name, lot and class from the file, bldfile.suggest_class; enabled only when the
file's category is a house, shop or factory). Frames come from bldfile.frames(): the player's BAT.DAT frames when
BAT.DAT holds the same building (all four views), else the file's 200x200 preview (slot 0, mirrored for slots 1
and 3). Per-entry option `x_bld: {"art": "auto" | "bat" | "preview"}`. Format: re/analysis/BLD_FORMAT.md.

Render style per entry: `x_bldrender: {"style": "stock" | "stock_sharp" | "clean"}` (bldrender.STYLES, task
bldlook). OBJ models: unset = $SC3BLD_STYLE, else bldrender.DEFAULT_STYLE. .bld preview art: unset = the BA's own
BAT.DAT look (bldfile.BA_LOOK), a named style applies its zoom-4 and palette steps. Part of the render cache key.

What one enabled growable entry becomes (re/analysis/BUILDING_ART.md 6; recipe of BUILDING_PICK.md 6 C, the same
containers as re/tools/batgrow.py, which is proven in game):

  frames       20 frames rendered by bldrender.py (5 zooms x 4 rotation slots, zoom 4 drawn natively, scale byte 0)
  pixels       20 type-0 records (RGB565, key 0xF81F) + 20 type-1 anchors {0, T, w, h - T}, keys
               (GROUP, id << 16 | frame), in a new container mods\netmod\overlay\Apps\Res\Sprites\B1D10001_bldimport.DAT
  frame table  the class base building's 0x6300 table header, 20 entries (frame k -> (GROUP, id << 16 | k), flag 0),
               key {0x6300, GROUP, id}, in the overlay CSAttrib_Korea.IXF
  exemplar     the base building's TKB1 (same class prop 0x65, same lot size prop 0x66) re-keyed {0x207EDC0E, 0x57E,
               id}: prop 0x67 -> the frame table, prop 0x6D -> the name, prop 0x64 = the name. Overlay
               OccupantAttribs_Korea.IXF ([OccAttribCache] Entry5)
  name         {0x2026960B, 0xA1096A4F, id} in every overlay Res\Text\<lang>\SC3StringsNetpack.IXF. Per language
               (task bricklane 2026-12-07): models.json "names": {"es": .., "de": .., ...} (NAME_LANGS), a missing
               code takes "name". The Spanish one goes to the ENGLISH folder's twin overlay\langtwin\es\Apps\Res\
               Text\ENGLISH\SC3StringsNetpack.IXF (sc3netmod LANGTWIN serves it on a Spanish install), written
               whenever that twin exists or an entry has "es". This record is where the game, the query dialog and
               the Styles editor read a building's name (SIMUI attrib manager GetName, sc3resize_stylesets.c)
  family line  "Key: 1406,545184782,<id>,<weight>   <name>" first in every family the class grows from
               (batgrow.class_table), BuildingCount raised

Airports and seaports (task airsea, 2026-11-19): `"kind": "airport"` / `"kind": "seaport"` entries grow in airport and
seaport zones (re/analysis/PORT_PICK.md). The target is the family of one rule of SC3ZoneLayer.ini [ZoneDeveloperRules]
instead of a lot class (PORTS below): airport = the airpark rule 0x2207D9EE (family 3), 1x1 only, stats of the first
plain 1x1 building member (Parked Airplane 231); seaport = the dockyard rule 0xE2D3FD92 (family 27), 1x1 or 2x2, stats
of the first member of that size with attrib flag 0x100 clear (Seaport Crane 224, Loading Bay 240). "class" is not
used for them (the exemplar keeps the base's LandUse 12310 / 12330). The airpark's AddFamily (SIMRCI 0x10003022)
pushes each family pair once and ignores the Key weight, so an airport entry's weight is written as that many Key
lines of weight 1 (at most PORT_MAX_COPIES); the dockyard's (0x1002bfec) honours the weight like the RCI rules.

Landmarks (task plop, 2026-11-19): `"kind": "landmark"` entries become new landmarks in the stock landmark dialog
("Elige un Edificio Destacado"), placed with the game's own tool (re/analysis/PLOPPABLES.md). The dialog lists every
occupant exemplar whose type IsA 18000 (SIMADV 0x10008ef2, CitySim.ini [AgentTypeHierarchy]), so a landmark is data
only. It is written the way Maxis shipped its landmark packs, as a plugin the game loads by itself (SIMINIT
cISC3PluginBuildingMgr, sc3plugin.py): Apps\PlugIn\bldimport\bldimport.pin + bldimport.dat, which holds the
exemplar {0x207EDC0E, LM_GROUP, id} (stats of the first stock landmark of that lot, by id: LANDMARK below; prop 0x65 =
18000 "Landmarks"), its name {0x2026960B, LM_TEXT_GROUP, id}, the line under the name in the dialog (prop 0x7C,
{0x2026960B, LM_DESC_GROUP, id}: the entry's "description", else its name; a stock landmark's says where it stands),
the frame table {0x6300, LM_CS_GROUP, id} and the 40 pixel / anchor records (GROUP, id << 16 | frame). No overlay file
and no road mod are needed for a landmark: it works in a stock game. Lots 1x1 to 5x5, weight not used.

Non-square landmarks and rewards (task lotshape, 2026-11-20, re/analysis/LOT_SHAPES.md 8): "lot": [w, d] with w and d
from 1 to 5 each. prop 0x66 = (w, the base's height, d) = (SizeInCellsX, height, SizeInCellsZ); stats of the stock base
of the longer side (the square the lot fits in); the frames are drawn for the w x d lot (bldrender: slots 0 and 2 are
w x d, 1 and 3 d x w, anchor at the lot's left vertex). The game places, saves, moves and bulldozes such a building as
it is, but draws it whole only with sc3perf's LOTRECT patch (mods page row "Non-square buildings"); without it the
sprite is registered as w x w. Ports stay square. Civic looks take any lot since task civlot (below).

Non-square growables (task lotgrowb, 2026-11-24, re/analysis/LOT_SHAPES.md 11): "lot": [w, d] = 1x2, 2x3 or 3x4 (short
side first: the zone developer never turns a growable, so the long side runs along z; LOTRECT orders the art against
its neighbours when the sides differ by one). Stats of the class's d x d base, prop 0x66 = (w, h, d), frames for the
w x d lot as for a landmark. The stock zone developer lays out squares only: they grow with sc3simrun LOTGROW (mods page
row "Non-square zoned buildings") and LOTRECT on. The family line goes only in families no fixed-layout rule uses
(FIXED_FAMILIES); classes 3500 and 3700 reach a generic rule only through a family a fixed rule shares (10, 16), so
those get a copy family (COPY_FAMILIES: 38100, 38116 = the family's members now + ours) and the generic rule's
[ZoneDeveloperRules] rows point at the copy (overlay SYS.PAK). Run bat_growables.ps1 / netpack before bldimport, as for
any family line: a later edit of family 10 or 16 does not reach the copy until bldimport runs again. Without the mods a
saved one comes back as a square stock building of its class on its first w x w cells, the rest empty zoned land
(measured).

Civic looks and new rewards (task civmod, 2026-11-19, re/analysis/CIVIC_REWARD.md): two more plugin kinds (exemplar,
name, line under the name, frame table, pixels as for a landmark). Civic looks go into bldimport.pin / .dat, rewards into
their own plugin Apps\PlugIn\bldimport_rewards (bldimport_rewards.pin / .dat), so sc3mods_patch -Restore can move the
rewards out of PlugIn for the stock game. sc3resize (CIVVAR / NEWREWARD) makes them reachable in game, the mods loader
(sc3mods.dll) declares the reward types. The .ini files below are read only by those two, never by the game.
  "kind": "civic"   a second look for a stock civic button. models.json fields:
                      base         the button: police, jail, fire, hospital, school, college, library, museum, small_park,
                                   big_park, zoo, baseball, playground, pond, fountain, bus_stop, train_station (CIVIC)
                      lot          optional, default the base's lot (police 3x3, library 2x2, small_park 1x1, ...).
                                   Task civlot (2026-11-23): any lot 1x1 to 5x5 or [w, d] (1..5 each), as landmarks;
                                   the look keeps the base's type, coverage radius and price on it. A [w, d] with
                                   w > d is stored turned a quarter (lot d x w, model turned 90 degrees): a saved look
                                   whose key is gone comes back as an X x X exemplar of its type (SIMINIT 0x1000cb3d),
                                   which must fit inside the lot.
                      description  optional: the line under the name; else the base's own
                    The exemplar is the base's own (same type id, coverage, price, prop 0x65 kept). Each press of the
                    stock button builds the next look: the stock building, then the civic entries of that base in
                    models.json order, then the stock one again. Written to bldimport_civic.ini [Variants] / [Names].
                    Without the plugin a placed look comes back as the stock building of its type (measured) when
                    it is on the stock lot; on another lot it comes back as an empty lot (civlot).
  "kind": "reward"  a new entry of Rewards and Opportunities. models.json fields:
                      lot          1x1 to 5x5, or [w, d] (task lotshape); stats of the first stock reward of that
                                   lot (REWARD), of the longer side for [w, d]
                      population   whole number, default 20000: unlocked once the city has that many people
                      year         whole number, default 0 (any year)
                      description  optional: the line under the name; else the name
                      name         may not hold ; = or line breaks (it goes into the reward row)
                    Its type id = its id (38000-38999, the ids.json block; 38xxx is free in every SYS.PAK ini). Written
                    to bldimport_rewards.ini [REWARD_BUILDINGS] (<type>=<name> ;<population>;<year>;0;0, the stock row
                    format, read with the game's own ini class) and bldimport_types.ini ([AgentTypes] /
                    [AgentTypeHierarchy], the base reward type's CitySim.ini rows with our type): a placed reward of an
                    undeclared type stops the game while the city loads. The loader declares them whenever it runs, mods
                    on or off (owner call "Loader declares"). The bare stock exe does not: sc3mods_patch -Restore moves
                    the rewards plugin to Apps\sc3mods_off\PlugIn, a normal patch run moves it back. `restore` (both
                    plugins gone) loads such a city safely, with empty lots.

Ids 38000-38999, kept per model file in <folder>\sc3build\ids.json so a saved city keeps finding its buildings.
Needs the sc3mods road mod (sc3netmod) installed: the files go into mods\netmod\overlay like bat_growables.ps1's.
Re-runnable: each run first puts back the files it wrote last time (state.json + backups), then installs again; a
record or family line of this tool's ids found in a file that changed since (another tool rewrote it) is replaced,
not duplicated. Run it after bat_growables.ps1 when you use both.
"""
import argparse
import hashlib
import json
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, TOOLS)
sys.path.insert(0, os.path.join(TOOLS, "netmod"))

import batgrow as BG          # noqa: E402  IXF / TKB1 helpers, class table, Game
import bldrender as R         # noqa: E402
import bldfile as BF          # noqa: E402  .bld reader + frames (task bldfile)
import bldprops as BP         # noqa: E402  the game's BA props on the free lot (task objprops)

GROUP = 0xB1D10001                       # frame tables + pixels of this tool (no stock or tool container uses it)
ID_FIRST, ID_LAST = 38000, 38999         # brief 2026-11-18b; 36xxx tests/slots, 37xxx BAT conversions
PIX_DAT = "Apps/Res/Sprites/B1D10001_bldimport.DAT"
STATE_DIR = "mods/netmod/bldimport"
BUILD_DIR = "sc3build"
OVL, OCC_KOREA, CS_KOREA, BUILDFAM, NAMES = BG.OVL, BG.OCC_KOREA, BG.CS_KOREA, BG.BUILDFAM, BG.NAMES
BLD_TYPE, BLD_GROUP, CS_TYPE = BG.BLD_TYPE, BG.BLD_GROUP, BG.CS_TYPE
TEXT_TYPE, TEXT_GROUP, FAM_TYPE, FAM_GROUP = BG.TEXT_TYPE, BG.TEXT_GROUP, BG.FAM_TYPE, BG.FAM_GROUP
CELL_M = 16.0                            # metres per lot cell (classifier page convention; BUILDING_ART.md 7)
FRAMES = 20
# task airsea: kind -> the [ZoneDeveloperRules] rule whose families an entry joins (re/analysis/PORT_PICK.md)
#   rule     rule CLSID in SC3ZoneLayer.ini; its families with this LandUse get the Key line
#   sizes    lot sizes the rule can grow: airpark filler list = SizeInCellsX 1 only (SIMRCI 0x10003022); dockyard
#            draws any size that fits its rect (0x1002c12a), stock members are 1x1 and 2x2
#   filler   base = a member with attrib flag 0x100 set (True) / clear (False) / either (None)
#   copies   True = the rule ignores the Key weight: write `weight` lines of weight 1 instead
PORTS = {
    "airport": {"rule": 0x2207D9EE, "landuse": 12310, "sizes": (1,), "filler": None, "copies": True,
                "label": "Airport (airpark filler)"},
    "seaport": {"rule": 0xE2D3FD92, "landuse": 12330, "sizes": (1, 2), "filler": False, "copies": False,
                "label": "Seaport (dockyard)"},
}
PORT_MAX_COPIES = 20
# task plop: a landmark joins the stock landmark dialog (every exemplar whose type IsA 18000); stats of the first stock
# exemplar by id with a type in `types`, a square footprint of that size, a 0x6300 frame table and a name key
LANDMARK = {"landuse": 18000, "types": (18000, 18999), "sizes": (1, 2, 3, 4, 5), "label": "Landmark"}
LM_GROUP, LM_CS_GROUP, LM_TEXT_GROUP, LM_DESC_GROUP = 0xB1D10002, 0xB1D10003, 0xB1D10004, 0xB1D10005
PLUGIN_NAME = "bldimport"
PLUGIN_DIR = "Apps/PlugIn/" + PLUGIN_NAME + "/"
LM_PIN, LM_DAT = PLUGIN_DIR + PLUGIN_NAME + ".pin", PLUGIN_DIR + PLUGIN_NAME + ".dat"
# task civmod (2026-11-19): civic looks and new rewards, also plugin kinds (re/analysis/CIVIC_REWARD.md 3). The two
# files below are read by sc3resize (sc3resize_civic.c); the game's plugin scan reads only *.pin and sprite *.DAT.
CIVIC_INI = PLUGIN_DIR + "bldimport_civic.ini"
# rewards are a plugin of their own (owner call 2026-11-19 "Loader declares"): a placed reward of an undeclared type stops
# the game on load, so sc3mods_patch -Restore takes this one folder out of Apps\PlugIn and the bare stock exe never sees
# a reward exemplar. The type declarations are made by the loader (sc3mods.dll) from TYPES_INI.
RW_PLUGIN_NAME = "bldimport_rewards"
RW_DIR = "Apps/PlugIn/" + RW_PLUGIN_NAME + "/"
RW_PIN, RW_DAT = RW_DIR + RW_PLUGIN_NAME + ".pin", RW_DIR + RW_PLUGIN_NAME + ".dat"
REWARD_INI = RW_DIR + "bldimport_rewards.ini"
TYPES_INI = RW_DIR + "bldimport_types.ini"   # the reward types' [AgentTypes] / [AgentTypeHierarchy] rows
PLUGIN_KINDS = ("landmark", "civic", "reward")
# task lmimport (round 2026-12-01): per-landmark data for the mods, read by sc3resize LMLOCK (lock=) and LMSEL (volume=)
# with GetPrivateProfileString: one section per landmark, [0x<group>,0x<instance>] of its exemplar (type 0x207EDC0E).
# Written only when a landmark has a milestone, so an install without one writes the same files as before.
LANDMARK_INI = PLUGIN_DIR + "bldimport_landmarks.ini"
# models.json "milestone" of a landmark = lmlock's rule syntax (re/sessions/STATUS_lmlock.md "rule syntax"): empty =
# the class default, "none" = never locked, else "<measure> <number>, ..." (each holds when the measure is >= the
# number, crime and pollution when <=, all must hold) or "built <type id> <count>". Ranges: rating and pollution 0..100,
# crime and landvalue 0..255 (the game's graphs, lmlock 2026-12-01)
MILESTONE_MEASURES = ("pop", "year", "funds", "rating", "eq", "le", "rewards", "landmarks", "crime", "pollution", "landvalue")
MILESTONE_RANGE = {"rating": 100, "pollution": 100, "crime": 255, "landvalue": 255}
MILESTONE_MAX = 2147483647
# models.json "size_class" of a landmark (1..5): lmselect's volume class set by hand, written as volume=class:N. Missing:
# the mod measures the installed frames itself (re/sessions/STATUS_lmselect.md).
SIZE_CLASSES = (1, 2, 3, 4, 5)
# task lmbuff (round 2026-12-01b): models.json "buff" of a landmark = its purpose for sc3resize LMBUFF, written as
# buff=<category>. Missing: the mod's table for stock and Maxis-pack keys, else monument. none: no effect.
BUFF_CATEGORIES = ("worship", "government", "culture", "tower", "business", "palace", "monument", "square", "venue", "none")
# prop 0x66 middle value = cISC3OccupantAttrib::SizeInCellsY, the height in cells of 16 m (lmselect: SIMGEOM 0x1002286f,
# getter 0x10022863; read for the bounds' y and a marker sprite over the roof only, footprint / placement / picking use
# X and Z). A landmark gets its model's own: ceil(height / 16 m), 1..255 (a byte getter). A .bld keeps the base's.
HEIGHT_CELL_M, HEIGHT_MAX = 16.0, 255
# civic "base" -> the exemplar instance (group 0x57E) the stock button builds: the 17 plain commands of SIMGEOM's command
# factory 0x1000a896 (CIVIC_REWARD.md 1). Marina, subway and rail-to-subway use other tools: not offered.
CIVIC = {"police": 0xD2, "jail": 0x1F41, "fire": 0xD3, "hospital": 0xD1, "school": 0x1F94, "college": 0xD6,
         "library": 0xF5, "museum": 0xD4, "small_park": 0xD, "big_park": 0xD5, "zoo": 0xDA, "baseball": 0xD7,
         "playground": 0x234B, "pond": 0x234C, "fountain": 0x234E, "bus_stop": 0x1F96, "train_station": 0xED}
# task lotshape: 5x5 for landmarks and rewards: the first stock 5x5 landmark by id is 9500 (San Francisco City Hall,
# type 18044). Rewards skip a base whose type's [AgentTypeHierarchy] parent is in no_parent: the first 5x5 reward by id is
# 8023 Defense Contractor, type 11001 under 11000 "Military", and a new reward's type takes its base's parent
# (agent_type_rows), so 5x5 rewards take 8046 Country Club (type 14370 under 14300 "RecreationEntertainment"); the 5x5
# rewards before it by id (8009 Geyser Park, 8018 Space Port, 8020 Stadium) have 0x6301 frame tables. No base of the sizes 1x1 to 4x4 has a Military parent (Historic Statue 14100, Mayor's House 10001,
# City Hall 10001, Stock Exchange 1000), so those keep their bases. The stock game has 102 5x5 exemplars, none non-square.
# reward: stats of the first stock exemplar by id whose type is a [REWARD_BUILDINGS] row of Advisor-CityPlanner.ini, with
# a square lot of that size, a plain 0x6300 frame table and a name key, the 4-piece tool's instances left out (their
# tool is not the plain one). Its own type id = its id (ID_FIRST..ID_LAST): the City Planner keys rewards by type
# (SIMADV FUN_100089e7, the exemplar is the first one of that type), and sc3resize unlocks and moves types in that
# block. Population / year: the row's columns 1 and 2, petition 0 and own-rule 0 (the plain population + year rule).
REWARD = {"sizes": (1, 2, 3, 4, 5), "label": "Reward", "population": 20000, "year": 0,
          "four_piece": set(range(0x1F5D, 0x1F61)) | set(range(0x1F8B, 0x1F8F)) | set(range(0x1F98, 0x1F9C)),
          "no_parent": ("11000",)}


class ImportError_(Exception):
    pass


# =================================================================== models.json

def is_bld(f):
    return f.lower().endswith(".bld")


def bld_entry(folder, f):
    """Default models.json entry for a .bld file (what `scan` writes and what an unlisted .bld gets)."""
    try:
        b = BF.read_bld(os.path.join(folder, f))
    except (BF.BldError, OSError, struct.error) as e:
        return {"file": f, "kind": "growable", "enabled": False, "x_bld": {"error": str(e)}}
    cls = BF.suggest_class(b)
    cat = "0x%X" % b["category"] if b["category"] is not None else None
    e = {"file": f, "name": b["name"], "kind": "growable", "lot": [b["lot"], b["lot"]], "weight": 1,
         "enabled": cls is not None, "x_bld": {"art": "auto", "architect": b["architect"], "category": cat}}
    if cls is not None:
        e["class"] = cls
    return e


def read_models(folder, with_bld=True):
    """models.json entries, plus a default entry for every .bld in the folder that has none."""
    p = os.path.join(folder, "models.json")
    blds = sorted(n for n in os.listdir(folder) if is_bld(n)) if with_bld and os.path.isdir(folder) else []
    if not os.path.isfile(p):
        if blds:
            return [bld_entry(folder, f) for f in blds]
        raise ImportError_("%s has no models.json (make one with classifier.html)" % folder)
    j = json.load(open(p, encoding="utf-8"))
    if j.get("sc3models") != 1:
        raise ImportError_("models.json: sc3models is %r, this tool reads version 1" % j.get("sc3models"))
    models = j.get("models", [])
    have = {m.get("file") for m in models}
    return models + [bld_entry(folder, f) for f in blds if f not in have]


def ids_for(folder, models):
    """file -> id, stable: ids.json keeps every id ever given (a removed model's id is not reused)."""
    p = os.path.join(folder, BUILD_DIR, "ids.json")
    ids = json.load(open(p, encoding="utf-8")) if os.path.isfile(p) else {}
    used = set(ids.values())
    changed = False
    for m in models:
        f = m.get("file")
        if f and f not in ids:
            nid = next((k for k in range(ID_FIRST, ID_LAST + 1) if k not in used), None)
            if nid is None:
                raise ImportError_("no free id left in %d-%d" % (ID_FIRST, ID_LAST))
            ids[f] = nid
            used.add(nid)
            changed = True
    if changed:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as fh:
            json.dump(ids, fh, indent=1, sort_keys=True)
    return ids


RECT_KINDS = ("landmark", "reward", "civic")   # task lotshape: the kinds that may have a w x d lot, and 5x5 (civic: civlot)
RECT_MAX = 5
# task lmbig (round 2026-12-01 round 2, re/analysis/LOT_SHAPES.md 13): landmarks and rewards on lots above 5 cells a side,
# up to BIG_MAX each (w x d, non-square allowed). The stock game has 5 loading placeholders (SIMSPR 0x10005b42) and reads
# past them for a side above 5, so prop 0x66 keeps an s x s core (s = min(5, w, d)) that a game without sc3perf LOTBIG
# places safely, and the true lot goes in BIG_PROP = (w, d), before the exemplar's end token {1, uint32, 1} (GZResourceD
# 0x10004698 stops reading there). A lot up to 5x5 is written exactly as before (no BIG_PROP).
BIG_KINDS = ("landmark", "reward")
BIG_MAX = 12
BIG_PROP = 0x5A3C0066
# task lotgrowb (round 2026-11-24d, re/analysis/LOT_SHAPES.md 11): growables on a w x d lot. sc3simrun LOTGROW makes the
# generic zone developer rules place them; the zone developer never turns a growable, so the long side runs along z
# (w < d), and LOTRECT orders the art against its neighbours only when the sides differ by one (8.3).
GROW_RECT = ((1, 2), (2, 3), (3, 4))
# families a fixed-layout rule also draws from (row houses 1, large lot 10, L blocks 16 28 29 30, farm 25): a w x d
# member there would be laid out as a square, so it never goes in them
FIXED_FAMILIES = (1, 10, 16, 25, 28, 29, 30)
# 3500 and 3700 reach a generic rule only through a family a fixed rule shares: a copy of that family (stock members +
# ours) takes its place in the generic rule's [ZoneDeveloperRules] rows (SC3ZoneLayer.ini, overlay SYS.PAK)
COPY_FAMILIES = {10: (38100, ("2,0xa22653c0", "3,0xa22653c0")), 16: (38116, ("2,0x222c9d00", "3,0x222c9d00"))}
COPY_IDS = {v[0]: k for k, v in COPY_FAMILIES.items()}
SYSPAK = "Apps/Sys/SYS.PAK"


def civic_turn(kind, n):
    """Task civlot: a civic look on a w x d lot with w > d is stored turned a quarter (lot d x w, the model turned 90
    degrees, sc3slot groups s -> s - 1): a saved look whose key is gone comes back as an X x X exemplar of its type
    (SIMGEOM 0x100038a8 -> SIMINIT 0x1000cb3d), so X must be the short side or the stock station overlaps the neighbours."""
    return kind == "civic" and isinstance(n, (tuple, list)) and n[0] > n[1]


def turned_model(m):
    """The entry turned a quarter (civic_turn): rotate_deg + 90 and the render marker _quarter (render_key, render_one)."""
    return dict(m, rotate_deg=m.get("rotate_deg", 0) + 90, _quarter=1)


def lot_of(m, rect=False, grow=False, big=False):
    """-> (lot, error). lot = n for a square lot, (w, d) for a non-square one (rect: kinds RECT_KINDS; grow: a growable,
    GROW_RECT only, task lotgrowb; big: kinds BIG_KINDS, sides up to BIG_MAX, task lmbig)."""
    lot = m.get("lot", [1, 1])
    if not (isinstance(lot, list) and len(lot) == 2 and all(isinstance(x, int) for x in lot)):
        return None, "lot %r is not [n, n]" % (lot,)
    if rect and big and not all(1 <= x <= BIG_MAX for x in lot):
        return None, "lot %dx%d: landmarks and rewards are 1 to %d cells on each side" % (lot[0], lot[1], BIG_MAX)
    if rect and not big and not all(1 <= x <= RECT_MAX for x in lot):
        return None, "lot %dx%d: landmarks, rewards and civic looks are 1 to %d cells on each side" % (lot[0], lot[1], RECT_MAX)
    if lot[0] != lot[1]:
        if rect:
            return (lot[0], lot[1]), None
        if grow and tuple(lot) in GROW_RECT:
            return (lot[0], lot[1]), None
        if grow and (lot[1], lot[0]) in GROW_RECT:
            return None, ("lot %dx%d: a non-square growable lists its short side first ([%d, %d]): zone growth places "
                          "it with the long side along z; turn the model with rotate_deg" % (lot[0], lot[1], lot[1], lot[0]))
        if grow:
            return None, "lot %dx%d: non-square growables are 1x2, 2x3 or 3x4 (sides differing by one)" % tuple(lot)
        return None, "lot %dx%d: only square lots grow (every stock base is n x n, batgrow.class_table)" % tuple(lot)
    if not rect and not 1 <= lot[0] <= 4:
        return None, "lot %dx%d: growables are 1x1 to 4x4" % tuple(lot)
    return lot[0], None


def grow_families(fams, n):
    """The families an entry's family line goes in: all of them for a square lot; for a w x d growable the ones only
    generic rules use, a fixed rule's shared family replaced by its copy (COPY_FAMILIES) (task lotgrowb)."""
    if not isinstance(n, (tuple, list)):
        return list(fams)
    return [COPY_FAMILIES[f][0] if f in COPY_FAMILIES else f for f in fams if f not in FIXED_FAMILIES or f in COPY_FAMILIES]


def copy_family_rules(pak, used):
    """SYS.PAK with each used copy family put in place of its source family in the generic rule's
    [ZoneDeveloperRules] rows (SC3ZoneLayer.ini), task lotgrowb. used = the source families (COPY_FAMILIES keys)."""
    import syspak_parse
    names, _, _, recs = syspak_parse.parse(pak)
    lines = [list(r["lines"]) for r in recs]
    i = [k for k, nm in enumerate(names) if nm.lower() == "sc3zonelayer.ini"]
    if len(i) != 1:
        raise ImportError_("SYS.PAK has %d SC3ZoneLayer.ini members" % len(i))
    L = lines[i[0]]
    for src in sorted(used):
        inst, rows = COPY_FAMILIES[src]
        for row in rows:
            hit, sec = 0, None
            for k, ln in enumerate(L):
                s = ln.strip()
                if s.startswith("["):
                    sec = s.lower()
                    continue
                if sec != "[zonedeveloperrules]" or "=" not in s or s.split("=", 1)[0].strip().lower() != row:
                    continue
                key, val = ln.split("=", 1)
                new, c = re.subn(r"(0x81f53d09\s*,\s*0x01f58d3d\s*,\s*)%d\b" % src, r"\g<1>%d" % inst, val, flags=re.I)
                if c != 1:
                    raise ImportError_("SC3ZoneLayer.ini [ZoneDeveloperRules] %s does not list family %d once" % (row, src))
                L[k] = key + "=" + new
                hit += 1
            if hit != 1:
                raise ImportError_("SC3ZoneLayer.ini [ZoneDeveloperRules] has %d rows %s" % (hit, row))
    return syspak_parse.build(names, lines)


def copy_family_text(text, inst, add):
    """A copy of a BUILDFAM family record (its members as they are now) with `add` Key lines first, count raised."""
    mc = re.search(rb"BuildingCount:\s*(\d+)[^\r\n]*\r?\n", text)
    if not mc:
        raise ImportError_("BUILDFAM family has no BuildingCount line (copy %d)" % inst)
    return text[:mc.start()] + b"BuildingCount: %d\r\n" % (int(mc.group(1)) + len(add)) + b"".join(add) + text[mc.end():]


def lot_wd(n):
    """(w, d) of a lot: n or (w, d)."""
    return (n[0], n[1]) if isinstance(n, (tuple, list)) else (n, n)


def lot_base(n):
    """The base size of a lot: n, or the longer side of a w x d lot (task lotshape)."""
    return max(lot_wd(n))


def lot_str(n):
    return "%dx%d" % lot_wd(n)


def lot_big(n):
    """Task lmbig: a lot with a side above RECT_MAX (written with BIG_PROP)."""
    return lot_base(n) > RECT_MAX


def rule_families(pak, fams):
    """-> {rule CLSID: [family, ...]} over every [ZoneDeveloperRules] row of SC3ZoneLayer.ini (SYS.PAK), in row
    order, each family once (task airsea)."""
    import syspak_parse
    names, _, _, recs = syspak_parse.parse(pak)
    i = [k for k, n in enumerate(names) if n.lower() == "sc3zonelayer.ini"]
    if len(i) != 1:
        raise ImportError_("SYS.PAK has %d SC3ZoneLayer.ini members" % len(i))
    sec, out = None, {}
    for ln in recs[i[0]]["lines"]:
        s = ln.strip()
        if s.startswith("["):
            sec = s.lower()
            continue
        if sec != "[zonedeveloperrules]" or "=" not in s or s.startswith(";"):
            continue
        left, right = s.split("=", 1)
        m = re.match(r"\s*\d+\s*,\s*0x([0-9a-f]+)\s*$", left, re.I)
        if not m:
            continue
        lst = out.setdefault(int(m.group(1), 16), [])
        for mm in re.finditer(r"0x81f53d09\s*,\s*0x01f58d3d\s*,\s*(\d+)", right, re.I):
            if int(mm.group(1)) not in lst:
                lst.append(int(mm.group(1)))
    return out


def port_table(game):
    """-> {kind: {"families", "bases" {size: (id, file)}, "landuse", "copies", "label"}} for PORTS (task airsea).
    Families: the rule's families whose LandUse is the kind's. Base per size: the first member, in family order, of
    type 0x207EDC0E with a plain 0x6300 frame table, a name key, prop 0x65 == the LandUse, a square footprint of that
    size and the kind's filler flag (prop 0xCA & 0x100), as batgrow.class_table picks lot-class bases."""
    fams = BG.family_records(game.read(BUILDFAM))
    rules = rule_families(game.read("Apps/Sys/SYS.PAK"), fams)
    bld = BG.stock_buildings(game)
    out = {}
    for kind, pt in PORTS.items():
        fl = [f for f in rules.get(pt["rule"], []) if f in fams and BG.family_landuse(fams[f]) == pt["landuse"]]
        if not fl:
            raise ImportError_("%s: rule 0x%08X has no family with LandUse %d" % (kind, pt["rule"], pt["landuse"]))
        bases = {}
        for f in fl:
            for m in BG.KEY_RE.finditer(fams[f]):
                if int(m.group(1)) != BLD_GROUP or int(m.group(2)) != BLD_TYPE:
                    continue
                bid = int(m.group(3))
                if bid not in bld:
                    continue
                p = bld[bid][1]
                fp, cs, fl_ = BG.tkb1_get(p, 0x66), BG.tkb1_get(p, 0x67), BG.tkb1_get(p, 0xCA)
                if not fp or fp[0] != fp[2] or fp[0] not in pt["sizes"] or fp[0] in bases:
                    continue
                flag = bool(fl_ and fl_[0] & 0x100)
                if not cs or cs[0] != CS_TYPE or (pt["filler"] is not None and flag != pt["filler"]):
                    continue
                if BG.tkb1_get(p, 0x65) != (pt["landuse"],) or BG.tkb1_get(p, 0x6D) is None:
                    continue
                bases[fp[0]] = (bid, bld[bid][0])
        miss = [n for n in pt["sizes"] if n not in bases]
        if miss:
            raise ImportError_("%s: no stock base building for lot %s in families %s" % (
                kind, ", ".join("%dx%d" % (n, n) for n in miss), fl))
        out[kind] = {"families": fl, "bases": dict(sorted(bases.items())), "landuse": pt["landuse"],
                     "copies": pt["copies"], "label": pt["label"]}
    return out


def landmark_table(game):
    """-> {"landmark": {"families": [], "bases" {size: (id, file)}, "landuse", "copies", "label"}} (task plop). Base per
    size: the first stock exemplar by id of type 0x207EDC0E whose prop 0x65 is in LANDMARK["types"], with a square
    footprint of that size, a 0x6300 frame table and a name key."""
    bld = BG.stock_buildings(game)
    lo, hi = LANDMARK["types"]
    bases = {}
    for bid in sorted(bld):
        f, p = bld[bid]
        lu, fp, cs = BG.tkb1_get(p, 0x65), BG.tkb1_get(p, 0x66), BG.tkb1_get(p, 0x67)
        if not lu or not lo <= lu[0] <= hi or not fp or fp[0] != fp[2] or fp[0] not in LANDMARK["sizes"]:
            continue
        if fp[0] in bases or not cs or cs[0] != CS_TYPE or BG.tkb1_get(p, 0x6D) is None:
            continue
        bases[fp[0]] = (bid, f)
    miss = [n for n in LANDMARK["sizes"] if n not in bases]
    if miss:
        raise ImportError_("landmark: no stock base landmark for lot %s" % ", ".join("%dx%d" % (n, n) for n in miss))
    return {"landmark": {"families": [], "bases": dict(sorted(bases.items())), "landuse": LANDMARK["landuse"],
                         "copies": False, "label": LANDMARK["label"]}}


def civic_table(game):
    """-> {"civic:<base>": {"bases" {size: (instance, file)}, "lot", "landuse", "label", ...}} for every CIVIC base (task
    civmod). Task civlot: every lot 1..RECT_MAX takes the button's own exemplar (its type, coverage and price; prop 0x66
    rewritten to the look's lot); "lot" = the stock building's square lot, the default."""
    bld = BG.stock_buildings(game)
    out = {}
    for name, inst in CIVIC.items():
        if inst not in bld:
            raise ImportError_("civic %s: stock exemplar 0x%X not found" % (name, inst))
        f, p = bld[inst]
        fp, lu, cs = BG.tkb1_get(p, 0x66), BG.tkb1_get(p, 0x65), BG.tkb1_get(p, 0x67)
        if not fp or fp[0] != fp[2] or not lu or not cs or cs[0] != CS_TYPE:
            raise ImportError_("civic %s: stock exemplar 0x%X is not a square plain building" % (name, inst))
        out["civic:" + name] = {"families": [], "bases": {s: (inst, f) for s in range(1, RECT_MAX + 1)}, "lot": fp[0],
                                "landuse": lu[0], "copies": False,
                                "label": "Civic look of %s" % BG.tkb1_get(p, 0x64).decode("cp1252")}
    return out


def syspak_sections(game, member):
    """-> {"[section]" (lower case): [(key, value), ...]} of one SYS.PAK ini member, rows in file order."""
    import syspak_parse
    names, _, _, recs = syspak_parse.parse(game.read("Apps/Sys/SYS.PAK"))
    i = [k for k, n in enumerate(names) if n.lower() == member.lower()]
    if len(i) != 1:
        raise ImportError_("SYS.PAK has %d %s members" % (len(i), member))
    sec, out = None, {}
    for ln in recs[i[0]]["lines"]:
        s = ln.strip()
        if s.startswith("["):
            sec = s.lower()
            out.setdefault(sec, [])
        elif sec and "=" in s and not s.startswith(";"):
            k, v = s.split("=", 1)
            out[sec].append((k.strip(), v.strip()))
    return out


def reward_types(game):
    """[REWARD_BUILDINGS] type ids of SYS.PAK's Advisor-CityPlanner.ini, in row order."""
    return [int(k, 0) for k, _ in syspak_sections(game, "Advisor-CityPlanner.ini").get("[reward_buildings]", [])]


def agent_type_rows(game, base_type, nid):
    """-> ([AgentTypes] value, [AgentTypeHierarchy] parent) for a new reward type (task civmod): the base reward type's
    CitySim.ini rows with our own name token. A type that is not declared has no agent type object, and placing it
    faults the City Planner (SIMADV 0x1000b392); sc3resize NEWREWARD passes these rows to the game's own registry
    callbacks right after CitySim.ini's (SC3U cSC3App::LoadRegistry 0x0040bc80 / 0x0040bccb)."""
    cs = syspak_sections(game, "CitySim.ini")
    at = {int(k, 0): v for k, v in cs.get("[agenttypes]", [])}
    hi = {int(k, 0): v for k, v in cs.get("[agenttypehierarchy]", [])}
    if base_type not in at or base_type not in hi:
        raise ImportError_("CitySim.ini has no [AgentTypes] / [AgentTypeHierarchy] row for type %d" % base_type)
    name, _, key = at[base_type].partition(":")
    return ("bldimport%d:%s" % (nid, key)).encode("ascii"), hi[base_type].encode("ascii")


def reward_table(game):
    """-> {"reward": {"bases" {size: (id, file)}, ...}} (task civmod), the base rule in REWARD above."""
    bld = BG.stock_buildings(game)
    types = set(reward_types(game))
    hier = {int(k, 0): v for k, v in syspak_sections(game, "CitySim.ini").get("[agenttypehierarchy]", [])}
    bases = {}
    for bid in sorted(bld):
        f, p = bld[bid]
        lu, fp, cs = BG.tkb1_get(p, 0x65), BG.tkb1_get(p, 0x66), BG.tkb1_get(p, 0x67)
        if bid in REWARD["four_piece"] or not lu or lu[0] not in types or not fp or fp[0] != fp[2]:
            continue
        if hier.get(lu[0]) in REWARD["no_parent"]:        # task lotshape: not under Military (11000)
            continue
        if fp[0] not in REWARD["sizes"] or fp[0] in bases or not cs or cs[0] != CS_TYPE or BG.tkb1_get(p, 0x6D) is None:
            continue
        bases[fp[0]] = (bid, f)
    miss = [n for n in REWARD["sizes"] if n not in bases]
    if miss:
        raise ImportError_("reward: no stock base reward for lot %s" % ", ".join("%dx%d" % (n, n) for n in miss))
    return {"reward": {"families": [], "bases": dict(sorted(bases.items())), "landuse": None, "copies": False,
                       "label": REWARD["label"]}}


def target_of(e):
    """Key of an entry's target in plan()'s table: the lot class (growable), the kind (airport / seaport / landmark /
    reward) or "civic:<base>"."""
    if e["kind"] == "civic":
        return "civic:" + e["base"]
    return e["kind"] if e["kind"] in PORTS or e["kind"] in PLUGIN_KINDS else e["class"]


def tkb1_set_u32(buf, prop, v):
    """Set a one-value type-3 prop (task plop: prop 0x65 of a landmark copy)."""
    b = bytearray(buf)
    for p, t, n, off, ln in BG.tkb1_props(buf):
        if p == prop:
            if t != 3 or n != 1:
                raise ImportError_("prop 0x%x is not one number" % prop)
            struct.pack_into("<I", b, off, v)
            return bytes(b)
    raise ImportError_("prop 0x%x not present" % prop)


def height_cells(h_m):
    """The model's height in prop 0x66 cells (task lmimport)."""
    return max(1, min(HEIGHT_MAX, math.ceil(h_m / HEIGHT_CELL_M)))


def tkb1_set_height(buf, h):
    """prop 0x66 middle value (SizeInCellsY) -> h (task lmimport)."""
    b = bytearray(buf)
    for p, t, n, off, ln in BG.tkb1_props(buf):
        if p == 0x66:
            if t != 3 or n != 3:
                raise ImportError_("prop 0x66 is not three numbers")
            struct.pack_into("<I", b, off + 4, h)
            return bytes(b)
    raise ImportError_("prop 0x66 not present")


def tkb1_set_biglot(buf, wd):
    """Task lmbig: a lot with a side above RECT_MAX: prop 0x66 -> (s, height, s), s = min(RECT_MAX, w, d) (what a game
    without sc3perf LOTBIG places), and BIG_PROP = (w, d) inserted before the end token {1, uint32 x 1}."""
    s = min(RECT_MAX, wd[0], wd[1])
    b = bytearray(tkb1_set_footprint(buf, (s, s)))
    if BG.tkb1_get(bytes(b), BIG_PROP) is not None:
        raise ImportError_("prop 0x%08X already present" % BIG_PROP)
    term = struct.pack("<IHHI", 1, 3, 1, 0)
    if bytes(b[-12:]) != term:
        raise ImportError_("the exemplar does not end with the end token {1, uint32, 1}")
    b[-12:-12] = struct.pack("<IHH2I", BIG_PROP, 3, 2, wd[0], wd[1])
    return bytes(b)


def tkb1_set_footprint(buf, wd):
    """prop 0x66 (three numbers: SizeInCellsX, height, SizeInCellsZ) -> (w, height, d) (task lotshape)."""
    b = bytearray(buf)
    for p, t, n, off, ln in BG.tkb1_props(buf):
        if p == 0x66:
            if t != 3 or n != 3:
                raise ImportError_("prop 0x66 is not three numbers")
            h = struct.unpack_from("<3I", b, off)[1]
            struct.pack_into("<3I", b, off, wd[0], h, wd[1])
            return bytes(b)
    raise ImportError_("prop 0x66 not present")


def plugin_pin(keys, name=PLUGIN_NAME):
    """The .pin of a plugin (landmarks + civic looks: bldimport; rewards: bldimport_rewards), in the Maxis landmark packs'
    layout (sc3plugin.py). keys: [(id, name bytes)]."""
    nm = name.encode()
    out = (b"[Admin]\r\nEnabled=ON\r\n\r\n[DBSegments]\r\n0x00000001=0x80C381D7;%PluginDirectory%" + nm + b"\\" + nm +
           b".dat\r\n\r\n[SpriteSegments]\r\n" + nm + b"=addon-enabled\r\n\r\n[OccupantKeys]\r\n")
    for nid, name in keys:
        out += b"0x%08X,0x%08X,0x%08X=%d %s\r\n" % (BLD_TYPE, LM_GROUP, nid, nid, name)
    return out


def milestone_rule(v):
    """-> (rule, None) or (None, why). rule: "" (empty: the class default), "none", or the conditions written the
    canonical way (measures lower case, decimal numbers, ", " between them). bldweb.js milestoneRule."""
    if not isinstance(v, str):
        return None, "not text"
    s = v.strip()
    if not s:
        return "", None
    if s.lower() == "none":
        return "none", None
    out = []
    for part in s.split(","):
        w = part.split()
        if not w:
            return None, "an empty condition (two commas in a row, or one at the end)"
        m = w[0].lower()
        if m == "built":
            if len(w) != 3 or not re.fullmatch(r"[0-9]{1,10}|0[xX][0-9a-fA-F]{1,8}", w[1]) or not re.fullmatch(r"[0-9]{1,10}", w[2]):
                return None, "built takes a building type id and a count, as in: built 14600 1"
            t = int(w[1], 16) if w[1][:2].lower() == "0x" else int(w[1])
            if t > MILESTONE_MAX or int(w[2]) > MILESTONE_MAX:
                return None, "a number is larger than %d" % MILESTONE_MAX
            out.append("built %d %d" % (t, int(w[2])))
        elif m in MILESTONE_MEASURES:
            if len(w) != 2 or not re.fullmatch(r"[0-9]{1,10}", w[1]):
                return None, "%s takes one whole number, as in: %s %s" % (m, m, {"rating": "60", "year": "1960"}.get(m, "1000"))
            n = int(w[1])
            top = MILESTONE_RANGE.get(m, MILESTONE_MAX)
            if n > top:
                return None, "%s is 0 to %d" % (m, top) if m in MILESTONE_RANGE else "a number is larger than %d" % top
            out.append("%s %d" % (m, n))
        else:
            return None, "%s is not a measure (pop, year, funds, rating, eq, le, rewards, landmarks, crime, pollution, landvalue, built <type> <count>)" % w[0]
    return ", ".join(out), None


def landmark_ini(rows):
    """bldimport_landmarks.ini (task lmimport): rows [(id, name bytes, rule, size class, buff)] in install order; lock=
    when the rule is set, volume=class:N when the class is, buff= when the purpose is (task lmbuff; its header line only
    then, so an install without one writes the same file as before)."""
    out = (b"; bldimport landmarks (task lmimport), read by sc3resize LMLOCK (lock=) and LMSEL (volume=) with\r\n"
           b"; GetPrivateProfileString. One section per landmark: its exemplar's group,instance (type 0x%08X).\r\n"
           b"; lock= missing: the class default. none: never locked. Else conditions that must all hold.\r\n"
           b"; volume= missing: measured by the mod from the pictures. class:N: size class N set by hand.\r\n" % BLD_TYPE)
    if any(r[4] for r in rows):
        out += b"; buff= (sc3resize LMBUFF) missing: monument. none: no effect. Else the landmark's purpose.\r\n"
    for nid, nm, rule, sc, buff in rows:
        out += b"[0x%08X,0x%08X]\r\n; %s\r\n" % (LM_GROUP, nid, nm)
        if rule:
            out += b"lock=%s\r\n" % rule.encode("ascii")
        if sc:
            out += b"volume=class:%d\r\n" % sc
        if buff:
            out += b"buff=%s\r\n" % buff.encode("ascii")
    return out


def civic_ini(lines, names):
    """bldimport_civic.ini (task civmod): [Variants] <base instance>=<ids in group LM_GROUP, models.json order> and
    [Names] <id>=<name>, read by sc3resize CIVVAR (each press of the stock button: stock look, then each variant)."""
    out = (b"; bldimport civic looks (task civmod), read by sc3resize CIVVAR. Each press of the stock button builds the\r\n"
           b"; next look: the stock building, then these, in order. Variants are instances in group 0x%08X.\r\n"
           b"[Variants]\r\n" % LM_GROUP)
    for b in sorted(lines):
        out += b"0x%08X=%s\r\n" % (b, b",".join(b"0x%08X" % i for i in lines[b]))
    out += b"\r\n[Names]\r\n" + b"".join(b"0x%08X=%s\r\n" % (i, nm) for i, nm in names)
    return out


def opts(m):
    x = m.get("x_bldrender") or {}
    return {"shadow": bool(x.get("shadow", True)), "ground": x.get("ground", "grass"),
            "cell_m": float(x.get("cell_m", CELL_M)), "style": style_name(m)}


def style_name(m):
    """bldrender style of an entry: x_bldrender.style, else $SC3BLD_STYLE, else bldrender.DEFAULT_STYLE (task
    bldlook). Resolved here so the render cache key changes with it."""
    return R.style_of((m.get("x_bldrender") or {}).get("style"))[0]


def bld_style(m):
    """.bld preview art: only a style named in the entry (x_bldrender.style), checked; None = the BA's own BAT.DAT
    look (bldfile.BA_LOOK: zoom 4 doubled, no palette cut). $SC3BLD_STYLE is for bldrender's renders only."""
    s = (m.get("x_bldrender") or {}).get("style")
    return R.style_of(s)[0] if s else None


# =================================================================== render (cached)

def _sha_file(p, h):
    with open(p, "rb") as fh:
        h.update(fh.read())


def model_files(folder, m):
    """The OBJ plus every MTL and texture it names (for the cache key)."""
    obj = os.path.join(folder, m["file"])
    out = [obj]
    if is_bld(m["file"]):
        return out
    for ln in open(obj, encoding="utf-8", errors="replace"):
        p = ln.split()
        if p[:1] == ["mtllib"]:
            for n in p[1:]:
                mp = os.path.join(os.path.dirname(obj), n)
                if os.path.isfile(mp):
                    out.append(mp)
                    for l2 in open(mp, encoding="utf-8", errors="replace"):
                        q = l2.split()
                        if q[:1] and q[0].lower() == "map_kd" and len(q) > 1:
                            tp = os.path.join(os.path.dirname(mp), q[-1])
                            if os.path.isfile(tp):
                                out.append(tp)
    return out


def bld_art(m):
    return (m.get("x_bld") or {}).get("art", "auto")


def render_key(folder, m, n, game=None):
    h = hashlib.sha256()
    for p in model_files(folder, m):
        _sha_file(p, h)
    for p in (os.path.join(HERE, "bldrender.py"), os.path.join(HERE, "bldfile.py")):
        _sha_file(p, h)
    ps = BP.set_of(m) if not is_bld(m["file"]) else None
    if ps is not None and game is not None:                       # task objprops: the props and paint read
        _sha_file(os.path.join(HERE, "bldprops.py"), h)
        lib = BP.Library(game)
        for rel in lib.key_files(ps):
            h.update(rel.encode() + b"\0")
            if game.exists(rel):
                h.update(game.read(rel))
    if is_bld(m["file"]):
        if game is not None and bld_art(m) != "preview" and game.exists(BG.BAT_REL):
            h.update(game.read(BG.BAT_REL))
        side = os.path.join(os.path.dirname(os.path.join(folder, m["file"])), BF.SIDE_NAME)
        if bld_art(m) != "preview" and os.path.isfile(side):        # sc3compat-a: the player's BA render beside it
            _sha_file(side, h)
        h.update(json.dumps([n, bld_art(m), game is not None, bld_style(m)]).encode())
    else:
        h.update(json.dumps([n, m.get("scale", 1.0), m.get("rotate_deg", 0), opts(m)] + (["quarter"] if m.get("_quarter")
                            else []), sort_keys=True).encode())
    return h.hexdigest()


def frame_dir(folder, m):
    return os.path.join(folder, BUILD_DIR, os.path.splitext(m["file"])[0])


def render_one(folder, m, n, force=False, log=print, game=None):
    """-> (frames {(z, r): (image, (L, T))}, info). Cached in sc3build/<stem>/ (PNG + anchors.json + meta.json).
    game: the game folder (batgrow.Game); a .bld entry looks its building up in that game's BAT.DAT."""
    from PIL import Image
    d = frame_dir(folder, m)
    key = render_key(folder, m, n, game)
    meta_p = os.path.join(d, "meta.json")
    if not force and os.path.isfile(meta_p):
        meta = json.load(open(meta_p, encoding="utf-8"))
        if meta.get("key") == key:
            anc = json.load(open(os.path.join(d, "anchors.json"), encoding="utf-8"))
            fr = {}
            for z in range(R.ZOOMS):
                for r in range(R.ROTS):
                    nm = "z%d_r%d.png" % (z, r)
                    fr[(z, r)] = (Image.open(os.path.join(d, nm)).convert("RGBA"), tuple(anc[nm]))
            return fr, meta["info"]
    if is_bld(m["file"]):
        b = BF.read_bld(os.path.join(folder, m["file"]))
        fr, src, where = BF.frames_from(b, game, bld_art(m), style=bld_style(m))
        info = {"bld": True, "art": src, "from": where, "style": bld_style(m) or "ba", "lot": b["lot"], "architect": b["architect"], "ident": "%08X" % b["ident"],
                "grid": b["model"]["grid"], "height": b["model"]["height"]}
        return _cache_frames(d, fr, key, info, n, m), info
    o = opts(m)
    mesh = R.load_obj(os.path.join(folder, m["file"]))
    if m.get("_quarter") and mesh.get("slot") is not None:     # task civlot: turned a quarter, slot r shows view r + 1
        import numpy as np
        mesh = dict(mesh, slot=np.where(mesh["slot"] >= 0, (mesh["slot"] - 1) % 4, mesh["slot"]))
    mt, info = R.place(mesh, n, cell_m=o["cell_m"], scale=float(m.get("scale", 1.0)),
                       rotate_deg=float(m.get("rotate_deg", 0)))
    info["triangles"] = int(len(mesh["tri"]))
    mt, pinfo = BP.add_props(mt, n, m, game)                      # task objprops
    if pinfo is not None:
        info["props"] = pinfo
        if pinfo.get("missing"):
            log("  note: %s: props not in this game's Building Architect library: %s"
                % (m["file"], ", ".join(pinfo["missing"])))
    hm = m.get("height_m")
    if isinstance(hm, (int, float)) and hm > 0 and abs(info["size_m"][1] - hm) > 0.1 * hm:
        log("  note: %s is %.1f m tall after scale, models.json says height_m %.1f (scale wins)"
            % (m["file"], info["size_m"][1], hm))
    if not info["fits"] and isinstance(n, (tuple, list)):     # task lotshape: a w x d lot
        log("  note: %s is %.1f x %.1f m, larger than its %s lot (%.0f x %.0f m): it will overhang the neighbours"
            % (m["file"], info["size_m"][0], info["size_m"][2], lot_str(n), info["lot_m"][0], info["lot_m"][1]))
    elif not info["fits"]:
        log("  note: %s is %.1f x %.1f m, larger than its %dx%d lot (%.0f m): it will overhang the neighbours"
            % (m["file"], info["size_m"][0], info["size_m"][2], n, n, info["lot_m"]))
    info["style"] = o["style"]
    fr = R.render_model(mt, n, ground=None if o["ground"] == "none" else o["ground"], shadows=o["shadow"],
                        style=o["style"])
    return _cache_frames(d, fr, key, info, n, m), info


def _cache_frames(d, fr, key, info, n, m):
    """Write the frames, anchors.json, sheet.png and meta.json into the cache folder d; -> fr."""
    meta_p = os.path.join(d, "meta.json")
    os.makedirs(d, exist_ok=True)
    anc = {}
    for (z, r), (im, LT) in fr.items():
        nm = "z%d_r%d.png" % (z, r)
        im.save(os.path.join(d, nm))
        anc[nm] = list(LT)
    with open(os.path.join(d, "anchors.json"), "w", encoding="utf-8", newline="\n") as fh:
        json.dump(anc, fh, indent=1, sort_keys=True)
    R.sheet(fr, os.path.join(d, "sheet.png"), scale=2)
    with open(meta_p, "w", encoding="utf-8", newline="\n") as fh:
        json.dump({"key": key, "info": info, "lot": n, "file": m["file"]}, fh, indent=1)
    return fr


# =================================================================== validate

# task bricklane 2026-12-07: per-language names. models.json "names": {"es": ..., "de": ...} (codes NAME_LANGS); a
# missing code takes "name". Text folder -> code: FOLDER_LANG. The ENGLISH folder holds Spanish text on a Spanish
# install (netpack.py TWINS): its Spanish name goes to the twin overlay\langtwin\es\Apps\Res\Text\ENGLISH\<NAMES>,
# which sc3netmod LANGTWIN serves there. The twin is written when it exists (netpack wrote one) or when an entry has its
# own "es" name; a new twin starts as a copy of the ENGLISH file, so every other name stays in a Spanish game.
NAME_LANGS = ("en", "es", "de", "fr", "it", "nl", "sv")
FOLDER_LANG = {"ENGLISH": "en", "ENGLISH-UK": "en", "FRENCH": "fr", "GERMAN": "de", "ITALIAN": "it", "DUTCH": "nl",
               "SWEDISH": "sv"}
TWIN_DIRS = {"ENGLISH": ("es", OVL + "langtwin/es/Apps/Res/Text/ENGLISH/")}


def lang_names(v):
    """models.json "names" -> ({code: name}, None) or ({}, why)."""
    if v is None:
        return {}, None
    if not isinstance(v, dict):
        return {}, "names must be an object {language code: name}"
    out = {}
    for k in sorted(v):
        t = v[k]
        if k not in NAME_LANGS:
            return {}, "names: language %r is not one of %s" % (k, ", ".join(NAME_LANGS))
        if not isinstance(t, str) or not t.strip():
            return {}, "names.%s must be a non-empty text" % k
        try:
            t.strip().encode("cp1252")
        except UnicodeEncodeError:
            return {}, "names.%s %r has characters the game's text files cannot hold (cp1252)" % (k, t)
        out[k] = t.strip()
    return out, None


def name_in(e, code):
    """The entry's name in language `code` (None = the folder has no language code: its plain name)."""
    return (e.get("names") or {}).get(code, e["name"]) if code else e["name"]


def plan(folder, game, log=print):
    """-> (entries to install, report lines). game None = render-only checks (no class table)."""
    models = read_models(folder)
    ids = ids_for(folder, models)
    table = BG.class_table(game) if game else None
    ports = port_table(game) if game else None
    civic = civic_table(game) if game else None
    out, rep = [], []
    for m in models:
        f = m.get("file", "?")
        nid = ids.get(f)
        name = (m.get("name") or os.path.splitext(f)[0]).strip()
        why = None
        kind0 = m.get("kind", "growable")
        base = m.get("base")
        if kind0 == "civic" and "lot" not in m and civic and isinstance(base, str) and "civic:" + base in civic:
            m = dict(m, lot=[civic["civic:" + base]["lot"]] * 2)   # civic: the base's lot by default
        n, lot_err = lot_of(m, rect=kind0 in RECT_KINDS, grow=kind0 == "growable", big=kind0 in BIG_KINDS)
        if not lot_err and civic_turn(kind0, n):          # task civlot: the short side first (X <= Z)
            n, m = (n[1], n[0]), turned_model(m)
        if is_bld(f) and os.path.isfile(os.path.join(folder, f)) and not lot_err:
            try:
                bl = BF.read_bld(os.path.join(folder, f))["lot"]
            except (BF.BldError, OSError, struct.error) as e:
                lot_err = "not a readable .bld file (%s)" % e
            else:
                if "lot" in m and n != bl:
                    lot_err = "lot %s in models.json, the .bld file is %dx%d" % (lot_str(n), bl, bl)
                n = bl
        cls = m.get("class")
        w = m.get("weight", 1)
        kind = m.get("kind", "growable")
        port = PORTS.get(kind) if isinstance(kind, str) else None
        lm = kind in PLUGIN_KINDS                     # a plugin building: landmark, civic look or reward (no class)
        pop, year = m.get("population", REWARD["population"]), m.get("year", REWARD["year"])
        if not m.get("enabled", True):
            why = "enabled is false"
        elif kind != "growable" and port is None and not lm:
            why = "kind %r: only growable, airport, seaport, landmark, civic and reward buildings" % (kind,)
        elif kind == "civic" and not (isinstance(base, str) and base in CIVIC):
            why = "civic base %r: one of %s" % (base, ", ".join(sorted(CIVIC)))
        elif kind == "reward" and not (isinstance(pop, int) and 0 <= pop <= 100000000):
            why = "population %r is not a whole number from 0 to 100000000" % (pop,)
        elif kind == "reward" and not (isinstance(year, int) and 0 <= year <= 9999):
            why = "year %r is not a whole number from 0 to 9999 (0 = any year)" % (year,)
        elif kind == "reward" and any(c in name for c in ";=\r\n"):
            why = "reward name %r: the reward row cannot hold ; = or line breaks" % name
        elif not os.path.isfile(os.path.join(folder, f)):
            why = "file not in the folder"
        elif not (f.lower().endswith(".obj") or is_bld(f)):
            why = "only .obj models and .bld files"
        elif cls is None and is_bld(f) and port is None and not lm:
            why = "no class: its category (%s) is not a house, shop or factory, set one in models.json" % (
                (m.get("x_bld") or {}).get("category"))
        elif lot_err:
            why = lot_err
        elif not isinstance(w, int) or not 1 <= w <= 1000:
            why = "weight %r is not a whole number from 1 to 1000" % (w,)
        elif port is not None and port["copies"] and w > PORT_MAX_COPIES:
            why = ("weight %d: an %s's weight is the number of copies in the airpark's list (the rule ignores Key "
                   "weights), at most %d" % (w, kind, PORT_MAX_COPIES))
        elif kind in ("landmark", "reward") and any(x not in LANDMARK["sizes"] and not RECT_MAX < x <= BIG_MAX for x in lot_wd(n)):
            why = "%s lot %s: %ss are %s" % (kind, lot_str(n), kind, ", ".join("%dx%d" % (s, s) for s in LANDMARK["sizes"]))
        elif port is not None and n not in port["sizes"]:
            why = "%s lot %dx%d: the %s grows %s" % (kind, n, n, port["label"].lower(), " and ".join(
                "%dx%d" % (s, s) for s in port["sizes"]))
        elif port is None and not lm and table is not None and cls not in table:
            why = "class %r is not a growable class (%s)" % (cls, ", ".join(map(str, sorted(table))))
        elif port is None and not lm and table is not None and isinstance(n, int) and n not in table[cls]["bases"]:
            why = "class %d has no %dx%d lot (it has %s)" % (cls, n, n, ", ".join(
                "%dx%d" % (s, s) for s in table[cls]["bases"]))
        elif port is None and not lm and table is not None and lot_base(n) not in table[cls]["bases"]:
            why = "class %d has no %dx%d base for a %s lot (a w x d growable takes the stats of the d x d one; it has %s)" % (
                cls, n[1], n[1], lot_str(n), ", ".join("%dx%d" % (s, s) for s in table[cls]["bases"]))
        elif port is None and not lm and table is not None and not grow_families(table[cls]["families"], n):
            why = "class %d grows only from fixed-layout families (%s): a %s lot cannot grow there" % (
                cls, ",".join(map(str, table[cls]["families"])), lot_str(n))
        else:
            try:
                name.encode("cp1252")
            except UnicodeEncodeError:
                why = "name %r has characters the game's text files cannot hold (cp1252)" % name
        lnames, lerr = lang_names(m.get("names"))         # task bricklane: per-language names
        if not why and lerr:
            why = lerr
        desc = None
        if not why and lm:
            desc = m.get("description")
            desc = desc.strip() if isinstance(desc, str) and desc.strip() else (None if kind == "civic" else name)
            try:
                (desc or "").encode("cp1252")
            except UnicodeEncodeError:
                why = "description %r has characters the game's text files cannot hold (cp1252)" % desc
        lock = ""
        if not why and kind == "landmark" and m.get("milestone") is not None:
            lock, err = milestone_rule(m.get("milestone"))      # task lmimport
            if err:
                why = "milestone %r: %s" % (m.get("milestone"), err)
        size_class = m.get("size_class") if kind == "landmark" else None
        if not why and size_class not in (None, 0) and (not isinstance(size_class, int) or isinstance(size_class, bool)
                                                         or size_class not in SIZE_CLASSES):
            why = "size_class %r is not 1 to 5" % (size_class,)
        buff = m.get("buff") if kind == "landmark" else None      # task lmbuff
        if not why and buff not in (None, "") and buff not in BUFF_CATEGORIES:
            why = "buff %r is not one of %s" % (buff, ", ".join(BUFF_CATEGORIES))
        if why:
            rep.append("skip  [%s] %s: %s" % (nid, f, why))
            continue
        if port is not None:
            cls = port["landuse"]                       # the base's LandUse; models.json "class" is not used
        if kind == "landmark":
            cls = LANDMARK["landuse"]
        elif kind == "civic":
            cls = civic["civic:" + base]["landuse"] if civic else None   # the base's type id (police 13130, ...)
        elif kind == "reward":
            cls = nid                                                   # its own type id = its id
        out.append({"id": nid, "file": f, "name": name, "lot": n, "class": cls, "weight": w, "model": m,
                    "kind": kind if (port is not None or lm) else "growable"})
        if lnames:
            out[-1]["names"] = lnames
        if m.get("_quarter"):
            out[-1]["turned"] = True
        if lm:
            out[-1]["desc"] = desc
        if lock:
            out[-1]["lock"] = lock
        if size_class:
            out[-1]["size_class"] = size_class
        if buff:
            out[-1]["buff"] = buff
        if kind == "civic":
            out[-1]["base"] = base
        if kind == "reward":
            out[-1]["population"], out[-1]["year"] = pop, year
    if table is not None:
        table = dict(table)
        table.update(ports)
        table.update(landmark_table(game))
        table.update(civic)
        if any(e["kind"] == "reward" for e in out):
            table.update(reward_table(game))
    return out, rep, table


# =================================================================== pack

def frame_table(base_tab, nid):
    """Base table header (BIN\\r v1, ZoomCount 5, RotCount 4, ...) + 20 entries pointing at this id's records."""
    if base_tab[:4] != b"BIN\r" or len(base_tab) < 0x18:
        raise ImportError_("base frame table is not a BIN\\r table")
    hdr = bytearray(base_tab[:0x18])
    struct.pack_into("<H", hdr, 0x16, FRAMES)
    ents = b"".join(struct.pack("<HIIBHH", k, GROUP, (nid << 16) | k, 0, 0, 0) for k in range(FRAMES))
    return bytes(hdr) + ents


def stock_table_and_template(game, ex):
    """-> (frame table bytes, a format-1 pixel payload to take the key / pixel format from) of a base exemplar."""
    key = BG.tkb1_get(ex, 0x67)
    if not key or key[0] != CS_TYPE:
        raise ImportError_("base exemplar prop 0x67 is not a 0x6300 frame table key")
    tab = None
    for n in game.listdir("Apps/Res/Sprites"):
        if n.lower().startswith("csattrib") and n.lower().endswith(".ixf"):
            idx, _ = BG.records(game.read("Apps/Res/Sprites/" + n))
            tab = idx.get((key[1], key[2], key[0]))
            if tab:
                break
    if tab is None:
        raise ImportError_("frame table {0x%X,0x%X,0x%X} not found in Apps\\Res\\Sprites\\CSATTRIB*.IXF" % key)
    g, i = struct.unpack_from("<II", tab, 0x18 + 2)
    for n in game.listdir("Apps/Res/Sprites"):
        if n.lower().endswith(".dat"):
            try:
                idx, _ = BG.records(game.read("Apps/Res/Sprites/" + n))
            except BG.BatError:
                continue
            p = idx.get((g, i, 0))
            if p:
                return tab, p
    raise ImportError_("pixel record (0x%X, 0x%X) of the base frame table not found" % (g, i))


def upsert(d, recs):
    """Replace the records whose key exists, append the rest."""
    have = {s[:3] for s in BG.slots(d)[:-1]}
    old = [r for r in recs if (r[0], r[1], r[2]) in have]
    new = [r for r in recs if (r[0], r[1], r[2]) not in have]
    if old:
        d = BG.replace(d, old)
    if new:
        d = BG.append(d, new)
    return d


KEY_LINE = re.compile(rb"Key:\s*1406,545184782,(\d+),\d+[^\r\n]*\r?\n")


def buildfam_lines(bf, lines):
    """Strip this tool's id range from every family, then put `lines` {family: [line]} first, counts fixed."""
    fams = BG.family_records(bf)
    new = []
    for f, text in fams.items():
        drop = [mm for mm in KEY_LINE.finditer(text) if ID_FIRST <= int(mm.group(1)) <= ID_LAST]
        add = lines.get(f, [])
        if not drop and not add:
            continue
        for mm in reversed(drop):
            text = text[:mm.start()] + text[mm.end():]
        mc = re.search(rb"BuildingCount:\s*(\d+)[^\r\n]*\r?\n", text)
        if not mc:
            raise ImportError_("BUILDFAM family %d has no BuildingCount line" % f)
        cnt = int(mc.group(1)) - len(drop) + len(add)
        text = text[:mc.start()] + b"BuildingCount: %d\r\n" % cnt + b"".join(add) + text[mc.end():]
        new.append((FAM_GROUP, f, FAM_TYPE, text))
    return BG.replace(bf, new) if new else bf


def describe(info):
    if info.get("bld"):
        return "%s art from %s (id %s, by %s)%s" % (
            info["art"], info.get("from", "the .bld"), info["ident"], info["architect"],
            ", style %s" % info.get("style", "ba") if info["art"] == "preview" else "")
    return "%d tris, %.1f x %.1f x %.1f m, style %s" % (info["triangles"], info["size_m"][0], info["size_m"][2],
                                                       info["size_m"][1], info.get("style", "?"))


def build_files(folder, game, src, log=print, force_render=False):
    """-> (files {rel: bytes}, report lines)."""
    from sprite_patch import record_from_image, anchor_payload

    def cur(rel):
        if rel in src:
            return src[rel]
        return game.read(rel) if game.exists(rel) else None

    entries, rep, table = plan(folder, game, log)
    # the overlay (road mod) only for growables / ports, or to put back what an earlier run wrote there (task plop)
    need_ovl = any(e["kind"] not in PLUGIN_KINDS for e in entries) or any(r.startswith(OVL) for r in src)
    langs = []
    if need_ovl:
        for rel in (OVL + OCC_KOREA, OVL + CS_KOREA):
            if cur(rel) is None:
                raise ImportError_("%s not found: the road mod (sc3netmod, mods\\netmod) must be installed" % rel)
        langs = [n for n in game.listdir(OVL + "Apps/Res/Text") if cur(OVL + "Apps/Res/Text/%s/%s" % (n, NAMES))]
        if not langs:
            raise ImportError_("no mods\\netmod\\overlay\\Apps\\Res\\Text\\<language>\\%s found" % NAMES)
    occ, cs, pix, names, lines = [], [], [], [], {}
    lm_recs, lm_keys = [], []
    rw_recs, rw_keys = [], []                       # task civmod: the reward plugin's records and keys
    civ_lines, civ_names, rw_rows = {}, [], []      # task civmod: base -> [id], (id, name), reward rows
    lm_rows = []                                    # task lmimport: (id, name, milestone rule)
    rw_types, rw_hier = [], []                      # task civmod: the reward types' CitySim.ini-format declarations
    bld = BG.stock_buildings(game)
    copy_used = set()                               # task lotgrowb: source families whose copy an entry joined
    for e in entries:
        nid, n, lu = e["id"], e["lot"], e["class"]
        tg = table[target_of(e)]
        if nid in bld:
            raise ImportError_("id %d already has a stock building exemplar" % nid)
        frames, info = render_one(folder, e["model"], n, force=force_render, log=log, game=game)
        base, bfile = tg["bases"][min(lot_base(n), RECT_MAX)]     # task lmbig: a big lot takes the 5x5 base
        ex = BG.base_exemplar(game, base, bfile)
        tab, tmpl = stock_table_and_template(game, ex)
        nm = e["name"].encode("cp1252")
        lm = e["kind"] in PLUGIN_KINDS
        base_type = BG.tkb1_get(ex, 0x65)[0]
        ex = BG.tkb1_set_key(ex, 0x67, (CS_TYPE, LM_CS_GROUP if lm else GROUP, nid))
        ex = BG.tkb1_set_key(ex, 0x6D, (TEXT_TYPE, LM_TEXT_GROUP if lm else TEXT_GROUP, nid))
        ex = BG.tkb1_set_text(ex, 0x64, nm)
        if e["kind"] in ("landmark", "reward"):
            ex = tkb1_set_u32(ex, 0x65, lu)     # landmark 18000, reward its own type; a civic look keeps the base's
        if lm and e["desc"] is not None:
            ex = BG.tkb1_set_key(ex, 0x7C, (TEXT_TYPE, LM_DESC_GROUP, nid))
        if isinstance(n, (tuple, list)) or e["kind"] == "civic":   # task lotshape: prop 0x66 = (w, the base's height, d)
            ex = tkb1_set_footprint(ex, lot_wd(n))                   # (civlot: a civic look on any lot)
        if lot_big(n):                                              # task lmbig: 0x66 core + BIG_PROP
            ex = tkb1_set_biglot(ex, lot_wd(n))
        if e["kind"] == "landmark" and not info.get("bld"):         # task lmimport: the model's own height
            ex = tkb1_set_height(ex, height_cells(info["size_m"][1]))
        BG.tkb1_props(ex)
        if lm:
            precs, pkeys = (rw_recs, rw_keys) if e["kind"] == "reward" else (lm_recs, lm_keys)
            precs.append((LM_GROUP, nid, BLD_TYPE, ex))
            precs.append((LM_TEXT_GROUP, nid, TEXT_TYPE, struct.pack("<I", len(nm)) + nm))
            if e["desc"] is not None:
                dsc = e["desc"].encode("cp1252")
                precs.append((LM_DESC_GROUP, nid, TEXT_TYPE, struct.pack("<I", len(dsc)) + dsc))
            precs.append((LM_CS_GROUP, nid, CS_TYPE, frame_table(tab, nid)))
            pkeys.append((nid, nm))
            if e.get("lock") or e.get("size_class") or e.get("buff"):
                lm_rows.append((nid, nm, e.get("lock", ""), e.get("size_class", 0), e.get("buff", "")))
            if e["kind"] == "civic":
                civ_lines.setdefault(base, []).append(nid)
                civ_names.append((nid, nm))
            elif e["kind"] == "reward":
                rw_rows.append(b"%d=%s ;%d;%d;0;0\r\n" % (nid, nm, e["population"], e["year"]))
                at_v, at_p = agent_type_rows(game, base_type, nid)
                rw_types.append(b"%d=%s\r\n" % (nid, at_v))
                rw_hier.append(b"%d=%s\r\n" % (nid, at_p))
        else:
            occ.append((BLD_GROUP, nid, BLD_TYPE, ex))
            cs.append((GROUP, nid, CS_TYPE, frame_table(tab, nid)))
        epix = (rw_recs if e["kind"] == "reward" else lm_recs) if lm else pix
        nudged = 0
        for k in range(FRAMES):
            z, r = (k % 20) // 4, k % 4
            im, (L, T) = frames[(z, r)]
            p0, (w, h), nd = record_from_image(tmpl, im)
            nudged += nd
            epix.append((GROUP, (nid << 16) | k, 0, p0))
            epix.append((GROUP, (nid << 16) | k, 1, anchor_payload(L, T, w, h)))
        if lm:
            extra = (", type %d, unlocks at population %d%s" % (nid, e["population"], ", year %d" % e["year"] if e["year"]
                     else "") if e["kind"] == "reward" else ", type %d, look %d of the button" % (
                     lu, len(civ_lines[base]) + 1) + (" (turned a quarter: the short side first)" if e.get("turned") else "")
                     if e["kind"] == "civic" else "")
            rep.append("plop  [%d] %s: \"%s\", %s, %s, stats of stock %d%s, in %s, %s%s" % (
                nid, e["file"], e["name"], tg["label"], lot_str(n), base, extra, RW_PIN if e["kind"] == "reward" else LM_PIN, describe(info),
                ", %d magenta px nudged" % nudged if nudged else ""))
            continue
        names.append(e)
        copies = tg.get("copies", False)
        efams = grow_families(tg["families"], n)
        for f in efams:
            if f in COPY_IDS:
                copy_used.add(COPY_IDS[f])
            if copies:                       # airpark: weight ignored by the rule, one line per copy (PORTS)
                lines.setdefault(f, []).extend([b"Key: 1406,545184782,%d,1   %s\r\n" % (nid, nm)] * e["weight"])
            else:
                lines.setdefault(f, []).append(b"Key: 1406,545184782,%d,%d   %s\r\n" % (nid, e["weight"], nm))
        what = ("%s, %dx%d, %d %s" % (tg["label"], n, n, e["weight"], "copy" if e["weight"] == 1 else "copies")
                if copies else "%s, %s, weight %d" % (
                    tg["label"] if e["kind"] in PORTS else "class %d (%s)" % (lu, BG.CLASS_LABEL[lu]), lot_str(n), e["weight"]))
        rep.append("grow  [%d] %s: \"%s\", %s, stats of stock %d, families %s, %s%s" % (
            nid, e["file"], e["name"], what, base,
            ",".join(map(str, efams)), describe(info),
            ", %d magenta px nudged" % nudged if nudged else ""))
    files = {}
    keep = set(e["id"] for e in entries)
    if lm_recs:
        files[LM_PIN] = plugin_pin(lm_keys)
        files[LM_DAT] = BG.new_container(lm_recs)
    if rw_recs:
        files[RW_PIN] = plugin_pin(rw_keys, RW_PLUGIN_NAME)
        files[RW_DAT] = BG.new_container(rw_recs)
    if civ_lines:
        files[CIVIC_INI] = civic_ini(civ_lines, civ_names)
    if lm_rows:
        files[LANDMARK_INI] = landmark_ini(lm_rows)
    if rw_rows:
        files[REWARD_INI] = (b"; bldimport rewards (task civmod), read by sc3resize NEWREWARD with the game's own ini class.\r\n"
                             b"; <type>=<name> ;<population>;<year>;<petition 0>;<own rule 0>, the stock row format.\r\n"
                             b"[REWARD_BUILDINGS]\r\n" + b"".join(rw_rows))
        files[TYPES_INI] = (b"; bldimport reward types (task civmod), declared as CitySim.ini declares the base reward's type.\r\n"
                            b"; The mods loader (sc3mods.dll) passes these rows to the game's own registry callbacks after\r\n"
                            b"; CitySim.ini's, with every mod on or off: a placed reward of an undeclared type stops the game on load.\r\n"
                            b"[AgentTypes]\r\n" + b"".join(rw_types) + b"\r\n[AgentTypeHierarchy]\r\n" + b"".join(rw_hier))
    if need_ovl and (entries or src):
        files[OVL + OCC_KOREA] = upsert(cur(OVL + OCC_KOREA), occ) if occ else cur(OVL + OCC_KOREA)
        files[OVL + CS_KOREA] = upsert(cur(OVL + CS_KOREA), cs) if cs else cur(OVL + CS_KOREA)
        if pix:
            files[OVL + PIX_DAT] = BG.new_container(pix)
        def recs(code):
            return [(TEXT_GROUP, x["id"], TEXT_TYPE, struct.pack("<I", len(t)) + t)
                    for x in names for t in [name_in(x, code).encode("cp1252")]]
        for lang in langs:
            rel = OVL + "Apps/Res/Text/%s/%s" % (lang, NAMES)
            files[rel] = upsert(cur(rel), recs(FOLDER_LANG.get(lang.upper()))) if names else cur(rel)
            tw = TWIN_DIRS.get(lang.upper())                    # task bricklane: the language twin of this folder
            if tw:
                trel = tw[1] + NAMES
                base = cur(trel)
                if base is None and any("es" in (x.get("names") or {}) for x in names):
                    base = cur(rel)                             # a new twin: the folder's file + the Spanish names
                if base is not None:
                    files[trel] = upsert(base, recs(tw[0])) if names else base
        bf = cur(OVL + BUILDFAM)
        if bf is None:
            bf = game.read(BUILDFAM)
        bf = buildfam_lines(bf, lines)
        if copy_used:                               # task lotgrowb: the copy families, then their rule rows
            fams = BG.family_records(bf)
            bf = upsert(bf, [(FAM_GROUP, COPY_FAMILIES[f][0], FAM_TYPE, copy_family_text(
                fams[f], COPY_FAMILIES[f][0], lines.get(COPY_FAMILIES[f][0], []))) for f in sorted(copy_used)])
            pak = cur(OVL + SYSPAK)
            files[OVL + SYSPAK] = copy_family_rules(pak if pak is not None else game.read(SYSPAK), copy_used)
        files[OVL + BUILDFAM] = bf
    rep.append("%d building(s) to install: %s" % (len(keep), ", ".join(map(str, sorted(keep))) or "none"))
    return files, rep


# =================================================================== install / restore (batgrow's scheme)

def sha(b):
    return hashlib.sha256(b).hexdigest()


def sources(game):
    st_path = STATE_DIR + "/state.json"
    state = json.loads(game.read(st_path)) if game.exists(st_path) else {"files": {}}
    src = {}
    for rel, ent in state["files"].items():
        c = game.read(rel) if game.exists(rel) else None
        if c is not None and sha(c) == ent["written"]:
            src[rel] = game.read(STATE_DIR + "/backup/" + rel) if ent["existed"] else None
        else:
            src[rel] = c
    return src, state


def write_new(game, rel, data):
    """temp + rename: never writes through a hard link (test trees are hard-linked), never half a file."""
    p = game.path(rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    tmp = p + ".bldimport-tmp"
    with open(tmp, "wb") as fh:
        fh.write(data)
    os.replace(tmp, p)


def running(game):
    try:
        import subprocess
        out = subprocess.run(["powershell", "-NoProfile", "-Command",
                              "Get-Process -Name SC3U -ErrorAction SilentlyContinue | ForEach-Object { $_.Path }"],
                             capture_output=True, text=True, timeout=30).stdout
    except (OSError, ValueError):
        return False
    apps = os.path.normcase(os.path.abspath(game.path("Apps")))
    return any(os.path.normcase(os.path.dirname(x.strip())) == apps for x in out.splitlines() if x.strip())


def apply(game, files, src, state):
    """Put back the last run's files, then write `files`; state.json records what was written."""
    new_state = {"files": {}}
    for rel, b in state["files"].items():                       # restore everything the last run touched
        orig = src.get(rel)
        if orig is None:
            if game.exists(rel) and rel not in files:
                os.remove(game.path(rel))
        elif rel not in files:
            write_new(game, rel, orig)
    for rel, b in sorted(files.items()):
        if b is None:
            continue
        orig = src[rel] if rel in src else (game.read(rel) if game.exists(rel) else None)
        now = game.read(rel) if game.exists(rel) else None
        if orig == b:                                          # nothing of ours left in this file
            if now != b:
                write_new(game, rel, b)
            continue
        if orig is not None:
            write_new(game, STATE_DIR + "/backup/" + rel, orig)
        if now != b:
            write_new(game, rel, b)
        new_state["files"][rel] = {"existed": orig is not None, "written": sha(b)}
    write_new(game, STATE_DIR + "/state.json", json.dumps(new_state, indent=1, sort_keys=True).encode())
    return new_state


def cmd_build(a, render_only=False):
    folder = os.path.abspath(a.folder)
    if render_only:
        entries, rep, _ = plan(folder, None)
        for r in rep:
            print(r)
        game = BG.Game(a.game) if getattr(a, "game", None) else None
        for e in entries:
            fr, info = render_one(folder, e["model"], e["lot"], force=a.force, game=game)
            print("render [%s] %s -> %s (%s)" % (
                e["id"], e["file"], os.path.join(frame_dir(folder, e["model"]), "sheet.png"), describe(info)))
        return 0
    game = BG.Game(a.game)
    if not game.exists("Apps/Sys/SYS.PAK"):
        raise ImportError_("%s has no Apps\\Sys\\SYS.PAK: pass the game folder with --game" % a.game)
    src, state = sources(game)
    files, rep = build_files(folder, game, src, force_render=getattr(a, "force", False))
    for r in rep:
        print(r)
    if getattr(a, "out", None):
        for rel, b in sorted(files.items()):
            p = os.path.join(a.out, *rel.split("/"))
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "wb") as fh:
                fh.write(b)
            print("wrote %-70s %9d" % (rel, len(b)))
        return 0
    if running(game):
        raise ImportError_("SimCity 3000 is running from this folder: close it first")
    st = apply(game, files, src, state)
    for rel in sorted(st["files"]):
        print("installed %s" % rel)
    return 0


def cmd_scan(a):
    """Add a models.json entry for every .bld in the folder that has none (other entries kept as they are)."""
    folder = os.path.abspath(a.folder)
    p = os.path.join(folder, "models.json")
    j = json.load(open(p, encoding="utf-8")) if os.path.isfile(p) else {"sc3models": 1, "models": []}
    if j.get("sc3models") != 1:
        raise ImportError_("models.json: sc3models is %r, this tool reads version 1" % j.get("sc3models"))
    have = {m.get("file") for m in j["models"]}
    added = [bld_entry(folder, f) for f in sorted(os.listdir(folder)) if is_bld(f) and f not in have]
    j["models"] += added
    for e in added:
        print("added %s: \"%s\" %s, class %s%s" % (e["file"], e.get("name", "?"), "x".join(map(str, e.get("lot", []))),
                                              e.get("class"), "" if e["enabled"] else " (disabled: set a class)"))
    with open(p, "w", encoding="utf-8", newline="\n") as fh:
        json.dump(j, fh, indent=1)
    print("%s: %d added, %d entries" % (p, len(added), len(j["models"])))
    return 0


# =================================================================== landmarks (bulk import)
# Task lmimport (round 2026-12-01): a landmark pack in one go. The page's "Make landmarks" button (classifier.html
# landmarkInto) and this command write the same models.json: every model file named (default: every .obj and .bld of
# the folder) becomes kind landmark, no class, lot from the model's footprint (each side ceil(f / 16 - 0.15), 1 to 5:
# the page's landmarkLot) or a .bld's own lot, height from the model, on when the landmark menu takes the lot. Name,
# description (--description sets one for all of them), scale and rotation are kept; SimCity 4 entries (x_sc4) are left
# as the converter wrote them. The other entries are written as the page saves them (makeRecord + entryOf: missing keys
# filled, whole floats as ints, JSON.stringify layout), so the page's Save after the same action gives the same bytes.
# Parity limits: glTF / GLB / FBX files are measured only by the page (this command refuses them), and a file the page
# shows that has no entry and is not made a landmark gets a page suggestion this tool does not make (not written here).
LANDMARK_FILES = re.compile(r"\.(obj|bld)$", re.I)
PAGE_MODEL = re.compile(r"\.(obj|gltf|glb|fbx|bld)$", re.I)


# the page's card order: files.models.sort((a, b) => a.name.localeCompare(b.name, undefined, {numeric: true})), ICU's
# root collation. This key follows it for file names of letters (accents second, lower case before upper case third),
# digit runs (by value) and the punctuation below (ICU's order); any other character sorts by code point after them.
_ICU_PUNCT = " _-,;:!?.'\"()[]{}@*/\\&#%`^+<=>|~$"


def page_sort_key(name):
    import unicodedata
    prim, sec, ter = [], [], []
    for tok in re.findall(r"\d+|\D", name):
        if tok.isdigit():
            prim.append((3, int(tok), ""))
            sec.append(0)
            ter.append(0)
            continue
        d = unicodedata.normalize("NFD", tok)
        if d[0].isalpha():
            prim.append((4, 0, d[0].lower()))
            sec.append(len(d) - 1 and ord(d[1]))
            ter.append(0 if not tok.isupper() else 1)
        else:
            k = _ICU_PUNCT.find(tok)
            prim.append((1, k, "") if k >= 0 else (2, ord(tok), ""))
            sec.append(0)
            ter.append(0)
    return prim, sec, ter


def pretty_name(f):
    """The page's prettyName: the file name without its extension, _ and - as spaces, first letter upper case."""
    b = re.sub(r"[_\-]+", " ", re.sub(r"\.[^.]+$", "", f)).strip()
    return b[:1].upper() + b[1:]


def obj_extent(path):
    """(x, y, z) size of an OBJ in metres as the page measures it (three.js OBJLoader + Box3): the vertices of its
    faces, stored as float32. None when the file has no face."""
    V, used = [], set()
    with open(path, encoding="utf-8", errors="replace") as fh:
        for ln in fh:
            p = ln.split()
            if not p:
                continue
            if p[0] == "v":
                V.append(struct.unpack("<3f", struct.pack("<3f", *(float(x) for x in p[1:4]))))
            elif p[0] == "f":
                for s in p[1:]:
                    vi = int(s.split("/")[0])
                    used.add(vi - 1 if vi > 0 else len(V) + vi)
    if not used:
        return None
    pts = [V[i] for i in used]
    return tuple(max(q[k] for q in pts) - min(q[k] for q in pts) for k in range(3))


def js_round(v, p):
    """The page's round(v, p) = Math.round(v * p) / p."""
    return math.floor(v * p + 0.5) / p


def page_ints(v):
    """JSON.stringify writes 2.0 as 2."""
    if isinstance(v, float) and v.is_integer():
        return int(v)
    if isinstance(v, list):
        return [page_ints(x) for x in v]
    if isinstance(v, dict):
        return {k: page_ints(x) for k, x in v.items()}
    return v


def landmark_lot(fx, fz, cell=CELL_M):
    """The page's landmarkLot: each side from the footprint, 1 to RECT_MAX cells."""
    side = lambda f: max(1, min(RECT_MAX, math.ceil(f / cell - 0.15)))
    return [side(fx), side(fz)]


def _is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def page_record(folder, f, e):
    """-> (meta, raw, base, bld) as the page's makeRecord / makeBldRecord build them for file f with entry e."""
    raw = dict(e) if e is not None else None
    e = e or {}
    g = lambda k, d: e[k] if e.get(k) is not None else d
    bld = None
    if is_bld(f):
        try:
            bld = BF.read_bld(os.path.join(folder, f))
        except (BF.BldError, OSError, struct.error):
            bld = None
        n = bld["lot"] if bld else 1
        base = (n * CELL_M, n * CELL_M * 1.45 * 0.92, n * CELL_M)
        meta = {"name": g("name", bld["name"] if bld else pretty_name(f)),
                "lot": list(e["lot"]) if isinstance(e.get("lot"), list) else [n, n], "height_m": e.get("height_m")}
        if raw is None:
            raw = {}
        if bld and not raw.get("x_bld"):
            raw["x_bld"] = {"art": "auto", "architect": bld["architect"],
                            "category": None if bld["category"] is None else "0x%X" % bld["category"]}
    else:
        ext = obj_extent(os.path.join(folder, f)) if f.lower().endswith(".obj") else None
        base = ext or (0, 0, 0)
        meta = {"name": g("name", pretty_name(f)), "lot": list(e["lot"]) if isinstance(e.get("lot"), list) else None,
                "height_m": e.get("height_m")}
    meta.update({"kind": g("kind", "growable"), "class": e.get("class"), "weight": g("weight", 1), "scale": g("scale", 1),
                 "rotate_deg": g("rotate_deg", 0), "style": g("style", "any"), "enabled": g("enabled", True),
                 "notes": g("notes", ""),
                 "description": e["description"] if isinstance(e.get("description"), str) else "",
                 "milestone": e["milestone"] if isinstance(e.get("milestone"), str) else "",
                 "size_class": e["size_class"] if _is_int(e.get("size_class")) and e["size_class"] in SIZE_CLASSES else 0,
                 "buff": e["buff"] if isinstance(e.get("buff"), str) and e["buff"] in BUFF_CATEGORIES else "",
                 "base": e["base"] if isinstance(e.get("base"), str) else None,
                 "population": e["population"] if _is_int(e.get("population")) else 20000,
                 "year": e["year"] if _is_int(e.get("year")) else 0})
    if not bld and base[1] and meta["height_m"] is None:
        meta["height_m"] = js_round(base[1] * meta["scale"], 10)
    return meta, raw, base, bld


def page_entry(f, meta, raw):
    """The page's entryOf: the entry's own keys first (unknown keys kept), the known keys after."""
    o = dict(raw or {})
    for k in ("file", "name", "kind", "class", "lot", "weight", "height_m", "scale", "rotate_deg", "style", "enabled",
              "notes"):
        o[k] = f if k == "file" else meta[k]
    for k in ("description", "base", "population", "year", "milestone", "size_class", "buff"):
        o.pop(k, None)
    if meta["description"]:
        o["description"] = meta["description"]
    if meta["kind"] == "landmark" and meta["milestone"]:
        o["milestone"] = meta["milestone"]
    if meta["kind"] == "landmark" and meta["size_class"]:
        o["size_class"] = meta["size_class"]
    if meta["kind"] == "landmark" and meta["buff"]:
        o["buff"] = meta["buff"]
    if meta["kind"] == "civic" and meta["base"]:
        o["base"] = meta["base"]
    if meta["kind"] == "reward":
        o["population"], o["year"] = meta["population"], meta["year"]
    return o


def cp1252_or_none(s):
    try:
        return s.encode("cp1252")
    except UnicodeEncodeError:
        return None


def landmarks_json(folder, files=None, description=None, log=print, milestone=None, size_class=None, buff=None):
    """-> models.json text after the page's "Make landmarks" on `files` (None: every .obj / .bld of the folder)."""
    p = os.path.join(folder, "models.json")
    j = json.load(open(p, encoding="utf-8")) if os.path.isfile(p) else {"sc3models": 1, "models": []}
    if j.get("sc3models", 1) != 1:
        raise ImportError_("models.json: sc3models is %r, this tool reads version 1" % j.get("sc3models"))
    if description is not None:
        description = description.strip()
        if cp1252_or_none(description) is None:
            raise ImportError_("--description has characters the game's text files cannot hold (Windows-1252)")
    if milestone is not None:
        milestone = milestone.strip()
        err = milestone_rule(milestone)[1]
        if err:
            raise ImportError_("--milestone %r: %s" % (milestone, err))
    names = sorted((n for n in os.listdir(folder) if os.path.isfile(os.path.join(folder, n)) and PAGE_MODEL.search(n)),
                   key=page_sort_key)
    have = {n.lower() for n in names}
    want = {n.lower() for n in (files if files else [n for n in names if LANDMARK_FILES.search(n)])}
    miss = sorted(w for w in want if w not in have)
    if miss:
        raise ImportError_("not in %s: %s" % (folder, ", ".join(miss)))
    bad = sorted(n for n in names if n.lower() in want and not LANDMARK_FILES.search(n))
    if bad:
        raise ImportError_("only .obj and .bld files are measured here (the page measures glTF / GLB / FBX): %s"
                           % ", ".join(bad))
    by = {}
    for m in j.get("models", []):
        by.setdefault(str(m.get("file")).lower(), m)
    out, seen, made = [], set(), 0
    for f in names:
        e = by.get(f.lower())
        if e is not None:
            seen.add(f.lower())
        if e is not None and e.get("x_sc4"):
            out.append(e)                     # SimCity 4 cards keep the converter's kind
            if f.lower() in want:
                log("keep  %s: a SimCity 4 entry (its landmark lots are landmarks already)" % f)
            continue
        lm = f.lower() in want
        if e is None and not lm:
            log("skip  %s: no models.json entry and not made a landmark (the page suggests one)" % f)
            continue
        meta, raw, base, bld = page_record(folder, f, e)
        if lm:
            if is_bld(f):
                n = bld["lot"] if bld else 1
                meta["lot"], meta["enabled"] = [n, n], n in LANDMARK["sizes"]
            else:
                r = (meta["rotate_deg"] or 0) * math.pi / 180
                s = meta["scale"] or 1
                c, sn = abs(math.cos(r)), abs(math.sin(r))
                fx, fz = (base[0] * c + base[2] * sn) * s, (base[0] * sn + base[2] * c) * s
                meta["lot"], meta["height_m"], meta["enabled"] = landmark_lot(fx, fz), js_round(base[1] * s, 10), True
            meta["kind"], meta["class"] = "landmark", None
            if description is not None:
                meta["description"] = description
            if milestone is not None:
                meta["milestone"] = milestone
            if size_class is not None:
                meta["size_class"] = size_class
            if buff is not None:
                meta["buff"] = "" if buff == "default" else buff
            made += 1
            log("landmark %s: \"%s\" lot %dx%d%s" % (f, meta["name"], meta["lot"][0], meta["lot"][1],
                                                  "" if meta["enabled"] else " (off: landmarks are 1x1 to 5x5)"))
        out.append(page_entry(f, meta, raw))
    out += [m for m in j.get("models", []) if str(m.get("file")).lower() not in seen]
    top = {k: v for k, v in j.items() if k != "models"}
    top["sc3models"] = 1
    top["models"] = out
    log("%d landmarks, %d entries" % (made, len(out)))
    return json.dumps(page_ints(top), indent=2, ensure_ascii=False) + "\n"


def cmd_landmarks(a):
    folder = os.path.abspath(a.folder)
    text = landmarks_json(folder, a.files or None, a.description, milestone=a.milestone, size_class=a.size_class,
                          buff=a.buff)
    with open(os.path.join(folder, "models.json"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
    return 0


def cmd_restore(a):
    game = BG.Game(a.game)
    if running(game):
        raise ImportError_("SimCity 3000 is running from this folder: close it first")
    src, state = sources(game)
    apply(game, {}, src, state)
    print("restored %d file(s)" % len(state["files"]))
    return 0


def cmd_list(a):
    folder = os.path.abspath(a.folder)
    game = BG.Game(a.game)
    entries, rep, table = plan(folder, game)
    for r in rep:
        print(r)
    for e in entries:
        base = table[target_of(e)]["bases"][min(lot_base(e["lot"]), RECT_MAX)][0]
        kd = "class %d" % e["class"] if e["kind"] == "growable" else "%s (LandUse %d)" % (e["kind"], e["class"])
        print("ok    [%d] %s: %s %s weight %d (stats of stock %d)" % (e["id"], e["file"], kd,
                                                                 lot_str(e["lot"]), e["weight"], base))
    return 0


# =================================================================== calibrate / preview

def stock_building_frames(game, bid):
    """-> {(z, r): (image, (L, T))} of a stock building, z 0..3 (zoom 4 = zoom 3 at scale 2 in stock)."""
    import qfs
    import sprite_render as sr
    bld = BG.stock_buildings(game)
    ex = bld[bid][1]
    tab, _ = stock_table_and_template(game, ex)
    want = {}
    for k in range(16):
        g, i = struct.unpack_from("<II", tab, 0x18 + 15 * k + 2)
        want[(g, i)] = k
    out = {}
    for n in game.listdir("Apps/Res/Sprites"):
        if not n.lower().endswith(".dat"):
            continue
        try:
            idx, _ = BG.records(game.read("Apps/Res/Sprites/" + n))
        except BG.BatError:
            continue
        for (g, i), k in want.items():
            if (g, i, 0) in idx and k not in out:
                kind, block, inf = qfs.decode_record(idx[(g, i, 0)])
                L, T, _r, _b = struct.unpack("<4h", idx[(g, i, 1)])
                out[k] = (sr.span_to_image(block), (L, T))
        if len(out) == 16:
            break
    return {(k // 4, k % 4): v for k, v in out.items()}


def cmd_calibrate(a):
    """Ground diamond of an empty lot vs the stock frames below the registration row (always ground)."""
    import numpy as np
    game = BG.Game(a.game)
    empty = {"tri": np.zeros((0, 3, 3)), "uv": np.zeros((0, 3, 2)), "has_uv": np.zeros(0, bool),
             "mat": np.zeros(0, np.int32), "mats": [{"kd": (1, 1, 1), "tex": None}]}
    bad = 0
    for bid in a.ids:
        fp = BG.tkb1_get(BG.stock_buildings(game)[bid][1], 0x66)
        n = fp[0]
        fr = stock_building_frames(game, bid)
        line = []
        for (z, r), (im, (L, T)) in sorted(fr.items()):
            sm = (np.asarray(im)[..., 3] >= 128)[T:]
            f, (L2, T2) = R.render_frame(empty, n, z, r, ss=8, shadows=False)
            m = (np.asarray(f)[..., 3] >= 128)[T2:]
            hh = min(sm.shape[0], m.shape[0])
            x = int((sm[:hh] ^ m[:hh]).sum()) + 1000 * (sm.shape != m.shape)
            bad += x > 0
            line.append("z%dr%d %d/%d" % (z, r, x, int(m[:hh].sum())))
        print("%d (%dx%d): %s" % (bid, n, n, " ".join(line)))
    print("calibrate: %d frame(s) differ" % bad)
    return 1 if bad else 0


def cmd_preview(a):
    """Each model next to its class's stock base building, at one zoom, every slot; JPEG for phones (<= 1400 px)."""
    from PIL import Image, ImageDraw
    folder = os.path.abspath(a.folder)
    game = BG.Game(a.game)
    entries, rep, table = plan(folder, game)
    z = a.zoom
    rows = []
    for e in entries:
        fr, _ = render_one(folder, e["model"], e["lot"], game=game)
        base = table[target_of(e)]["bases"][min(lot_base(e["lot"]), RECT_MAX)][0]
        st = stock_building_frames(game, base)
        sz = min(z, 3)
        sc = 2 if z == 4 else 1
        stock = []
        for r in range(4):
            im, LT = st[(sz, r)]
            if sc != 1:
                im = im.resize((im.width * sc, im.height * sc), Image.NEAREST)
            stock.append(im)
        rows.append(("%s (%d) vs stock %d" % (e["name"], e["id"], base), [fr[(z, r)][0] for r in range(4)] + stock))
    pad = 10
    W = max(sum(i.width for i in rw) + pad * (len(rw) + 2) for _, rw in rows)
    H = sum(max(i.height for i in rw) + pad + 16 for _, rw in rows) + pad
    im = Image.new("RGB", (W, H), (60, 100, 60))
    d = ImageDraw.Draw(im)
    y = pad
    for label, rw in rows:
        d.text((pad, y), label, fill=(255, 255, 255))
        y += 16
        x = pad
        for k, f in enumerate(rw):
            if k == 4:
                x += pad
            im.paste(f, (x, y), f)
            x += f.width + pad
        y += max(i.height for i in rw) + pad
    if im.width > 1400:
        im = im.resize((1400, round(im.height * 1400 / im.width)), Image.LANCZOS)
    im.save(a.out, quality=90)
    print("wrote", a.out, im.size)
    return 0


def cmd_check(a):
    """Read the installed (or --root) files back: every id's exemplar -> frame table -> 20 pixel + anchor records,
    decoded pixels == the rendered PNGs (5/6/5), anchors == anchors.json, name record, family lines."""
    import numpy as np
    import qfs
    import sprite_render as sr
    from PIL import Image
    folder = os.path.abspath(a.folder)
    game = BG.Game(a.game)
    root = BG.Game(a.root) if a.root else game
    entries, rep, table = plan(folder, game)

    def rd(rel):
        return root.read(rel) if root.exists(rel) else game.read(rel) if game.exists(rel) else None

    grow = [e for e in entries if e["kind"] not in PLUGIN_KINDS]
    plug = [e for e in entries if e["kind"] in PLUGIN_KINDS]
    occ = cs = px = fams = {}
    langs = []
    if grow:
        occ, _ = BG.records(rd(OVL + OCC_KOREA))
        cs, _ = BG.records(rd(OVL + CS_KOREA))
        px, _ = BG.records(rd(OVL + PIX_DAT))
        fams = BG.family_records(rd(OVL + BUILDFAM))
        langs = [n for n in game.listdir(OVL + "Apps/Res/Text") if game.exists(OVL + "Apps/Res/Text/%s/%s" % (n, NAMES))]
    # task civmod: plugin kinds read the plugin .dat (exemplar, name, frame table and pixels together), the .pin's
    # [OccupantKeys] line, and for civic / reward the sc3resize ini lines
    pdat, rdat, pin, rpin, civ, rwi, tyi = {}, {}, b"", b"", b"", b"", b""
    if plug:
        d, d2 = rd(LM_DAT), rd(RW_DAT)
        pdat = BG.records(d)[0] if d else {}
        rdat = BG.records(d2)[0] if d2 else {}
        pin, rpin = rd(LM_PIN) or b"", rd(RW_PIN) or b""
        civ, rwi, tyi = rd(CIVIC_INI) or b"", rd(REWARD_INI) or b"", rd(TYPES_INI) or b""
    bad = 0
    ldat, lpin = pdat, pin
    for e in entries:
        nid, errs = e["id"], []
        pk = e["kind"] in PLUGIN_KINDS
        pdat, pin = (rdat, rpin) if e["kind"] == "reward" else (ldat, lpin)   # rewards: their own plugin
        ex = (pdat if pk else occ).get((LM_GROUP if pk else BLD_GROUP, nid, BLD_TYPE))
        if ex is None:
            print("FAIL [%d] no exemplar" % nid)
            bad += 1
            continue
        key = BG.tkb1_get(ex, 0x67)
        if tuple(key) != (CS_TYPE, LM_CS_GROUP if pk else GROUP, nid):
            errs.append("0x67 = %r" % (key,))
        if BG.tkb1_get(ex, 0x65) != (e["class"],):
            errs.append("0x65 = %r" % (BG.tkb1_get(ex, 0x65),))
        fp = BG.tkb1_get(ex, 0x66)
        big = BG.tkb1_get(ex, BIG_PROP)                              # task lmbig: the true lot of a big one
        if lot_big(e["lot"]):
            s = min(RECT_MAX, *lot_wd(e["lot"]))
            if (fp[0], fp[2]) != (s, s) or big is None or tuple(big) != lot_wd(e["lot"]):
                errs.append("0x66 = %r, 0x%08X = %r" % (fp, BIG_PROP, big))
        elif (fp[0], fp[2]) != lot_wd(e["lot"]) or big is not None:
            errs.append("0x66 = %r" % (fp,))
        if BG.tkb1_get(ex, 0x64) != e["name"].encode("cp1252"):
            errs.append("0x64 name")
        tab = pdat.get((LM_CS_GROUP, nid, CS_TYPE)) if pk else cs.get((GROUP, nid, CS_TYPE))
        if tab is None:
            print("FAIL [%d] no frame table" % nid)
            bad += 1
            continue
        anc = json.load(open(os.path.join(frame_dir(folder, e["model"]), "anchors.json"), encoding="utf-8"))
        same = 0
        for k in range(FRAMES):
            idx, g, i, fl, u1, u2 = struct.unpack_from("<HIIBHH", tab, 0x18 + 15 * k)
            z, r = (k % 20) // 4, k % 4
            p0, p1 = (pdat if pk else px).get((g, i, 0)), (pdat if pk else px).get((g, i, 1))
            if idx != k or fl != 0 or p0 is None or p1 is None:
                errs.append("frame %d entry" % k)
                continue
            kind, block, inf = qfs.decode_record(p0)
            got = np.asarray(sr.span_to_image(block))
            want = np.asarray(Image.open(os.path.join(frame_dir(folder, e["model"]), "z%d_r%d.png" % (z, r)))
                              .convert("RGBA"))
            L, T, Rr, Bb = struct.unpack("<4h", p1)
            if got.shape != want.shape or (L, T) != tuple(anc["z%d_r%d.png" % (z, r)]) or                     Rr != got.shape[1] - L or Bb != got.shape[0] - T:
                errs.append("frame %d size/anchor" % k)
                continue
            ma, mb = got[..., 3] >= 128, want[..., 3] >= 128
            q = lambda x: (x[..., 0] >> 3, x[..., 1] >> 2, x[..., 2] >> 3)  # noqa: E731
            eq = (ma == mb) & (~ma | np.all(np.stack(q(got.astype(int))) == np.stack(q(want.astype(int))), 0))
            if eq.all():
                same += 1
            else:
                errs.append("frame %d pixels (%d differ)" % (k, int((~eq).sum())))
        for lang in ([] if pk else langs):
            nr, _ = BG.records(rd(OVL + "Apps/Res/Text/%s/%s" % (lang, NAMES)))
            if (TEXT_GROUP, nid, TEXT_TYPE) not in nr:
                errs.append("no name in %s" % lang)
            elif nr[(TEXT_GROUP, nid, TEXT_TYPE)][4:] != name_in(e, FOLDER_LANG.get(lang.upper())).encode("cp1252"):
                errs.append("name in %s is not the entry's %s name" % (lang, FOLDER_LANG.get(lang.upper(), "plain")))
            tw = TWIN_DIRS.get(lang.upper())                    # task bricklane: the Spanish twin
            td = rd(tw[1] + NAMES) if tw else None
            if td is not None:
                tr, _ = BG.records(td)
                if tr.get((TEXT_GROUP, nid, TEXT_TYPE), b"")[4:] != name_in(e, tw[0]).encode("cp1252"):
                    errs.append("no %s name in %s" % (tw[0], tw[1] + NAMES))
            elif tw and "es" in (e.get("names") or {}):
                errs.append("no %s%s" % (tw[1], NAMES))
        if pk:
            if (LM_TEXT_GROUP, nid, TEXT_TYPE) not in pdat:
                errs.append("no name record")
            if b"0x%08X,0x%08X,0x%08X=%d " % (BLD_TYPE, LM_GROUP, nid, nid) not in pin:
                errs.append("no [OccupantKeys] line in %s" % (RW_PIN if e["kind"] == "reward" else LM_PIN))
            if e["kind"] == "civic":
                base = table[target_of(e)]["bases"][min(lot_base(e["lot"]), RECT_MAX)][0]
                m = re.search(rb"^0x%08X=([^\r\n]*)" % base, civ, re.M | re.I)
                if not m or nid not in [int(x, 0) for x in m.group(1).split(b",") if x.strip()]:
                    errs.append("not in %s [Variants] of base 0x%X" % (CIVIC_INI, base))
            if e["kind"] == "reward":
                row = b"%d=%s ;%d;%d;0;0" % (nid, e["name"].encode("cp1252"), e["population"], e["year"])
                if row not in rwi:
                    errs.append("no row %r in %s" % (row, REWARD_INI))
                if b"\n%d=bldimport%d:" % (nid, nid) not in tyi or len(re.findall(rb"(?m)^%d=" % nid, tyi)) != 2:
                    errs.append("no [AgentTypes] / [AgentTypeHierarchy] rows for type %d in %s" % (nid, TYPES_INI))
        tg = table[target_of(e)]
        for f in grow_families(tg["families"], e["lot"]):
            ws = [int(mm.group(1)) for mm in re.finditer(rb"Key:\s*1406,545184782,%d,(\d+)" % nid, fams[f])]
            if ws != ([1] * e["weight"] if tg.get("copies") else [e["weight"]]):
                errs.append("family %d line(s) %r" % (f, ws))
            mc = re.search(rb"BuildingCount:\s*(\d+)", fams[f])
            keys = [mm for mm in BG.KEY_RE.finditer(fams[f])]
            if not mc or int(mc.group(1)) > len(keys):
                errs.append("family %d count %s > %d Key lines" % (f, mc and mc.group(1), len(keys)))
        bad += bool(errs)
        print("%s [%d] %s: %d/20 frames equal%s" % ("FAIL" if errs else "ok  ", nid, e["file"], same,
                                                    ("; " + "; ".join(errs[:6])) if errs else ""))
    print("check: %d of %d building(s) failed" % (bad, len(entries)))
    return 1 if bad else 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("build")
    s.add_argument("folder")
    s.add_argument("--game", required=True)
    s.add_argument("--force", action="store_true", help="render again even when the cache is current")
    s = sub.add_parser("pack")
    s.add_argument("folder")
    s.add_argument("--game", required=True)
    s.add_argument("--out", help="write the files here instead of installing them")
    s = sub.add_parser("render")
    s.add_argument("folder")
    s.add_argument("--force", action="store_true")
    s.add_argument("--game", help=".bld files: look the building up in this game's BAT.DAT")
    s = sub.add_parser("scan")
    s.add_argument("folder")
    s = sub.add_parser("landmarks", help="make every model of a folder (or --files) a landmark in models.json (task lmimport)")
    s.add_argument("folder")
    s.add_argument("--files", nargs="+", help="only these model files (default: every .obj and .bld of the folder)")
    s.add_argument("--description", help="the line under the name in the landmark menu, the same for all of them")
    s.add_argument("--milestone", help="when they unlock (sc3resize LMLOCK), the same for all of them: "
                                       "'pop 50000, year 1960', 'none', '' = the class default")
    s.add_argument("--size-class", type=int, choices=(0,) + SIZE_CLASSES,
                   help="their size class in the landmark menu (sc3resize LMSEL), 1..5; 0 = measured by the mod")
    s.add_argument("--buff", choices=("default",) + BUFF_CATEGORIES,
                   help="their purpose for the landmark effects (sc3resize LMBUFF); default = the mod's choice")
    s = sub.add_parser("restore")
    s.add_argument("--game", required=True)
    s = sub.add_parser("list")
    s.add_argument("folder")
    s.add_argument("--game", required=True)
    s = sub.add_parser("calibrate")
    s.add_argument("--game", required=True)
    s.add_argument("ids", nargs="*", type=int, default=[115, 3065, 126, 3077, 3020, 141])
    s = sub.add_parser("preview")
    s.add_argument("folder")
    s.add_argument("--game", required=True)
    s.add_argument("--out", required=True)
    s.add_argument("--zoom", type=int, default=4)
    s = sub.add_parser("check")
    s.add_argument("folder")
    s.add_argument("--game", required=True)
    s.add_argument("--root", help="read the written files from here (a pack --out folder) instead of the game")
    a = ap.parse_args(argv)
    try:
        if a.cmd == "render":
            return cmd_build(a, render_only=True)
        return {"build": cmd_build, "pack": cmd_build, "restore": cmd_restore, "list": cmd_list, "scan": cmd_scan,
                "calibrate": cmd_calibrate, "landmarks": cmd_landmarks, "preview": cmd_preview, "check": cmd_check}[a.cmd](a) or 0
    except (ImportError_, BG.BatError, R.RenderError, BF.BldError) as e:
        print("bldimport: %s" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
