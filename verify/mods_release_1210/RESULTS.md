# RESULTS - sc3mods release 2026-12-10, prepared, not published

Child "rel1210" (round 2026-12-10 and its follow-up). Source: **main 3cc184f0** (= origin/main) in `dev/rel1210/wt`, no
source change of mine. Templates: verify/mods_release_1209/RESULTS.md and NOTES.md. Published baseline: sc3mods-2026-12-09
= `stage/release` (LAN, label 2026-12-09) and `stage/sc3mods_2026-12-09.zip`. Not done, by the brief: commit, push,
`stage\release` swap, LAN deploy, GitHub release. Commands in section 10.

**Verdict: ready to publish, with one size flag.** One zip, `stage/sc3mods_2026-12-10.zip`, **1,991,793,109 bytes, 2,667
entries, testzip clean, SHA-256 0205BC3D14B65723D387447FA3B336DC735D0F0C8F8362EFE5E8813D677C82F3**. That is 1.855 GiB:
GitHub's per-asset limit is 2 GiB, so it fits with about 156 MB to spare, but the next release that grows the overlay will
not (owner call 1). 3 DLLs changed (sc3resize, sc3netmod, sc3undo), the other 10 keep their 12-09 bytes. stage\src got the
new package art and versions, tunnel_twin 2.0.0 and avenue_underpass (overlay **228,552,236 -> 356,652,754 bytes**).
`avenue_underpass_more` ships as an optional add-on in `extras\avenue_underpass_more` with a README. Validate exit 0
for all 8 packages, selftest 47 ok. Stage `stage/release_1210` (label 2026-12-10) against the LAN 12-09 manifest: 100 added, 168 changed, 0 removed, every group
traced. Jotti 0 of 13 on each changed DLL. Smoke on the staged files: every check passed, no crash, no unexpected REFUSE /
FAILED / threw line. The two extras folders were applied by their README steps and checked in game.

Defaults for the open owner calls, as briefed: DIAGSNAP on, the wide single-opening portal (TWTWIDE on), everything else
as merged. The Simtropolis post is drafted (section 9).

## 1. Build (main 3cc184f0, `stage/build_1210`)

`work/build_all.sh`: `build_mod.ps1` per mod from the worktree, CL cleared, **13 of 13 exit 0** (`logs/build_*.log`).
Compared with `stage/release/Apps` (12-09) with PE timestamp, checksum and debug record masked
(verify/mods_release_1208/work/pecmp.py, `work/dll_vs_1209.txt`):

| DLL | vs 12-09 | shipped | streams |
|---|---|---|---|
| sc3resize.dll | code change, 1,077,760 -> 1,080,320 bytes | new build, SHA-256 9ec341d2e1739ab86d396359d696ef7d1440b4ab104397a73f812f57e4d64144 | diagpanel (DIAGSNAP), avunder (panel rows under a deck) |
| sc3netmod.dll | code change, 698,368 -> 719,360 | new build, df65da1a7f33672264e7ffa4b91b1831ffa1359ee689908693b8af06b0e9b1e6 | avjunc (DAVKEEP, DAVDEFER, AVXTWICE), bridgeends2 (AVBSHORT, BVBSHORT, ABTSHORT), avtunnel + avtunnel2 (TWT, TWTRM, TWTWIDE), underbridge3 (UBRSAME, UBTRIM), avunder (AVUNDER) |
| sc3undo.dll | code change, 156,672 -> 161,280 | new build, 998d593dbc06c89c08b1ba3322cd1090901ab3caeac189972de602fbe5241a15 | undotrace (TERRAINBATCH + RESEAT) |
| the other 10 (sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3autosave, sc3landfill, sc3dataview, sc3restore, sc3mp, sc3mods) | 6 bytes differ each, all in .rsrc (the VERSIONINFO date) | 12-09 bytes | |

`stage/bins_1210` = those 10 + `sc3natworld.bin` copied from `stage/release/Apps` + the 3 new builds (`work/bins_1210.sha`).
`sc3lang.py check`: 894 keys in each of the 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252 (no
new text this round; the sc3lang files are unchanged in the stage).

## 2. Packages in stage\src

Backup first: `stage/src_backup_rel1210` (75,079 of 75,079 files, real copy). Before the install `stage/src` hashed equal
to rel1209's `src_post.txt` (0 added, 0 changed, 0 removed). Worktree package folders checked first: the art of every
package below equals MAIN's examples (0 differences) and differs from what stage\src held (diagonal_avenue 388 files,
bridge_onepiece 515, avenue_bridge 56, lamps 48, towers / statues / obelisks 72 each, bridge_underpass 1,812 = the
streams' counts).

Script `work/install_1210.sh` (log `logs/install_1210.log`), 15:12 to 15:46:

1. `bldimport.py restore --game stage/src` (Brick Lane out before netpack writes).
2. `widetun_paint.py build examples/tunnel_twin` (15 s).
3. The installed folders `packs/<name>` of diagonal_avenue, bridge_onepiece, avenue_bridge, the 4 bridge_deco_* and
   bridge_underpass replaced by the worktree's (netpack's own `_copy_pack`, art included; 0 differences after the copy).
4. **One** `netpack.py remanifest` of those 8 packages: exit 0, 0 ERROR lines, about 10 minutes (one rebuild instead of
   uninstall + install per package; the 0.5.0 manifest's new pieces come in with it). Versions in the ledger:
   diagonal_avenue 0.9.1, bridge_onepiece 0.4.0, avenue_bridge 0.4.1, bridge_underpass 0.5.0, the 4 deco 0.1.0.
5. `netpack.py install examples/tunnel_twin` (2.0.0): exit 0, 0 ERROR lines, 8 minutes.
6. `netpack.py install examples/avenue_underpass` (0.1.0): exit 0, 0 ERROR lines, 11 minutes.
7. Brick Lane back (`bldimport.py build`, `stylepack.py from-bldimport`).

Result (`work/src_diff.txt`, grouped in `work/src_diff_summary.txt`): **49,047 added, 2,877 changed, 0 removed**. Added:
48,947 package files under `packs/` (not shipped), 98 sprite containers, `tables/tunnel_twin.txt`,
`tables/avenue_underpass.txt`. Changed: 133 sprite containers, 2,628 package files, 9 TilingRules, 14 SSimData, 7 name
containers + the es twin, OccupantAttribs, `tables/bridge_underpass.txt`, `ledger.json`, 10 files of Brick Lane's
bldimport state. Ledger: 38 packages (was 36). Overlay 228.6 MB -> 356.7 MB.

Art checks (the streams ran in parallel, so I rebuilt the derived art into scratch folders from the current worktree):
`ub_art.py` (bridge_underpass) 34,324 of 34,324 files and the manifest byte-equal; `ubav_art.py` (avenue_underpass and
avenue_underpass_more) all files byte-equal. So the crossing art was drawn from the new bridge-deck art.
`bridgepick_thumbs.py`: the 16 Bridge window pictures are byte-equal to the 12-09 ones (`stage/bridgepick_1210`).

Derived package versions (bridge_deco_*, bridge_mat_*, bridge_viaduct): left at 0.1.0. The tooling does not need a bump:
the remanifest rebuilt the outputs from the new art, the zip and the LAN updater go by file hash, and the multiplayer mod
check compares tables (unchanged for these packages). Owner call 4.

Checks: `netpack.py validate <pkg> --tree stage/src` for diagonal_avenue, bridge_onepiece, avenue_bridge,
bridge_deco_statues, bridge_underpass, tunnel_twin, avenue_underpass, avenue_underpass_more: **each exit 0, 0 errors**,
warnings of the known tree-wide kinds only (Collapse.txt group full, variants no tiler rule places because a DLL block
writes them, frames taller than the source): 7,114 lines each, 8,794 for avenue_underpass_more (its 720 pieces added),
`logs/validate_*.log`.
`netpack.py selftest` (test slot, hub off): **47 ok, 0 failures** (`logs/selftest.log`).

## 3. Optional folders in extras

`work/alt_build.sh` + `work/alt_all.sh` (8 trees in parallel, `stage/alt1210/<name>` = hard-linked copy of the new
stage\src, Brick Lane out, packages swapped, Brick Lane back): every uninstall / install exit 0 (`logs/alt_*`), 15:46 to
16:59.

**Bridge looks** (`work/looks.py`, rel1209's with the 12-10 paths):

| look | uninstalled | installed | files | MB |
|---|---|---|---:|---:|
| long_grey / long_green | bridge_deco_lamps | bridge_mat_long_grey / _green | 273 / 273 | 298.5 / 298.9 |
| susp_concrete / susp_redbrick | bridge_deco_towers | bridge_mat_susp_concrete / _redbrick | 273 / 273 | 298.6 / 298.4 |
| arch_steel / arch_green | bridge_deco_statues | bridge_mat_arch_steel / _green | 273 / 273 | 299.0 / 299.3 |
| viaduct | the four bridge_deco_* | bridge_viaduct | 261 | 290.6 |

- Each folder grew from about 170 MB to about 299 MB: it carries every sprite container, which now also hold the
  0.5.0 crossings and the avenue_underpass twins. 21 non-container files in the union.
- **README delete pattern changed** from `4E3D00*_netpack.DAT` to `4E3D*_netpack.DAT`: the release's containers now
  run to `4E3D00F1` (12-09: `4E3D008F`) and the add-on adds `4E3D0100..012A`, so the old pattern would leave stale
  containers behind on a switch. `extras/bridge_looks/README.txt` = `extras_readme.txt` (12-09's text with that
  pattern, the release name, "one optional folder at a time", the arch / long suspension line updated: roads now pass
  under the game's own arch and long suspension bridges).

**avenue_underpass_more** (`work/aumore.py`): packed like a look, so the same delete-then-copy steps work: every file
of the README delete set from its tree (298 sprite containers, the bridge tables, ROAD_GRND_Bridges.txt, its table) plus
the 25 other files its install changed (TilingRules, TRBLKATT, names, OccupantAttribs, CSAttrib). **332 files, 358.1
MB.** README = `extras_aumore_readme.txt` (what it does, the steps, how to remove it, remove it before an update because
its 4E3D01xx files are not in the release).

`looks.py verify`: **58 of 58 switches** (default to each look and back, look to look, default to the add-on and back)
give exactly the target tree on hash lists (`logs/looks_verify.log`). A switch between a look and the add-on goes back to
the release first (READMEs say so): making them direct would add the add-on's 57 MB of changed text and lane files to
every look folder.

## 4. Stage

```
py -3.12 dev/rel1210/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1210 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1210 --label 2026-12-10 --community stage/community_1106
py -3.12 verify/mods_release_1210/work/add_bridgepick.py stage/release_1210 stage/bridgepick_1210
```

- The stager wrote 3,898 files, 998.5 MB. The 16 Bridge window pictures added after it (rel1209's script, owner call 1 of
  rel1209 still open: the stager does not ship `mods\netmod\bridgepick`).
- Final stage: **3,914 files, 999,290,447 bytes (5 seed, 478 own)**. No `ledger.json`, `packs\` or `bldimport\`.
- `check_staged_stock.txt` (`sc3mods_patch.ps1 -Check`): stock build 2.0.0.3, NOT patched (by design), all 30 game DLLs
  match, all 13 mod DLLs present, community add-ons listed, no warnings. Staged `Apps\SC3U.exe` = the anchor (SHA-256
  49dd55e1...026349dc7), also after the test trees patched their own copies.

`manifest_compare_vs_lan1209.txt`: **100 added, 168 changed, 0 removed** against the LAN 12-09 manifest:

| files | count | stream |
|---|---:|---|
| `Apps/sc3resize.dll`, `sc3netmod.dll`, `sc3undo.dll` | 3 M | section 1 |
| overlay sprite containers `4E3D00xx_netpack.DAT` | 98 A, 131 M | art of all 8 packages (diagonal_avenue box asphalt, mask-3 decks, underpass 0.5.0, tunnel_twin, avenue_underpass), records ordered by id |
| overlay TilingRules: ROAD and RAIL Set / Convert / Complex_Convert / Protected | 8 M | underbridge3 (rail under rail, tier B), avunder (twins) |
| overlay `TilingRules/Collapse.txt` | 1 M | the new variants' groups |
| overlay SSimData TRBLKATT / VPATHATT (7 languages) | 14 M | lanes of the new pieces (rail-under-rail curves, twin lanes, portal lanes) |
| overlay `OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF` | 2 M | new pieces |
| overlay name containers (7 folders + es twin) | 8 M | names of the new pieces |
| `mods/netmod/tables/tunnel_twin.txt`, `avenue_underpass.txt` | 2 A | avtunnel2, avunder |
| `mods/netmod/tables/bridge_underpass.txt` | 1 M | underbridge3 (0.5.0) |

Label 2026-12-09 -> 2026-12-10, bytes 871,088,114 -> 999,290,447. No sc3lang change.

## 5. Zip

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-09.zip --stage stage/release_1210 --dir stage/zip_1210 --game
stage/src` (`zipsync.log`): changed 168, added 100, removed 0. Then `extras/bridge_looks/<look>` replaced by
`stage/bridge_looks_1210/<look>` and its README by `extras_readme.txt`, and `extras/avenue_underpass_more` added from
`stage/extras_1210` with `extras_aumore_readme.txt`. README.txt (`work/mkreadme.py`): header "Release 2026-12-10
(replaces 2026-12-09)", a WHAT'S INSIDE line for `extras\avenue_underpass_more\`, and "NEW IN 2026-12-10"
(`readme_new_in.txt`, the 12-10 part of NOTES.md) before "NEW IN 2026-12-09", UTF-8 and LF like before.
`zip_sync.py pack` (`mkzip.log`):

**`stage/sc3mods_2026-12-10.zip`: 1,991,793,109 bytes, 2,667 entries, testzip clean, SHA-256
0205BC3D14B65723D387447FA3B336DC735D0F0C8F8362EFE5E8813D677C82F3.**

`zip_check.txt` (`work/zipcheck.py`, CRC and size per entry, then byte compares):
- against the 12-09 zip: 1,121 added, 1,251 changed, 0 removed, the old entries keep their order. Outside `extras/`:
  100 added, 169 changed (the stage's 168 + README.txt). In `extras/`: 1,021 added, 1,082 changed.
- 427 entries also in the stage: byte-equal, except the overlay SYS.PAK, taken from `stage/src` without the community
  bundle's lines (by design since 11-10d)
- 1,899 extras look files byte-equal to `stage/bridge_looks_1210`, 332 add-on files byte-equal to
  `stage/extras_1210/avenue_underpass_more`, both READMEs equal to their sources
- `mods/netmod/bridgeprice.ini` and 16 `mods/netmod/bridgepick/*.bmp` present. 0 ledger / packs / bldimport entries

Size: 12-09's zip was 985 MB. The growth is the extras: 7 looks x about 299 MB + the 358 MB add-on, about 2.45 GB
unpacked, against 1.19 GB in 12-09.

## 6. Jotti (`jotti.log`, `jotti_results.json`, same script and service as 12-09)

| file (zip = stage = build) | job | result |
|---|---|---|
| sc3resize.dll (3cc184f0) | 96i3k0rupe | 0 of 13 |
| sc3netmod.dll | 93fnl3drsf | 0 of 13 |
| sc3undo.dll | cw8v5e5iti | 0 of 13 |
| the other 10 | 12-09 bytes (0 of 13 each, earlier records) | |

## 7. Smoke on the staged files

Trees `dev/rel1210/tree_c` and `tree_x` linked from `stage/release_1210` (`work/setup_tree.sh`: `link_tree.py`, the
staged `sc3mods_patch.ps1` patching the tree's own exe, `check_patched.txt`: "patched (imports sc3mods.dll)"), the
stage's `sc3mods.dll` in Apps, the stage's 12 mod DLLs, perf.ini, menu_bg.bmp, sc3natworld.bin, menu sheets and sc3lang
in `inst_c` / `inst_d` / `inst_x`, every DLL byte-compared to the stage. `tree_x` holds a real copy of `mods\netmod` for
the extras steps. Windowed 800x600, posted window messages and Frida game calls only (no real mouse, keyboard or
foreground), harness claimed and released, every game inside a test slot (`work/start.sh`, hub off), at most 2 games at a
time, only my PIDs stopped, city copies with no spaces. Lab tools: the streams' own (`twt_drive.py`, `av_lab.py`,
`ub_lab.py` setv, avunder's `avdrag.sh` method for the real Roads panel, sc3undo's test commands).
`SC3NETMOD_BRIDGEPICK_AUTO=1` (the Bridge window answers Yes with the game's pick) in the games that built bridges, as
avunder ran. Logs per game under `logs/<tag>/`, pictures `owner_shots/` (local, never committed).

| # | check | result | evidence |
|---|---|---|---|
| 1 | a 12-09 save loads | **PASS**: `stage/berlin_saved_by_1209_tunnel.sc3`: `variant section 4640 entries`, `all 4640 variant tiles restored`; DIAGSNAP, AVUNDER, TWT (2 portals, 5-id lines), forcetunnel 3 of 3 patches all armed | logs/ber |
| 2 | wide avenue tunnel (items 8 + follow-up) | **PASS**: Berlin, 2 forced rows x 51..60, z 55/56: `forcetunnel: built ... charged 7175`, `twt: edit: (52,55) -> 33901 ... (52,56) -> 33900 ... (59,55) -> 33900 ... (59,56) -> 33901` = avtunnel2's ids; one wide portal at both ends in 4 views | 01 |
| 3 | Berlin 5-minute soak, save, reload | **PASS**: speed 4, alive 10 of 10; Save 805,297 -> 806,104 bytes; `CTL> load ... ok`, `all 4712 variant tiles restored`; the 4 wide portal cells read back 33901 / 33900 / 33900 / 33901; alive 2 of 2 after | logs/soak_ber.log |
| 4 | avenue under a statues bridge (follow-up, item 11) | **PASS**: Roadless Paradise, forced statues bridge (38..52, z 11), the panel's row sequence along z at x 47/48: `avunder: 2 rows across a bridge: every row passes`, twins 39000 / 39001 (= avunder's A1), band `-> one-way (ends: U-turn / U-turn)`, column (46,11) -> trimmed 35700 | 02 |
| 5 | rail under a rail bridge (item 9) | **PASS**: forced rail bridge (100..114, z 30), rail along z at x 107: crossing 34520 (rail variant of 16002), rail columns (106,30) / (108,30) -> trimmed 35604, rail 44 on both sides | 03 |
| 6 | bent avenue from the real Roads panel (items 1, 2) | **PASS**: on levelled ground, Avenida drag (70,170)->(86,149) (5 straight, 16 diagonal): `Avenida built: 2 of 2 rows, 60 points, cost 590`, `dav: edit: band ... 50 written`, `avl: ... -> one-way`; the shorter drags on the way logged `DIAGSNAP> ... laid as the 45 degree drag`. My first site was on a side slope: the drag built, the diagonal stayed stock (35 / 31 / 32 pieces), as the stock road rules require along a slope; not a release defect | 04b (04a = the sloped site) |
| 7 | Undo / Redo (items 6, 7) | **PASS**: paused, Roads panel Avenida + Force bridge, sc3undo's test drag: `APPLY> road: 30 inserted, 22 removed ... 1 terrain op(s)`; Undo `53 op(s), 0 failed, $132 refunded`, `TERRAINBATCH> ... refreshed once`; Redo 53 ops; `cmp_saves.py`: S0 == S2 and S1 == S3 byte-identical | logs/undo_rp.log |
| 8 | Roadless Paradise 2-minute run, save, reload | **PASS**: alive 4 of 4, Save 186,088 -> 203,152 bytes, reload ok, `all 100 variant tiles restored`; twins 39000 / 39001, trimmed 35700, rail crossing 34520 and trimmed 35604 read back | logs/soak_rp.log |
| 9 | new saves in the stock game | **PASS**: `sc3winonly.dll` only (`SC3MODS_LIST`, sc3mods.log "1 mod(s) loaded"), the reloaded Berlin (wide portals) and Roadless Paradise (twins, crossings, diagonal avenue) both load and draw, alive after 75 s | stk_ber, stk_rp |
| 10 | `extras\avenue_underpass_more` by its README | **PASS**: in `tree_x` the delete set removed (249 files), the folder copied: tree = the add-on build tree except SYS.PAK (the release's, by design). In game, lamp viaduct (6..32, z 37), the crossing vertices set to the deck height (avunder's A2 layout), avenue along z at x 12/13: twins **38000 / 38001** (the add-on's ids) with the ground left at 84 (avunder measured a fill to drop 2 and twins 38040 / 38041 without the add-on), band one-way. The add-on had not run in game before | 05, logs/x1 |
| 11 | way back + an optional look by the README | **PASS**: from the add-on, delete set + the zip's mods folder: tree = the release except SYS.PAK. Then `arch_green` from the zip: tree = its build tree, 0 differences. In game the 7-cell forced span offered "Arco de hierro verde" as the game's pick (the statues entry gone) and built it (31700..31707); an avenue under it was refused `no crossing art for the bridge look` and at a column `drag across a bridge column`, nothing built, as the README says | logs/x2 |

Logs: 0 REFUSE / FAILED / threw lines in ber and x1. rp: 10, all the Roads panel's preview refusals while my drags passed
over water or a side slope (`REFUSED No se puede: fila 2: empieza en el agua`, `pendiente de costado`). x2: 2, the two
intended refusals of check 11. Faults: only the start-up set in each of the 4 games (1 x `0xC0000096 at
SC3U.exe+0x84122`, 4 x `0xC0000005 at KERNEL32.DLL+0x1CA9E`). No crash.

Not run here (the streams' results cover them): boulevard cases (avunder 08 / 09, bridgeends2), the diagonal x straight
avenue box look (avjunc, art only), multiplayer, 1024 maps, the main menu (no change since 12-09).

## 8. Leak check

origin/main = main = 3cc184f0: nothing unpushed. `git log -p c9acabe0..3cc184f0` (31 commits since the 12-09 release
target): 0 home paths, 0 private IP addresses in added lines. This stream's files for the repo: logs stay local; the
RESULTS / NOTES / README texts hold no home path or IP. The worktree's tracked `__pycache__/*.pyc` were rewritten by tool
runs and restored with `git checkout`. The work scripts that held the repo path (env.sh, avdrag.sh, rp_suite.sh,
undo_check.sh) and check_patched.txt / stage.log were masked to `<repo>` / `<home>` (`work/maskpath.py`): 0 left, 0 IPs.

## 9. Simtropolis post

`simtropolis_post_1210.html` (1,932,760 bytes, 14 pictures) + `simtropolis_post_1210_links.html`, made by
`work/mkpost.py` from `work/post_pics/` (`work/mkpics.py`: the streams' owner_shots, 1000 px wide, JPEG quality 80, two
before / after pairs composed from quadrants). Format of `simtropolis_post_1206.html`: bare HTML, no CSS, no links in
the post, h2 / h3, each picture `<p><img src="data:image/jpeg;base64,..." alt=""></p>` + `<p><i>caption</i></p>`.
`work/postcheck.py`: 0 em / en dashes, 0 ellipses, 0 intensifiers, 0 links, 0 home paths, 0 IPs, 0 style attributes;
the only semicolons are inside the `data:image/jpeg;base64` URIs. Links file: the install anchor and
`https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-10`.

One deviation from the brief: the first h2 is "From my own test of 2026-12-09", not "Your reports". The 11 items are the
owner's own reports, and I could not read the forum thread for new player replies (account2 has no usable web access).
If players posted since the 12-09 post, add a "Your reports" section above it. Also "Known issues" is its own h2, as in
the 12-09 post.

## 10. Owner / orchestrator calls

1. **Zip size: 1.855 GiB, the GitHub limit is 2 GiB per asset.** The 7 looks and the add-on each carry every sprite
   container (the README method). Next release options: ship `extras` as a second asset (the main zip would be about
   1 GB), or one shared container set per look family with per-look tables.
2. The stager still does not ship `mods\netmod\bridgepick` (rel1209 call 1, the extra step used again).
3. The look README's delete pattern changed to `4E3D*_netpack.DAT`. Players who apply a look from an older zip with the
   old README after this update would leave nothing stale (the release has no 4E3D01xx files), so no action needed.
4. Derived package versions left at 0.1.0 (section 2). Bump them in the manifests when convenient for the ledger's sake.
5. Open from the streams, unchanged: box asphalt look and diagonal x diagonal boxes, deck median hatch / dashed divider,
   twin portal facade A or B (A shipped), material-look crossings (~2,000 ids), tier B one-piece forms (~500 pieces),
   boulevards under the column-dense looks, rail trips stepping levels at a rail-under-rail crossing.
6. VOICE.md is not on this PC: the texts follow the rules quoted in CLAUDE.md.

## 11. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; pictures, logs and work data stay out):

```bash
cd <repo>
git checkout -- re/tools/netmod/__pycache__ 2>/dev/null    # tool runs can rewrite tracked .pyc files
git add -f re/sessions/STATUS_rel1210.md verify/mods_release_1210/{RESULTS.md,NOTES.md,notes_head.md,notes_body.md,\
notes_tail.md,readme_new_in.txt,extras_readme.txt,extras_aumore_readme.txt,manifest_compare_vs_lan1209.txt,\
check_staged_stock.txt,check_patched.txt,zip_check.txt,zipsync.log,mkzip.log,stage.log,jotti.log,jotti_results.json,\
simtropolis_post_1210.html,simtropolis_post_1210_links.html}
git add -f verify/mods_release_1210/work/{build_all.sh,install_1210.sh,alt_build.sh,alt_all.sh,looks.py,aumore.py,\
add_bridgepick.py,mkreadme.py,mkpost.py,mkpics.py,postcheck.py,zipcheck.py,treecmp.py,addon_apply.sh,setup_tree.sh,\
start.sh,launch.ps1,env.sh,soak_live.sh,rp_suite.sh,avdrag.sh,undo_check.sh,stock_load.sh,srcsum.py,jotti.py,maskpath.py,\
dll_vs_1209.txt,bins_1210.sha,src_diff_summary.txt}
git status --short | grep -E '\.(jpg|png|bmp)$'      # expect nothing staged
git commit -m "release record sc3mods-2026-12-10: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'    # expect 0 (work scripts masked with work/maskpath.py)
git push origin main
```

(`simtropolis_post_1210.html` is 1.9 MB with 14 embedded game pictures: leave it out of the commit if game art must not
reach the public repo, the owner only needs the local file.)

LAN deploy (incremental: 268 changed / added files + the manifest; the LAN has no extras folder). Swap first, so new
trees from `sc3dev new` get 12-10 as their base:

```bash
cd <repo>/stage
mv release release_1209_old && mv release_1210 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py $(grep -E '^[AM] ' verify/mods_release_1210/manifest_compare_vs_lan1209.txt | cut -c3-)
# expect: served label 2026-12-10, served manifest == local manifest: True, 268 of 268 fetched files match
```

The script uploads to `mariano@mariano-server2.local` and fails unless the players' URL serves the same manifest plus
one real file. (`dev/rel1210/tree_c` and `tree_x` link to `stage/release_1210` files: the rename keeps the links.)

GitHub release: ONE asset, target = the pushed main (full SHA, after the commit above), then check it and mark 12-09
superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-10 stage/sc3mods_2026-12-10.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-10" --notes-file verify/mods_release_1210/NOTES.md
gh release view sc3mods-2026-12-10 --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect: sc3mods_2026-12-10.zip 1991793109 sha256:0205bc3d14b65723d387447fa3b336dc735d0f0c8f8362efe5e8813d677c82f3
gh release download sc3mods-2026-12-10 --repo nanofives/sc3kre -p sc3mods_2026-12-10.zip -D "$TEMP/rel1210chk" \
  && sha256sum "$TEMP/rel1210chk/sc3mods_2026-12-10.zip"   # expect 0205bc3d...677c82f3
gh release view sc3mods-2026-12-09 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1209.md"
( echo "Superseded by sc3mods-2026-12-10."; echo; cat "$TEMP/n1209.md" ) > "$TEMP/n1209_new.md"
gh release edit sc3mods-2026-12-09 --repo nanofives/sc3kre --notes-file "$TEMP/n1209_new.md"
```

If the 1.99 GB upload is cut off: `gh release upload sc3mods-2026-12-10 stage/sc3mods_2026-12-10.zip --repo
nanofives/sc3kre --clobber`, then the digest and download checks. NOTES.md is 33,609 bytes with the earlier notes
appended. GitHub release notes are limited to 125,000 characters: fine.

Forum: `simtropolis_post_1210.html` + `simtropolis_post_1210_links.html` (owner posts it).

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1210` (no commits on child/rel1210 beyond main; the extra
folders `dev/rel1210/{tree_c,tree_x,inst_c,inst_d,inst_x,inst_stock}` go with it). `stage/build_1210`, `stage/bins_1210`,
`stage/zip_1210`, `stage/alt1210`, `stage/bridge_looks_1210`, `stage/extras_1210`, `stage/bridgepick_1210` can go after
the publish. Keep `stage/src_backup_rel1210` and `stage/release_1209_old` until the LAN build is confirmed.
