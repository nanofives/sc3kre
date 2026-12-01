# LANDMARK_LOCKS: landmarks locked until city milestones (lmlock, round 2026-12-01)

Round 2026-12-01 "landmarks with a purpose", stream lmlock. Static reading of SIMADV, SIMUI, SIMMISC, SIMSERV, SIMRCI
(`re/ghidra_export_<module>/`, PE disassembly of the shipped DLLs, `original/retail_2.0.949/iface/qi_*.tsv`), then
in-game checks in `dev\lmlock\tree` (`verify/lmlock/RESULTS.md`). Code: `re/harness/src/sc3resize_lmlock.c`
(sc3resize LMLOCK, off by default). Every claim carries an address, a measurement or `[UNCERTAIN]`.

**Verdict.** The stock landmark window already has a "not available" row state: the one it uses for a placed landmark
(item uint `0xc2ebe7d0` != 0: grey row, OK disabled, no selection). LMLOCK reuses it with value 2 for a locked landmark
and writes its condition into the label. The achievements are read where the game itself reads them (City Planner
snapshot, the cell maps the stock graphs push). Unlocks are saved as extra entries in the City Planner's own save
record, which the stock loader skips for keys that are not rewards. The notice is a real petition since round 2
(PETITION, section 8): stock petitioner queue, text records shipped as a netpack package, our ids kept out of the saved
queue. Without the package, the in-frame message box (section 5).

## 1. The row state (stock, SIMADV + SIMUI)

| step | code | what it does |
|---|---|---|
| list request | SIMUI catalog Init `0x1006749d` -> `0x1006950a` | city message {`0x2dc6d7f`, mode} (the create message calls it at SIMUI `0x100682e0`, lmselect measured) |
| landmark rows | SIMADV City Planner `0x1000b067` -> call at **`0x1000b0c9`** -> `0x1000b0dd` | one property item per landmark of the map at advisor+0xa4 whose vt+0x40 is 1: key `0xba64f91e/0xfa64f93a/0xfa64f957`, text `0x2ebe76b` / `0x2ebe7cb`, uint **`0xc2ebe7d0` = placed byte** (item vt+0x44) |
| items | SIMUI AddItem `0x1000c006` | vector obj+8..obj+0xc; enumerator obj vt+0xc, item = enum vt+0x18(index) |
| row text | builder `0x10068603`, `0x10068abd..0x10068b07` | landmark mode and `0xc2ebe7d0` != 0: row = sprintf("%s%s", "#7D81B5", name) (`0x100bf03c`, `0x100bf044`): grey |
| selection | winproc `0x1006751b`, call at **`0x1006759f`** -> `0x10069029` | landmark mode and `0xc2ebe7d0` > 0: label obj+0x58 = string 0x70 of `0x62e69238` ("Ya existente"), OK obj+0x64 vt+0xf4(2,0), obj+0x29 = 0 |
| OK / double click | winproc `0x1006751b` | double click (msg 0xf) returns at once when obj+0x29 == 0; WasOK needs obj+0x28 and obj+0x29 |

**Trap (measured).** The item's SetUint (vtable `0x100a27c8` +0x24 = `0x1000c48a`) builds a new holder and inserts it
with +0x10 = `0x1000c2f8`, a map insert that keeps an existing key: after it the stock 0 stayed (run 1: 99 rows marked,
none grey). LMLOCK finds the holder (+0xc = `0x1000c2c8`), takes its cIGZVariant (holder +0x10) and writes the storage
through AsSint32 (variant +0xac, the slot GetUint `0x1000c5ae` reads back). `lml_setuint`.

**Trap (measured, combined build).** lmselect's `lms_select_first` selects row 0 and, when obj+0x29 is still 0, calls
`0x10069029` directly. A locked row always leaves obj+0x29 = 0, so that call rewrote "Ya existente" over the condition
(`verify/lmlock/owner_shots/21`). Fixed with a function pointer in sc3resize_lmsel.c (`g_lms_after_select`) that LMLOCK
sets; NULL with LMLOCK absent or off.

## 2. What the game measures, and where LMLOCK reads it

City Planner advisor (SIMADV class 2, ctor `0x10006656`). Its tick `0x10009453` runs the snapshot (base+4 iface
vt+0x90 = `0x100094e7`) and the reward unlock `0x1000a324` (ecx = base). Its Init `0x10006c7f` runs on the base+0x14
iface (vtable `0x10030458` slot 0x24), so Init's +X is base+0x14+X and the snapshot's +X is base+4+X. Offsets below on
the base.

| measure | field / call | source | C-level | check |
|---|---|---|---|---|
| `pop` | u32 base+0x1f8 | residential layer (Init +0x2b0, iid `0x4106c508`) vt+0x78, the "Residentes" graph's source | C2, reward column a @`0x1000a324` | game: 151,600 = HUD |
| `year` | u32 base+0x204 | cISC3City::GetDate 2nd out (city vt+0x1e8) | C2, column b (ini 1975/1999/2050) | game: 2032 = HUD date |
| `funds` | i64 base+0x1f0 | layer iid `0xe11bcc69` vt+0x10 | C2, FUNDS_NEEDED_FOR_STOCK_EXCHANGE | game: 102,174 = HUD |
| `eq` / `le` | bytes base+0x1fc / +0x1fd | residential vt+0x84 / +0x8c = GetWorkforceEQ / GetWorkforceLE (SIMRCI `0x100251f6` / `0x10025292`: the cohort average of ages 20..65) | C3, EQ_NEEDED_* / LE_NEEDED_* | game: 102 / 64 = the getters called live; NOT the graphs (2.1) |
| `built <type> <n>` | building layer base+0x2d0 (Init +0x2bc, iid `0x20631788`) vt+0x60(type) | the snapshot stores types 3000, 5000, 8000, 12330, 12310 at base+0x20c..0x21c the same way (`0x100094e7`) | C3 | game: 12310 = 87 = snapshot +0x21c; rule `built 12310 88` locked "(hoy 87)", `built 12310 87` open |
| `rewards` | reward map base+0xb0, item +0x4d placed | `0x1000b32a` sets it | C2 | game: 13 |
| `landmarks` | landmark map base+0xa4, item vt+0x44 | `0x10008ef2` | C2 | game: 4, 5 after a placement |
| `rating` 0..100 | aura layer: city GetSpecificLayer(`0x259c03f`) (vt+0x1b8), QI `0x40ace11f` = cell map base, signed byte +0xa4 (month average, SIMMISC `0x10002b98`) | the "Aprobacion" graph pushes byte + 0x7f, scale 260 (`0x10002bcb`) | C3 | game: byte 48, graph 175 (`owner_shots/11`) |
| `crime` (below) | city vt+0x170 CrimeLayer, QI `0xa0ace10a` = base, byte +0xc4 (SIMSERV `0x10007a59`) | "Crimen" graph `0x100079d1` | C3 | game: 2 = graph 2 |
| `landvalue` | city vt+0x188 LandValueLayer, QI `0xa0ace10a` = base, byte +0xc0 (SIMRCI `0x1001d69b`) | "Valor del Terreno" graph | C3 | game: 92, graph 91..92 |
| `pollution` (below) | city vt+0x16c PollutionLayer: (water * 100 / max + air * 100 / max) / 2, cap 100 | "Polucion" graph `0x10007b5d` | C3 | game: 2 = graph 2 |

### 2.1 EQ and LE are the workforce values, not the graphs (round 2, measured)

The snapshot's EQ / LE are residential vt+0x84 / +0x8c, which CodeView names GetWorkforceEQ / GetWorkforceLE: both call
the cohort average vt+0x88 / +0x90 with ages 20..65 (`0x100251f6`: `vt+0x88(0x14, 0x41)`). The Educacion / Salud graphs
push vt+0x88 / +0x90 with ages 0..89 (GRAPH_SERIES 3, `0x10024347`). Measured live on Madison, 2034, with Frida calls of
the four getters (`verify/lmlock/RESULTS.md` 7): workforce EQ 102, graph EQ 93; workforce LE 64, graph LE 65. So `eq` /
`le` stay the workforce values (the stock reward rules EQ_NEEDED_FOR_UNIVERSITY etc. test exactly these, and rewlock
will show those rules), and the condition text says so now: "educación de la fuerza laboral 103 (hoy 102)" /
"workforce education 103 (now 102)" (keys `resize.lml_eq` / `resize.lml_le`, 7 tables).

Rating mapping: `rating N` = N % of the graph's range, (byte + 127) * 100 / 254. The owner's default `rating 55` = the
Aprobacion graph at 140 of its 0..254 values. Madison 2032: 175 = 68 %. The stock game shows the mayor rating only as
that graph (no number); with GRAPHAXIS the graph has a 0..260 axis. `aura vt+0x44` (PLACEHINTS' "city aura") is a
different value: 4 in the same city.

Stock reward conditions that are not measures (CIVIC_REWARD.md 2.2): the 12 petition answers (`0x1000abb2`), Military
Base placed, the Halloween / winter months. A rule can test a placed reward with `built <type> 1`.

## 3. Rules as data

`sc3resize.ini [lmlock] class1..class5` (defaults = the owner's option B: `pop 2000` / `pop 10000` / `pop 30000, rating
55` / `pop 75000, eq 100, rewards 2` / `pop 150000, funds 100000, rewards 4`), per landmark
`<PlugIn>\bldimport\bldimport_landmarks.ini [<group>,<instance>] lock=`, and the owner's own
`sc3resize.ini [lmlock_landmarks] <group>,<instance>=<rule>` (wins). Class = lmselect's `lms_class(key)` (it answers
with LMSEL off too); without sc3resize_lmsel.c in the build every landmark uses class 3. Syntax: STATUS_lmlock.md. A
rule that does not parse is logged at load and never unlocks.

## 4. Unlocked state: saved, stock-safe

Decided with evidence: recomputing on load would re-lock a landmark when its condition stops holding (population falls)
and repeat its notice; the stock rewards keep "unlocked" once set (saved, CIVIC_REWARD.md 2.3). So LMLOCK saves.

| piece | code |
|---|---|
| record | City Planner Save `0x100073b3`, record {`0x206c6e7c`, `0xc28d0b6e`, 0}: count, then per item key (vt+0x2c -> vt+0x14, written vt+0xa8) + byte vt+0x44 + byte vt+0x40 |
| append | 7 bytes at **`0x1000747f`** (after the item loop, before the count): our fake items (key, 0, `'L'`) pushed with the vector's own push_back `0x1000b98f` |
| load | stock `0x100071ed` matches each entry only against the reward map (base+0xb0) and skips any other key `[CONFIRMED @ 0x100071ed]`; 7 bytes at **`0x100072cd`** (after both bytes are read) give LMLOCK each entry; second byte `'L'` + landmark key = unlocked |
| reset | vtable `0x10030458` slot 0x1c (`0x10030474` = `0x100071ed`) wrapped: our set cleared before the stock load; a city that starts without a load is caught in the tick (city pointer changed) |
| first tick | conditions already met on the first tick of a city unlock silently (no flood of notices on load) |

Measured: 3 unlocks saved, 3 restored on reload; the same save opened with LMLOCK off lists stock (only the two placed
landmarks grey); its Rewards window equals the original Madison's. The stock game was not run on it here: the stock
control does not load while unfocused (STATUS, needs owner check).

## 5. The notice, and what a stock petition needs

Built: the in-frame message box sc3resize draws for PICKER (`pkr_toast_pre`), 9 s, one per tick: "Nuevo edificio
destacado disponible: X" or "19 edificios destacados nuevos (Gigantes), entre ellos X".

The stock petition path, read end to end:

| piece | code | consequence for a new petition id |
|---|---|---|
| raise | City Planner `FUN_1001dcbd(advisor+4, id, 0)` -> `0x10020837` -> `0x100208ac(mgr, id, p2, 1, 0, 0)`: queued once (`0x100230b0`), 0x1c record | a call, cheap |
| texts | `0x1001fe57(mgr, id, kind, out)`: group = mgr vt+0x2c (`0x1001fdec`: first group of `PETITIONER_STRINGS_<kind>` whose {`0x2026960b`, group, id} exists in the resource manager), out = cSC3String(id, group) (`0x1002a207`: a resource-backed string) | 10 text records per id (ADVICE, BUTTON1/2, HEADING, MESSAGE, NAME, REACTION1/2, TICKER, TICKER_X/Y), resources, not strings a mod can hand over |
| language | text records come from the loaded segments; per-language text lives in `Res\Text\<lang>\*.IXF` (netpack writes `SC3StringsNetpack*.IXF` there, `netpack.py` 22, 101) | one IXF per language, 7 files; a plugin .dat would show one language to everybody |
| no text | SIMUI petition window `0x1000690a`: a NULL heading becomes sprintf "Pet Hdr 0x%08lX %ld" (`0x100be1f8`) | a missing record shows debug text `[static, not run]` |
| answer | `0x1002096a`: ids 1..303 go through a byte table (`0x10021051`) to the advisors; `0x10020997 cmp eax, 0x12e; ja` returns 0 for any other id | an id > 303 is answer-safe |
| save | petitioner manager Save `0x1001e98d` record {`0x206c6e7c`, `0x2619041`} writes the queue (`0x1002427b`), load `0x10024316` | an unanswered landmark petition goes into the save and the stock game reads it; with our texts absent there it shows the debug text |
| size cap | `NumberOfPetitionerMessages` / `PETITIONER_ADVICE_MAPPING` are in PetitionerManager.ini but no module's strings hold those keys | no 210 cap `[CONFIRMED: absent from every export's strings.csv]` |
| face | `PetitionerExtraInfo.ini` id -> (picture, ?) via `LAB_1001fdd8` | a row per id, or a default `[UNCERTAIN: default not read]` |

So a petition per class (5 ids > 303) is data plus a call, plus two extras that make it more than that: the texts must
ship as 7 per-language IXF files (a new package in the release, not the bldimport plugin), and the queue is saved, so
LMLOCK would also have to take its ids out of the queue before the petitioner Save (one more hook at `0x1001e98d`) to
keep saves clean for the stock game. Estimated cost: one session (generator from the sc3lang tables with
`ixf_insert.new_container`, release packaging, raise call in the tick, a Save filter, checks in two languages and in the
stock game by the owner). Built in round 2 (section 8), with two corrections to this table: the queue drops a
petition that is not raised again each month, and the strings group list needs no SYS.PAK edit (the stock groups
take the new instances).

## 6. Round 2 note: the same view in the Rewards list

City Planner list `0x1000b1dd` adds an item only when placed == 0 and unlocked == 1 (or byte +0x30d, dead in stock).
For greyed locked rewards with their condition: add the locked rows there (same item builder, value 2), and patch the
two mode tests that limit the grey state to landmarks: builder `0x10068abd cmp [edi+0x24], 0x22e92581` and selection
`0x10069029` (`*(this+0x24) == 0x22e92581` before the label / OK block). The condition text comes from the reward row
columns a (population), b (year) and the own-rule switch of `0x1000a324` (2.2): each case maps to a measure above
(EQ, LE, funds, airports = `built 12310`, parks = `built 14310`, Military Base = `built 11002`); the 12 petition
rewards can only say "a petition".

## 7. Open

- The stock game on a city saved with locks on and a petition waiting: run in round 2 with `sc3dev run -Stock`. Its
  SIMADV read the save (queue of 25 records = the record's count, no landmark petition id, process alive). The stock
  renderer stays black while unfocused, so the owner still has to look at the city in the stock game (STATUS).
- Closed in round 2: `eq` / `le` against their graphs (2.1, they differ by design), `built <type> <n>` (in game).

## 8. PETITION: the real advisor petition (round 2, lmpet)

Block PETITION at the end of `re/harness/src/sc3resize_lmlock.c`, switch `sc3resize.ini [lmlock] petition=1` (default)
/ `SC3RESIZE_LMPET`, acts only when LMLOCK is on. Checked in game: `verify/lmlock/RESULTS.md` 6.

**Ids and texts.** 6 petition ids `0x4C4D5000` + lmselect class (0 = no class). Each has the four records the stock
reward petitions have (ids 1 / 4 / 7 / 10 in `Sc3StringsPetitioner*.IXF`: NAME, HEADING, MESSAGE, TICKER, no BUTTON /
REACTION / ADVICE records, so the window shows one "Descartar"), in the stock groups `0x826DD2D0`, `0xC26DD29B`,
`0xC26DD2AB`, `0x026DD322` (SYS.PAK PetitionerManager.ini `[PETITIONER_STRINGS_*]`, first entry of each), and a
PetitionerExtraInfo.ini row `0x4C4D500n=2,0` (the reward petitions' face; with no row `0x10022bb1` zeroes the face key).

**Route: a netpack package** (`re/tools/netmod/examples/landmark_petitions`, written by `re/tools/lmpet_pack.py`),
text-only like `highway_ask`. netpack writes one IXF per group and language (`Res\Text\<lang>\SC3StringsNetpack_<group>.IXF`,
28 files), appends their lines to SYS.PAK Default.ini `[DBSegments]` under the group keys (the resource manager opens
only listed IXF, netpack arm O; the shipped list already repeats a key) and adds the 6 PetitionerExtraInfo rows. sc3netmod
serves them from its overlay; without it the game is stock. Not a plugin .dat: one text for every language. Not
OVMERGE: it merges other mods' edits of overlay files and carries no new data. Release step (orchestrator):
`py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/landmark_petitions --tree <stage source>`.

netpack puts the English text in `Res\Text\ENGLISH` (owner 2026-11-17, `netpack.py` `_names`), the folder both a US game
and the owner's Spanish install read. The package sets `"lang_twin": true` (lmlang, 2026-12-01, `verify/lmlang/RESULTS.md`),
so netpack also writes its Spanish texts as twins in `overlay\langtwin\es\`. sc3netmod LANGTWIN serves them when that
folder's Preferences title reads Spanish, so the petition follows the game's language: Spanish on the owner's install,
English on a US game (both checked in game). The other packages do not set the flag and still read English there.

| piece | stock code | what PETITION does |
|---|---|---|
| raise | `0x1002087a(mgr, id, 0, 1)` -> `0x100208ac`: record 0x1c, +0x11 life 1, +0x14 0 (not sticky), queued once (`0x100230b0`), arrival ticker (`0x10022fd2` -> `0x10023cae` kind 8) | `lmp_pump` on the City Planner tick; mgr = city vt+0x1b4 (SIMCITY `0x10002c1a`: city+0x120) |
| keep | each month `0x1001ff04`: the aging `0x100240ab` erases a non-sticky record whose seen byte +0x16 is 0, then `0x10024059` clears +0x16 on all; raising an id again sets it (`0x100230b0`) | raised again every tick while unanswered (measured: without it both petitions were gone a month later) |
| text | `0x1001fe57` -> GetPetitionerStringGroup vt+0x2c (`0x1001fdec`), 0 when no group holds the record | `lmp_has_text` asks for kind 4 (MESSAGE) first; 0 = package missing = the in-frame box |
| window | SIMUI `0x1000690a` -> GetPetitionerStructureFromID vt+0x1c (slot `0x10031520` = `0x10021b7c` -> `0x10023539`): record [4] name, [5] heading, [6] message, cRZString each | slot wrapped: `%LANDMARK%` in [6] becomes the name (attrib GetName) or "<n> landmarks, among them <name>" (cRZString vt+0xc assign, as `0x1002a46a`); ReplaceParameters `0x1002a6d3` leaves unknown tokens alone |
| answer | SIMUI `0x10007c7a` -> vt+0x24 `0x1002096a`(id, 0/1/2): `0x10024033` (ticker only for 1 / 2), `0x100231b6` sets +0x13 (needs +0x11, +0x14 or +0x15), `0x10021180`, then `id - 1 < 0x12f` fails: returns 0, no advisor dispatch | nothing: an answered record is not raised again, the next aging erases it, and the class can petition again |
| save | petitioner Save `0x1001e98d` (vtable `0x1003148c` slot 0x28 = `0x100314b4`, this = mgr + 8) -> `0x1002427b`: u32 1, count, version, 1, records | slot wrapped: our nodes unlinked under the queue lock (list next / prev / record, as `0x100246d4`), stock write, relinked in reverse order |
| reload | the petitioner load `0x10024316` re-inserts the saved records | an unanswered petition is kept as an entry of LMLOCK's City Planner record {id, landmark group, instance}, second byte = count (the stock loader `0x100071ed` compares the full key with the rewards: skipped); raised again on the first tick |

The words the mod writes into the message ("%d landmarks, among them %s", key `resize.lmp_many`) follow the records'
language: the mods' table, except English when the mods' language is es and no Spanish twin is served
(`sc3netmod_langtwin()` export: older sc3netmod, `SC3NETMOD_LANGTWIN=0`, or a package installed without twins).

