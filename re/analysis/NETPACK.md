# netpack: network mod packages (netmod framework step 1, 2026-10-13)

**Status: game-proven on stock DLLs** (`verify/netpack/RESULTS.md`, PRE `8b381a8`). Two example packages installed
by the tool render in game (blue variant road 20029, red-reskinned highway 73), the variant's name shows in the query
dialog, and uninstalling them leaves the test tree byte-identical to the stock install (3,488 of 3,488 files).

Owner intent: a framework to add textures, artwork, interactions and variants to the existing game. The blue road is
a test fixture, not content.

Files: `re/tools/netmod/netpack.py` (CLI), `netpack_rules.py` (rule edits, also a library for the netrules editor),
`netpack.schema.json` (manifest JSON Schema, draft 2020-12), `examples/example_blue_road`, `examples/example_reskin`,
`re/harness/src/sc3netmod.c` (overlay + per-package variant tables).

## 1. A package

One folder, one `manifest.json`, optional PNG art. Nothing else.

```json
{
  "netpack": 1, "name": "example_blue_road", "version": "1.0.0", "author": "...", "description": "...",
  "game": {"Apps/SIMNTWRK.DLL": "<sha256 of the stock file the package was made against>"},
  "variants": [{"id": 20029, "base": 29, "network": "ROAD", "name": {"*": "Blue road", "ENGLISH": "Carretera azul"},
                "art": {"from": 29, "recolor": "blue"}, "trblkatt": "copy_base"}],
  "reskins":  [{"piece": 73, "art": {"recolor": "red"}}],
  "rule_edits": [{"op": "set_results", "file": "ROAD_GRND_SimpleRules.txt", "rule": 15,
                  "expect": {"selector": 10, "conds": [], "results": [[255, 29, 1]]}, "results": [[255, 20029, 1]]}],
  "ini":      [{"file": "Occupant.ini", "section": "...", "key": "...", "value": "...", "op": "set"}]
}
```

| part | meaning | checks (`validate`, `install`) |
|---|---|---|
| `game` | path -> sha256 anchors | refused if the tree's file differs |
| `variants[]` | a NEW piece id that behaves as `base` (exemplar, cost, traffic, crossings, saved id) and draws its own art | id 1..65535, no stock exemplar, not 15130..15141 (`FUN_1001a5f2`), not in the Set; base has an exemplar and is in `<network>_GRND_Set.txt`; no other installed package declares the id |
| `variants[].art` | start from the frames of `from` (default `base`), optional `recolor`, then any `png_dir` PNG replaces its frame | PNG size must equal the frame (`sprite_patch.image_to_surface`); a PNG that names no frame is refused |
| `variants[].name` | piece name, one string or `{language folder or "*": text}` | written per `Apps\Res\Text\<folder>` |
| `texts[]` (task hwask) | free-standing strings `{group, id, text}`, text one string or `{language folder or "*": text}`; identical entries in two packages merge | `Apps\Res\Text\<folder>\SC3StringsNetpack_<GROUP>.IXF` per group + a SYS.PAK `[DBSegments]` line under the group's key (HWY_ASK.md 2) |
| `variants[].trblkatt` | `copy_base` (default): the base's TrBlkAtt records re-keyed to the new id, every language; `none` | the reserved index must have room (161 free slots per language) |
| `reskins[]` | new art for the frames of an EXISTING piece | no two packages reskin the same frame table; pieces that share the table are reported |
| `rule_edits[]` | TilingRules edits, section 4 (format agreed with netrules) | stock rule N must exist and equal `expect`; `rulecheck` ERROR refuses, WARNING / INFO reported (4.1) |
| `ini[]` | keys inside a SYS.PAK member: `set` (existing key), `add` (new key), `append` (line even if the key exists) | member, section and key found exactly as required |
| `ramps[]` | hardcoded SIMNTWRK piece tables (on-ramp tool, tunnels, slope pieces): `{"table", "from", "to", "slots"?}`, task netramp, `NET_RAMPS.md` | table and slot exist and hold `from`; `to` is a variant of that base or a stock piece of the same Sets; one package per slot |

Art file names inside `png_dir`: frame position k in the piece's table -> `z{zoom}_r{rot}.png` with zoom `(k % 20) // 4`,
rotation slot `k % 4`, layer `k // 20` (`l{layer}_z.._r...png` for layer > 0); the layout netcat measured over all 380
pieces. `netpack.py export-art <piece> <dir>` writes the stock frames under exactly these names, which is the starting
point for authoring. Transparency is the colour key: alpha below 128 = transparent.

Recolour: `blue` and `green` are newpiece.py's 5/6/5 tints (the 20029 art game-proven in `verify/newpiece`); `red`,
`gray`, `yellow` or `{"mul": [r,g,b], "add": [r,g,b]}` work on 8-bit channels. No pixel can land on the colour key.

## 2. What install builds (all packages merged, every time, from the stock files)

Merge order is package NAME order, so install order does not change a byte (selftest U3).

| output | content | why there |
|---|---|---|
| `Apps\Res\Occupant\OccupantAttribs_Korea.IXF` | one exemplar per variant: the base's TKB1 record, prop 0x67 -> `{0x6300, 0x55908ADB, id}`, prop 0x6D -> `{0x2026960B, 0xA1096A4F, id}` when named | SYS.PAK `Default.ini [DBSegments] 0x55908ADC` lists it, GOG does not ship it (`NEW_PIECE.md` 2) |
| `Apps\Res\Sprites\CSAttrib_Korea.IXF` | one frame table per variant, frames pointed at the new records | `[DBSegments] 0x55908ADB` |
| `Apps\Res\Sprites\4E3D00nn_netpack.DAT` | anchor (verbatim) + pixel record per distinct source frame, key `(group, piece << 16 | ordinal)`; a new group every 1,022 records | `Res\Sprites\*.DAT` is listed at startup (arm F: SC3U and SIMSPR call `FindFirstFileA "...\Res\Sprites\*.DAT"`) |
| `Apps\Res\Sprites\CSATTRIB.IXF` (or whichever CSAttrib holds the table) | copy with each reskinned piece's frame table rewritten in place (same size: only the frames' group/instance change) | the stock exemplar keeps pointing at its table, so no exemplar edit |
| `Apps\Res\SSimData\<lang>\TrBlkAtt.IXF` | copy + appended records, old bytes kept (`ixf_insert.append`) | no loose override exists for it (`NETMOD_CATALOG.md` 5) |
| `Apps\Res\TilingRules\<NET>_GRND_Set.txt` + edited rule files | variant ids added to the Set, then the packages' rule edits | the tiler reads these loose files (`TILINGRULES.md` T0) |
| `Apps\Res\Text\<lang>\SC3StringsNetpack.IXF` | name records `{0x2026960B, 0xA1096A4F, id}`, u32 length + cp1252 text | new file |
| `Apps\Sys\SYS.PAK` | copy with `Default.ini [DBSegments]` += `0xa1096a4f=0x80c381d7;Res\Text\%Language%\SC3StringsNetpack.IXF` (only when a variant is named) plus the packages' `ini` edits | the text containers are opened by the names in that list, not by folder listing (arm O); the shipped list already repeats key 0xa1096a4f (`SC3StringsBuildings.IXF`, `SC3StringsBuildings_Holidays.IXF`); SYS.PAK wins over loose ini files `[CONFIRMED @ 0x004872e8]` |
| `mods\netmod\tables\<package>.txt` | `<variant> <base>` per line | read by `sc3netmod.dll` (section 5) |

Measured in arm N: a SYS.PAK whose `Default.ini` grew by one line (+67 bytes, rebuilt by `syspak_parse.build`) loads,
and the container it names is opened. That is the first game load of a length-changing SYS.PAK in this project, and it
closes gap 1 of the capability map in practice: a package can add `[DBSegments]` lines, so the Korea pair is no longer
the only place new containers can go. netpack still merges into the Korea pair (1,023 variants fit).
Correction 2026-11-10 (verify/batslots): 1,023 is the stock 0x5000-byte index. `ixf_insert.new_container` grows the
index, and records past it load in game: growable 36001 at slot 1,231 and the 16 bat_slots ids in a 1,248-record
`OccupantAttribs_Korea.IXF` all grew. No upper limit was found.

## 3. Delivery: overlay (default) vs direct, decided by arm F

**Overlay.** `install` writes the outputs under `<root>\mods\netmod\overlay\<same relative path>` and nothing under
`Apps\`. `sc3netmod.dll` hooks the import slots of `CreateFileA`, `GetFileAttributesA`, `FindFirstFileA`,
`FindNextFileA`, `FindClose` (and `LoadLibraryA/ExA`, to hook each module as it loads) in every module of the game:
a read-only open of `<root>\X` is served from `overlay\X` when that file exists, and a listing of a folder the overlay
mirrors is merged (stock entries first, overlay-only names after). Basis: every game module imports those functions
from KERNEL32.dll by name, ANSI only, and `fopen`/`_sopen` reach `CreateFileA` through the shipped `MSVCRT.DLL`'s own
import (import tables read with pefile).

Arm F (newpiece's blue road files only in the overlay, `SC3NETMOD_FILELOG=1`), every class of file the format uses was
seen going through a hook and served from the overlay, with the calling module:

| file | opened by | how |
|---|---|---|
| `TilingRules\ROAD_GRND_Set.txt`, `ROAD_GRND_SimpleRules.txt` | SIMNTWRK.DLL | `GetFileAttributesA` then `CreateFileA`, redirected |
| `Occupant\OccupantAttribs_Korea.IXF`, `Sprites\CSAttrib_Korea.IXF`, `SSimData\English\TrBlkAtt.IXF` | GZResourceD.dll | `CreateFileA`, redirected |
| `Sprites\*.DAT` listing | SC3U.exe, SIMSPR.DLL | `FindFirstFileA`, merged: 31 entries, 1 from the overlay |
| `Sprites\4E3D0001_NewPiece20029.DAT` | SIMSPR.DLL | `GetFileAttributesA` + `CreateFileA`, redirected |
| `Sys\SYS.PAK` (arm N) | SC3U.exe, simvariables.dll, SIMINIT.DLL | redirected |
| `Text\English\SC3StringsNetpack.IXF` (arm N) | GZResourceD.dll | redirected |

and the blue straights drew. `link_tree.py --verify` after the run: 3,488 linked, 0 de-linked, so the stock files
were not touched. Overlay is therefore the default: the stock install is never written, uninstall is deleting a
folder, and a game started without the DLL is exactly stock.

**Direct** (`install --mode direct`) writes the same files into `Apps\`, for a game run without `sc3netmod.dll`.
Every replaced stock file is copied to `mods\netmod\backup\` first (hash in the ledger), and every target is deleted
before it is written, so a hard-linked tree never writes through to its source. Without the DLL a variant loses the
crossings and the stock-safe saves (`NEW_PIECE.md` 4); reskins and names do not need the DLL.

Ledger: `<root>\mods\netmod\ledger.json` (mode, packages, every output file with its sha256 and, in direct mode, the
stock file's sha256). Installed package sources are copied to `mods\netmod\packs\<name>\` so uninstall and re-merge
do not depend on the original folder. A tree with a `mods\netmod` folder but no ledger, or with newpiece.py files in
`Apps\Res` that no ledger owns, is refused.

## 4. Rule edits (`netpack_rules.py`, format agreed with `netrules`)

The sibling `netrules` (tiler simulator and rule editor) owns the semantics; `netpack_rules.py` is the one
implementation, used by netpack and offered to `netrules apply-edits`. Manifest key `rule_edits`, applied in order:

```
{"op": "set_results", "file": F, "rule": N, "expect": RULE, "results": [[dir, id, state], ...]}
{"op": "insert_rule", "file": F, "at": N | "end", "rule": RULE}
{"op": "delete_rule", "file": F, "rule": N, "expect": RULE}
{"op": "list_add" | "list_remove", "file": "<NET>_GRND_Set.txt" | "DIAG_Set.txt" | "<NET>_GRND_Protected.txt", "ids": [...]}
{"op": "convert_add" | "convert_remove", "file": "<NET>_GRND_Convert.txt" | "..._Complex_Convert.txt", "from": [id, state], "to": [id, state]}
RULE = {"selector": int, "conds": [[dir, id, state], ...], "results": [[dir, id, state], ...]}
```

- No byte offsets and no raw values: a record is `[dir, id, state]` (dir 0..23 or 255 = the tile itself; id 0 with
  state 5 / 1 / 0 = empty / pending / foreign). Header counts are recomputed.
- `rule` and `at` are 0-based indexes into the STOCK file. All installed packages' edits to one file are applied in
  one pass, so an insert by one package never shifts another package's indexes. `expect` is required on
  `set_results` and `delete_rule`: the edit is refused when the rule's current content differs, which also refuses a
  second package editing a rule the first already changed. Several inserts at one index keep list order.
- `list_add` skips ids already present; `list_remove` and `convert_remove` refuse an absent item. `convert_add`
  appends (the game takes the last matching row, per netrules).
- Untouched rules and lines are re-emitted byte for byte; every live rule file round-trips identical. DEAD files are
  refused. What a rule may contain and what can match is judged by `rulecheck.py` (4.1), not by this module.
- `netpack.py new` writes the edits for the chosen base: the bare rules with selectors 10 and 5 (the plain straights,
  T2-proven for road 29), else the first bare rule that places the base.

The two edits of `example_blue_road` (stock rules 15 and 21) produce the same bytes as newpiece.py's `rules_retarget`,
the game-proven 20029 edit (selftest).

Library use: `netpack_rules.apply(file_name, stock_bytes, edits) -> bytes`; `check(stock_files, new_files) ->
[rulecheck.Finding]`; `parse_rules` (each `Rule` has `stock_no`, `sel`, `conds`, `results`, `as_dict()`),
`result_ids`, `family`, `stage_mode` (= `rulecheck.stage_mode`, the 18 files `tiler.Rules.FILES` binds).

### 4.1 Rule findings: one checker for netpack and netrules (`rulecheck.py`, 2026-10-13, child/packlint)

`validate`, `build` and `install` lay the merged TilingRules files over the stock ones and keep the findings the
merge ADDS (compared by a position-free key, so an insert does not re-report every rule after it). It is the same
call `netrules lint --rules <merged> --base <stock>` and `netrules apply-edits` make, so both tools print the same
finding, word for word, for the same input (selftest U7 compares them). The bounds come from `tiler.py`, the
re-implementation validated in `TILER_SIM.md`, and the functions it cites:

| severity | effect | kinds |
|---|---|---|
| ERROR | refuses the package (`validate` exits non-zero); `netrules lint` exits 1 | `misparse`: the file read the way `FUN_10022676` reads it (a token state machine: a rule is stored when its `4,N` result count is reached, `2,N` is never used, the selector resets to 0 after each rule) gives other rules than its `1,` records. `bad-value`: a dir outside the 25-entry table `FUN_1002205c` reads at `0x10032134` (entries 24..31 hold zero offsets, 32 on are other data), a dir over one byte, an id over 65535, a state over 3 with an id, id 0 with a state other than 5 / 1 / 0 |
| WARNING | reported, in `BUILD.json` `warnings` | `never-matches`: a Complex selector other than 0x100 or 0 (`FUN_10019768` writes no mask bit in mode 0x18), a Simple / final selector bit >= the mode, a Simple / final condition outside dirs 0..7 or with id 0 off the centre, two conditions at one dir. `shadowed`: an earlier rule always matches first (`FUN_100228ff`, `FUN_100222f9`; in Complex 0 and 0x100 both match). `unknown-id`: a result id in no Set file |
| INFO | printed | `duplicate`: the same rule as an earlier one, conditions in another order |

Legal and not reported (the old `netpack_rules.lint()` refused them): a result at any of the 24 dirs in any stage
(`FUN_10016327` never compares a result dir with the mode), and a final-stage condition at the diagonals 4..7
(`FUN_1001a056` sets the dir with no mode test). A ComplexRules selector other than 0x100 / 0, which the old lint
accepted, is now a WARNING.

Edit refusals stay in `netpack_rules.apply` (ERROR, the edit cannot apply): bad shape, `expect` differing from the
stock rule, the same stock rule edited twice, an index past the stock file, a record `rulecheck.record_problem`
rejects. `netpack.schema.json` keeps the record domain for authors' editors; selftest U7 pins it to
`rulecheck.record_problem` (dir 31, which the parser reads as self like 255, is the one value only rulecheck takes).
Stock rules: 0 ERROR, 75 WARNING (shadowed), 440 INFO (duplicate). The two example packages add none, and build the
same 25 files byte for byte as before the change.

## 5. sc3netmod.dll changes

- Overlay block (section 3). Off with `SC3NETMOD_OVERLAY=0`; nothing is hooked when `mods\netmod\overlay` is absent.
  `SC3NETMOD_FILELOG=1` logs every hooked call under `Apps\Res` with the calling module.
- Variant tables: every `<root>\mods\netmod\tables\*.txt` in name order, then `Apps\Res\netmod_variants.txt`
  (newpiece.py installs). A variant two tables give different bases is dropped and logged. `SC3NETMOD_TABLE=<file>`
  still reads that one file only. `SC3NETMOD_CROSS=0` and `SC3NETMOD_SAVEBASE=0` are unchanged.

## 6. CLI

```
py -3.12 re/tools/netmod/netpack.py new <dir> [--id 20100 --base 29]   # scaffold: one green variant + its two rule edits
py -3.12 re/tools/netmod/netpack.py export-art <piece> <dir>           # stock frames as PNG, to paint over
py -3.12 re/tools/netmod/netpack.py validate <pack> [--tree <game>]    # alone, or merged with what <game> has installed
py -3.12 re/tools/netmod/netpack.py build <pack> --out <dir>           # deterministic outputs + BUILD.json (inspection)
py -3.12 re/tools/netmod/netpack.py install <pack> --tree <game> [--mode overlay|direct]
py -3.12 re/tools/netmod/netpack.py uninstall <name> --tree <game>
py -3.12 re/tools/netmod/netpack.py list --tree <game>
py -3.12 re/tools/netmod/netpack.py selftest                           # U1..U5 on temporary hard-linked trees
```
The stock files are read from `$SC3_GAME_ROOT` (or the main checkout). `install` refuses the dev install and
`Simcity_stock` unless `--allow-tree`.

## 7. Limits and open points

- Art keeps the source frame sizes (anchor + `.SII` untouched, `SPRITE_MODDING.md` rule 1). Format-0 alpha masks are
  copied, not recoloured.
- A variant's art always derives from STOCK frames, never from another package's reskin.
- A crossing over a variant uses the stock crossing tile (`NETVARIANT.md`); variants of rail, power, highway, pipe,
  subway and bridges as bases are accepted by the format but not proven in game (crossings for them are not wired).
- TrBlkAtt has 161 free index slots per language; `install` refuses past that (it never moves old payloads).
- `ini` edits other than the `[DBSegments]` line were not run in game. Occupant.ini keys are only names; nothing found
  so far reads them for network pieces.
- Not tested: 1024 cities, the owner's dev install (MAIN\Apps), the release layout with the DLL in Apps, two packages
  editing the same rule (the second edit's match then sees the first edit's result and fails loudly if it changed).

## 8. Highways, bridges, crossings (task netbridge, 2026-10-13)

Three manifest additions, game-proven on stock DLLs (`NETBRIDGE.md`, `verify/netbridge/RESULTS.md`): variants inherit
their base's Set / DIAG / Protected membership, Convert rows and Collapse groups (`"inherit"`, default true);
`"replace_base": true` retargets every rule RESULT that places the base; `bridges` inserts / deletes records of the four
Bridges files; `crossings` gives a variant its own crossing piece (`mods\netmod\cross\<package>.txt`, read by
`sc3netmod.dll` XCROSS). Code: `netpack_bridges.py`. Selftest U8..U10.

## 9. Lanes and connections (task lanekit, 2026-10-13)

Two manifest keys, code `netpack_lanes.py`, format and semantics `NET_LANES.md` (game-proven: `verify/lanekit/RESULTS.md`):

```json
"lanes":    [{"piece": 20400, "spec": "quarter.lanes.json", "langs": ["ENGLISH"]}],
"connects": [{"piece": 73, "road": [["z-", "z+"]]}, {"piece": 15051, "road": {"low": [], "high": []}}]
```

| key | effect | where it lands |
|---|---|---|
| `lanes[].spec` | a lanekit spec (file in the package folder or inline): street-sim lanes for the states it lists, every language folder (`langs` to narrow), English-UK mirrored unless `"mirror_uk": false`; its own `connects` key, if any, sets the turn matrix | variant: its TrBlkAtt records (replacing the `copy_base` ones) and its Korea exemplar. Stock piece: copies of `SSimData\<lang>\TrBlkAtt.IXF` with the records replaced |
| `connects[]` | turn matrix only: `road` / `rail` / `subway` = exemplar props 310 / 311 / 312. A list sets the low half and its transpose as the high half (the rule of all 311 stock masks), `{"low", "high"}` sets both, `"auto"` is not allowed here (no lanes) | variant: its Korea exemplar. Stock piece: a copy of the Occupant container that holds its exemplar |

Stock records and exemplars are replaced with `netpack_lanes.replace_records`: the new payload is appended, the index
slot re-pointed, every other record keeps offset and bytes. One package per (piece, lanes) and per (piece, connects).
Checks: ERROR = spec does not compile, a node outside -16..271, an exit code over 31, no exemplar for a matrix edit,
two packages on one piece. WARNING = a lane turn missing from the low half, a used side with no arm in either half
(the tiler will not connect it), a matrix turn no lane drives, a curve whose end points are not the lane's nodes in some
language. Examples: `example_lanes_t_exit_only`, `example_connects_hway_block`, `roundabout` (the 20400 demo: art recipe + lanes + template in one package).

## 10. Templates: multi-cell intersections (task multitile, 2026-10-13)

Manifest section `templates` (schema `template`, `template_cell`): a fixed block of pieces the player places in one
click with the On-ramp tool in template mode (keys T / R, sc3netmod TMPL block). netpack checks shape, states, arms
(exemplar connectivity), inner arms, exits and the 4 generated rotations; install adds the template pieces to their
network's Protected list (so later retiles keep them), one Collapse.txt group per package (so demolish takes the whole
block), and `tmpl` lines to `mods\netmod\tables\<package>.txt`. Simulator: `netpack_templates.py place`. Game-proven
on stock DLLs, guide and evidence: `MULTITILE.md`, `verify/multitile/RESULTS.md`.

Also fixed in that task: `recolor` given as `{"mul": [r,g,b], "add": [r,g,b]}` failed with `unhashable type: 'dict'`
(the preset lookup hashed the spec before checking it was a string).

## 11. Piece id ranges (grants)

New piece / variant ids are granted per package so packages never overlap. `netpack.py validate` already refuses an
id another installed package holds; this list is the record of what is reserved even when not installed.

| ids | package / owner | granted |
|---|---|---|
| 20400.. 29999 | netmod packages of the 2026-10 rounds (roundabouts, avenues, boulevards, highways, bridge styles, ...) | 2026-10 |
| 30000..30069 (used), 30070..30099 (spare) | `diagonal_xnet` (task diagxnet; `xnet_build.py` IDS narrowed from 30000..30199 to 30000..30099 on 2026-12-06) | 2026-11-16 |
| 30100..30149 | `bridge_underpass` (task forcebridge): a network under a bridge deck; 30100..30111 variants of 69, 30112..30121 road under a road deck (variants of the deck pieces, round 3), 30122..30143 the same 22 drawn for a drop of 3 | 2026-12-06 (orchestrator, round 12-06) |
| 30200..30376, 30400..30403 | avenue / boulevard packages (dbv, diagonal sets) | 2026-11 |
| 31000..31199 | `bridge_onepiece` (task spbridge): parallel road bridges drawn as one bridge; 0.2.0 uses 31000..31137 (ramp cells 31000..31002, 31009..31011; approach decks 31120..31137). Slots must never move: a save restores an id whatever its base is now | 2026-12-07 (orchestrator, round 12-06 part 3) |
| 31200..31999 | bridge material variants (task bridgemat) and their one-piece forms: six `bridge_mat_*` packages in blocks of 100, 31200..31787 used | 2026-12-07 (orchestrator, round 12-06 part 4) |
| 31800..31999 | `bridge_viaduct` (task viaduct): 31800..31803 pier and ramp pieces, 31804..31809 reserved, 31810..31821 one-piece forms, 31822..31999 free | 2026-12-07 (orchestrator, round 12-06 part 4) |
| 32000..32799 | decorated bridges (task bridgedeco): `bridge_deco_lamps` / `towers` / `statues` / `obelisks`, package k at 32000 + 200 k, pieces from slot 0, one-piece forms from slot 40; used 32000..32051, 32200..32257, 32400..32457, 32600..32657 | 2026-12-07 (orchestrator, round 12-06 part 4) |
| 32800..33599 | one-piece rail bridges (task hwrail1): `bridge_onepiece_rail` uses 32800..32817 (3 per rail bridge piece 59, 16002, 90, 60, 16003, 91, in that order); 32818..33599 free. Slots never move | 2026-12-07 (orchestrator, round 12-06 part 4) |
| 33600..33799 | look-only twins of the slope / transition cells before a boulevard bridge (task bridgelanes, block ABT, package `avenue_bridge` 0.4.0): 33600..33611 used; avenues reuse avenue_lanes twins 21728..21731 | 2026-12-08 (orchestrator, round 12-06 part 5) |
| 33800..33899 | `highway_fork` (task berlint, block HWFORK): highway fork junction where two diagonal legs land on a through highway (stock 15149 cells): pieces 33800..33809, lit twins 33850..33859, lane curves 33860..33877 used, 33878..33899 free. Slots never move | 2026-12-09 (orchestrator, round 12-09) |
| 33900..33919 | `tunnel_twin` (task avtunnel): tunnel portal variants with the layer-1 side wing blanked, for two or three portals side by side (2.0.0 wide portals: 64 = 33900 / 33901 / 33902 / 33906 / 33907, 63 = 33903 / 33904 / 33905 / 33908 / 33909; 33910..33919 spare). Slots never move | 2026-12-10 (orchestrator, round 12-10) |
| 34000..35999 | `bridge_underpass` 0.4.0 (task underbridge2): road / rail crossing pieces under every bridge look, fixed slots per look; 34000..34575 used (release looks), slots for the stock long / arch looks reserved by `ub_art.py --tiers A,B`. Slots never move. 0.5.0 (task underbridge3, 2026-12-10): 34512..34527 / 34544..34559 rail under the rail decks, tier B in its slots 34576..35535 (two drops per look, no forms: 98 pieces), trimmed columns 35536..35887 (16 per column: 3 cuts x look + 3 one-piece forms; 210 used), lane curve shapes 35990..35995 (rail deck lanes at drops 1..3); free: the unused tier B slots and 35888..35989, 35996..35999 | 2026-12-09 (orchestrator, round 12-09) |
| 36000.. | landmark / growable packages (36001, 36100..36121) | 2026-11 / 12 |
| 37000..37999 | converted BAT buildings (`re/scripts/bat_growables.ps1`) | 2026-11 |
| 38000..39999 | avenue / boulevard twins of the road-under crossings (task avunder): 38000 + 5 x slot + t (t = 2 avenue halves, 2 boulevard outer rows, 1 boulevard middle; slot = road-under crossing in LOOKS order, append-only); `avenue_underpass` 38000..39839 (920 pieces: release looks drops 2/3 + forms, stock long / arch), optional `avenue_underpass_more` (720 pieces, drops 0/1), lane curves 39840..39843. Slots never move | 2026-12-10 (orchestrator, round 12-10 follow-up) |
| 40000..42999 | road / rail crossings under the six material bridge looks and the arch / long one-piece crossing forms (task matunder), plus their avenue / boulevard twins. Slots never move. Used (`mu_art.py`): `bridge_mat_long_grey_under` 40000..40437, `_long_green_under` 40440..40877, `_susp_concrete_under` 40880..41245, `_susp_redbrick_under` 41250..41615, `_arch_steel_under` 41620..41991, `_arch_green_under` 42000..42371 (block B: crossings B + 16 e + 8 k + 4 di + m, long state-2 halves B + 160 + 8 s + 4 di + m, twins TW + 20 e + 5 m + t with TW = B + 160 / long B + 232, trimmed columns TW + 200 + 3 p + cut - 1); `bridge_underpass_forms` 42380..42973 (stock tier B crossing forms 42380 + 12 i0 + 6 k + 3 di + m - 1, state-2 42620 + 6 i2 + 3 di + m - 1, twins of the road-under forms 42674 + 15 i0 + 5 (m - 1) + t). Free: 42974..42999 and the block tails | 2026-12-11 (orchestrator, round 12-11) |
| 43000..44499 | one-way one-piece bridge forms (task bvdeck): avenue A/B, boulevard outer A/B, boulevard middle per one-piece piece; bridge_onepiece 43000..43249, bridge_mat k 43300 + 100 k (43300..43899), bridge_viaduct 43900..43919, bridge_deco lamps / towers / statues / obelisks 43920 / 43950 / 43980 / 44010 (+30 each), curve shapes 44400..44499 (44400..44412 used); also ABT boulevard slope twins with trees 33612..33615 (in the 33600..33799 grant). Slots never move | 2026-12-11 (orchestrator, round 12-11) |
| 45000..54103, 60000..60090 | third party: thronekidd's SC3KU (Estate / farm roads, monorail; re/analysis/SC3KU_INTEGRATION.md 3.11) | not ours |
