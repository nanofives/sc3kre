# RESULTS - sc3mods release 2026-12-09, prepared, not published

Child "rel1209" (round 2026-12-09, parts 1 to 3). Source: **main 63437c23** (zcross merged, already on origin) in
`dev/rel1209/wt`, no source change of mine. Templates: verify/mods_release_1208/RESULTS.md and
verify/mods_release_1208b/RESULTS.md. Published baseline: sc3mods-2026-12-08b = `stage/release` (LAN, label 2026-12-08b)
and `stage/sc3mods_2026-12-08b.zip`. Not done, by the brief: commit, push, `stage\release` swap, LAN deploy, GitHub
release. Commands in section 10.

**Verdict: ready to publish.** One zip, `stage/sc3mods_2026-12-09.zip`, **985,322,418 bytes, 1,546 entries, testzip
clean, SHA-256 BF2833D8B4BE5EFA702E98498940B7BA6C952B504E6F9B49693697D125CBBDCF**, with the 7 optional bridge looks
rebuilt in `extras\bridge_looks`. 4 DLLs changed (sc3resize, sc3netmod, sc3mp, sc3undo), the other 9 keep their 12-08b
bytes. highway_fork 1.0.0 and bridge_underpass 0.4.0 installed in `stage\src`, `bridgeprice.ini` and the 16 bridgepick
pictures staged and in the zip. Selftest 47 ok, 0 failures. Stage `stage/release_1209` (label 2026-12-09) against the
LAN 12-08b manifest: 60 added, 106 changed, 0 removed, every group traced to a stream. Jotti 0 of 13 on each changed
DLL (sc3resize.dll 0 of 12). Smoke on the staged files passed every item of the brief, with no crash and no REFUSE /
FAILED / threw line.

## 1. Build (main 63437c23, `stage/build_1209`)

`work/build_all.sh`: `build_mod.ps1` per mod from the worktree, CL cleared, **13 of 13 exit 0** (`logs/build_*.log`).
Compared with `stage/release/Apps` (12-08b) with PE timestamp, checksum and debug record masked
(verify/mods_release_1208/work/pecmp.py, `work/dll_vs_1208b.txt`):

| DLL | vs 12-08b | shipped | streams |
|---|---|---|---|
| sc3resize.dll | code change, 1,021,440 -> 1,077,760 bytes | new build, SHA-256 00c673f91fa1ac3ce525eb969b61f0f268eb93a9c0508fd579886812185cf349 | roadpanel2, roadpanel3, toolpanel, tunhl, bridgepick (window), bridgeprice (window, mods row), bpfps, bptotal, wpreview, garbgraph |
| sc3netmod.dll | code change, 649,728 -> 698,368 | new build, e50b018ff279d6ee6c44b5f66c3e6448d697442c30e565f119b00836404c853b | ftberlin, berlint (HWFORK), bridgepick, bridgeprice, underbridge2, eu1024, wpreview (FBWATER export), bptotal, mpforce |
| sc3mp.dll | code change, 506,368 -> 511,488 | new build, a6564511609ca5ecba023f38523dda68ad4248751ab8e6cfa835a551f082e8da | mpforce (protocol 2, netrows record) |
| sc3undo.dll | code change, same size (156,672): 20,815 bytes differ, one string added (`mp_cls_name` class 32 "network rows") shifts .rdata | new build, 0d3590279689dca3d7c8dc91ac989dc19d1c80179147abd6edcdd8fd1cec3eb0 | mpforce |
| the other 9 (sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3autosave, sc3landfill, sc3dataview, sc3restore, sc3mods) | 4 bytes differ each, all in .rsrc (the VERSIONINFO date) | 12-08b bytes | |

`stage/bins_1209` = those 9 + `sc3natworld.bin` copied from `stage/release/Apps` + the 4 new builds (`work/bins_1209.sha`).
`sc3lang.py check`: 894 keys in each of the 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252.

## 2. Packages in stage\src

Backup first: `stage/src_backup_rel1209` (53,712 of 53,712 files, real copy). Script `work/install_1209.sh`, tools and
package folders (with their gitignored art) from the worktree (348 / 21,921 files, equal counts to MAIN examples):

1. `bldimport.py restore --game stage/src` (Brick Lane out before netpack writes).
2. `netpack.py install highway_fork` (1.0.0): exit 0, 0 ERROR lines, about 5 minutes.
3. `netpack.py uninstall bridge_underpass` (0.3.0), then `install bridge_underpass` (0.4.0): exit 0, 0 ERROR lines, about 7 minutes.
4. `netpack.py remanifest bridge_underpass highway_fork`: **0 added, 0 changed, 0 removed** against the tree right after
   the installs (the install already wrote the 0.4.0 manifest, `logs/remanifest.log`).
5. Brick Lane back (`bldimport.py build`, `stylepack.py from-bldimport`).

Result (`work/src_diff.txt`): **21,367 added, 172 changed, 0 removed**. Added: 20,976 + 348 under `packs/` (not shipped),
42 sprite containers, `tables/highway_fork.txt`. Changed: 58 sprite containers, 12 TilingRules, 14 SSimData TRBLKATT /
VPATHATT, 8 name containers (7 folders + the es twin), OccupantAttribs, CSAttrib, `tables/bridge_underpass.txt`,
`ledger.json`, 65 files of the installed underpass pack (the 44 old ids' art redrawn with layer 1), 11 files of Brick
Lane's bldimport state. Ledger: 36 packages (was 35).

Checks: `netpack.py validate <pkg> --tree stage/src` for highway_fork and bridge_underpass: **exit 0, 0 errors**, warnings
of the known kinds only (variant pieces no tiler rule places because a DLL block writes them, full Collapse groups,
frames taller than the source, 4,406 lines each, `logs/validate_*.log`). `netpack.py selftest` (test slot, hub off):
**47 ok, 0 failures** (`logs/selftest.log`).

## 3. Optional bridge looks (`extras\bridge_looks`, rebuilt with 0.4.0)

`work/alt_build.sh`, `work/alt_all.sh` (7 in parallel, BelowNormal priority): each look tree = hard-linked copy of the new
`stage/src`, Brick Lane out, the replaced decorated package(s) uninstalled, the look package installed, Brick Lane back.
Every uninstall / install exit 0 (`logs/alt_*`). `work/looks.py` (rel1208's, 12-09 paths):

| look | uninstalled | installed | files | MB |
|---|---|---|---:|---:|
| long_grey / long_green | bridge_deco_lamps | bridge_mat_long_grey / _green | 175 / 175 | 170.5 / 170.8 |
| susp_concrete / susp_redbrick | bridge_deco_towers | bridge_mat_susp_concrete / _redbrick | 175 / 175 | 170.5 / 170.3 |
| arch_steel / arch_green | bridge_deco_statues | bridge_mat_arch_steel / _green | 174 / 174 | 170.9 / 171.2 |
| viaduct | the four bridge_deco_* | bridge_viaduct | 163 | 162.5 |

- **56 of 56 switches** (default to look, look to look, look back to default) give exactly the target tree on hash lists
  (`logs/looks_verify.log`). 21 non-container files in the union (as 12-08).
- Each look folder carries `tables/bridge_underpass.txt` 0.4.0 (136 ubx lines), byte-equal to the stage's.
  `bridgeprice.ini` holds a factor for each look (`bridge_mat_*` 2.20 / 2.75, `bridge_viaduct` 1.00), and the 16 base
  pictures include one per look, so a look needs no file of its own for its price or picture.
- Folders are about 170 MB each (12-08: about 118 MB): the 0.4.0 crossing art sits in the same sprite containers, which
  every look folder carries. `extras` in the zip: 1,211 look files, 1,187 MB unpacked (12-08b: 915 files, 825.5 MB).
- `extras/bridge_looks/README.txt` = `extras_readme.txt` (12-08's text, release name 12-09, plus two lines: the Bridge
  window lists the look with its picture and price, and a road dragged under a material look is refused with the reason).

## 4. Stage

```
py -3.12 dev/rel1209/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1209 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1209 --label 2026-12-09 --community stage/community_1106
py -3.12 verify/mods_release_1209/work/add_bridgepick.py stage/release_1209 stage/bridgepick_1209
```

- The stager wrote 3,798 files, 870.3 MB, and `mods\netmod\bridgeprice.ini` landed (byte-equal to
  `re/harness/data/bridgeprice.ini`).
- **The stager does not ship `mods\netmod\bridgepick`** (`NETMOD_PARTS = ["overlay", "tables"]`). The 16 pictures were
  made with `bridgepick_thumbs.py --out stage/bridgepick_1209` (16 of 16, the example_bridge_style package skipped, no
  art) and added to the stage and its `manifest.json` by `work/add_bridgepick.py` with the stager's rules (seed false,
  own true, sorted, count and bytes updated). Owner call 1.
- Final stage: **3,814 files, 871,088,114 bytes (5 seed, 378 own)**. No `ledger.json`, `packs\` or `bldimport\`.
- `check_staged_stock.txt` (`sc3mods_patch.ps1 -Check`): stock build 2.0.0.3, NOT patched (by design), all 30 game DLLs
  match, all 13 mod DLLs present, community add-ons listed, no warnings. Staged `Apps\SC3U.exe` = the anchor (SHA-256
  49dd55e1...026349dc7).

`manifest_compare_vs_lan1208b.txt`: **60 added, 106 changed, 0 removed** against the LAN 12-08b manifest:

| files | count | stream |
|---|---:|---|
| `Apps/sc3resize.dll`, `sc3netmod.dll`, `sc3mp.dll`, `sc3undo.dll` | 4 M | section 1 |
| `Apps/sc3lang/*.txt` | 7 M | new keys 823 -> 894: roadpanel, bridgepick, bridgeprice, toolpanel, underbridge2, eu1024, garbgraph, wpreview, bptotal |
| `mods/netmod/bridgeprice.ini` | 1 A | bridgeprice |
| `mods/netmod/bridgepick/*.bmp` | 16 A | bridgepick (pictures, added after the stager) |
| `mods/netmod/tables/highway_fork.txt` | 1 A | berlint |
| `mods/netmod/tables/bridge_underpass.txt` | 1 M | underbridge2 (0.4.0, 136 ubx lines) |
| overlay sprite containers `4E3D00xx_netpack.DAT` | 42 A, 58 M | highway_fork + underpass 0.4.0 art (records ordered by id) |
| overlay TilingRules: HWAY_GRND Set / Convert / Complex_Convert, DIAG_Set | 4 M | berlint (fork pieces 33800..33859; DIAG_Set gains 33802..33805, 33852..33855) |
| overlay TilingRules: ROAD and RAIL Set / Convert / Complex_Convert / Protected | 8 M | underbridge2 (crossing pieces) |
| overlay SSimData TRBLKATT / VPATHATT (7 languages) | 14 M | lanes of the new pieces |
| overlay `OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF` | 2 M | new pieces |
| overlay name containers (7 folders + es twin) | 8 M | piece names (fork "Nudo de autopista" family, crossings) |

Label 2026-12-08b -> 2026-12-09, bytes 818,446,664 -> 871,088,114.

## 5. Zip

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-08b.zip --stage stage/release_1209 --dir stage/zip_1209 --game
stage/src` (`zipsync.log`): changed 106, added 60 (bridgeprice.ini and the 16 pictures among them), removed 0. Then
`extras/bridge_looks/<look>` replaced by `stage/bridge_looks_1209/<look>` and its README by `extras_readme.txt`.
README.txt (`work/mkreadme.py`): header "Release 2026-12-09 (replaces 2026-12-08b)", a WHAT'S INSIDE line for
`mods\netmod\bridgepick\` and bridgeprice.ini, and "NEW IN 2026-12-09" (`readme_new_in.txt`, the 12-09 part of NOTES.md)
before "NEW IN 2026-12-08b", UTF-8 and LF like before. `zip_sync.py pack` (`mkzip.log`):

**`stage/sc3mods_2026-12-09.zip`: 985,322,418 bytes, 1,546 entries, testzip clean, SHA-256
BF2833D8B4BE5EFA702E98498940B7BA6C952B504E6F9B49693697D125CBBDCF.**

`zip_check.txt` (`work/zipcheck.py`, CRC and size per entry, then byte compares):
- against the 12-08b zip: 356 added, 667 changed, 0 removed, the old entries keep their order. Outside `extras/`: 60
  added, 107 changed (the stage's 106 + README.txt). In `extras/`: 296 added, 560 changed (the rebuilt looks).
- 326 entries also in the stage: byte-equal, except the overlay SYS.PAK, taken from `stage/src` without the community
  bundle's lines (by design since 11-10d)
- 1,211 extras look files byte-equal to `stage/bridge_looks_1209`, extras README = `extras_readme.txt`
- `mods/netmod/bridgeprice.ini` and 16 `mods/netmod/bridgepick/*.bmp` present. 0 ledger / packs / bldimport entries

GitHub's limit is 2 GiB per release asset, so the 985 MB asset needs nothing special (the 12-08b one was 688 MB).

## 6. Jotti (`jotti.log`, `jotti_results.json`, same script and service as 12-08b)

| file (zip = stage = build) | job | result |
|---|---|---|
| sc3resize.dll (63437c23) | j0twlhud6f | 0 of 12 (12 scanners answered) |
| sc3netmod.dll | elvzsc4ns9 | 0 of 13 |
| sc3mp.dll | 7go2xeb5u9 | 0 of 13 |
| sc3undo.dll | 934djij1p1 | 0 of 13 |
| the other 9 | 12-08b bytes (0 of 13 each, earlier records) | |

## 7. Smoke on the staged files

Tree `dev/rel1209/tree_c` linked from `stage/release_1209` (`link_tree.py`, exe patched, `check_patched.txt`: "patched
(imports sc3mods.dll)"), the stage's `sc3mods.dll` in Apps, the stage's 12 mod DLLs, perf.ini, menu_bg.bmp,
sc3natworld.bin, menu sheets and sc3lang in `inst_c` / `inst_d` (one per running game), every DLL byte-compared to the
stage. Windowed, posted window messages and Frida game calls only, harness claimed and released, every game inside a test
slot (`work/start.sh`, hub off), at most 2 games at a time, only my PIDs stopped, city copies with no spaces (real
copies, never the linked files). Logs per session under `logs/<tag>/`, pictures `owner_shots/` (local, never committed).

| # | check | result | evidence |
|---|---|---|---|
| 1 | main menu | **PASS**: `MENUBTN> 2 button(s) added; menu ... has 19 children`; at 1200x900 `MENULBL> glyphs rebuilt at x1.5000`, `labels: 9 on top (sharp)`; hover burst on Multiplayer: 2 distinct frames in 8 | 00, 01 |
| 2 | a 12-08b save loads | **PASS**: Berlin run 1 year and saved by the 12-08b build (`stage/release` DLLs, 781,807 -> 805,520 bytes), loaded in 12-09: `variant section 4583 entries`, `all 4583 variant tiles restored` | logs/old, logs/ber |
| 3 | Berlin fork junction (215,89)-(215,90) | **PASS**: `hwfork: load: fork T at ...` for all 5 Berlin junctions (`built full=3, basic=2`); cells z 88..91 at x 215: 33852.1, 33858.1, 33851.1, 33853.1, x 214 z 90 33857.1, x 216 z 89 33854.1 (= berlint's), drawn complete at zoom 4 | `logs/ber_fork_cells.txt`, work/shots/ber_fork_view1 |
| 4 | Roads panel at Auto 16:9 | **PASS**: 1600x900, `embedded in the bar at native [554 844 796 900], drawn [31 816 394 900] (... HUD factor 1.50)`, 242 x 56; TAB `width Avenida`, then Bulevar, Calle | 02, 03 |
| 5 | Roads panel at 1200x900 | **PASS**: `floating at native [695 118 931 229], drawn [636 90 990 256] (client 1200x900, dialog factor 1.50)`, TAB works | 08 |
| 6 | forced tunnel through trees, Berlin start 1 | **PASS**: the 30 occupied cells of (27..38, 58..60) all trees (SIMGEOM flora class); F9 -> mode 1; real Road tool drag (28..37, 59); question "¿Construir un túnel de 8 celdas por $7,370? ... 14 puntos"; Sí: `built: portals (29,59) and (36,59) at h=32, length 8, ... charged 7350`, funds 139,054 -> 131,684 = $7,370; `force tunnel unticked after the build` | 04, 05 |
| 7 | building panel | **PASS**: police station: `3 looks shown as tick boxes`, `Girar yes, looks 3, Detalles yes`; América clicked `look 2 of 3 (Norteamericano)`; Girar `rotation 1 (90 degrees) ... footprint 3x3`; Aspectos opens "Elegir aspecto" with Norteamérica selected | 06, 07 |
| 8 | forced tunnel through trees, Berlin start 2 | **PASS**: `forcetunnel: on, 3 of 3 patches` (also on every other start of this run), (31..40, 31): portals (32,31) / (39,31), charged 7,350, funds 117,006 -> 109,636 = $7,370, unticked after | logs/soak |
| 9 | Berlin 10-minute soak, save, reload | **PASS**: speed 4, alive 20 of 20 checks, 10/21/2067 -> 10/24/2077; Save 781,807 -> 804,535 bytes; `CTL> load ...: ok`; after the reload alive 2 of 2, same city (pop 817,193, funds $167,219), shown paused after the load | 16, logs/soak |
| 10 | avenue across water, the Puente window | **PASS**: Roadless Paradise, Avenida (78..94, z 4/5), 9 water cells: 4 types with their prices (statues $2,160, Arco $3,960, obelisks $4,230, Vigas $1,800), "Puente $2,160 + avenida $340 = $2,500", "¿Construir por $2,500 (2 filas)?"; Sí: funds 24,835 -> 22,335 = $2,500, `drag over: shown $2500, the commits took bridge + drag $2500`; one-piece statues deck on both rows (`2 bridge run(s), 2 with a twin, 22 cell(s)`) | 09, 10 |
| 11 | a road under a decorated bridge | **PASS**: forced bridge over land (102..121, z 39), window 6 types, gate towers $1,560 + calle $200 = $1,760, taken $1,760 (22,335 -> 20,575), Force bridge unticked; road dragged along z at x 111 under the deck: `(111,39) 32200.0 -> crossing 34328.0 (ground 82, deck 80) written`, road 29 on z 35..38 and 40..43 | 11, 12 |
| 12 | garbage graph | **PASS**: Madrid (12 waste-to-energy, 3 recycling, 5 incinerators), English, garbgraph's lab: 4 months, every graph value = the game's getter (2077-02: recycled 39,684, to energy 496,620, landfill 171,205, made 921,349); picture shows "Burnt for power 496,620" and "Recycled 39,684" | 13, logs/garb |
| 13 | Europolis 1024 load + forced bridge over a pipe | **PASS**: loads (`TRAVERSE: 1024x1024 map`); eu1024 site L2 (236..248, z 205), Force bridge: `the approaches stand on 6 pipe + 0 subway cell(s) ... about $30`, window obelisks $1,058 + calle $130 = $1,188; Sí: funds 364,671 -> 363,453 = $1,218 = $1,188 + $30; pipe commits at x 237 and 247, `slope pieces: 2 run(s), 4 piece(s) put back`; bridge cells 32604 / 32602 / 32600, unticked after | 14, 15, 15b |
| 14 | new saves in the stock game | **PASS**: `sc3winonly.dll` only (`SC3MODS_LIST`), the soaked Berlin (forced tunnel drawn with the game's pieces, pop 817,193) and the Roadless Paradise town (decorated decks as stock pieces, the crossing cell as the stock deck, so the road under stops there in the stock game, as underbridge2 documented) both load and draw | 17 |
| 15 | optional look switch + way back (README steps) | **PASS**: test tree `tree_x` with a real copy of `mods\netmod`; steps 2-3 with `arch_green` from the zip folder (`work/look_apply.sh`): the tree equals the arch_green build except SYS.PAK. In game the 9-cell avenue offers "Arco de hierro verde" $3,960 with its picture, the statues entry gone; built one-piece, ids 31740..31783, $4,300 shown and taken. Way back (delete, the zip's mods folder): `mods\netmod` equals the stage's except SYS.PAK; next launch the same span offers and builds the statues bridge again (ids 32440..32453), $2,500 taken | 18, 19, 20 |

Logs: 0 REFUSE / FAILED / threw lines in all 9 sessions (old, menu, ber, rp, garb, eu, soak, x1, x2). Handled faults:
the start-up set of every run (1 x `0xC0000096 at SC3U.exe+0x84122`, 4 x `0xC0000005 at KERNEL32.DLL+0x1CA9E`), 5 in
old, menu, ber, eu and soak. More IsBadReadPtr probes (`KERNEL32.DLL+0x1CA9E`) in rp (9: 4 extra, at the opening and
closing of its 2 Puente windows), x1 and x2 (7 each) and garb (6, Ver datos opened twice), the same kind 12-08b recorded
around the Styles and Multiplayer windows. No crash.

Not as asked / notes:
- The first two launches passed the city on the command line through a quoting mistake in my first `start.sh`; the game
  showed "El archivo especificado en la línea de órdenes no es válido" and the box did not close by posted messages, so I
  stopped that PID. `work/launch.ps1` (the `sc3dev run` form) fixed it. sc3mp's `load` command opens the Load dialog from
  the main menu, so it only works from inside a city.
- The first garbage lab run wrote its log relative to the game folder (my relative `--out`), and the second needed
  `[graphs] tab=4` in the inst's sc3resize.ini for the picture. The value check passed in both.
- `ft_r2.py` / `bt_drive.py` pixel aiming hung on Europolis 1024 (as zcross found). The 1024 bridge went through
  `bp_drive.py build`, the same commit slot the Road tool's Apply reaches, with the real window answered by a posted click.
- Not run here: multiplayer (mpforce ran 83 of 83 checks on its build), a forced span over pipes in a session (known
  issue), the road under a material look (pendtests measured the refusal reason with 0.4.0).

## 8. Leak check

origin/main = main = 63437c23: nothing unpushed. `git log -p 6e70b4ab..63437c23` (55 commits since the 12-08b release
target): 0 home paths, 0 private IP addresses in added lines. This stream's files for the repo: home paths masked to
`<repo>` / `<home>` (`work/maskpath.py`), 0 left, 0 IPs. `owner_shots/`, `logs/`, `work/shots`, `work/menu`,
`work/frames` stay local.

## 9. Owner / orchestrator calls

1. **The stager does not ship `mods\netmod\bridgepick`.** This release adds the 16 pictures after staging
   (`work/add_bridgepick.py`). For the next release either add `"bridgepick"` to `NETMOD_PARTS` in
   `stage_lan_release.py` and keep the pictures in `stage\src\mods\netmod\bridgepick`, or keep the extra step. LAN PCs
   get them through the manifest either way (`own` true, so `-Prune` keeps them).
2. The zip grew to 985 MB (688 MB before) because each optional look carries every sprite container, now with the 0.4.0
   crossing art. Shipping the looks as one shared container set plus per-look tables would need a new switch method.
3. The Simtropolis post assumes the 12-08b draft was posted: its release list names only 2026-12-09 and the Blitzprog
   reply is written as confirmed fixed. If the 12-08b post never went up, add the 12-08 / 12-08b lines from
   `.happy-share/.../simtropolis_post_1208b.html`.
4. Open from the streams, unchanged: German Roads panel floats at Auto 16:9 by 8 px; chooser always vs 3+ types; per-look
   crossing art for the material looks; the pipe cost is not in the Bridge window's total.
5. VOICE.md is not on this PC: the texts follow the rules quoted in CLAUDE.md and the owner's earlier posts.

## 10. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; pictures, logs and work data stay out):

```bash
cd <repo>
git checkout -- re/tools/netmod/__pycache__ 2>/dev/null    # tool runs can rewrite tracked .pyc files
git add -f re/sessions/STATUS_rel1209.md verify/mods_release_1209/{RESULTS.md,NOTES.md,notes_head.md,readme_new_in.txt,\
extras_readme.txt,manifest_compare_vs_lan1208b.txt,check_staged_stock.txt,check_patched.txt,zip_check.txt,zipsync.log,\
mkzip.log,stage.log,jotti.log,jotti_results.json,simtropolis_post_1209.html,simtropolis_post_1209_links.html}
git add -f verify/mods_release_1209/work/{build_all.sh,install_1209.sh,alt_build.sh,alt_all.sh,looks.py,add_bridgepick.py,\
mkreadme.py,mkpost.py,zipcheck.py,look_apply.sh,start.sh,launch.ps1,env.sh,soak.sh,soak_pre_tunnel.sh,bt_drive.py,\
jotti.py,maskpath.py}
git status --short | grep -E '\.(jpg|png|bmp)$'      # expect nothing staged
git commit -m "release record sc3mods-2026-12-09: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'    # expect 0
git push origin main
```

(`simtropolis_post_1209.html` is 4.0 MB with 12 embedded game pictures: leave it out of the commit if game art must not
reach the public repo, the owner only needs the local file.)

LAN deploy (incremental: 166 changed / added files + the manifest; the LAN has no extras folder). Swap first, so new
trees from `sc3dev new` get 12-09 as their base:

```bash
cd <repo>/stage
mv release release_1208b_old && mv release_1209 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py $(grep -E '^[AM] ' verify/mods_release_1209/manifest_compare_vs_lan1208b.txt | cut -c3-)
# expect: served label 2026-12-09, served manifest == local manifest: True, 166 of 166 fetched files match
```

The script uploads to `mariano@mariano-server2.local` and fails unless the players' URL serves the same manifest plus
one real file. (`dev/rel1209/tree_c` and `tree_x` link to `stage/release_1209` files: the rename keeps the links.)

GitHub release: ONE asset, target = the pushed main (full SHA, after the commit above), then check it and mark 12-08b
superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-09 stage/sc3mods_2026-12-09.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-09" --notes-file verify/mods_release_1209/NOTES.md
gh release view sc3mods-2026-12-09 --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect: sc3mods_2026-12-09.zip 985322418 sha256:bf2833d8b4be5efa702e98498940b7ba6c952b504e6f9b49693697d125cbbdcf
gh release download sc3mods-2026-12-09 --repo nanofives/sc3kre -p sc3mods_2026-12-09.zip -D "$TEMP/rel1209chk" \
  && sha256sum "$TEMP/rel1209chk/sc3mods_2026-12-09.zip"   # expect bf2833d8...25cbbdcf
gh release view sc3mods-2026-12-08b --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1208b.md"
( echo "Superseded by sc3mods-2026-12-09."; echo; cat "$TEMP/n1208b.md" ) > "$TEMP/n1208b_new.md"
gh release edit sc3mods-2026-12-08b --repo nanofives/sc3kre --notes-file "$TEMP/n1208b_new.md"
```

If the 985 MB upload is cut off: `gh release upload sc3mods-2026-12-09 stage/sc3mods_2026-12-09.zip --repo
nanofives/sc3kre --clobber`, then the digest and download checks. NOTES.md is 24,465 bytes with the earlier notes appended
(12-08b's was 14,123).

Forum: `simtropolis_post_1209.html` + `simtropolis_post_1209_links.html` (owner posts it).

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1209` (no commits on child/rel1209 beyond main; the extra
folders `dev/rel1209/{tree_c,tree_x,inst_c,inst_d,inst_x,inst_old,inst_stock,inst_stock2}` go with it).
`stage/build_1209`, `stage/bins_1209`, `stage/zip_1209`, `stage/alt1209`, `stage/bridge_looks_1209`,
`stage/bridgepick_1209` and the `stage/*_saved_by_*.sc3` test saves can go after the publish. Keep
`stage/src_backup_rel1209` and `stage/release_1208b_old` until the LAN build is confirmed.
