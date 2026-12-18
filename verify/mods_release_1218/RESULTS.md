# RESULTS - sc3mods release 2026-12-18, prepared, not published

Child "rel1218" (round 2026-12-17). Source: **main 5a9acb78** (12 commits ahead of origin, not pushed) in
`dev/rel1218/wt`, package art of the extras packages copied in from MAIN's examples (0 differences), no source change of
mine. Template: verify/mods_release_1211. Published baseline: sc3mods-2026-12-11 = `stage/release` (LAN, label
2026-12-11) and `stage/sc3mods_2026-12-11*.zip`. Not done, by the brief: commit, push, `stage\release` swap, LAN deploy,
GitHub release. Commands in section 11.

**Verdict: ready to publish, three GitHub assets as in 12-11.**

| asset | bytes | GiB | entries | SHA-256 |
|---|---:|---:|---:|---|
| `stage/sc3mods_2026-12-18.zip` (main, no extras) | 335,185,166 | 0.312 | 514 | 6683B90158EE4D5D1A182A4266A00EDE7CEA9A6AAE30694C3CE58CFCC7652E3C |
| `stage/sc3mods_2026-12-18_extras_1.zip` (long_grey, long_green, susp_concrete, susp_redbrick) | 1,249,800,677 | 1.164 | 1,563 | 1D7DA1AC6BBAB3128B89D59BE1D3FC934567901114E71BA261D69AA5F499C5A3 |
| `stage/sc3mods_2026-12-18_extras_2.zip` (arch_steel, arch_green, viaduct, avenue_underpass_more) | 1,214,585,279 | 1.131 | 1,512 | F6A5F7E2751EABFF5737BF97C3F1B93B896CC14EA617B4EE55858475E4A1101A |

testzip clean on all three. 4 DLLs changed (sc3resize, sc3netmod, sc3mp, sc3mods), the other 9 keep their 12-11 bytes.
stage\src: tree_mix 1.0.0 (installed by the orchestrator) plus **a repair of mine: that install had dropped Brick Lane**
(section 2). Extras rebuilt, because every 12-11 extras folder ships its own `OccupantAttribs_Korea.IXF` and
`CSAttrib_Korea.IXF` without tree_mix's 145 + 105 records (section 3). Stage vs LAN 12-11: 4 added, 6 changed, 0
removed. Jotti 0 of 12 on the four changed DLLs. Smoke on the staged files: all 4 briefed checks pass, no crash.

## 1. Build (main 5a9acb78, `stage/build_1218`)

`work/build_all.sh`: `build_mod.ps1` per mod from the worktree, CL cleared, **13 of 13 exit 0** (`logs/build_*.log`).
`git log 55473c73..5a9acb78`: langany (c6f9ef93 + 9c24df71), waterlook (d0c8d6e8, analysis only, tracker rows), treemix
(499a85de + 17a39dee), board commits. Source files changed: `sc3mods_lang.c`, `sc3mp_cmd.c`, `sc3mp_session.c`,
`sc3netmod_stylepick.c`, `sc3netmod_treemix.c` (new), `sc3resize.c`, `sc3resize_stylepick.c`, netpack (`flora_sets`,
`netpack_florasets.py`, `treemix_build.py`, schema) and `examples/tree_mix`.
Against `stage/release/Apps` (12-11), PE timestamp, checksum and debug record masked (`work/pecmp.py`, `work/dll_vs_1211.txt`):

| DLL | vs 12-11 | shipped | streams |
|---|---|---|---|
| sc3resize.dll | 1,082,368 -> 1,088,000 bytes | new, 801bfea63701345a968f30bedd0ca17d10a0f5310c25036243b7f19723181eaf | langany (LANGANY), treemix (TREEBOX) |
| sc3netmod.dll | 728,576 -> 737,280 | new, 274f81eb9ae1d94798ad40d968fa781a327d6c52018c1c8e8426b5d0917780df | treemix (TREEMIX) |
| sc3mp.dll | 511,488 -> 514,560 | new, f1aa1d8371fc00ba082a02a21da640ea9c1e88eb1194ac0355bc9d44f4b3b5fe | treemix (City Properties 'T' block, join line) |
| sc3mods.dll | 130,048 -> 131,072 | new, 1be4dcb72d50c1090359a6b7c0701336d304d9b133f35e22d5da662bb2a181c4 | langany (code-page tables, English fallback) |
| the other 9 | 4 or 6 bytes differ each, all in .rsrc (VERSIONINFO date) | 12-11 bytes | |

`stage/bins_1218` = those 9 + `sc3natworld.bin` from `stage/release/Apps` + the 4 new builds (`work/bins_1218.sha`).
`sc3lang` and both menu sheets built equal to 12-11's. `sc3lang.py check`: 894 keys in each of the 7 tables, 0 missing,
0 unknown, 0 format mismatches, 0 not in cp1252 (`logs/sc3lang_check.log`).

## 2. stage\src: tree_mix and the Brick Lane repair

Backup first: `stage/src_backup_rel1218` (robocopy, 155,792 files, 1.357 GB, 0 errors, `logs/backup_src.log`). It holds
stage\src as the orchestrator left it (tree_mix in, Brick Lane out).

**Finding.** The brief's install (`netpack.py install examples/tree_mix --tree stage/src`) ran without the Brick Lane
out / back steps that every earlier release ran around netpack (12-11 `work/install_1211.sh` steps 2 and 6). netpack
rebuilt `BUILDFAM.IXF`, `OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF` and the 8 `SC3StringsNetpack.IXF` without
Brick Lane's lines: ids 38000..38008 were in the 12-11 BUILDFAM and in none of stage\src's (`grep -a -o 3800[0-9]`),
and bldimport's state.json hashes no longer matched 12 of its 13 files.

**Repair.** `bldimport.py build stage/pack_src_1207/brick_lane --game stage/src` then `stylepack.py from-bldimport`
(12-11's step 6, exit 0 both, `logs/bldimport.log`, `logs/stylepack.log`). bldimport takes a file whose hash no longer
matches its record as the new base (`sources()`, bldimport.py 1326), so tree_mix's records stay. Per-record check
(`work/ixfcmp.py`, `logs/ixfcmp.log`), stage\src now vs the 12-11 staged overlay:

| file | vs 12-11 |
|---|---|
| BUILDFAM.IXF | 0 added, 0 changed, 0 removed (Brick Lane's 10 family records back) |
| OccupantAttribs_Korea.IXF | +145 (tree_mix), 0 changed, 0 removed (Brick Lane's 9 back) |
| CSAttrib_Korea.IXF | +105 (tree_mix), 0 changed, 0 removed |
| 8 x SC3StringsNetpack.IXF | 0 / 0 / 0 (Brick Lane's 9 names back) |

The staged files later confirm it: against the LAN 12-11 manifest only the two tree IXFs changed, BUILDFAM and the name
tables are byte-equal to 12-11 (section 4). Ledger: 40 packages, tree_mix 1.0.0 last. Overlay +4 sprite containers
`*_netpack_flora.DAT` (4,640,905 bytes).

Checks: `netpack.py validate examples/tree_mix --tree stage/src`: **exit 0, `package tree_mix 1.0.0: OK (408 file(s)
after merge with 39 installed package(s))`**, 0 ERROR lines, 0 warnings naming tree_mix or flora. The 8,902 warnings are
the other packages' known kinds (Collapse.txt group full 3,555 as in 12-11, "no rule RESULT places", diagonal_xnet lanes,
frames taller than the source) (`logs/validate_tree_mix.log`). `netpack.py selftest` (test slot, hub off): **47 ok, 0
failures** (`logs/selftest.log`). Bridge window pictures: no bridge package changed, so `stage/bridgepick_1211` is reused.

## 3. Optional folders (extras zips): rebuilt

Why: each of the 8 extras folders of 12-11 ships `OccupantAttribs_Korea.IXF` and `CSAttrib_Korea.IXF` (they are in the
looks' union of changed files). The 12-11 copies hold **0 of tree_mix's 145 / 105 records**
(`logs/looks_treemix_records.log`, `work/ixfsub.py`), so applying a 12-11 look over 12-18 would leave the tree copies
without their occupant and sprite records.

`work/alt_build.sh` + `work/alt_all.sh` (12-11's with 12-18 paths; 8 trees in parallel, `stage/alt1218/<name>` =
hard-linked copy of the repaired stage\src, Brick Lane out, packages swapped, Brick Lane back), 12:29 to 14:44. The add-on
tree first failed at its install (`png_dir art/38000 does not exist`: package art is gitignored and was not in my
worktree). I copied the art of the 14 extras packages from MAIN's examples (0 differences after) before the other 7
trees reached their install, and finished the add-on tree with `work/alt_resume.sh` (exit 0). Every other step exit 0.

`work/looks.py build` / `work/aumore.py build`:

| folder | files | MB | vs the 12-11 folder |
|---|---:|---:|---|
| long_grey / long_green | 394 / 394 | 436.5 / 438.9 | the 2 IXFs differ, nothing else |
| susp_concrete / susp_redbrick | 387 / 387 | 430.2 / 429.5 | same |
| arch_steel / arch_green | 385 / 385 | 432.8 / 435.4 | same |
| viaduct | 333 | 373.8 | same |
| avenue_underpass_more | 407 | 447.7 | same |

Every folder now carries all 145 + 105 tree_mix records byte-equal to stage\src. Each look lacks only the records of the
decorated package it replaces (36 / 54 / 198). `looks.py verify`: **58 of 58 switches** give exactly the target tree
(`logs/looks_verify.log`). READMEs: 12-11's with the release name (`extras_readme.txt`, `extras_aumore_readme.txt`).
The flora containers are named `*_netpack_flora.DAT`, outside the README delete pattern `4E3D*_netpack.DAT`, so a switch
keeps them.

## 4. Stage

```
py -3.12 dev/rel1218/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1218 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1218 --label 2026-12-18 --community stage/community_1106
py -3.12 verify/mods_release_1210/work/add_bridgepick.py stage/release_1218 stage/bridgepick_1211
```

Final stage: **3,994 files, 1,093.6 MB** (5 seed, 558 own). `check_staged_stock.txt`: stock 2.0.0.3, NOT patched (by
design), all 30 game DLLs match, all 13 mod DLLs present, no warnings. Staged `Apps\SC3U.exe` = the anchor (49dd55e1...).

`manifest_compare_vs_lan1211.txt`: **4 added, 6 changed, 0 removed**: the 4 `*_netpack_flora.DAT`, the 4 DLLs,
`OccupantAttribs_Korea.IXF`, `CSAttrib_Korea.IXF`.

## 5. Zips

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-11.zip --stage stage/release_1218 --dir stage/zip_1218 --game
stage/src` (`zipsync.log`): changed 6, added 4, removed 0, no extras folder. README.txt (`work/mkreadme.py`): header
"Release 2026-12-18 (replaces 2026-12-11)", the two extras zip names in WHAT'S INSIDE, the sc3netmod line names mixed tree
styles, "NEW IN 2026-12-18" (`readme_new_in.txt`) before "NEW IN 2026-12-11". Extras: `stage/zip_1218x1` and
`stage/zip_1218x2`, hard links to `stage/bridge_looks_1218` / `stage/extras_1218`, split as 12-11. `zip_sync.py pack` for
each with the matching 12-11 zip as `--prev-zip` (`mkzip*.log`).

`zip_check.txt` (`work/zipcheck.py`):
- main against the 12-11 zip: 4 added, 7 changed (the stage's 6 + README.txt), 0 removed, old entries keep their order,
  0 `extras/` entries
- 507 main entries also in the stage: byte-equal, except the overlay SYS.PAK (from stage\src without the community
  lines, by design since 11-10d, unchanged from the 12-11 zip)
- extras_1 1,563 and extras_2 1,512 entries, every one byte-equal to its source, together 3,074 distinct = 3,072 files +
  2 READMEs (the looks README in both). Same counts as 12-11.
- `bridgeprice.ini` and 16 `bridgepick/*.bmp` present, 0 ledger / packs / bldimport entries

NOTES.md: 47,350 characters (12-11's notes appended), under the 125,000 limit.

## 6. Jotti (`jotti.log`, `jotti_results.json`)

| file (zip = stage = build) | job | result |
|---|---|---|
| sc3resize.dll | 92cz74oe9j | 0 of 12 |
| sc3netmod.dll | mb2kp574ck | 0 of 12 |
| sc3mp.dll | iailr7qdu8 | 0 of 12 |
| sc3mods.dll | 58al65drce | 0 of 12 |
| the other 9 | 12-11 bytes (earlier records) | |

## 7. Smoke on the staged files

Tree `dev/rel1218/tree_c` linked from `stage/release_1218` (`work/setup_tree.sh`, the staged `sc3mods_patch.ps1` patched
the tree's own exe: `check_patched.txt` "patched"), loader in Apps, the stage's 12 mod DLLs and data in `inst_c`
(byte-equal to the stage). Windowed 800x600, posted input (`sc3io_cli.py`) and sc3mp test lines (`SC3MP_TEST=1`) only, no
real mouse, keyboard or foreground. Harness claimed and released as rel1218, one game at a time, only my PIDs stopped
(`work/smk.py kill` checks the exe path). Logs `work/smk/*.log`, `dev/rel1218/inst_c/*.log`, pictures `work/smk/`,
post copies in `owner_shots/` (local).

| # | check | result | evidence |
|---|---|---|---|
| 1 | New City with tree boxes ticked | **PASS**: main menu > New City (posted clicks), the dialog shows 5 boxes (`TREEBOX> New City: 5 tree box(es) of 5 style(s)`), 3 ticked + Pequena + OK: `TREEBOX> OK: tree boxes 0B`, `treemix: SetCityScheme from New City ... styles 0D`. Terrain generated: `new trees stock 0, base 79, jungle 74, desert 63 ... copy ids planted 209, failed 0`. After Accept, `treecount` over the map: stock 0, base 77, jungle 73, desert 59, other 0. A 12 x 10 patch, tree tool 3 times: base 33, jungle 40, desert 47. Save: `329 tree(s), 329 of them in a mixed style: written` | `smk/n1..n6*.png`, `smk/nc.log` |
| 2 | a 12-11 save loads | **PASS**: 12-11's smoke save of the bridge lab (`owl_lab_saved.sc3`): `all 856 variant tiles restored`, `spb: load pass ... 29 bridge run(s), 29 with a twin, 0 cell(s) written`, `treemix: load: no tree styles (stock trees ...)`, treecount 2,829 stock ids, 0 copies. 0 REFUSE / FAILED / threw lines | `smk/old1211.log`, `smk/o1_1211_save.png` |
| 3 | language picker with a self-made folder | **PASS**: `verify/langany/make_fake_lang.py dev/rel1218/tree_c --name JapaneseTest --cp 932` (real copies in the tree), `inst_c/sc3resize.ini` `[language] folder=JapaneseTest`: LANGSEL lists the 7 stock folders + `Res\Text\JapaneseTest = language 15 (by its fonts ...), label Japanese (JapaneseTest)`, `LM vt+0x38 ... patched: language 15 -> Res\Text\JapaneseTest`, `answered 15`. sc3mods: `the game runs language 15 -> ja (code page 932)`, no ja.txt so English. Menu shows the 4 Shift-JIS strings. ini removed after | `smk/l1_menu_ja.png`, `inst_c/sc3resize.log`, `inst_c/sc3mods.log` |
| 4 | stock game opens a new save | **PASS**: `sc3winonly.dll` only ("1 mod(s) loaded", built from the worktree into `inst_stock`): `rel1218_treemix_new.sc3` loads, alive after 75 s, trees drawn in the city's own style (the picked conifer) | `smk/s1_stock_new_save.png` |

Faults: none fatal. In check 2's start, `sc3mods.log` has one `LANG> fault 0xC0000005 reading the Preferences title:
English`, caught by the probe's own `__try` (sc3mods_lang.c, guarded since 46f1b5f4, 2026-11-02, not touched by
langany). The next call read "Preferencias" -> es and loaded the tables. Not run (light testing, streams cover them): a
2-player session with tree boxes, the extras looks in game (files checked by the 58 switches and the record check),
Mod options page button cycling (langany ran it), 1024 maps.

## 8. Leak check

`git log -p 55473c73..5a9acb78`: 0 home paths, 0 private IP addresses in added lines. This stream's texts (RESULTS, NOTES
parts, READMEs, post) hold no home path or IP. `stage.log`, `check_patched.txt`, `check_staged_stock.txt` masked to
`<repo>` (`work/maskpath.py`). `git -C dev/rel1218/wt status`: clean (the copied package art is gitignored).

## 9. Simtropolis post

`simtropolis_post_1218.html` (456,528 bytes, 4 pictures) + `simtropolis_post_1218_links.html`, built by
`work/mkpost.py` from `work/post_pics/` (`work/mkpics.py`: crops of the smoke grabs of the staged build, JPEG q72).
Format of the 12-06 / 12-11 posts: bare HTML, no CSS, no links, h2 What's new / Known issues / Install, h3 per reply.

- One release line (2026-12-18).
- @NicoMT: tree mixing ships (boxes in New City Options and City Properties, cell-based pick, standing trees keep their
  look, saved, opens without the mods), 3 pictures from check 1, thanks for the Spanish check, two-player test not run.
- @Koodu: the language button lists any Res\Text folder (CJK by name or fonts, .fon files needed, mods' text in English),
  no EA language files shipped, tested only with a self-made Japanese folder, 1 picture from check 3. Accepts the iPad
  art offer and asks for the rip (private message or a download link).
- @thronekidd: trees mix now, iPad trees looked at when the rip arrives. Water: no water art, colours from the depth
  palette PALWATER.BMP plus a fixed brightness pattern, recolour = data, more = drawing code, parked, nothing ships.
- Known issues: treemix not tested in a 2-player session, langany only tested with a self-made Japanese folder, CJK text
  not re-rendered sharp, 12-11's issues still apply.
- Install: three zips, use the 2026-12-18 extras (the 12-11 folders lack the tree copies' data).
- `work/postcheck.py`: 0 em / en dashes, 0 ellipses, 0 intensifiers ("very" hits are inside "every"), 0 links, 0 home
  paths, 0 IPs, 0 style attributes, the only semicolons are in the `data:image/jpeg;base64` URIs.

## 10. Owner / orchestrator calls

1. **Install packages into stage\src with Brick Lane out / back.** The tree_mix install dropped Brick Lane (repaired here).
   Either run `bldimport.py restore --game stage/src` before netpack and `bldimport.py build` + `stylepack.py
   from-bldimport` after, or at least the two after, as done here.
2. The extras grow with any change to OccupantAttribs / CSAttrib: every look ships both files. Any release that adds
   pieces must rebuild all 8 extras folders (about 2 h 15 min here, CPU-bound with 8 trees).
3. The stager still does not ship `mods\netmod\bridgepick` (the extra step used again).
4. The post accepts Koodu's iPad art offer, per the board ("owner wants it shipped in releases"). EA art: the publish
   policy check stays with the owner before anything from the rip ships.

## 11. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; pictures, logs, dumps and work data stay out):

```bash
cd <repo>
git add -f re/sessions/STATUS_rel1218.md verify/mods_release_1218/{RESULTS.md,NOTES.md,notes_head.md,notes_body.md,\
notes_tail.md,checks.md,readme_new_in.txt,extras_readme.txt,extras_aumore_readme.txt,manifest_compare_vs_lan1211.txt,\
check_staged_stock.txt,check_patched.txt,zip_check.txt,zips.sha256,zipsync.log,mkzip.log,mkzip_extras_1.log,\
mkzip_extras_2.log,stage.log,jotti.log,jotti_results.json,simtropolis_post_1218_links.html}
git add -f verify/mods_release_1218/work/{build_all.sh,alt_build.sh,alt_all.sh,alt_resume.sh,looks.py,aumore.py,\
mkreadme.py,mkpost.py,mkpics.py,postcheck.py,zipcheck.py,setup_tree.sh,smk.py,ixfcmp.py,\
ixfsub.py,pecmp.py,jotti.py,maskpath.py,dll_vs_1211.txt,bins_1218.sha}
git status --short | grep -E '\.(jpg|png|bmp|sc3|jsonl)$'      # expect nothing staged
git commit -m "release record sc3mods-2026-12-18: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'      # expect 0
git push origin main
```

(`simtropolis_post_1218.html` holds 4 embedded game pictures: left out, as for 12-10 and 12-11.)

LAN deploy (incremental: 10 changed / added files + the manifest, the LAN has no extras). Swap first, so new trees from
`sc3dev new` get 12-18 as their base:

```bash
cd <repo>/stage
mv release release_1211_old && mv release_1218 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py $(grep -E '^[AM] ' verify/mods_release_1218/manifest_compare_vs_lan1211.txt | cut -c3-)
# expect: served label 2026-12-18, served manifest == local manifest: True, 10 of 10 fetched files match
```

The script uploads to the host in `DockerApps/server2-projects.txt` and fails unless the players' URL serves the same
manifest plus one real file. (`dev/rel1218/tree_c` links to `stage/release_1218` files: the rename keeps them.)

GitHub release: three assets, target = the pushed main (full SHA, after the commit above), then check each and mark 12-11
superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-18 stage/sc3mods_2026-12-18.zip stage/sc3mods_2026-12-18_extras_1.zip \
  stage/sc3mods_2026-12-18_extras_2.zip --repo nanofives/sc3kre --target "$(git rev-parse HEAD)" \
  --title "sc3mods 2026-12-18" --notes-file verify/mods_release_1218/NOTES.md
gh release view sc3mods-2026-12-18 --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect:
#   sc3mods_2026-12-18.zip 335185166 sha256:6683b90158ee4d5d1a182a4266a00ede7cea9a6aae30694c3ce58cfcc7652e3c
#   sc3mods_2026-12-18_extras_1.zip 1249800677 sha256:1d7da1ac6bbab3128b89d59be1d3fc934567901114e71ba261d69aa5f499c5a3
#   sc3mods_2026-12-18_extras_2.zip 1214585279 sha256:f6a5f7e2751eabff5737bf97c3f1b93b896cc14ea617b4ee55858475e4a1101a
gh release download sc3mods-2026-12-18 --repo nanofives/sc3kre -D "$TEMP/rel1218chk" \
  && (cd "$TEMP/rel1218chk" && sha256sum sc3mods_2026-12-18*.zip)     # expect the three hashes above
gh release view sc3mods-2026-12-11 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1211.md"
( echo "Superseded by sc3mods-2026-12-18."; echo; cat "$TEMP/n1211.md" ) > "$TEMP/n1211_new.md"
gh release edit sc3mods-2026-12-11 --repo nanofives/sc3kre --notes-file "$TEMP/n1211_new.md"
```

If an upload is cut off: `gh release upload sc3mods-2026-12-18 <that zip> --repo nanofives/sc3kre --clobber`, then the
digest and download checks.

Forum: `simtropolis_post_1218.html` + `simtropolis_post_1218_links.html` (owner posts it).

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1218` (no commits on child/rel1218 beyond main; the extra
folders `dev/rel1218/{tree_c,inst_c,inst_stock}` go with it. `tree_c` holds the self-made `Res\Text\JapaneseTest` test
folder: test only, never publish it). `stage/build_1218`, `stage/bins_1218`, `stage/zip_1218`, `stage/zip_1218x1`,
`stage/zip_1218x2`, `stage/alt1218`, `stage/bridge_looks_1218`, `stage/extras_1218` can go after the publish. Keep
`stage/src_backup_rel1218` and `stage/release_1211_old` until the LAN build is confirmed.
