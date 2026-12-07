# RESULTS - packs: install into stage\src + combined smoke on main (round 2026-12-06 part 2)

Child "packs". Final smoke on **main 2db5d182** (all part 2 streams merged). Nothing deployed, published, committed or
swapped (`stage\release` untouched). Posted input and the game's own calls only, windowed, every PID mine.

**Verdict: Task A done. Smoke: every case PASS on 2db5d182 (road cases on 6885021f, only sc3resize's menu-button code
changed after it). Things for the release, none of them a crash:**
1. **Brick Lane building names are missing in a Spanish game.** The Styles editor lists them as "#38002" etc.
   bldimport writes the 7 `Text\<lang>` name containers but not the Spanish twin
   (`overlay/langtwin/es/.../SC3StringsNetpack.IXF`).
2. **`stage_lan_release.py` does not copy `mods\styles`** (`NETMOD_PARTS` = overlay, tables). A release staged from
   stage\src now ships the 9 Brick Lane buildings as growables (in the overlay) but not `brick_lane.ini`, so they grow as
   unstyled added buildings. To ship Brick Lane the stager needs `mods\styles`. To leave it out: one command (section 1.3).
3. **Avenue side rule, rotations 2 and 3: not settled.** In rotations 0 and 1 the two press points gave opposite sides.
   In rotations 2 and 3 my press landed one cell off its target (no relief in my screen map), so both presses gave +z
   and the test does not separate them. Details in 2.1.
4. Road under a forced road bridge: the crossing piece is written and the road runs on both sides. Trips on both levels
   were not measured (Roadless Paradise has no traffic). forcebridge's R3-2 traffic run is the evidence for that part.

## 1. Task A: what is installed in stage\src

Backups: `stage/src_netmod_backup_20261206b` (real copy of `stage/src/mods/netmod` before anything, 39,768 files).
Hash lists of all of stage\src (43,260 files) before / between / after each step in `verify/packs/work/` (local).
Hard links: 39,764 of the 39,768 netmod files were hard-linked (stage\release and the dev trees). `netpack.py install /
uninstall` and the ledger write are link-safe (delete then write, `os.replace`). Checked after: no file outside
stage\src changed.

### 1.1 Netpacks (final state: both at 0.3.0)

| package | version | source | ids | install |
|---|---|---|---|---|
| avenue_bridge | 0.3.0 (orchestrator, main 5d93977f) | `re/tools/netmod/examples/avenue_bridge` + its `art/{11204,20700}` (MAIN, gitignored) | 21743..21747 | `netpack.py uninstall avenue_bridge` (0.2.0, installed first in this stream), then `install`, exit 0, 0 ERROR lines |
| bridge_underpass | 0.3.0 (orchestrator, main 6885021f) | manifest + 20 `under_*.lanes.json` = main's `re/tools/netmod/examples/bridge_underpass` (byte-equal to dev\forcebridge's); art (44 dirs, 924 files) **copied, not moved** from `dev/forcebridge/wt/re/tools/netmod/examples/bridge_underpass/art` into `stage/pack_src_1206/bridge_underpass_030` | 30100..30143 | `uninstall bridge_underpass` (0.1.0, installed first) then `install stage/pack_src_1206/bridge_underpass_030`, exit 0, 0 ERROR lines |

Checks:
- `netpack.py validate` (avenue_bridge with `--tree stage/src`, bridge_underpass alone): exit 0. Warnings only, all
  expected: "no rule RESULT places 3010x" (sc3netmod FORCEBRIDGE writes those pieces, not the tiler) and "Collapse.txt
  group 1 is full (29 entries)" for 30139..30143 (forcebridge R3-4 notes it: sc3netmod INHERIT maps them at removal).
- 30100..30111 art in 0.3.0 is byte-identical to 0.1.0 (`diff -rq` on 30100, 30105, 30111).
- Ledger: 29 packages (was 27). The manifest SHA-256 of both packages equals its ledger entry. The `packs/` folder names
  equal the ledger names.
- No id collision: 1,848 variant ids over all 29 installed manifests, 0 used twice.
- Files under stage\src vs the start (both packages + Brick Lane): **1,012 added, 114 changed, 0 removed**.
  - added: 945 under `packs/bridge_underpass/` (art + manifest + 20 lane specs), 49 under `packs/avenue_bridge/`, 2 new
    sprite containers `4E3D0050/51_netpack.DAT`, `tables/avenue_bridge.txt`, `tables/bridge_underpass.txt`, and Brick
    Lane's 14 (1.3)
  - changed: `ledger.json`, 79 sprite containers `4E3D00xx_netpack.DAT`, 14 SSimData `TRBLKATT / VPATHATT`, 9 TilingRules
    (Collapse + RAIL/ROAD Convert / Complex_Convert / Protected / Set), 8 name containers (7 langs + the es twin),
    OccupantAttribs, CSAttrib, BUILDFAM (BUILDFAM and the 7 name containers also hold Brick Lane's lines)

**dev\forcebridge is no longer needed by this stream** (its art is copied into `stage/pack_src_1206/bridge_underpass_030`
and installed in `stage/src/mods/netmod/packs/bridge_underpass`).

### 1.2 Test base

`stage/release_packs`, staged with the worktree's (main's) script:

```
py -3.12 dev/packs/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_packs \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_packs --label packs-test --community stage/community_1106
```

`stage/bins_packs` = the 12 mod DLLs + `sc3mods.dll` built from main 6885021f by `sc3dev build packs`, plus
`sc3natworld.bin` from stage\release. 3,725 files. Against stage\release (LAN 12-06): 7 added, 134 changed, 0 removed
(`verify/packs/manifest_compare_vs_release1206.txt`).
Test tree: `dev/packs/tree` = `link_tree.py stage/release_packs dev/packs/tree`, `sc3mods_patch.ps1 -Apps`, the loader
copied into Apps, `mods/styles/brick_lane.{ini,bmp}` copied in (the stager does not carry them). The game ran the mods
from `dev/packs/inst` (`sc3dev run`), rebuilt on 2db5d182 before sessions B to D. Test package for "Otros paquetes":
`inst/sc3mods.d/packs_demo.ini` -> `inst/packs_demo/sc3loadtest.dll` (loadlist's harmless test DLL; under the harness
the loader reads sc3mods.d from SC3MODS_DIR, not Apps).

### 1.3 Brick Lane (style example: install so it can be tested)

Built last (bldimport must run after every netpack install, BLDIMPORT note):
`re/tools/styles/examples/brick_lane/make_models.py stage/pack_src_1206/brick_lane`, then
`bldimport.py build stage/pack_src_1206/brick_lane --game stage/src` (ids 38000..38008, no earlier bldimport building in
stage\src), then `stylepack.py from-bldimport ... --meta re/tools/styles/examples/brick_lane/style.json`.

**Files it adds (14):** `mods/styles/brick_lane.ini`, `mods/styles/brick_lane.bmp`,
`mods/netmod/overlay/Apps/Res/Sprites/B1D10001_bldimport.DAT`, `mods/netmod/bldimport/state.json`, and 10 backups
under `mods/netmod/bldimport/backup/`. **Files it changes (10):** overlay `BUILDFAM.IXF`, `OccupantAttribs_Korea.IXF`,
`CSAttrib_Korea.IXF`, and `Text/{DUTCH,ENGLISH,English-UK,FRENCH,GERMAN,ITALIAN,SWEDISH}/SC3StringsNetpack.IXF`.

**To leave it out of a release, one step:** `py -3.12 re/tools/bldimport/bldimport.py restore --game stage/src`
(tested: after it, stage\src was byte-identical to the state before Brick Lane, except `mods/styles/brick_lane.*` and
the bldimport backup folder, which the stager does not ship). Delete `mods/styles/brick_lane.*` too if wanted.

## 2. Smoke (main 6885021f for session A, 2db5d182 for B to D)

Logs per session under `verify/packs/logs/` (local), pictures `verify/packs/owner_shots/` (JPEG, local, not committed).

### Session A: Roadless Paradise, road panel

| case | result | evidence |
|---|---|---|
| TAB with the Road tool | **PASS**: Calle -> Avenida -> Bulevar -> Calle, the panel radio follows each step | `ROADMENU> TAB: width Avenida / Bulevar (3 filas) / Calle`; a_01_tab_cycle |
| road, avenue, boulevard drags (modes picked with TAB) | **PASS**: road $110, `Avenida built: 2 of 2 rows, 22 points, cost 220`, `Bulevar (3 filas) built: 3 of 3 rows, 36 points, cost 360`; AVL converted the band, BV wrote 36 cells | a_02 |
| TAB while placing a building (police station) | **PASS**: `ROTPLACE> TAB: rotation 1 (90 degrees)`, no ROADMENU TAB line, road mode still Calle afterwards | a_03_rotplace_tab |
| avenue side rule, 4 rotations | rot 0: press below-right -> side +z, above-left -> -z. rot 1: below-right -> -z (that drag was refused, its end cell was off-axis), above-left -> +z. rot 2 and 3: both presses -> +z, **but both presses landed one cell off target** (log start cells (105,82), (104,82), (105,88) instead of the aimed ones), so these two rotations are **not settled** | `verify/packs/work/side4_run*.txt` |
| Force tunnel on flat land, real question, posted click on Si | **PASS**: one question, `built: portals (47,40) and (54,40) at h=82, length 8 ... charged 7350`, treasury down 7,350 | a_05, a_06 |
| forced avenue tunnel with row 2 refused | **PASS**: `rows: row 1 of 2 planned`, `row 2 of 2 refused while planning: nothing built`, `forcerows: ... BUILD NOTHING`, dialog "No se puede forzar el tunel: fila 2 de 2 ...", treasury $15,483 before, at the dialog and after | a_07, a_08, a_09 |
| Force bridge on land | **PASS**: `ends 82 / 82 ... deck surface 80`, built | a_10 |
| avenue across two parallel forced bridges | **PASS**: `question 0x28B asked once for 2 row(s): price 500 shown as 1000`, 2 of 2 rows; approaches with force off: `(55,44) rows 0..5 -> one-way (ends: bridge / U-turn)`, `(43,44) rows 0..4 -> one-way (ends: U-turn / bridge)`, `bridge-end cells written=4, bridge spans marked for HOP=2`. A west approach of 4 columns was refused at row 2's last cell (stock road rule); 3 columns built | a_11, a_12 |
| boulevard across three parallel forced bridges | **PASS**: one question for 3 rows, 3 bridges (z 60..62); BVB on (`pieces 21745 / 21746 / 21747`); west approach `boulevard axis 0, columns 100..116 at row 61, 45 written`, east `columns 126..145 at row 60, 45 written` | a_13, a_14 |
| road under a forced rail viaduct (drop 3) | **PASS** with bridge_underpass 0.3.0: `(31,26) 16002 -> crossing 30122.1 written`, same at (33,26); cells read back 30122.1 / pier 90 / 30122.1. (Run 1 with 0.1.0: no crossing, "not 2 above": reported to forcebridge, fixed by their drop-3 set) | a_15, a_16 |
| road under a forced road bridge | **PASS** (pieces): `(103,100) 88 -> crossing 30112.0 written`, road 29 on z 96..104 both sides. Trips not measured (see verdict 4) | a_17 |
| road across a bridge tower | **PASS**: `REFUSED, drag across a bridge column at (104,100)`, nothing on x=104 | a_18 |
| forced bridge over pipes | **PASS**: water pipe (101, 108..116), then forced road bridge z=112: `REFUSED, approach vertex (101,112) must move and a pipe or subway lies on one of its 4 cells`, dialog "No se puede forzar el puente: hay tuberias o metro bajo un acceso", nothing built (0 pieces on z=112), treasury $8,732 before / at the dialog / after | a_19, a_20 |
| bulldoze a bridge that holds crossings (Bulldozer drag along the viaduct, x 26..38, z 26) | the whole viaduct row goes, **including both crossing cells**: (31,26) and (33,26) become empty and the two roads under it get end caps 11225 at z 25 and z 27, so each road is cut in two. No 30122 piece or bridge piece is left behind. Cells read back before / after (29 -> 16 pieces in the box) | a_21, a_22, `work/bulldoze_{before,after}.txt` |

### Session B: main menu, New City (2db5d182)

| case | result | evidence |
|---|---|---|
| both new buttons, MAXIS stamp | **PASS**: `MAXIS stamp copied into 3729 pixels`, `2 button(s) added; menu has 19 children` | b_menu_mp_styles |
| Multiplayer opens its window | **PASS**: `MPUI> Multiplayer window requested`, window shown, Cerrar closes it | b_menu_mp_styles |
| Styles opens, Brick Lane listed | **PASS**: 4 styles incl. "Calle de ladrillo" (Paquete: brick_lane.ini, Resid. 6, comerc. 3); editor: Origin "Importados" shows the 9 buildings with pictures, **names missing in Spanish** (verdict 1) | b_menu_mp_styles, run 1 m_editor_imported |
| "Otros paquetes" | **PASS**: `extra packs_demo: loaded packs_demo\sc3loadtest.dll`; Activar mods page 1 lists `packs_demo (1/1 DLL)` | b_otros_paquetes |
| New City: style boxes, Enorme 512, start | **PASS**: 3 stock boxes + "Calle de ladrillo", `add radio 0x2552485B "Enorme" -> OK`, `SIZE: New City OK with "Enorme" -> 512 x 512`, city started | b_city512 |
| menu reached from a city (menubtn test trigger `SC3RESIZE_MENUBTN_TEST`) | **PASS**: `2 button(s) added; menu has 19 children` (no duplicates), Multiplayer and Styles open over the city, Styles shows "Esta ciudad: Norteamericano, Europeo, Asiatico, Calle de ladrillo" | c_menu_from_city |

### Sessions C and D: Berlin and Europolis 1024 (2db5d182, copies of the cities so a save never writes through a hard link)

| case | result | evidence |
|---|---|---|
| water pump placement hint (Berlin, river) | **PASS**: "bombeara (agua dulce al lado) / produce 1500", "al 20% (agua dulce a 2 celdas) / 274", "SECA, no hay agua dulce a 2 celdas", "6% menos por contaminacion" | c_07, c_08, c_09 |
| rail-subway interchange hint (Berlin) | **PASS**: all three states seen: "Transbordo: Si, tren y metro llevan a otras estaciones", "valido sin uso, el metro no lleva a otra estacion ni al borde" (placehints5 had not seen this one in game), "NO, no toca el metro (solo estacion de tren)" | c_04, c_05, c_06 |
| Berlin, 5 min at speed 4, save, reload | **PASS**: alive 20 of 20 checks over 300 s, saved (781,807 -> 810,022 bytes), `CTL> load ... ok`, back at the save's date 7/2/2093 | c_10, c_11, c_12 |
| Europolis 1024, 5 min at speed 4, save, reload | **PASS**: 2/1/2100 -> 5/23/2103 (33,057,994 people), alive 20 of 20, saved 10,093,077 bytes, reload ok at 5/31/2103. (My first soak ran with the city paused: re-done, that one is not counted) | d_02, d_06, d_07 |

### Panel radio labels at 800x600, 7 languages (cosmetic, no fix)

No text overlaps other text in any language. In es, en, fr, nl and sv each label ends against the next radio circle
(0 to 2 px gap): "Calle(o)Avenida(o)Bulevar", "Road(o)Avenue(o)Boulevard", "Route(o)Avenue(o)Boulevard",
"Weg(o)Laan(o)Boulevard", "Vag(o)Aveny(o)Boulevard". de and it have a gap after the short second label (Allee, Viale)
but the first label still touches. Picture: `owner_shots/p_panel_labels_7_languages.jpg`.

## 3. Log sweep

- REFUSE / FAILED / threw in every mod log: sessions B, C, D: **0 lines**. Session A: only the refusals the cases asked
  for (ROADMENU refused drags, forcebridge column and pipes refusals). `stats: rbt / hwy ... faults=0` throughout,
  sc3perf `0 fault` on every TRAFFIC_SMOOTH line.
- No crash in any session.

### Handled faults in sc3resize.log (orchestrator's question)

| run | main 2db5d182 + packs | 12-06 release tree (`stage/release` DLLs, dev tree, same city copy) |
|---|---|---|
| Berlin, start-up load | **5**: 4 x `KERNEL32.DLL+0x1CA9E`, 1 x `SC3U.exe+0x84122` | **21**: 16 x `SC3U.exe+0x6334`, 4 x `KERNEL32.DLL+0x1CA9E`, 1 x `SC3U.exe+0x84122` |
| Berlin, reload (game's own Load) | 0 | 0 |
| Europolis 1024 (fresh copy), reload | **226**, all `KERNEL32.DLL+0x1CA9E` | **226**, all `KERNEL32.DLL+0x1CA9E` |
| Europolis 1024 after the soak, reload | 124 (twice) | not run |

- The 1024 reload faults are all READ at address 0x10. Their first caller is `sc3resize.dll+0x7726F` on main and
  `+0x6C56F` in the 12-06 DLL: the same instruction, `call ebx` with ebx = IsBadReadPtr, inside the code that installs
  the ddraw Blt hook (its strings: "BLT> REFUSE ddraw hook", "BLT> ddraw Blt hooked"). So it is the Blt hook's pointer
  probe, run again on each load, **not new on main**. Its count follows the load, not the build.
- menubtn's 392 faults (callers `+0x763DD / +0x765B0` in its build) were not reproduced as such: a Berlin load from the
  command line or through Load gives 0 to 5 here. The menu-from-city step and a load from the menu were not combined in
  one run.
- Run 1 (f22b8230), menu session: 75 x `KERNEL32+0x1CA9E` while the Multiplayer / Styles windows were open (menubtn
  noted the same probe with sc3mp on the stack).

## 4. Run 1 (main f22b8230, before the reinstall) for the record

Same road cases on bridge_underpass 0.1.0 + avenue_bridge 0.2.0: all PASS except the road under the rail viaduct (no
crossing, drop 3, fixed in 0.3.0). New City, Styles, Multiplayer PASS. Logs `verify/packs/logs/s1`, `s2`.

## 5. Files

Commit: `verify/packs/RESULTS.md`, `verify/packs/manifest_compare_vs_release1206.txt`, `re/sessions/STATUS_packs.md`.
Local only: `verify/packs/owner_shots/`, `verify/packs/logs/`, `verify/packs/work/` (scripts, hash lists, shots).
Gitignored: `stage/src` (installed), `stage/src_netmod_backup_20261206b`, `stage/pack_src_1206`, `stage/bins_packs`,
`stage/release_packs`, `dev/packs` (worktree child/packs, no source change; tree holds the city copies).
