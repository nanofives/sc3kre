# RESULTS - sc3mods release 2026-12-08, prepared, not published

Child "rel1208" (round 2026-12-06, release after parts 2 to 5 and the lowbank fix). Source: **main 7a29ac73** in
`dev/rel1208/wt` (fast-forwarded from 863b205d, no source change of mine). Template: verify/mods_release_1206b/RESULTS.md.
Published baseline: sc3mods-2026-12-06 = `stage/release` (LAN) and `stage/sc3mods_2026-12-06.zip`. Not done (by the
brief): commit, push, `stage\release` swap, LAN deploy, GitHub release. Commands in section 10.

Owner answers (2026-12-08 evening, through the orchestrator): publish after the low-bank Force bridge fix (child
lowbank, merged as 7a29ac73), the optional looks INSIDE the main zip, a shorter forum post. All three are done here.

**Verdict: ready to publish.** One zip, `stage/sc3mods_2026-12-08.zip`, 688,394,970 bytes, 1,190 entries, testzip clean,
SHA-256 **E1E44857DC8FBCB100F7D542A480353F28F776997EBA1EE260033391B672DF6E**, with the 7 optional bridge looks in
`extras\bridge_looks`. 13 DLLs (6 new builds since 12-06: the five of the first prep, sc3netmod rebuilt on 7a29ac73),
selftest 47 ok, 14 of 14 packages validate, manifest difference fully explained, Jotti 0 of 13 on every changed DLL,
`-Check` clean, two smoke passes on the staged files with no crash and no unexpected REFUSE / FAILED line.

## 1. Build

First prep (main 863b205d): `stage/build_1208`, `build_mod.ps1` per mod from the worktree, CL cleared, 13 of 13 exit 0.
Rebuild (main 7a29ac73): only `sc3netmod_forcebridge.c` and `sc3netmod_forcerows.c` changed, both compiled into
sc3netmod.dll only (grep of every source that includes them), so only sc3netmod was rebuilt (`stage/build_1208b`,
exit 0). Compared with the 12-06 DLLs with PE timestamp, checksum and debug record masked (`work/pecmp.py`):

| DLL | vs 12-06 | shipped | SHA-256 |
|---|---|---|---|
| sc3resize.dll | code change, 1,020,928 bytes (12-06: 869,376) | new build (863b205d) | ca69889f358bdabddeeb89aebe85cc16e8aef6b4d90a5e713a95913bd023ce51 |
| sc3bigcity.dll | code change, 152,576 (144,896) | new build (863b205d) | 0e80b6e3364418529b4434f16bf14bd44d8af505b2156f792fd0d82dc45ed835 |
| sc3netmod.dll | code change, 649,728 (564,736; first 12-08 prep 645,120) | new build (7a29ac73) | e413d3cdd6e8a1ee7982b6321ba588f63fabe9afcd45df1ed6493394eba636fc |
| sc3mp.dll | code change, 506,368 (503,808) | new build (863b205d) | f8478124db8f7e3fe6c75d2dbc773e3e32bb489c30e7112c195759a1fee2e8c7 |
| sc3mods.dll | code change, 130,048 (127,488) | new build (863b205d) | bd312fe70fd135dbc9838f758556a8bab386ec72e1e5870477221dd0578627a1 |
| the other 8 | 4 bytes differ each, all in .rsrc (the VERSIONINFO date) | 12-06 bytes | as 12-06 |

`stage/bins_1208` = those 13 + `sc3natworld.bin` from stage\release. `sc3lang.py check`: 823 keys in 7 tables, 0
missing. The first prep's sc3netmod.dll is kept as `work/sc3netmod_1208_prev.dll`.

## 2. Packages in stage\src (unchanged by the rebuild: lowbank changed no package)

Backup first: `stage/src_backup_rel1208` (44,273 of 44,273 files). Script `work/install_default.sh`, tools from the
worktree, package folders (with their gitignored art) from MAIN `re/tools/netmod/examples`:

1. `bldimport.py restore --game stage/src` (Brick Lane out first: bldimport must run after every netpack install).
2. `netpack.py uninstall avenue_bridge` (0.3.0), then install in order: `avenue_bridge` 0.4.0, `bridge_onepiece` 0.3.0,
   `bridge_onepiece_rail` 0.1.0, `bridge_deco_lamps`, `bridge_deco_towers`, `bridge_deco_statues`,
   `bridge_deco_obelisks`. Each exit 0, 0 ERROR lines (`logs/install_*.log`).
3. Brick Lane back (`bldimport.py build`, `stylepack.py from-bldimport`), still ticked by default.

Result (`work/src_diff.txt`): **9,439 added, 122 changed, 0 removed**. Added: 9,412 under `packs/` (not shipped), 20
sprite containers `4E3D0052..0065_netpack.DAT`, the overlay `ROAD_GRND_Bridges.txt` (the decorated packages replace the
8 stock ROAD Bridges records), 6 tables. Changed: 81 sprite containers, 9 TilingRules, 7 SSimData TRBLKATT, 8 name
containers (7 folders + the es twin), OccupantAttribs, CSAttrib, `tables/avenue_bridge.txt`, `ledger.json`,
`overlay_base.txt`, the avenue_bridge pack manifest, 11 files of Brick Lane's bldimport state and backups. BUILDFAM.IXF
and `mods/styles/brick_lane.ini` came out byte-identical. Ledger: 35 packages (was 29).

Checks: `netpack.py validate` on all 14 bridge-related packages: 14 of 14 exit 0, warnings only, the known kinds.
`netpack.py selftest` (test slot, hub off): **47 ok, 0 failures**. `bldimport.py check ... --game stage/src`: 0 of 9
failed.

## 3. Optional bridge looks: in the zip as `extras\bridge_looks` (owner decision)

No player-side switch exists for netpack packages (the "Activar mods" rows switch DLL blocks through `[env]`, "Otros
paquetes" / `sc3mods.d` are for DLL packages, `community\` is another installer). Every look differs from the default
install in about 95 files and about 100 MB (netpack orders records by piece id, a swapped package shifts about 70 of the
101 sprite containers).

Built and checked:
- 8 alternative stage sources `stage/alt1208/<name>` = hard-linked copies of the backup with the swapped package
  installed last (long_grey, long_green, susp_concrete, susp_redbrick, arch_steel, arch_green, viaduct, stock_looks),
  every install exit 0.
- `work/looks.py`: each look's folder = every `4E3D00*_netpack.DAT` + every `tables/bridge_*.txt` of that look + its
  version of the 21 other files any look changes. Steps: delete `mods\netmod\overlay\Apps\Res\Sprites\4E3D00*_netpack.DAT`,
  `mods\netmod\tables\bridge_*.txt`, `mods\netmod\overlay\Apps\Res\TilingRules\ROAD_GRND_Bridges.txt`, then copy the
  look's mods folder in. Simulated on hash lists: **56 of 56 switches** (default to look, look to look, look back to
  default) give exactly the target tree.
- In the zip: `extras/bridge_looks/<look>/mods/...` (915 files, 825.5 MB unpacked, each byte-equal to the tested look
  folder) + `extras/bridge_looks/README.txt` (= `extras_readme.txt`: the looks, the steps, switching, the way back to
  the decorated bridges, the 5-file way back to the game's own looks, and "do steps 1 to 3 again after every update").
- Way back to the game's own looks without the folder: delete the 4 `bridge_deco_*.txt` tables and the overlay
  `ROAD_GRND_Bridges.txt`. Tested in game (7.2).
- The 7 separate look zips of the first prep stay on disk (`stage/sc3mods_2026-12-08_bridges_*.zip`), not in the
  publish plan.

LAN stage and updater (`re/scripts/lan_release/stage_lan_release.py`, `sc3_update.ps1`, read, not changed):
- The stager does not ship `extras\` (it ships Apps files, `mods\netmod\{overlay,tables}`, `mods\styles`, the community
  bundle). So the LAN build has no extras folder. Adding it is a stager change and costs every LAN PC about 825 MB once.
- `sc3_update.ps1 -Prune` deletes only under `mods\netmod`, so an extras folder (copied in from the zip) is never pruned.
- An applied look does not survive an update: the updater re-downloads every manifest file whose SHA-256 differs (the
  look's containers, tables, text and attribute files), and the look's own extra files stay until `-Prune`. Unzipping a
  newer release does the same. Avoiding it needs an updater change (for example a "kept: player's bridge look" rule like
  the known third-party mods table). The README says it: "Do steps 1 to 3 again after every update, before you start the
  game."

## 4. Stage

```
py -3.12 dev/rel1208/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1208 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1208 --label 2026-12-08 --community stage/community_1106
```

**3,754 files, 818.4 MB (5 seed, 318 own)** (`stage.log`). No `ledger.json`, `packs\` or `bldimport\`.
- Against the first 12-08 stage (`manifest_compare_vs_prev1208.txt`): **0 added, 1 changed (`Apps/sc3netmod.dll`), 0
  removed.**
- Against the LAN 2026-12-06 manifest (`manifest_compare_vs_lan1206.txt`): **36 added, 127 changed, 0 removed**:

| files | count | stream |
|---|---:|---|
| `Apps/sc3resize.dll`, `sc3bigcity.dll`, `sc3netmod.dll`, `sc3mp.dll`, `sc3mods.dll` | 5 M | round 12-06 parts 1 to 5 + lowbank (FBWATER) |
| `Apps/sc3lang/*.txt` | 7 M | new keys (821 -> 823) and langrev |
| `sc3mods_patch.ps1` | 1 M | 12-06b |
| `Apps/menubtn_mp.bmp`, `menubtn_styles.bmp` | 2 A | menubtn |
| `mods/styles/brick_lane.ini`, `.bmp`, overlay `B1D10001_bldimport.DAT` | 3 A | bricklane |
| `mods/netmod/tables/avenue_bridge.txt`, `bridge_underpass.txt` | 2 A | packs (12-06b) |
| `mods/netmod/tables/bridge_onepiece.txt`, `bridge_onepiece_rail.txt`, `bridge_deco_{lamps,towers,statues,obelisks}.txt` | 6 A | spbridge, hwrail1, bridgedeco |
| overlay `TilingRules/ROAD_GRND_Bridges.txt` | 1 A | bridgedeco |
| overlay sprite containers `4E3D0050..0065_netpack.DAT` | 22 A | netpack art of the new packages |
| overlay sprite containers (other `4E3D00xx`) | 79 M | same (records ordered by id) |
| overlay TilingRules (Collapse, RAIL and ROAD Set / Convert / Complex_Convert / Protected) | 9 M | new pieces |
| overlay SSimData TRBLKATT / VPATHATT (7 languages) | 14 M | lanes of new pieces |
| overlay `BUILDFAM.IXF`, `OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF` | 3 M | Brick Lane + netpack |
| overlay name containers (7 folders + es twin) | 8 M | Brick Lane names + piece names |
| `mods/netmod/overlay_base.txt` | 1 M | netpack |

Stock files: `sc3mods_patch.ps1 -Check` on the stage (`check_staged_stock.txt`): "stock build 2.0.0.3, NOT patched" (by
design), all 30 game DLLs match, all 13 mod DLLs present, community add-ons listed, no warnings. Staged `Apps\SC3U.exe` =
the anchor. `SIMSPR.DLL`, `GZGraphicD.dll` byte-equal to 12-06. Smoke tree's patched exe (`check_patched.txt`): "patched
(imports sc3mods.dll)".

## 5. Zip

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-06.zip --stage stage/release_1208 --dir stage/zip_1208 --game
stage/src`: changed 127, added 36, removed 0. README.txt (`work/mkreadme.py`): header "Release 2026-12-08 (replaces
2026-12-06)", WHAT'S INSIDE lines for `Apps\menubtn_*.bmp`, `Apps\sc3mods.d\`, `mods\styles\`, `extras\bridge_looks\`,
and "NEW IN 2026-12-08" (`readme_new_in.txt`, the text of NOTES.md) before the 12-06 section, UTF-8 and LF like before.
`extras/` copied in from `stage/extras_1208`. `zip_sync.py pack` (`mkzip.log`):

**`stage/sc3mods_2026-12-08.zip`: 688,394,970 bytes, 1,190 entries, testzip clean, SHA-256
E1E44857DC8FBCB100F7D542A480353F28F776997EBA1EE260033391B672DF6E.**

`zip_check.txt`:
- against the 12-06 zip: 952 added (916 under `extras/`), 128 changed (the 127 + README.txt), 0 removed
- against the first 12-08 zip (no extras, kept as `stage/sc3mods_2026-12-08_noextras_prev.zip`): 916 added (extras),
  changed `Apps/sc3netmod.dll` and `README.txt`, 0 removed
- 266 entries byte-equal to `stage/release_1208`. The only difference is the overlay SYS.PAK, taken from `stage/src`
  without the community bundle's lines (by design since 11-10d)
- 915 extras look files byte-equal to the tested look folders
- no ledger, packs or bldimport state

## 6. Jotti (`jotti.log`, `jotti_1208b.log`, `jotti_results*.json`, same script and service as 12-06 / 12-06b)

| file (zip = stage) | job | result |
|---|---|---|
| sc3netmod.dll (7a29ac73, shipped) | la6ww6wpdj | 0 of 13 |
| sc3resize.dll | chz3gvdugf | 0 of 13 |
| sc3bigcity.dll | clcb563t88 | 0 of 13 |
| sc3mp.dll | zn6syfw9b9 | 0 of 13 |
| sc3mods.dll | a7xq01ioo0 | 0 of 13 |
| sc3netmod.dll (first prep, not shipped) | x1ibi9mncn | 0 of 13 |
| the other 8 | 12-06 bytes (0 of 13 each, earlier records) | |

## 7. Smoke on the staged files

Tree `dev/rel1208/tree` linked from `stage/release_1208`, exe patched, the stage's `sc3mods.dll` in Apps, the stage's
12 mod DLLs (sc3netmod replaced by the 7a29ac73 build for pass 2; every other staged file is unchanged between the two
stages), perf.ini, sc3natworld.bin, sc3lang, menu sheets and menu_bg.bmp in the `inst` folders, byte-compared to the
stage. Windowed 800x600, posted input and read-only Frida calls only, harness claimed and released, test slot for the
soaks, every PID mine, at most 2 games at a time. City copies have no spaces in their names (a path with spaces is split
by the command line and by the control file's `load`).

### 7.1 Pass 1 (first prep, sc3netmod 863b205d; nothing there changed for the other DLLs)

| check | result | evidence (`owner_shots/`, local) |
|---|---|---|
| main menu, new buttons | **PASS**: `MENUBTN> 2 button(s) added; menu ... has 19 children`; hover bursts of 90 presents: 14 distinct frames per button, an 8-step loop, 6,300 to 7,000 pixels per step | 00, 01 |
| labels at x1.5 (1200x900) | **PASS**: `MENULBL> glyphs rebuilt at x1.5000`, 2,224 glyphs drawn sharp in 10 s | 02 |
| Styles window | **PASS**: 4 styles, "Calle de ladrillo" listed, `brick_lane.ini ... R 6 C 3 ... default on` | 03 |
| Multiplayer window | **PASS** | 03b |
| New City at Huge 512 | **PASS**: "Enorme 512" + slider, "Calle de ladrillo" ticked, `New City OK with "Enorme" -> 512 x 512`, city started | 04 |
| Berlin, 10 min at speed 4, save, reload | **PASS**: alive 20 of 20, 11/17/2067 -> 7/17/2075, Save 781,807 -> 805,383 bytes, `CTL> load ...: ok`, running after the reload | 13 |
| Europolis 1024, same | **PASS**: alive 20 of 20, 4/5/2100 -> 9/27/2105 (33,052,498 people), Save 6,981,964 -> 10,117,673 bytes, reload ok, running | 14 |
| handled faults vs 12-06b | 5 each (4 x `KERNEL32.DLL+0x1CA9E`, 1 x `SC3U.exe+0x84122`), the start-up pair of every run (12-06b Berlin: 5) | logs/ |
| Road panel TAB | **PASS**: Avenida -> Bulevar (3 filas) -> Calle, the panel follows | 05 |
| avenues over water (stock banks, Force off): arch (9 cells), plain (2 cells) | **PASS**: one question for 2 rows, 2 of 2 rows, SPB one deck: statues ids 3244x..3245x (20 cells), obelisk ids 3264x..3265x (8 cells), ABT 4 approach cells each | 07 |
| Force bridge on land, spans 5 and 12 | **PASS**: obelisk ids 326xx, gate tower ids 322xx | 07 |
| Force tunnel, flat land | **PASS**: 14 vertices raised (a ridge), portals (47,40)/(54,40), charged 7,350, one question | 08 |
| lab town with older pairs (spbridge `bvb_grown.sc3`) | **PASS**: 157 variant entries restored, ABT 20 approach cells, SPB 7 of 7 runs paired, 242 cells; stock look (built before the packages) | 09 |
| mods pages Spanish; English on a 12-06 save | **PASS**: rows "Puentes paralelos en uno", "Textos del menú nítidos"; `two60_A.sc3` (saved by 12-06): 3,122 variant entries restored | 06, 11 |
| new saves in the stock game | **PASS**: soaked Berlin and the Roadless town with the new bridges and tunnel load and draw | 12 |

### 7.2 Pass 2 (rebuild 7a29ac73 + the zip with extras)

Fresh copy of Roadless Paradise (`R9_Roadless.sc3`). `forcebridge water: on (drag compute FUN_1000488d detoured ...)` at
start.

| check | result | evidence |
|---|---|---|
| forced Avenida across water at the 12-08 repro site (71..94, rows 70 / 71, 3 land cells each side) | **PASS** (refused in pass 1): `net 1 drag (71..94) z = 70 / z = 71, span 75..90 (16 cells), deck surface 80`, one question for 2 rows, `Avenida built: 2 of 2 rows`, `spb: ... 2 with a twin, 36 cell(s) written` (one-piece gate tower ids 3224x..3225x) | 15 |
| forced road across water (73..96, z 66) | **PASS**: `water under the span (surface 80): deck surface 78 -> 80`, span 77..92 (16), gate tower look, 24 cells | 15 |
| forced rail across water (76..97, z 57) | **PASS**: `net 2 drag ... span 80..93 (14 cells), deck surface 80`, 22 rail cells | 15 |
| stock bridge, Force off (avenue 17..34, z 133) | **PASS**, unchanged: one question, 2 of 2 rows, statues one-piece (20 cells), forcebridge's forced counter did not move | |
| forced land bridge (45..57, z 24) | **PASS**, unchanged: ends 82 / 82, span 5, deck 80, obelisk ids | |
| forced tunnel (46..55, z 40) | **PASS**, unchanged: portals (47,40)/(54,40), charged 7,350 | |
| undo once (forced road across water 69..92, z 77, paused, sc3undo messages) | **PASS**: `UNDO> entry 1 (road): 58 op(s), 0 failed, $1840 refunded`, `REDO> entry 1 (road): 58 op(s), 0 failed, $1840 charged`. The byte compare of test saves was not possible (the game was not started with `SC3UNDO_TEST=1`), and sc3undo clears its history on unpause, so no cell read-back around the undo. lowbank measured undo byte-identical | logs/fbw |
| save / reload (the game's own Save and Load) | **PASS**: 171 network cells in the 7 test boxes read before the save and after the reload: identical. `variant section 115 entries, 115 to restore` | |
| that save in the stock game | **PASS**: loads and draws, the forced water bridges as the game's own pieces (separate decks) | 15 |
| extras switch, from the unzipped final zip, by the README steps (test tree with a real copy of `mods\netmod`) | **PASS**: after steps 2 and 3 with `long_grey` the tree equals the long_grey build (only SYS.PAK differs, the community lines). In game a forced road across 18 water cells (70..95, z 70): span 74..91, long band, **long_grey ids 31200..31206** (20 cells) | 16 |
| way back, by the README steps (delete, the zip's mods folder again) | **PASS**: the tree is identical to the stage source (0 differences). In game the next long bridge (72..97, z 66, span 18) is the **lamp-lined viaduct, ids 32000 / 32002** | 16 |
| logs | 5 handled faults per session (the start-up pair), 0 REFUSE / FAILED / threw lines in every pass-2 session. No crash | logs/fbw, xg, xb |

The first pass's way back to the stock looks and the arch_steel look (7.1 of the first record, trees `tree_stock` /
`tree_look`): with the 5 files deleted, all 49 decorated cells of a saved town load as the game's pieces and a new forced
span-7 bridge uses the game's pieces; with arch_steel, the 20 statues cells load as stock and a new span-7 bridge uses
arch_steel ids 31600..31607.

### 7.3 Not done or not as asked

- No new boulevard bridge was built by drag in either pass (lowbank built one across water, 3 of 3 rows, A8). Boulevards
  were checked on the lab town (stock look) and in the bridgelanes / viaduct records.
- The forced rail case shows one row. A rail pair right next to a rail bridge is still refused by the stock rail tool
  at most places (hwrail1, known issue).
- Pass 1's posted drags near the map edge missed (a 2-cell avenue stub at (25,15) in that test town), not a release item.

## 8. Leak check

origin/main..main: 4 commits (863b205d forum read, lowbank 9c7618e4, merge 57bf3ea0, 7a29ac73). Added lines: 0 home
paths (either slash style), 0 IP addresses, 0 host names, accounts, tokens or private keys, 0 decomp lines, 0 binaries. This stream's files for the repo: home paths masked to `<repo>` /
`<home>` (`work/maskpath.py`), 0 left. `owner_shots/`, `logs/`, `work/` data stay local.

## 9. Owner calls left

1. LAN: no extras folder in the LAN build, and an update undoes an applied look (section 3). Leave it, or a later stream
   adds the folder to the stager and a "keep the player's look" rule to the updater.
2. In-game switch for the bridge looks (one look per bridge family on the mods page or per city): not built.
3. Derived package versions (`bridge_mat_*`, `bridge_viaduct`, `bridge_deco_*`) stay 0.1.0 with new art.
4. VOICE.md is not on this PC: the texts follow the rules quoted in CLAUDE.md and the owner's 12-06 post.

## 10. Commands left for the orchestrator (not run here)

Commit (paths under verify/ and re/sessions/ are ignored, so `-f`; pictures, logs and work data stay out):

```bash
cd <repo>
git checkout -- re/tools/netmod/__pycache__     # tool runs rewrite tracked .pyc files
git add -f re/sessions/STATUS_rel1208.md verify/mods_release_1208/{RESULTS.md,NOTES.md,FORUM_POST.md,LOWBANK_REPRO.md,\
readme_new_in.txt,extras_readme.txt,bridge_look_readme.txt,manifest_compare_vs_lan1206.txt,manifest_compare_vs_prev1208.txt,\
check_staged_stock.txt,check_patched.txt,zip_check.txt,jotti_results.json,jotti_results_1208b.json,jotti.log,jotti_1208b.log,\
mkzip.log,stage.log}
git add -f verify/mods_release_1208/work/{looks.py,looks_zip.py,mkreadme.py,altdiff.py,hashtree.py,hashdiff.py,mancmp.py,\
pecmp.py,cellcount.py,maskpath.py,fixbs.py,notes_extras.py,notes_fbwater.py,install_default.sh,alt_build.sh,alt_all.sh,\
soak.sh,start.sh,env.sh,bcase.sh,fcase.sh,undo_fbw.sh}
git commit -m "release record sc3mods-2026-12-08: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'    # expect 0
git push origin main
```

LAN deploy (incremental, 163 of 3,754 files; the LAN has no extras folder, section 3):

```bash
cd <repo>/stage
mv release release_1206_old && mv release_1208 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py $(grep -E '^[AM] ' verify/mods_release_1208/manifest_compare_vs_lan1206.txt | cut -c3-)
# expect: served label 2026-12-08, served manifest == local manifest: True, 163 of 163 fetched files match
```

(`dev/rel1208/tree`, `tree_look`, `tree_stock`, `tree_x` link to `stage/release_1208` files: the rename keeps the links.)

GitHub release: ONE asset, target = the pushed main (full SHA), then check it and mark 12-06 superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-08 stage/sc3mods_2026-12-08.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-08" --notes-file verify/mods_release_1208/NOTES.md
gh release download sc3mods-2026-12-08 --repo nanofives/sc3kre -p sc3mods_2026-12-08.zip -D "$TEMP/rel1208chk" \
  && sha256sum "$TEMP/rel1208chk/sc3mods_2026-12-08.zip"   # expect e1e44857...b672df6e
gh release view sc3mods-2026-12-06 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1206.md"
( echo "Superseded by sc3mods-2026-12-08."; echo; cat "$TEMP/n1206.md" ) > "$TEMP/n1206_new.md"
gh release edit sc3mods-2026-12-06 --repo nanofives/sc3kre --notes-file "$TEMP/n1206_new.md"
```

The 688 MB asset: GitHub's limit is 2 GiB per release asset, so nothing special is needed. The upload takes a while (the
earlier assets were 110 to 130 MB). If it is cut off, `gh release create` leaves a release without the asset: upload it
again with `gh release upload sc3mods-2026-12-08 stage/sc3mods_2026-12-08.zip --repo nanofives/sc3kre --clobber`, then
run the download check.

Forum: `FORUM_POST.md` (release link placeholder, 7 pictures listed).

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1208` (no commits on child/rel1208 beyond main).
`stage/build_1208*`, `stage/bins_1208`, `stage/zip_1208`, `stage/unz_1208`, `stage/extras_1208`, `stage/alt1208`,
`stage/bridge_looks_1208`, the 7 look zips, `stage/sc3mods_2026-12-08_noextras_prev.zip`,
`dev/rel1208/{tree_look,tree_stock,tree_x,inst_*}` can go after the publish. Keep `stage/src_backup_rel1208` until the
LAN build is confirmed. `stage/release_1206b` and its zip stay as the record of the unpublished 12-06b.
