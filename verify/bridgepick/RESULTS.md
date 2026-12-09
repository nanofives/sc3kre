# bridgepick: the player picks the bridge type (round 2026-12-09, owner item 6)

Owner, verbatim: "si al construir un puente la longitud permite varios tipos que al elegir si o no el panel muestre que
tipo de puentes hay disponibles". Branch child/bridgepick (from main 92e108a3). Analysis: `re/analysis/BRIDGE_TYPES.md`
section 7.

## Verdict

Built and checked in game. When a road bridge span fits 2 or more bridge types, the game's bridge question is replaced
by a "Puente" window: one row per type that fits (name and price), the selected type's picture, the price, Sí / No. The
type the game picks today is selected when the window opens, so Sí with no change builds what it builds now. Sí builds
the selected type for that drag (every row of an avenue or boulevard), No builds nothing (as the stock No). One type
only (rail, or a short span with no installed look): the stock question, unchanged.

Deciding site: SIMNTWRK FUN_1000122a, the question call 0x100014fc. The record walk leaves ESI on the matched record and
the decode after the question reads the record from ESI only [CONFIRMED @ 0x10001468..0x10001620, disassembly], so the
picked record is put in ESI when the question returns. Nothing else of the builder changes.

## Design

| part | where | what |
|---|---|---|
| type list and swap | `sc3netmod_bridgepick.c` (NEW, BRIDGEPICK block) | patch of the 6-byte call 0x100014fc; candidates = the game's Bridges vector (installed looks) + the shipped records, axis and minLen <= L (the game's rule), same content once, longest band first; ESI swap on Sí |
| window | `sc3resize_bridgepick.c` (NEW, export `sc3resize_bridgepick_ask`) | the exe's plain cGZWinGenDlg (DLGSCALE scales it, the dialog poll centres it), run modal with cIGZWinMgr::DoModalWin like the stock question; rows are check boxes used as radio rows; picture drawn into the window's background raster |
| pictures | `re/tools/netmod/bridgepick_thumbs.py` (NEW) | `<game>\mods\netmod\bridgepick\<look>.bmp`, composed offline from each look's own frames (stock DAT frames, package `art/`), view 0, zoom 2; a missing file shows "sin imagen" |
| names | `k_bp_pkgs` / `k_bp_stock` in sc3netmod_bridgepick.c | the 11 shipped looks and the 5 stock families, 7 languages; another package's look shows its netpack name |
| rows | forcebridge.c `sc3_force_bridge_batch` calls `bp_batch` | one window per avenue / boulevard drag, price x rows, the same look on every row |
| off | `SC3NETMOD_BRIDGEPICK=0`, `sc3mods.ini [env]`, "Activar mods" page 2 row "Puentes: elegir el tipo" | the call is not patched: the stock question and pick |
| multiplayer | `sc3mp_running()` | never shown in a session: the stock pick is built on every PC (a pick could not replay: questions are answered at apply) |
| tests | `SC3NETMOD_BRIDGEPICK_AUTO=<n>` (no window, row n, -1 = No), `SC3NETMOD_BRIDGEPICK_ALL=1` (also records above the band) | measurement only |

Types offered with the release's installed packages (the decorated looks): 1..5 cells 2 types, 6..9 4, 10..17 6, 18+ 8
(each band: its installed look and its stock family, plus every shorter band). Same price for every type: the game's price
is per water cell (budget 0x3e82 x cells), not per family; the window says so.

Not offered: a type whose minimum length is above the span. Measured (test switch ALL): the long suspension record on a
6-cell span laid 16067.2, 11266 x 6, 16067.0, a red deck with no towers and no cables (picture 08). Incomplete, so the
game's own minLen rule stays.

## Game checks (dev\bridgepick\tree, the release stage's packages: four decorated looks + bridge_onepiece; Roadless Paradise copy `bp_lab.sc3`; posted input + Frida game calls, no cursor)

| check | result | evidence |
|---|---|---|
| 18 cells over water (x 76..93 z 66), window | 8 types listed, lamp viaduct selected, picture shown | log `8 types fit`, picture 01 |
| pick another family | Arco (original) picked, picture follows; Sí: ramp, C x 3 (18067..18057), ramp = the layout rule on the stock arch pieces | cells 72..97, pictures 01, 02 |
| 10 cells (x 83..92 z 10), pick girder | 6 types; Vigas (original): 87 / 88 alternating, stock ramps 18051 | cells 78..97, picture 02 |
| z axis, 7 cells (x 53 z 135..141), Sí with default | 4 types; statues look built (32401 / 32403 / 32405), as with the mod off | cells, picture 05 |
| 4 cells (x 23..26 z 31), No | 2 types (obelisks, girder); No: nothing built in the drag (0 network cells) | log `No: nothing built`, picture 09 |
| Force bridge on land (z 116, span 149..168) | the window opens for the forced span (20 cells); Colgante largo (original): 16067, 11266, 11300..11304 x 2, built on land with its two towers | log, cells, picture 04 |
| avenue (Road tool, Avenue mode, real posted drag x 78..99 z 29) | ONE window, "$2,400 (2 filas)"; Colgante (original): both rows the stock suspension, later row answered by the batch; SPB `2 bridge run(s), 2 with a twin, 28 cell(s) written` (one-piece deck) | logs, cells rows 29 / 30, picture 03 |
| save / reload | 89 bridge cells, 0 differences; `variant section 10 entries, 10 to restore`, all restored | c_before / c_reload |
| load in the stock game (`-Stock`) | 132 bridge cells: every package or one-piece cell loads as its stock base, 0 ids >= 20000 | c_save2 / c_stock |
| rail over water (12 cells) | one rail family: no window, the stock question (0x28b, $1,200), stock rail bridge 59 / 90 / 16002 | cells |
| English (`SC3MODS_LANG=en`) | window, rows and buttons in English; 6 cells: Arch (original) built 18052 / 18067..18057 / 18052 | picture 06 |
| mods page row | "Bridges: choose the type" on "Activar mods" page 2; unticked + OK -> `[env] SC3NETMOD_BRIDGEPICK=0` | picture 06 |
| off switch | next start `bridgepick: off`; the game's own Engineer's Report question; Sí built the stock pick (lamp viaduct 32000 / 32002 / 88) | picture 07 |
| 1024 map (Big One, forced, x 783..809 z 701) | window for 19 cells; Arco (original) built: ramp, C x 3, D 18069, ramp | picture 11 |
| 1024 map, x 570..595 z 600 | the stock builder refused AFTER the question (0x285 "posible daño de los edificios circundantes") for the picked type AND for the default type: the site's stock rule, forcebridge put the terrain back (`restored=2`) | log |

Not run: multiplayer (static, above), sc3undo on a picked bridge (the build is the tool's own Apply, unchanged), a
boulevard (the batch path is the avenue's, 3 rows instead of 2), packages from `extras\bridge_looks` installed (the list
reads the vector, so it shows whatever record the install holds; the names and pictures for all 7 extras looks are in).

## Known issues

- While the window is open the city redraws at 2 to 6 fps (168 to 505 ms per frame measured), the stock question at
  about 10 fps: a text dialog over a running city (memory project-dialog-overlay-scale). Normal speed after it closes.
- The 1024 forced refusal above is not this stream's (default type refused the same way).

## Files (worktree dev\bridgepick\wt; no git add / commit)

NEW: `re/harness/src/sc3netmod_bridgepick.c`, `re/harness/src/sc3resize_bridgepick.c`, `re/tools/netmod/bridgepick_thumbs.py`,
`re/tools/netmod/bp_drive.py` (test driver: water map, builds without answering, fast camera object lookup `isofind`).
Changed: `re/harness/src/sc3netmod.c` (+3 lines: include, install, stats), `re/harness/src/sc3netmod_forcebridge.c` (+2 in
`sc3_force_bridge_batch`), `re/harness/src/sc3resize.c` (+3: include, `bpw_tick()` after `rdm_tick()`, one MODTOGGLE row),
`re/harness/lang/{es,en,de,fr,it,nl,sv}.txt` (26 keys; extract also re-sorted 3 existing forcebridge / spbridge lines),
`re/analysis/BRIDGE_TYPES.md` (section 7).

## Release staging

The pictures are game art (not committed). Before a release: `py -3.12 re/tools/netmod/bridgepick_thumbs.py --out
<stage>\mods\netmod\bridgepick` (needs every bridge package's `art/` folder, 16 BMPs, about 1 s each). Ship all 16 in the
base `mods\netmod\bridgepick`; an extras look then finds its picture without copying anything. Built copies:
`dev\bridgepick\tree\mods\netmod\bridgepick\`.

## Tool checks

- sc3netmod.dll 658,432 bytes and sc3resize.dll 1,032,704 bytes, 0 errors, 0 warnings (`sc3dev build bridgepick -Mods ...`).
- `sc3lang.py check`: 849 keys in all 7 tables, 0 missing, 0 format mismatches, 0 not in cp1252.

## Pictures (JPEG 1400 px, `verify/bridgepick/owner_shots/`, local only)

01 window, 18 cells: default and arch picked. 02 built: arch over 18 cells, girder over 10. 03 avenue: one window for 2
rows, built one-piece. 04 Force bridge on land: window and built long suspension. 05 z axis, 7 cells. 06 English window
and the mods page row. 07 off: the stock question and a stock refusal. 08 test switch: long family on 6 cells (no
towers). 09 short span (2 types) and the two-line caption. 10 the 16 pictures. 11 Big One (1024).
