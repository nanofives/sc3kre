# pendtests: tests never run in round 2026-12-09 (part 2)

Branch child/pendtests, workspace `dev\pendtests`, main 743a9fba ("round 12-09 part 2: open items"). Tests only: no source changed.
Game: the dev tree's own build (DLLs of 2026-12-09 19:03), windowed, posted window messages + Frida game calls, never the real
mouse / keyboard / foreground, my own PIDs only. City: a copy of Roadless Paradise (`bp_lab.sc3`, spans over the river) and
Big One (1024). Drivers (new files only, `verify/pendtests/work/`): `pt_manual.py` (posted press / move / release), `look.py`
(README steps on the pendtests tree, link-safe), `look_test.sh` / `look_finish.sh`, `undo.py` (sc3undo test saves), `snap.sh`.
Pictures (JPEG 800x600 frame dumps, not committed): `verify/pendtests/owner_shots/`.

## Setup facts found before any case

- `stage\release` and the `stage\sc3mods_2026-12-08b.zip` do NOT carry `mods\netmod\bridgeprice.ini` and `mods\netmod\bridgepick\*.bmp`
  (both streams ran after that stage). Without them the chooser lists every type at the stock price and shows "sin imagen".
  I installed both by hand in the pendtests tree only (`re/harness/data/bridgeprice.ini`, `bridgepick_thumbs.py --out`).
  The next release stage must include them (stage_lan_release.py has the ini line, the thumbnails are a separate step).
- sc3undo only journals while the game stays paused: "JOURNAL> cleared (1 entry): unpaused". Undo / redo have to run before
  the next unpause (by design, owner 2026-10-29).
- Aiming a drag with posted messages: the Avenue / Boulevard preview is red until the span is accepted, so the aim loops of
  `ft_r2.py` that read lit cells never converge over water. I aimed by screen position and checked the preview picture.
  An end cell on the water edge or on a slope is refused ("regla de la calle" / "agua"), not a bug of this round.

## Results

### Case 1: boulevard across water with the "Puente" chooser: PASS

Roadless Paradise copy, Boulevard (TAB twice), Force bridge ticked, drag x 78..102 at z 17..19 (3 rows, 17 water cells).
Pictures: `pt_blv_chooser1` (window), `pt_blv_chooser2_arch`, `pt_blv_built`.

| check | expected | result | evidence |
|---|---|---|---|
| one window for the 3 rows | one chooser | one window: "Este tramo cruza 17 celdas", 6 types | log `forcerows: mode 2, net 1, 3 rows, 75 points`, `bridgepick: net 1, 17 water cells ... 6 types fit`, `windows=1` |
| price times 3 rows | row price x 3 | towers $2,210 x 3 = $6,630 shown ("¿Construir el puente por $6,630 (3 filas)?"); after picking Arco $3,740 x 3 = $11,220 | pictures chooser1 / chooser2_arch |
| each family once in its band | one row per family | towers [10], Colgante [10], statues [6], Arco [6], obelisks [1], Vigas [1] | log line above |
| money charged | shown price | funds 24,835 -> 12,865 = $11,970 = $11,220 + $750. The $750 is the drag's own cost (75 points x $10), the same split bridgeprice measured (price + drag cost) | `bp_drive funds` before / after |
| picked family built on every row | same family 3 rows | `Yes, Arco (original) (picked, record minLen 6), $3740, for every row`; `later row ... Arco (original), $3740` x 2 | log |
| one-piece deck | 3-row forms | row 17 31127 / 31049.. , row 18 31128 / 31050.., row 19 31126 / 31048..; `spb: edit pass ... 3 bridge run(s), 3 with a twin, 38 cell(s) written` | cells, `pt_blv_built` |
| No | nothing built | `bridgepick: No: nothing built` then `later row: No, as the first row` x 2, funds unchanged | log (first run, before the price / thumbnail files were installed) |

### Case 2: undo / redo of a picked bridge: PASS (single road, avenue)

The journal only lives while the game stays paused, so the flow is: pause, test save S0, drag + pick + Sí, S1, Undo, S2, Redo,
S3 (all with the game paused), then `cmp_saves.py`. Funds read from the status bar and the log.

| case | built | undo | redo | evidence |
|---|---|---|---|---|
| single road, 12 cells, Arco (original) picked (default was gate towers) | funds 21,240 -> 18,330 ($2,640 + $270) | `UNDO> entry 1 (road): 56 op(s), 0 failed, $2910 refunded`; S0 == S2 byte-identical | `REDO> ... $2910 charged`; S1 == S3 byte-identical (same family) | `u2a_*` pictures, `work/u2a/` saves |
| avenue (2 rows), 13 cells, statues look picked (default towers) | funds 18,330 -> 14,676 ($3,120 + $534) | `UNDO> entry 2 (road): 201 op(s), 0 failed, $3654 refunded`; S0 == S2 byte-identical | `REDO> ... $3654 charged`; S1 == S3 byte-identical | `u2b_*` pictures, `work/u2b/` saves |

Undo while the game runs: `UNDO> ignored: not paused`; after an unpause: `JOURNAL> cleared`, `UNDO> nothing to undo` (by design).

### Case 3: optional looks from `extras\bridge_looks` (release zip 2026-12-08b): PASS for all 7, with two release-stage findings

Method (README steps, link-safe because the tree's files are hard links of the stage): close the game, delete
`mods\netmod\overlay\Apps\Res\Sprites\4E3D00*_netpack.DAT`, `mods\netmod\tables\bridge_*.txt`,
`ROAD_GRND_Bridges.txt`, then copy `extras\bridge_looks\<look>\mods` over the tree (each destination removed first,
`work/look.py apply <look>`), start the game, avenue (2 rows, posted drag, Avenue mode) over a span of the look's band.
Money: funds before - after. Charged = rows x chooser price + the drag's own cost (cells x $10), as in case 1.

| look | band / span | chooser entry (name [minLen price]) | factor | charged (funds) | one-piece forms (SPB) | road under it |
|---|---|---|---|---|---|---|
| arch_green | 6..9 / 9 cells | Arco de hierro verde [6 $1980, stock pick] | 2.20 (900 -> 1980) | 4,460 = 2 x 1,980 + 500 | `2 bridge run(s), 2 with a twin, 22 cell(s)`, ids 317xx | see below |
| arch_steel | 6..9 / 9 | Arco de acero gris [6 $1980] | 2.20 | 4,460 | 22 cells, 316xx | stops (12-08b underpass) |
| susp_concrete | 10..17 / 12 | Colgante con torres de hormigón [10 $3300] | 2.75 (1200 -> 3300) | 7,050 = 2 x 3,300 + 450 | 28 cells, 314xx | stops |
| susp_redbrick | 10..17 / 12 | Colgante con torres de ladrillo rojo [10 $3300] | 2.75 | 7,050 | 28 cells, 315xx | stops |
| long_green | 18+ / 22 | Colgante largo de acero verde [18 $6050] | 2.75 (2200 -> 6050) | 12,720 = 2 x 6,050 + 620 | 48 cells, 313xx | stops |
| long_grey | 18+ / 22 | Colgante largo de acero gris [18 $6050] | 2.75 | 12,720 | 48 cells, 312xx | stops |
| viaduct | all bands / 12 | Viaducto bajo [1 $1200, stock pick] (list: Colgante, Arco, Viaducto bajo, Vigas) | 1.00 | 2,850 = 2 x 1,200 + 450 | 28 cells, 310xx | stops |

Each chooser shows the look's own picture (`<look>.bmp` generated into the tree) and name; the replaced decorated look is
gone from the list (arch looks replace the statues entry, susp the towers entry, long the lamp viaduct, viaduct the four).
Pictures: `<look>_chooser.jpg`, `<look>_built.jpg`, `<look>_under.jpg`. Funds before: 24,835 (24,735 for susp_concrete: a
100-dollar stub of an earlier aim miss).

Road under a material look, with the 2026-12-08b package set (the zip's underpass 0.3.0, 44 fixed ids): the cross drag
returns 1 and builds nothing across the deck, no message, no log line (the "stops at the deck" known issue of the release
notes). With main's package set (underpass **0.4.0** from the repo installed over the stage with `netpack.py`, then the arch
look installed the same way): the Engineer's Report opens with "No se puede pasar bajo este puente: su tipo no tiene cruce
por debajo" and the log says `forcebridge under: (22,12) deck piece 31750 (look 31705, state 0) has no crossing for net 1`,
`forcebridge: REFUSED, no crossing art for the bridge look at (22,12)`; nothing is built on either side. **Reason shows: PASS.**
Picture `arch_green_under_reason.jpg`.

### Case 4: crossings under decorated bridges on a 1024 map (Big One): PASS for the x axis and for the obelisk look on z; FAIL / not built for z with towers and lamps

Main's packages (underpass 0.4.0 installed, arch_green present instead of the statues look, so the statues band was not run).
`ub_lab.py` (underbridge2's lab) run through a copy that raises nothing but the commit cost (`work/ub_lab_pt.py`: 130 instead of
100000, which the city funds of 43,615 refuse) on a dry empty patch of Big One (x 668.., z 824..), base height 92 (the land is
88, 86 puts the span under water: "water under the span"), with `SC3NETMOD_BRIDGEPICK_AUTO=1` (the chooser is modal and
blocks the lab's job hook, see findings). Forced bridge over land (Force bridge mode 2), then a road or rail drag across a deck
cell and across a column cell in mode 0. Plan `work/p_big.json`, results `work/r_big.json`.

| look (span) | ends | axis | road under | rail under | column cell |
|---|---|---|---|---|---|
| obelisks (5 cells) | level, 1 apart | x | pass (32600 -> 34456 / 34460) | pass (34472 / 34476) | - (no column in the layout) |
| towers (11) | level, 1 apart | x | pass (32200 -> 34328 / 34332) | pass (34344 / 34348) | refused, "drag across a bridge column" |
| lamps (19) | level, 1 apart | x | pass (88 -> 30112 / 30134) | pass (30102 / 30124) | refused |
| obelisks (5) | level, 1 apart | z | pass (32601 -> 34488 / 34492) | pass (34504 / 34508) | - |
| towers (11) | level | z | built; road across the deck **no crossing**: `forcebridge under: (717,923) deck crossed but the network is not on both sides after the drag: no crossing` | **bridge not built** | refused (column) |
| towers (11) | 1 apart | z | **bridge not built** | **bridge not built** | - |
| lamps (19) | level, 1 apart | z | **bridge not built** | **bridge not built** | - |

x axis 12 of 12 pass, z obelisks 4 of 4 pass, z towers / lamps 0 of 8 pass on Big One (7 not built, 1 built without a crossing).
The same z-axis towers and lamps cases on the 128-map copy (Roadless Paradise, `work/p_small_z.json`, level, road and rail):
**4 of 4 pass** (`deck:pass column:refused`). Not-built z cases: the stock builder returns 0 with no message, at 3 different
sites of the dry patch (the first two with trees in the block, the third patch chosen with no occupant in the 14 x 34 window,
`work/p_big3.json`): one site answered 0x285 (645, "possible damage to surrounding buildings") instead. Not analysed further
(tests only): it needs someone to read the z-axis forced bridge path on a 1024 city. A real Road tool drag on Big One was
not run; the "Puente" chooser itself opens and answers on Big One (`case4_big_one_chooser_obelisks.jpg`: forced span of
5 cells, 2 types, $1,175 / $500, Sí built `forced=1`).

### Case 5: tool panel with the Mover and with non-square plops: PASS (Mover real, non-square synthetic)

Berlin, query tool on the Brandenburg Gate (3x3 landmark), "Mover" in the query window, panel read from the screen and
`sc3resize.log`. Non-square: no stock plop is non-square (census of Berlin: none); a real one needs the SC4 importer's
test models (`make_testmodels.py --lotshape`), which was not built here. I armed Mayor's House (key 0x207EDC0E 0x57E 0xF3, 1x1)
and wrote the armed tool's +0x117 byte to 2 (footprint 1x2) so only the panel's rule is exercised.

| case | steps | expected | result | evidence |
|---|---|---|---|---|
| Mover | Query tool, click the gate, click Mover | panel "Edificio": Girar (+ Detalles), no look boxes, no Aspectos | `TOOLPANEL> building context: tool 0x1B9930D8, Girar yes, looks 0, Detalles yes (Mover)`; panel shows [Girar 0°] [ ] Detalles | `b5_query3.jpg`, `b5_mover_panel.jpg` |
| Girar on the Mover | click Girar twice | rotation 1 then 2, tooltip "Giro 90 grados (TAB)" | `ROTPLACE> panel Girar: rotation 1 (90 degrees) ... footprint 3x3 (Mover)`, then 180; the button label follows | `b5_mover_girar1.jpg`, `b5_mover_escape2.jpg` |
| non-square armed tool | arm 0xF3, poke footprint 1x2 | no Girar, looks listed | `building context: ... Girar yes, looks 2` before, `Girar no, looks 2, Detalles yes` after; panel = América / Asia boxes, Aspectos, Detalles | `b5_nonsquare.jpg` |

Not verified: cancelling the Mover with a posted Escape (it did not cancel with this driver, the tool and panel stayed; the relocate
stream reported it passing with its own driver), placing the moved gate (the checks refuse the sites in view), and a real
non-square plop (the cost label still read "Giro 0 grados (TAB)" under the synthetic 1x2 tool: ROTPLACE says TAB is ignored
for non-square lots, so that label line may be misleading there; needs a real non-square landmark to confirm).

## Findings (steps and evidence)

1. **The release stage lacks the price table and the chooser pictures.** `stage\release\mods\netmod` has no `bridgeprice.ini`
   and no `bridgepick\*.bmp`; the 12-08b zip has neither. Steps: start the game from a tree made from the stage, open the
   chooser: every type $1,700 on 17 cells, "sin imagen", log `bridgeprice: no mods\netmod\bridgeprice.ini: the stock bridge price`
   (picture `case1` was taken after installing both).
2. **The staged `bridge_underpass` is 0.3.0.** `forcebridge under: ... 44 crossing(s) from the fixed 0.3.0 ids (no ubx lines: stock
   decks only)` in both the stage and the zip's extras (every extras look folder carries its own old copy); the 0.4.0 package
   (`re/tools/netmod/examples/bridge_underpass`, 136 ubx lines, art 34000..34575) is not staged. Until it is, no decorated
   or extras look has a crossing and the road under stops silently. After installing 0.4.0 (case 4) the crossings pass.
3. **Case 4 z axis on Big One** (above): towers / lamps bridges not built (7 of 8) and one crossing missing. Repro: `work/ub_lab_pt.py run
   work/p_big.json`, game on `Big One.sc3`, `SC3NETMOD_BRIDGEPICK_AUTO=1`, `UB_TREE=<tree>`; cases `towers-level-z-road` (crossing
   missing) and every later z-axis towers / lamps case.
4. **The modal chooser blocks every script that builds bridges through slot +0xf0** (ub_lab, nb_drive build with real asks): the
   job returns after 300 s with "no result ... modal dialog open". Set `SC3NETMOD_BRIDGEPICK=0` or `_AUTO=<n>` (1-based; 0 = off)
   for a lab. Harness note, not a game bug. Also `ub_lab.py` commits with cost 100000, which a city with less funds refuses silently
   (`bridge_ret [0]`).
5. **Game process exited on its own twice** during this session: 19:24 right after a Frida client of mine was killed by `timeout`
   while a job was running, and later right after I dismissed an Engineer's Report that a `bp_drive build` job was waiting on
   (the log ends with the normal exit stats dump and a "save:" line, no crash entry). Not reproduced on purpose; both times the
   game was only driven by posted messages and Frida jobs. Marked uncertain.
6. Charged money is the shown bridge price **plus the drag's own cost** (cells x $10, 750 for the 75-point boulevard): the dialog
   shows the bridge only. Same split bridgeprice measured. Owner may expect the question to include it.
7. The preview of an Avenue / Boulevard drag over water is red ("No se puede: fila 2, celda 83,17 (agua)") until the mouse-up
   even when the commit will bridge it (observed with Force bridge on and off); a drag whose end cell sits on the water edge or
   a slope is refused with "agua" / "regla de la calle". Players may read the red band as a refusal. Not changed in this round.

## Files

New only: `verify/pendtests/RESULTS.md`, `re/sessions/STATUS_pendtests.md`, `verify/pendtests/work/*` (drivers, plans, results JSON,
saves), pictures in `verify/pendtests/owner_shots/` (never committed). Nothing in `re/harness`, `re/tools`, `re/scripts` changed.
The pendtests tree (`dev\pendtests\tree`) carries main's packs plus by-hand `bridgeprice.ini`, `bridgepick\`, the arch_green look
and underpass 0.4.0 (netpack ledger in `mods\netmod\ledger.json`): do not use it as a release stage.
