# RESULTS - sc3mods point release 2026-12-08b, prepared, not published

Child "rel1208b". Source: **main 17362dd2** (menulbl2 merged, already on origin) in `dev/rel1208b/wt`, no source change
of mine. Template: verify/mods_release_1208/RESULTS.md. Published baseline: sc3mods-2026-12-08 = `stage/release` (LAN,
label 2026-12-08) and `stage/sc3mods_2026-12-08.zip` (GitHub asset, target dbb361b9). Not done, by the brief: commit,
push, `stage\release` swap, LAN deploy, GitHub release. Commands in section 8.

What changes: only `Apps\sc3resize.dll`, the menulbl2 fix (sharp main menu labels were drawn over New City Options and
the other windows the main menu opens). Record: verify/menubtn/RESULTS.md "Round 5", re/sessions/STATUS_menulbl2.md,
player report verify/forumread/FEEDBACK_2026-12-09.md.

**Verdict: ready to publish.** `stage/sc3mods_2026-12-08b.zip`, 688,396,348 bytes, 1,190 entries, testzip clean,
SHA-256 **3EE8ED36600E6580CDB5559652E6C0D3AB4FAA1B7B81BB20F3F6F2BD64406BC9**. Against the 12-08 zip: 0 added, 2 changed
(`Apps/sc3resize.dll`, `README.txt`), 0 removed, same entry order, the 916 `extras/` entries unchanged. Stage
`stage/release_1208b` (label 2026-12-08b): against the LAN 12-08 manifest 0 added, 1 changed (`Apps/sc3resize.dll`), 0
removed. Jotti 0 of 13. Smoke on the staged files passed, with no crash and no REFUSE / FAILED line.

## 1. Build (main 17362dd2, `dev/rel1208b/build`)

`build_mod.ps1` per mod from the worktree, CL cleared, 13 of 13 exit 0 (`dev/rel1208b/build_all.sh`). Since 12-08
(7a29ac73) the only mod source change is `re/harness/src/sc3resize_menulbl.c` (`git diff --stat 7a29ac73..17362dd2`:
no other harness source, no `re/harness/lang` or `re/harness/art` file). Compared with `stage/release/Apps` with PE
timestamp, checksum and debug record masked (verify/mods_release_1208/work/pecmp.py):

| DLL | vs 12-08 | shipped |
|---|---|---|
| sc3resize.dll | code change, 1,021,440 bytes (12-08: 1,020,928) | new build, SHA-256 913645ca83e689935a5a3d2ab51cc23a6bd11927c3a5f7e87b416561eba09fc3 |
| the other 12 (sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3netmod, sc3undo, sc3autosave, sc3landfill, sc3dataview, sc3restore, sc3mp, sc3mods) | 4 bytes differ each, all in .rsrc (the VERSIONINFO date) | 12-08 bytes |

`stage/bins_1208b` = the 12 DLLs and `sc3natworld.bin` copied from `stage/release/Apps` + the new sc3resize.dll.

## 2. Stage

```
py -3.12 dev/rel1208b/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1208b \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1208b --label 2026-12-08b --community stage/community_1106
```

Same inputs as 12-08 except the bins folder. **3,754 files, 818.4 MB (5 seed, 318 own)** (`stage.log`). `stage/src` has
two files newer than the 12-08 manifest (`mods/styles/brick_lane.ini`, `.bmp`), both with the 12-08 hashes.

- `manifest_compare_vs_lan1208.txt`: **0 added, 1 changed (`Apps/sc3resize.dll`), 0 removed.** Seed and own flags equal
  on every file. Label 2026-12-08 -> 2026-12-08b, bytes 818,446,152 -> 818,446,664 (+512, the DLL).
- `check_staged_stock.txt` (`sc3mods_patch.ps1 -Check` on the stage): stock build 2.0.0.3, NOT patched (by design), all
  30 game DLLs match, all 13 mod DLLs present, community add-ons listed, no warnings. Staged `Apps\SC3U.exe` = the anchor.
- `stage\release`, `stage\src` and `stage\sc3mods_2026-12-08.zip` were not touched.

## 3. Zip

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-08.zip --stage stage/release_1208b --dir stage/zip_1208b --game
stage/src` (`zipsync.log`): changed 1 (`Apps/sc3resize.dll`), added 0, removed 0. README.txt (`work/mkreadme.py`): header
"Release 2026-12-08b (replaces 2026-12-08)" and a "NEW IN 2026-12-08b" section (`readme_new_in.txt`, the 12-08b part of
NOTES.md) before "NEW IN 2026-12-08", UTF-8 and LF like before. `zip_sync.py pack` (`mkzip.log`).

**`stage/sc3mods_2026-12-08b.zip`: 688,396,348 bytes, 1,190 entries, testzip clean, SHA-256
3EE8ED36600E6580CDB5559652E6C0D3AB4FAA1B7B81BB20F3F6F2BD64406BC9.**

`zip_check.txt` (`work/zipcmp.py`, CRC and size per entry):
- against the 12-08 zip: 1,190 vs 1,190 entries, 0 added, 2 changed (`Apps/sc3resize.dll` 1,020,928 -> 1,021,440,
  `README.txt` 109,047 -> 110,338), 0 removed, same order
- `extras/`: 916 entries, all equal to 12-08 (`extras\bridge_looks` sits in the zip as before)
- the zip's `Apps/sc3resize.dll` is byte-equal to the stage's
- no ledger or packs entries

## 4. Jotti (`jotti.log`, `jotti_results.json`, same script and service as 12-08)

| file (zip = stage) | job | result |
|---|---|---|
| sc3resize.dll (17362dd2) | peyff22axy | 0 of 13 |
| the other 12 | 12-08 bytes (0 of 13 each, 12-08 record) | |

## 5. Smoke on the staged files

Tree `dev/rel1208b/tree_b` linked from `stage/release_1208b` (`link_tree.py`, exe patched, `-Check`: "patched (imports
sc3mods.dll)"), the stage's `sc3mods.dll` in Apps, the stage's 12 mod DLLs, perf.ini, menu_bg.bmp, sc3natworld.bin,
menu sheets and sc3lang in `inst_b`, each byte-compared to the stage. Windowed, posted input only (sc3io via
`re/tools/mbt_lab.py`), MENUSCALE dumps for the menu and frame dumps in the city, harness claimed and released, every game
inside a test slot (`work/start.sh`, hub off), at most 2 games at a time, only my PIDs stopped. `SC3RESIZE_MENULBL_LOG=2`
for the per-label state lines. English = the tree's `ENGLISH` text folder swapped for `English-UK` (put back after).

### 5.1 Main menu, Spanish, x1.5 (1200x900)

| check | result (`MENULBL> labels:` line) |
|---|---|
| menu | **PASS**: glyphs rebuilt at x1.5, `9 on top (sharp)` |
| New City Options | **PASS**: no label over it, `9 not shown` (menu unlinked). "Enorme 512" and "Calle de ladrillo" listed |
| Load City | **PASS**: `9 not shown` (menu unlinked) |
| Preferences | **PASS**: `9 not shown` (hidden window on the path) |
| Styles | **PASS**: `9 under a window` [100 65 700 535] |
| Multiplayer | **PASS**: `1 on top, 8 under a window` [190 60 610 523], Salir sharp outside it |
| Exit box | **PASS**: `9 not shown` (menu unlinked, the game draws no menu), Cancel |
| back at the menu after each of the 6 | **PASS**: `9 on top (sharp)` every time |
| hover | **PASS**: pointer on Nueva Ciudad repaints it with the hover colour (fore FFE4, else FEAF), still sharp |

### 5.2 Main menu, English, Auto at the player's size (1829x1141)

| check | result |
|---|---|
| menu | **PASS**: glyphs rebuilt at x1.9013 / x1.9017, `9 on top (sharp)` |
| New City Options | **PASS**: `9 not shown`, no label over the dialog. Picture `owner_shots/rel1208b_01_newcity_1829x1141_en.jpg` (1400 px, local) |
| Load City, Preferences, Styles, Exit box | **PASS**: `9 not shown`, `9 not shown` (hidden), `9 under a window`, `9 not shown` |
| Multiplayer | **PASS**: `2 on top, 7 under a window` (Exit and Styles sharp, as menulbl2 measured in English) |
| back at the menu after each | **PASS**: `9 on top (sharp)` every time (contact sheet checked by eye) |

### 5.3 City

| check | result |
|---|---|
| New City at Huge 512 | **PASS**: `### SIZE: New City OK with "Huge" -> 512 x 512`, terrain accepted, city started |
| 2 minutes at speed 4 | **PASS**: 2/10/2000 -> 2/15/2002 in 120 s, game alive (the city starts paused, P then 4) |
| a 12-08 save | **PASS**: Berlin loaded and saved by the 12-08 build (12-08 DLLs from `stage/release/Apps` in `inst_old`, tree `dev/rel1208b/tree`): 781,807 -> 809,690 bytes. Loaded in the 12-08b game through sc3mp's control file: `CTL> load ...: ok`, `variant section 4583 entries, 4583 to restore`, `all 4583 variant tiles restored`, 8/27/2067 -> 9/2/2068 in 60 s at speed 4, alive |

### 5.4 Logs

- 0 REFUSE / FAILED / threw lines in all three sessions (`logs/es15`, `logs/en`, `logs/old`).
- Handled faults: 23 per session, the same in all three: 1 x `0xC0000096 at SC3U.exe+0x84122` (start-up), 22 x
  `0xC0000005 at KERNEL32.DLL+0x1CA9E` (IsBadReadPtr probes): 4 at start-up and the rest in groups when Styles and
  Multiplayer open and close. The 12-08 build (`logs/old`, same menu steps at x1.5) gave the same 23 at the same moments,
  so they come from code older than this fix. The 12-08 record counted 5 per session because its passes did not open
  those windows. No crash.

### 5.5 Not done or not as asked

- Starter Town, Play Scenario and Real City Terrain were not opened here (menulbl2 checked them, same "menu unlinked"
  path as New City and Load City, which were opened).
- Three game launches in all (12-08b Spanish, 12-08b English, 12-08 for the save), never more than 2 at a time. The
  first 12-08b launch was restarted once because the plain frame dump does not fire on the scaled menu (MENUSCALE dump used).

## 6. Leak check

origin/main = main = 17362dd2: nothing unpushed. `git log -p dbb361b9..17362dd2` (since the 12-08 release commit): 0 home
paths, 0 private IP addresses. This stream's files for the repo: home paths masked to `<repo>` / `<home>`
(`work/maskpath.py`), 0 left, 0 IPs. `owner_shots/`, `logs/`, `work/shots`, `work/frames` stay local.

## 7. Owner calls left

None for this point release. The handled IsBadReadPtr probes around Styles / Multiplayer (5.4) are older than 12-08b
and harmless as measured. A later stream can find the reader if a quieter log is wanted.

## 8. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; pictures, logs and work data stay out):

```bash
cd <repo>
git add -f re/sessions/STATUS_rel1208b.md verify/mods_release_1208b/{RESULTS.md,NOTES.md,notes_head.md,readme_new_in.txt,\
manifest_compare_vs_lan1208.txt,check_staged_stock.txt,zip_check.txt,zipsync.log,mkzip.log,stage.log,jotti.log,jotti_results.json}
git add -f verify/mods_release_1208b/work/{start.sh,mkreadme.py,zipcmp.py,maskpath.py,jotti.py}
git commit -m "release record sc3mods-2026-12-08b: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'    # expect 0
git push origin main
```

LAN deploy (incremental: 1 file + the manifest). Either deploy the new folder directly:

```bash
cd <repo>
bash re/scripts/lan_release/deploy_lan_release.sh stage/release_1208b
```

or swap first (then new trees from `sc3dev new` get 12-08b as their base):

```bash
cd <repo>/stage
mv release release_1208_old && mv release_1208b release
bash ../re/scripts/lan_release/deploy_lan_release.sh
```

The script reads the players' URL at the end (served label must be 2026-12-08b, served manifest == local, the largest
file fetched and compared). Extra check of the one changed file, after the swap only (the script compares with
`stage/release`): `py -3.12 verify/mods_release_1206/work/nginx_check.py Apps/sc3resize.dll` (expect served label
2026-12-08b, served manifest == local manifest: True, 1 of 1 match).
(`dev/rel1208b/tree_b` links to `stage/release_1208b` files: the rename keeps the links.)

GitHub release: ONE asset, target = the pushed main (full SHA, after the commit above), then check it and mark 12-08
superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-08b stage/sc3mods_2026-12-08b.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-08b" --notes-file verify/mods_release_1208b/NOTES.md
gh release view sc3mods-2026-12-08b --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect: sc3mods_2026-12-08b.zip 688396348 sha256:3ee8ed36600e6580cdb5559652e6c0d3ab4faa1b7b81bb20f3f6f2bd64406bc9
gh release download sc3mods-2026-12-08b --repo nanofives/sc3kre -p sc3mods_2026-12-08b.zip -D "$TEMP/rel1208bchk" \
  && sha256sum "$TEMP/rel1208bchk/sc3mods_2026-12-08b.zip"   # expect 3ee8ed36...64406bc9
gh release view sc3mods-2026-12-08 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1208.md"
( echo "Superseded by sc3mods-2026-12-08b."; echo; cat "$TEMP/n1208.md" ) > "$TEMP/n1208_new.md"
gh release edit sc3mods-2026-12-08 --repo nanofives/sc3kre --notes-file "$TEMP/n1208_new.md"
```

If the 688 MB upload is cut off: `gh release upload sc3mods-2026-12-08b stage/sc3mods_2026-12-08b.zip --repo
nanofives/sc3kre --clobber`, then the digest and download checks.

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1208b` (no commits on child/rel1208b beyond main; the
extra folders `dev/rel1208b/{build,tree_b,inst_b,inst_old}` go with it). `stage/bins_1208b` and `stage/zip_1208b` can
go. Keep `stage/release_1208_old` (if swapped) until the LAN build is confirmed.
