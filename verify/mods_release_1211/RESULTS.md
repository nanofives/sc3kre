# RESULTS - sc3mods release 2026-12-11, prepared, not published

Child "rel1211" (round 2026-12-11). Source: **main 4449ae6e** (= origin/main) in `dev/rel1211/wt`, package art copied
in as real files (0 differences to MAIN's examples), no source change of mine. Template: verify/mods_release_1210.
Published baseline: sc3mods-2026-12-10 = `stage/release` (LAN, label 2026-12-10) and `stage/sc3mods_2026-12-10.zip`. Not
done, by the brief: commit, push, `stage\release` swap, LAN deploy, GitHub release. Commands in section 11.

**Verdict: ready to publish, but as THREE GitHub assets, not two (owner call 1).** The `extras` folder alone zips to
2,464,300,114 bytes = 2.295 GiB, over GitHub's 2 GiB per-asset limit, so it is split in two zips by look family:

| asset | bytes | GiB | entries | SHA-256 |
|---|---:|---:|---:|---|
| `stage/sc3mods_2026-12-11.zip` (main, no extras) | 331,240,130 | 0.308 | 510 | 63C884CCCD3C7A2E01CB68B22C837B5BD0D1A00E452A02DC5BC3985A8DA1B081 |
| `stage/sc3mods_2026-12-11_extras_1.zip` (long_grey, long_green, susp_concrete, susp_redbrick) | 1,249,756,567 | 1.164 | 1,563 | 4B17FA5BBF18B8504F3BCA36EF84C5022BE6DCF6C9154AC811715CE3441F39F8 |
| `stage/sc3mods_2026-12-11_extras_2.zip` (arch_steel, arch_green, viaduct, avenue_underpass_more) | 1,214,540,389 | 1.131 | 1,512 | 6F07F06C02B95B7280A33F61B3807CB06BD6A2DB5265B28C3AFA36E3DF91A5F7 |

Each testzip clean, each about 0.85 GiB under the limit. 2 DLLs changed (sc3resize, sc3netmod), the other 11 keep their
12-10 bytes. stage\src: bridge_onepiece 0.5.1, avenue_bridge 0.5.0, the 4 bridge_deco_* 0.2.1, tunnel_twin 2.2.0 and
the new bridge_underpass_forms 0.1.0 (main zip, owner decision): **overlay 356,652,754 -> 446,110,780 bytes (+89.5 MB)**.
The 6 bridge_mat_* 0.2.1 with their `_under` packages, bridge_viaduct 0.2.1 and avenue_underpass_more ship in the extras
zips. Validate exit 0 for all 8 stage\src packages, selftest 47 ok. Stage `stage/release_1211` (label 2026-12-11)
against the LAN 12-10 manifest: 76 added, 281 changed, 0 removed, every group traced. Jotti 0 of 13 on both changed
DLLs. Smoke on the staged files: every check passed, no crash, 0 REFUSE / FAILED / threw lines. Extras: 58 of 58 README
switches exact, the arch_green look and the add-on applied by their READMEs.

## 1. Build (main 4449ae6e, `stage/build_1211`)

`work/build_all.sh`: `build_mod.ps1` per mod from the worktree, CL cleared, **13 of 13 exit 0** (`logs/build_*.log`).
Against `stage/release/Apps` (12-10) with PE timestamp, checksum and debug record masked (`work/dll_vs_1210.txt`):

| DLL | vs 12-10 | shipped | streams |
|---|---|---|---|
| sc3resize.dll | code change, 1,080,320 -> 1,082,368 bytes | new build, SHA-256 263dc03e7cf434abcf6b169d418aab423416c7834dfd33d8c14de4a1e1094e23 | panelcost (X button, floating width per language, PARTCOST) |
| sc3netmod.dll | code change, 719,360 -> 728,576 | new build, f70507da847a8835339669067ccd518dd809ac2776032bd9d1a614a5b724167a | mpunder (MPUNDER), bvdeck (OWDECK), owload (OWLOAD), matunder (MUBVX, SPBXB) |
| the other 11 | 4 or 6 bytes differ each, all in .rsrc (VERSIONINFO date) | 12-10 bytes | |

`stage/bins_1211` = those 11 + `sc3natworld.bin` from `stage/release/Apps` + the 2 new builds (`work/bins_1211.sha`).
Menu sheets and `sc3lang` built equal to the 12-10 ones. `sc3lang.py check`: 894 keys in each of the 7 tables, 0
missing, 0 unknown, 0 format mismatches, 0 not in cp1252 (`logs/sc3lang_check.log`).

## 2. Packages in stage\src

Backup first: `stage/src_backup_rel1211` (124,126 of 124,126 files, real copy). Before the install `stage/src` hashed
equal to rel1210's `src_post.txt` (0 added, 0 changed, 0 removed). The worktree's art equals MAIN's examples for every
package (0 differences). `tunnel_twin` art rebuilt from the worktree into scratch (`widetun_paint.py build`): byte-equal.

`work/install_1211.sh` (log `logs/install_1211.log`), 03:32 to 04:03:

1. `bldimport.py restore --game stage/src` (Brick Lane out).
2. The installed `packs/<name>` of bridge_onepiece, avenue_bridge, the 4 bridge_deco_* and tunnel_twin replaced by the
   worktree's (netpack's `_copy_pack`, rmtree first, so link-safe; 0 differences after the copy).
3. **One** `netpack.py remanifest` of those 7: exit 0, 0 ERROR lines, 13.5 min.
4. `netpack.py install examples/bridge_underpass_forms` (0.1.0): exit 0, 0 ERROR lines, 16 min.
5. Brick Lane back (`bldimport.py build`, `stylepack.py from-bldimport`).

Ledger: 39 packages (was 38), versions as briefed. `work/src_diff_summary.txt`: **31,661 added, 688 changed, 0 removed**:
the package files under `packs/` (not shipped), 75 new and 243 changed sprite containers, 14 SSimData, 8 TilingRules, 7
name containers + the es twin, OccupantAttribs, 6 changed tables + `tables/bridge_underpass_forms.txt`, `ledger.json`,
Brick Lane's bldimport state. Overlay **356.7 MB -> 446.1 MB**. bvdeck measured +28.9 MB for its 6 packages and matunder
+52.0 MB for bridge_underpass_forms: the sum is the growth.

`bridgepick_thumbs.py --out stage/bridgepick_1211`: the 16 Bridge window pictures are byte-equal to 12-10's.

Checks: `netpack.py validate <pkg> --tree stage/src` for the 8 packages: **each exit 0, 0 errors** (`logs/validate_*.log`).
Warning kinds are 12-10's: the same 502 diagonal_xnet lane warnings (identical set), plus "no rule RESULT places" (4,114,
was 3,176: the new form ids, written by a DLL block) and "Collapse.txt group full" (3,555, was 2,705).
`netpack.py selftest` (test slot, hub off): **47 ok, 0 failures** (`logs/selftest.log`).

## 3. Optional folders (extras zips)

`work/alt_build.sh` + `work/alt_all.sh` (8 trees in parallel, `stage/alt1211/<name>` = hard-linked copy of the new
stage\src, Brick Lane out, packages swapped, Brick Lane back): every uninstall / install exit 0 (`logs/alt_*`), 04:03 to 05:36.
Each material look installs `bridge_mat_<look>` then `bridge_mat_<look>_under` (matunder's order).

`work/looks.py build` (rel1210's with the 12-11 paths):

| look | uninstalled | installed | files | MB |
|---|---|---|---:|---:|
| long_grey / long_green | bridge_deco_lamps | bridge_mat_long_grey (+_under) / _green (+_under) | 394 / 394 | 436.4 / 438.8 |
| susp_concrete / susp_redbrick | bridge_deco_towers | bridge_mat_susp_concrete (+_under) / _redbrick (+_under) | 387 / 387 | 430.1 / 429.5 |
| arch_steel / arch_green | bridge_deco_statues | bridge_mat_arch_steel (+_under) / _green (+_under) | 385 / 385 | 432.7 / 435.3 |
| viaduct | the four bridge_deco_* | bridge_viaduct | 333 | 373.7 |

`work/aumore.py build`: `extras/avenue_underpass_more` **407 files, 447.6 MB** (382 in the README delete set, 25 other).
The release's own containers now reach `4E3D013C` (12-10: `4E3D00F1`), the README delete pattern `4E3D*_netpack.DAT` still
covers every one.

`looks.py verify`: **58 of 58 switches** give exactly the target tree (`logs/looks_verify.log`).

READMEs: `extras_readme.txt` (12-10's with the release name, a paragraph naming which zip holds which folder, and the
"Good to know" line now says roads, rail, avenues and boulevards pass under the six material looks) and
`extras_aumore_readme.txt` (450 MB, in extras_2).

## 4. Stage

```
py -3.12 dev/rel1211/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1211 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1211 --label 2026-12-11 --community stage/community_1106
py -3.12 verify/mods_release_1210/work/add_bridgepick.py stage/release_1211 stage/bridgepick_1211
```

Final stage: **3,990 files, 1,088,804,229 bytes (5 seed, 554 own)**. No ledger, `packs\` or bldimport state.
`check_staged_stock.txt`: stock build 2.0.0.3, NOT patched (by design), all 30 game DLLs match, all 13 mod DLLs present,
no warnings. Staged `Apps\SC3U.exe` = the anchor (49dd55e1...026349dc7).

`manifest_compare_vs_lan1210.txt`: **76 added, 281 changed, 0 removed**:

| files | count | stream |
|---|---:|---|
| `Apps/sc3resize.dll`, `Apps/sc3netmod.dll` | 2 M | section 1 |
| overlay sprite containers `4E3D00F2..013C_netpack.DAT` | 75 A | bridge_underpass_forms, OWDECK forms (bvdeck) |
| overlay sprite containers | 242 M | bvdeck / decknotree deck art, tunart + tunstrip portal art, records ordered by id |
| `TilingRules` ROAD and RAIL Set / Convert / Complex_Convert / Protected | 8 M | bvdeck, matunder |
| SSimData TRBLKATT / VPATHATT (7 languages) | 14 M | lanes of the one-way forms and crossing forms |
| `OccupantAttribs_Korea.IXF` | 1 M | new pieces |
| name containers (7 + es twin) | 8 M | names of the new pieces |
| `tables/bridge_onepiece.txt`, `avenue_bridge.txt`, 4 `bridge_deco_*.txt` | 6 M | bvdeck (owb / bvbw lines) |
| `tables/bridge_underpass_forms.txt` | 1 A | matunder |

Label 2026-12-10 -> 2026-12-11, bytes 999,290,447 -> 1,088,804,229.

## 5. Zips

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-10.zip --stage stage/release_1211 --dir stage/zip_1211 --game
stage/src` (`zipsync.log`): changed 281, added 76, removed 0. Then `extras/` taken out of the main folder. Extras:
`stage/zip_1211x1/extras` (4 looks + looks README) and `stage/zip_1211x2/extras` (3 looks + add-on + both READMEs), hard
links to `stage/bridge_looks_1211` / `stage/extras_1211`. README.txt (`work/mkreadme.py`): header "Release 2026-12-11
(replaces 2026-12-10)", the two extras lines of WHAT'S INSIDE replaced by one entry for the two extras zips, "NEW IN
2026-12-11" (`readme_new_in.txt`) before "NEW IN 2026-12-10". `zip_sync.py pack` for each (`mkzip.log`,
`mkzip_extras_1.log`, `mkzip_extras_2.log`). The single extras zip (2.295 GiB) was packed first and deleted
(`mkzip_extras_single_too_big.log`).

`zip_check.txt` (`work/zipcheck.py`):
- main against the 12-10 zip without `extras/`: 76 added, 282 changed (the stage's 281 + README.txt), 0 removed, old
  entries keep their order, 0 `extras/` entries
- 502 main entries also in the stage: byte-equal, except the overlay SYS.PAK (taken from stage\src without the community
  lines, by design since 11-10d)
- extras_1: 1,563 entries, extras_2: 1,512 entries, every one byte-equal to its source; together 3,074 distinct entries
  = 3,072 look / add-on files + 2 READMEs (the looks README is in both)
- `bridgeprice.ini` and 16 `bridgepick/*.bmp` present, 0 ledger / packs / bldimport entries

NOTES.md: 41,917 characters (12-10's notes appended), under the 125,000 limit of release notes.

## 6. Jotti (`jotti.log`, `jotti_results.json`)

| file (zip = stage = build) | job | result |
|---|---|---|
| sc3resize.dll | 1ocex30dhl | 0 of 13 |
| sc3netmod.dll | cw2l4txu0n | 0 of 13 |
| the other 11 | 12-10 bytes (0 of 13 each, earlier records) | |

## 7. Smoke on the staged files

Tree `dev/rel1211/tree_c` linked from `stage/release_1211` (`work/setup_tree.sh`, the staged `sc3mods_patch.ps1` patched
the tree's own exe: `check_patched.txt` "patched"), loader in Apps, the stage's 12 mod DLLs and data in `inst_c` / `inst_d`
(byte-equal to the stage). `tree_x`: the same with a real copy of `mods\netmod` (0 hard links left, 0 differences to the
stage) and `inst_x`. Windowed, posted messages and Frida game calls only, harness claimed and released, every game inside a
test slot (hub off), at most 2 games, only my PIDs stopped (`work/smk.py kill` checks the exe path). Logs
`work/smk/*.log`, dumps `work/smk/*.jsonl`, pictures `owner_shots/` (local).

| # | check | result | evidence |
|---|---|---|---|
| 1 | old save, convert at load (owload, bvdeck, decknotree) | **PASS**: bvdeck's lab (`bl_lab_after.sc3`, saved 2026-12-08 in merge mode): `spb: load pass ... 29 bridge run(s), 29 with a twin, 320 cell(s) written, 0 put back`, 16 OWLOAD lines; all 1,211 road cells **equal owload's tested ON load** (`diff_owl_vs_owload.txt`: 0 differ) | phaseA |
| 2 | save, reload | **PASS**: saved, loaded again through the game's Load: `all 856 variant tiles restored`, 0 of 1,211 cells differ | phaseA |
| 3 | stock arch / long one-piece crossings (bridge_underpass_forms) | **PASS**: matunder's config-2 save: `variant section 314 entries, 184 to restore, 130 not installed (stay base)` (the red brick look is extras only), `all 184 restored`; 22 cells with forms 42395 / 42396 / 42425 / 42426 / 42512 / 42513 / 42641 / 42642 / 42711 / 42728 / 42742 / 42884 / 42889 ... = the ids matunder reported | phaseA |
| 4 | Berlin with 12-10 wide portals | **PASS**: `all 4712 variant tiles restored`, TWT cells (52,55) 33901 / (52,56) 33900 / (59,55) 33900 / (59,56) 33901; the 2.2 portal (light strip, no ledge) in game | phaseB, `owner_shots/ber_portal_*` |
| 5 | partly red drag cost (PARTCOST) | **PASS**: Roadless Paradise, road (91,75) -> (66,75) across the river: `PARTCOST> 2 of 26 path points are 0x23: cost $20`, `APPLY> road: 3 inserted, 1 removed ... $20` (stock sum 26 x $10 = $260). Two earlier attempts did not drag (my pause key blocked the tool, then the press landed on the panel's edge): driver issues, not the build | phaseB2, `owner_shots/rp_partcost_*` |
| 6 | new saves in the stock game | **PASS**: `sc3winonly.dll` only ("1 mod(s) loaded"): the converted lab and the Roadless Paradise save load and draw (stock bridges), alive after 75 s | phaseS, `owner_shots/stock_*` |
| 7 | `extras\bridge_looks\arch_green` by its README | **PASS**: delete set (325 files) + the extras_2 folder: tree = the look's build tree except SYS.PAK (the release's, by design). matunder's two config-1 saves load: 297 / 405 variant tiles restored, **27 / 31 cells with arch green crossing ids** (42017 / 42018 / 42032 / 42203 / 42221 / 42224 / 42240 ...), 0 REFUSE / FAILED / threw | phaseX |
| 8 | `extras\avenue_underpass_more` and the way back by their READMEs | **PASS** on files: back to the release = release except SYS.PAK, add-on = its build tree (0 differ), back again = release. Not run in game this time (12-10 ran it, its pieces did not change) | `logs/extras_apply.log` |

Faults: only the known start-up set (`0xC0000096 at SC3U.exe+0x84122`, `0xC0000005 at KERNEL32.DLL+0x1CA9E`). No crash.
The first phase's two games ended when the test-slot wrapper exited after its last step (the slot closes what started in
it). Not run here (the streams' results cover them): multiplayer (mpunder 66 of 66), boulevard traffic on one-way decks,
undo of a converting edit, the other material looks in game, 1024 maps, the main menu.

## 8. Leak check

origin/main = main = 4449ae6e. `git log -p 38d92751..4449ae6e` (30 commits since the 12-10 target): 0 home paths, 0
private IP addresses in added lines. This stream's texts (RESULTS, NOTES parts, READMEs, post) hold no home path or IP.
`check_patched.txt`, `check_staged_stock.txt`, `stage.log` masked to `<repo>` / `<home>` (`work/maskpath.py`). The
worktree's tracked `__pycache__/*.pyc` were rewritten by tool runs and restored with `git checkout`.

One slip, no effect: a first run of my post builder failed its own patch step and ran the unpatched copy of postfix's
builder, which rewrote `verify/postfix/simtropolis_post_1210b.html` and its links file from the same inputs (same size,
4,559,477 bytes; deterministic). Local files, not tracked.

## 9. Simtropolis post

`simtropolis_post_1211.html` (4,600,133 bytes, 35 pictures) + `simtropolis_post_1211_links.html`, built by
`work/mkpost.py` (= postfix's builder patched by `work/patch_post.py`, then the Install / split edits) from
`work/post_pics/` (`work/mkpics.py`: postfix's pictures + 6 new ones from the 12-11 streams, 900 px, JPEG q72). Format of
`simtropolis_post_1206.html`: bare HTML, no CSS, no links, h2 What's new / Known issues / Install, h3 per topic.

- Release list: 12-11 line added ("Five releases"). The 12-11 content is merged into the existing topics: Roads panel
  (X, width), wide tunnels (2.2 redraw), a new "Lanes on avenue and boulevard bridges" h3 after One-piece bridges,
  Optional looks (separate downloads, crossings), Roads and rail under bridges (material looks, stock arch / long
  forms, MUBVX, SPBXB), Avenues under bridges (multiplayer, all-red row fix), Reasons in the preview (+ partial cost),
  Multiplayer.
- Pictures: 20 dropped and 22 replaced (old floating panel with the misaligned X). 21 kept with a new caption. 22 ->
  panelcost's c02 pair (current panel, $70 for the lit cells). 08 / 09 (2.0 portal) -> tunstrip's stock vs 2.2 sheet and
  its in-game 4 views. 04 (old boulevard deck), 05 and 06 (12-10 decks, superseded by bvdeck) dropped, replaced by one
  like-with-like pair: the same long suspension boulevard, 12-10 vs 12-11. 2 matunder pictures added.
- Known issues: removed material looks, arch / long forms, MP avenue under bridges, one-piece lanes, partly red charge.
  Kept rail next to a rail bridge, pipes in multiplayer, machine translation. Added: a deck with a crossing under it
  keeps the older deck (bvdeck call 3), material looks pass at drop 2 only and towers next to a crossing draw cut
  (matunder cuts), boulevard slope lanes (bvdeck call 4, owner: not now).
- Install: three zips, which one holds what, nothing active until the README steps.
- `work/postcheck.py`: 0 em / en dashes, 0 ellipses, 0 intensifiers ("very" hits are all inside "every"), 0 links, 0
  home paths, 0 IPs, 0 style attributes; the only semicolons are inside the `data:image/jpeg;base64` URIs. Links file:
  the install anchor and `https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-11`.

## 10. Owner / orchestrator calls

1. **Three assets instead of two.** The extras zip is 2.295 GiB. Shipped split by look family (each 1.13 to 1.16 GiB). If
   the owner wants exactly two assets: the looks need one shared container set with per-look tables (a tooling change),
   or fewer looks in the release. The texts (NOTES, README, extras README, post) already name the three zips.
2. The stager still does not ship `mods\netmod\bridgepick` (the extra step used again).
3. Each look still carries every sprite container (430 to 440 MB unpacked per look). The next release that grows the
   overlay grows every look by the same amount.
4. VOICE.md is not on this PC: the texts follow the rules quoted in CLAUDE.md.

## 11. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; pictures, logs, dumps and work data stay out):

```bash
cd <repo>
git -C dev/rel1211/wt checkout -- re/tools 2>/dev/null     # tool runs rewrite tracked .pyc files in the worktree
git add -f re/sessions/STATUS_rel1211.md verify/mods_release_1211/{RESULTS.md,NOTES.md,notes_head.md,notes_body.md,\
notes_tail.md,checks.md,readme_new_in.txt,extras_readme.txt,extras_aumore_readme.txt,manifest_compare_vs_lan1210.txt,\
check_staged_stock.txt,check_patched.txt,zip_check.txt,zips.sha256,zipsync.log,mkzip.log,mkzip_extras_1.log,\
mkzip_extras_2.log,stage.log,jotti.log,jotti_results.json,simtropolis_post_1211_links.html}
git add -f verify/mods_release_1211/work/{build_all.sh,install_1211.sh,alt_build.sh,alt_all.sh,looks.py,aumore.py,\
mkreadme.py,mkpost.py,patch_post.py,mkpics.py,postcheck.py,zipcheck.py,treecmp.py,addon_apply.sh,setup_tree.sh,smk.py,\
phaseA.sh,phaseB.sh,phaseB2.sh,phaseS.sh,phaseX.sh,split_text.py,srcsum.py,jotti.py,maskpath.py,stage_zip.sh,\
dll_vs_1210.txt,bins_1211.sha,src_diff_summary.txt}
git status --short | grep -E '\.(jpg|png|bmp|sc3|jsonl)$'      # expect nothing staged
git commit -m "release record sc3mods-2026-12-11: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'      # expect 0
git push origin main
```

(`simtropolis_post_1211.html` is 4.6 MB with 35 embedded game pictures: left out of the list above, as for 12-10.
`work/stage_zip.sh` is the plan I wrote first; the steps were run by hand as section 4 and 5 say.)

LAN deploy (incremental: 357 changed / added files + the manifest; the LAN has no extras). Swap first, so new trees from
`sc3dev new` get 12-11 as their base:

```bash
cd <repo>/stage
mv release release_1210_old && mv release_1211 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py $(grep -E '^[AM] ' verify/mods_release_1211/manifest_compare_vs_lan1210.txt | cut -c3-)
# expect: served label 2026-12-11, served manifest == local manifest: True, 357 of 357 fetched files match
```

The script uploads to the host in `DockerApps/server2-projects.txt` and fails unless the players' URL serves the same
manifest plus one real file. (`dev/rel1211/tree_c` and `tree_x` link to `stage/release_1211` files: the rename keeps them.)

GitHub release: THREE assets, target = the pushed main (full SHA, after the commit above), then check each and mark 12-10
superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-11 stage/sc3mods_2026-12-11.zip stage/sc3mods_2026-12-11_extras_1.zip \
  stage/sc3mods_2026-12-11_extras_2.zip --repo nanofives/sc3kre --target "$(git rev-parse HEAD)" \
  --title "sc3mods 2026-12-11" --notes-file verify/mods_release_1211/NOTES.md
gh release view sc3mods-2026-12-11 --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect:
#   sc3mods_2026-12-11.zip 331240130 sha256:63c884cccd3c7a2e01cb68b22c837b5bd0d1a00e452a02dc5bc3985a8da1b081
#   sc3mods_2026-12-11_extras_1.zip 1249756567 sha256:4b17fa5bbf18b8504f3bca36ef84c5022be6dcf6c9154ac811715ce3441f39f8
#   sc3mods_2026-12-11_extras_2.zip 1214540389 sha256:6f07f06c02b95b7280a33f61b3807cb06bd6a2db5265b28c3afa36e3df91a5f7
gh release download sc3mods-2026-12-11 --repo nanofives/sc3kre -D "$TEMP/rel1211chk" \
  && (cd "$TEMP/rel1211chk" && sha256sum sc3mods_2026-12-11*.zip)     # expect the three hashes above
gh release view sc3mods-2026-12-10 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1210.md"
( echo "Superseded by sc3mods-2026-12-11."; echo; cat "$TEMP/n1210.md" ) > "$TEMP/n1210_new.md"
gh release edit sc3mods-2026-12-10 --repo nanofives/sc3kre --notes-file "$TEMP/n1210_new.md"
```

If an upload is cut off: `gh release upload sc3mods-2026-12-11 <that zip> --repo nanofives/sc3kre --clobber`, then the
digest and download checks.

Forum: `simtropolis_post_1211.html` + `simtropolis_post_1211_links.html` (owner posts it).

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1211` (no commits on child/rel1211 beyond main; the extra
folders `dev/rel1211/{tree_c,tree_x,inst_c,inst_d,inst_x,inst_stock}` go with it). `stage/build_1211`, `stage/bins_1211`,
`stage/zip_1211`, `stage/zip_1211x`, `stage/zip_1211x1`, `stage/zip_1211x2`, `stage/alt1211`, `stage/bridge_looks_1211`,
`stage/extras_1211`, `stage/bridgepick_1211` can go after the publish. Keep `stage/src_backup_rel1211` and
`stage/release_1210_old` until the LAN build is confirmed.
