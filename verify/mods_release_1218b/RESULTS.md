# RESULTS - sc3mods point release 2026-12-18b, prepared, not published

Child "rel1218b". Source: **main 15b5bc7d** (the merge of child/issue4, fix for nanofives/sc3kre#4, not pushed yet) in
`dev/rel1218b/wt`, no source change of mine. Template: verify/mods_release_1208b/RESULTS.md. Published baseline:
sc3mods-2026-12-18 = `stage/release` (LAN, label 2026-12-18, 3,994 files) and `stage/sc3mods_2026-12-18*.zip` (three
assets). Not done, by the brief: commit, push, `stage\release` swap, LAN deploy, GitHub release, importer page publish.
Commands in section 9.

What changes: `Apps\sc3mods.dll` and `Apps\sc3resize.dll`. The building importer names its four settings files `.txt`
(Chromium refuses to create `.ini`), the loader and `cv_path` read the `.txt` name first, then the old `.ini`. Record:
verify/issue4/RESULTS.md.

**Verdict: ready to publish, one GitHub asset.** `stage/sc3mods_2026-12-18b.zip`, **335,185,810 bytes** (0.312 GiB), 514
entries, testzip clean, SHA-256 **DDDBA3E82E627CC7F82AF183CA463D4B0B5CDA8DF286BBE96646F207E58BB580**. Against the 12-18
main zip: 0 added, 3 changed (`Apps/sc3mods.dll`, `Apps/sc3resize.dll`, `README.txt`), 0 removed, same entry order. Stage
`stage/release_1218b` (label 2026-12-18b, 3,994 files, 1,093.6 MB): against the LAN 12-18 manifest 0 added, 2 changed, 0
removed. Jotti 0 of 12 on both DLLs. Smoke on the staged files passed (section 6), no crash, no REFUSE / FAILED line.
The 12-18 extras zips still apply (section 4).

## 1. Source diff and build (main 15b5bc7d, `stage/build_1218b`)

`git diff --stat eacea9b4..15b5bc7d`: 12 files. Mod sources: `re/harness/src/sc3mods.c` (+6 -2) and
`re/harness/src/sc3resize_civic.c` (+12 -2). The rest is the importer (`bldimport.py`, `bldweb.js`, `webtest/*`),
`docs/buildings/index.html`, `BOARD.md` and verify/issue4/RESULTS.md. No other harness source, no `re/harness/lang` or
`re/harness/art` file, nothing under `mods\netmod`, so no data change.

`work/build_all.sh`: `build_mod.ps1` per mod from the worktree, CL cleared, **13 of 13 exit 0** (`logs/build_*.log`).
Compared with `stage/release/Apps` (12-18), PE timestamp, checksum and debug record masked (`work/pecmp.py`,
`dll_vs_1218.txt`):

| DLL | vs 12-18 | shipped |
|---|---|---|
| sc3mods.dll | code change, same size 131,072 | new build, SHA-256 2caa05fe37848227dd4e2572541d74c9a98c859a820eba6e502a537d6c312a5d |
| sc3resize.dll | code change, 1,088,000 -> 1,088,512 bytes | new build, SHA-256 733641959caa320c988df7a597dcd2378c967cc2b8f51d8e136fb1827b4bdcb6 |
| sc3mp.dll, sc3netmod.dll | 0 bytes differ | 12-18 bytes |
| the other 9 | 4 or 6 bytes differ each, all in .rsrc (VERSIONINFO date) | 12-18 bytes |

Expected 2 changed DLLs, got 2. `stage/bins_1218b` = `stage/bins_1218` (the 12-18 files, each byte-equal to
`stage/release/Apps`) + the two new builds.

## 2. Stage

```
py -3.12 dev/rel1218b/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1218b \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1218b --label 2026-12-18b --community stage/community_1106
py -3.12 verify/mods_release_1210/work/add_bridgepick.py stage/release_1218b stage/bridgepick_1211
```

Same inputs as 12-18 except the bins folder. **3,994 files, 1,093.6 MB** (`stage.log`, 16 bridge window pictures added by
the second command as in 12-18). `stage/src` was not changed.

- `manifest_compare_vs_lan1218.txt`: **0 added, 2 changed (`Apps/sc3mods.dll`, `Apps/sc3resize.dll`), 0 removed.**
- `check_staged_stock.txt` (`sc3mods_patch.ps1 -Check` on the stage): all 30 game DLLs match, all 13 mod DLLs present, no
  warnings. The stage's exe is not patched by design, a tree gets its own patched copy.
- `stage\release`, `stage\src` and the 12-18 zips were not touched.

## 3. Zip

`zip_sync.py sync --prev-zip stage/sc3mods_2026-12-18.zip --stage stage/release_1218b --dir stage/zip_1218b --game
stage/src` (`zipsync.log`): changed 2, added 0, removed 0. README.txt (`work/mkreadme.py`): header "Release 2026-12-18b
(replaces 2026-12-18)", "NEW IN 2026-12-18b" (`readme_new_in.txt`, the 12-18b part of NOTES.md) before "NEW IN
2026-12-18", UTF-8 and LF. `zip_sync.py pack` (`mkzip.log`).

**`stage/sc3mods_2026-12-18b.zip`: 335,185,810 bytes, 514 entries, testzip clean, SHA-256
DDDBA3E82E627CC7F82AF183CA463D4B0B5CDA8DF286BBE96646F207E58BB580.**

`zip_check.txt` (`work/zipcheck.py`): against the 12-18 zip 514 vs 514 entries, 0 added, 3 changed, 0 removed, same
order. 506 entries byte-equal to the stage, plus the overlay `SYS.PAK` (from stage\src without the community lines, by
design, CRC unchanged from the 12-18 zip) and 7 zip-only entries that are not in the stage manifest (README.txt, PLAYER_GUIDE.md and the like, unchanged from 12-18 except README.txt). The
zip's two DLLs are byte-equal to the stage's. No `extras/`, ledger, packs or bldimport state entries.

## 4. Extras: not rebuilt, still apply

The three 12-18 assets were `sc3mods_2026-12-18.zip` plus `_extras_1` and `_extras_2`. This release leaves the two extras
zips as they are. They still apply because the extras folders hold only data (bridge looks and the avenue add-on:
`mods\netmod` files, among them `OccupantAttribs_Korea.IXF` and `CSAttrib_Korea.IXF`), and this release changes no data
file: the stage differs from 12-18 in 2 DLLs and nothing else (section 2), so every record the extras carry still equals
the stage's. The 12-18 extras were rebuilt against the 12-18 tree_mix records, and those are unchanged. The NOTES tell
players to keep the 12-18 extras zips or take them from the 12-18 release. The 12-18b release has one asset.

## 5. Jotti (`jotti.log`, `jotti_results.json`, `work/jotti.py`)

| file (zip = stage = build) | job | result |
|---|---|---|
| sc3resize.dll | w2wxff1z9h | 0 of 12 |
| sc3mods.dll | bvfrc6d1r4 | 0 of 12 |
| the other 11 | 12-18 bytes (12-18 record) | |

## 6. Smoke on the staged files

Tree `dev/rel1218b/tree_b` linked from `stage/release_1218b` (`work/setup_tree.sh`: own patched exe, "patched (imports
sc3mods.dll)"), the stage's loader in Apps, the stage's 12 mod DLLs in `inst_b` (12 of 12 byte-equal to the stage).
Windowed, no input at all (the loader and mods log their reads at start), no real mouse, keyboard or foreground. Harness
claimed and released as rel1218b, each game inside a test slot (`work/run1.sh`, hub off, one game at a time), only my PID
stopped (`work/smk.py kill` checks the exe path), 0 SC3U.exe of this tree left. The city is the 12-18 smoke save
`rel1218_treemix_new.sc3` (saved by the 12-18 build, 329 mixed-style trees). Logs `logs/txt/*`, `logs/ini/*`.

Building input: `make_testmodels.py --civmod` (a police look, a 2x2 police look, two rewards, a landmark, 2 entries to
refuse) built into `tree_b` by the worktree's `bldimport.py build` (5 buildings 38000..38004, `installed ...
bldimport_civic.txt`, `bldimport_rewards.txt`, `bldimport_types.txt`). Same method as the issue4 child's in-game check.

| # | check | result |
|---|---|---|
| 1 | game starts with the mods, 12-18 save loads | **PASS** both runs: 13 mod DLLs load, `treemix: load: the city has tree styles ... 329 tree(s) planted from the loader, 329 saved style(s)`, alive for the whole 150 s / 120 s |
| 2 | importer civic building, new `.txt` names | **PASS**: loader `reward types of ...\bldimport_types.txt`, 38001 and 38002 declared. `CIVVAR> base 0xD2: ... "Test police look" ... "Test police look 2x2"` (2 imported looks). `NEWREWARD> on: 2 reward row(s) from ...\bldimport_rewards.txt`, then `read by the game's ini class (EnumEntries true): 2 of 2 row(s) are reward items`, `2 reward type(s) declared by the loader` |
| 3 | the same with the old `.ini` names (the three files renamed in the same tree) | **PASS**: loader `reward types of ...\bldimport_types.ini`, 38001 and 38002 declared. CIVVAR 2 looks, `NEWREWARD> on: 2 reward row(s) from ...\bldimport_rewards.ini`, `EnumEntries true: 2 of 2` |

0 REFUSE / FAILED / threw lines in both sessions, no crash, game alive until I stopped it. Handled faults (VEH logger, `logs/*/sc3resize.log`): `.txt` run 5 = 1 x `0xC0000096 at SC3U.exe+0x84122` (start-up, same as the 12-08b record) + 4 x `0xC0000005 at KERNEL32.DLL+0x1CA9E` (IsBadReadPtr probes). `.ini` run 13 = the same 5 + **8 x `0xC0000005 at KERNEL32.DLL+0x2D680`**, which the `.txt` run did not have. Not investigated here: both runs read the same files with different names and the game swallowed all of them, so I treat it as run to run timing in the probes (the 12-08b record saw 23 handled faults per session in longer passes). Flag for the orchestrator if a quieter log matters.

Not done (light testing): no landmark with a milestone (`bldimport_landmarks.txt`) in the test set, a placed civic look
in the city, a 2-player session. The issue4 page tests (strict Chrome name rule, 17 of 17) and the page-side checks are in
verify/issue4/RESULTS.md. Two games in all, never both at once.

## 7. Importer page publish: what goes live (prepared, not run)

`py -3.12 re/tools/bldimport/sync_css.py --publish` copies `classifier.html`, `bldweb.js`, `sc4web.js`, `sc3font.js` and
`sc3pack.js` from `re/tools/bldimport/` to `docs/buildings/importer/` (`index.html` is the copy of `classifier.html`). Dry
run on the worktree (`sync_css.py --check`: sc3ui.css copy in sync, then a byte compare of each source against its
published file, nothing written):

| file under docs/buildings/importer/ | result |
|---|---|
| bldweb.js | **changes**: 201,391 -> 204,490 bytes, +61 -14 lines |
| index.html, sc4web.js, sc3font.js, sc3pack.js | identical, no change |

So `--publish` rewrites one file, `docs/buildings/importer/bldweb.js`. It carries two sets of changes:

1. issue4 (the reason for this release): the four settings files named `.txt` (`bldimport_civic`, `bldimport_rewards`,
   `bldimport_types`, `bldimport_landmarks`), `writeNew` removes its `.bldimport-tmp` and throws a `BldError` that names
   the file and says the browser refuses the name, and old entries are removed through the handle's own `remove()`.
2. The **12-07 per-language names (task bricklane)** the issue4 child noted: `NAME_LANGS`, `FOLDER_LANG`, `TWIN_DIRS`,
   `langNames`, `nameIn`. A model may carry `names` per language, the overlay name tables of each language folder get that
   language's name, and the `ENGLISH` folder gets a Spanish twin under `overlay/langtwin/es/Apps/Res/Text/ENGLISH/`. These
   were in `re/tools/bldimport/bldweb.js` (and `bldimport.py`) since 12-07 and never published. The mods release 2026-12-11
   and later already read the twin folder (mods `langtwin` copies), so the page and the 12-18 mods agree.

Also live with the next push of `main`, not part of `--publish`: `docs/buildings/index.html` (committed on main, its 4
mentions of the landmark and civic files now say `.txt`). It goes live on the push of main, so push it after the GitHub
release is out (section 9 orders it that way). The page must not go live before the release: a released
`sc3mods.dll` older than 12-18b reads only `bldimport_types.ini`, and a player who installs from the new page gets
`bldimport_types.txt`, so the loader would not declare the reward types and the game stops loading that city.

After `--publish` the page test of the published copy: `git diff --stat docs/` shows `bldweb.js` only. The page tests
already ran on this exact `bldweb.js` (verify/issue4/RESULTS.md: 25 of 26 suite steps, the one failure `zip_golden.mjs`
is older than this change and fails on main too, 17 of 17 strict-adapter steps, `fsa_names.mjs` 8 of 8).

## 8. Reply to the reporter

`reply_issue4.md` (copy of dev/issue4/wt/verify/issue4/reply.md with the release named: sc3mods 2026-12-18b, unzip over
the game folder, install again from the page, SC3KU needs the updated mods). VOICE.md checked by hand: no em or en
dashes, no semicolons, no emoji, no ellipsis, no intensifiers. Post it after the release and the page are live.

## 9. Commands left for the orchestrator (not run here)

Commit (verify/ and re/sessions/ are ignored, so `-f`; logs, pictures and work data stay out). Do the commit before the
publish of the page, and push `main` only when you want `docs/buildings/index.html` live too:

```bash
cd <repo>
git add -f re/sessions/STATUS_rel1218b.md verify/mods_release_1218b/{RESULTS.md,NOTES.md,notes_head.md,readme_new_in.txt,\
reply_issue4.md,manifest_compare_vs_lan1218.txt,check_staged_stock.txt,zip_check.txt,zipsync.log,mkzip.log,stage.log,\
dll_vs_1218.txt,jotti.log,jotti_results.json}
git add -f verify/mods_release_1218b/work/{build_all.sh,setup_tree.sh,run1.sh,smk.py,mkreadme.py,zipcheck.py,pecmp.py,\
maskpath.py,jotti.py}
git status --short | grep -E '\.(jpg|png|bmp|sc3|jsonl)$'      # expect nothing staged
git commit -m "release record sc3mods-2026-12-18b: prepared"
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]'      # expect 0 (checked on eacea9b4..15b5bc7d: 0)
git push origin main
```

LAN deploy (incremental: 2 files + the manifest). Swap first, so new trees from `sc3dev new` get 12-18b as their base:

```bash
cd <repo>/stage
mv release release_1218_old && mv release_1218b release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py Apps/sc3mods.dll Apps/sc3resize.dll
# expect: served label 2026-12-18b, served manifest == local manifest: True, 2 of 2 fetched files match
```

(`dev/rel1218b/tree_b` links to `stage/release_1218b` files: the rename keeps the links.)

GitHub release: ONE asset, target = the pushed main (full SHA), then check it and mark 12-18 superseded. The 12-18 release
keeps its three assets, and the 12-18 extras stay downloadable there.

```bash
cd <repo>
gh release create sc3mods-2026-12-18b stage/sc3mods_2026-12-18b.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-18b" --notes-file verify/mods_release_1218b/NOTES.md
gh release view sc3mods-2026-12-18b --repo nanofives/sc3kre --json assets -q '.assets[]|.name+" "+(.size|tostring)+" "+.digest'
# expect: sc3mods_2026-12-18b.zip 335185810 sha256:dddba3e82e627cc7f82af183ca463d4b0b5cda8df286bbe96646f207e58bb580
gh release download sc3mods-2026-12-18b --repo nanofives/sc3kre -p sc3mods_2026-12-18b.zip -D "$TEMP/rel1218bchk" \
  && sha256sum "$TEMP/rel1218bchk/sc3mods_2026-12-18b.zip"   # expect dddba3e8...58bb580
gh release view sc3mods-2026-12-18 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1218.md"
( echo "Superseded by sc3mods-2026-12-18b (the 12-18 extras zips below still apply to it)."; echo; cat "$TEMP/n1218.md" ) > "$TEMP/n1218_new.md"
gh release edit sc3mods-2026-12-18 --repo nanofives/sc3kre --notes-file "$TEMP/n1218_new.md"
```

If the upload is cut off: `gh release upload sc3mods-2026-12-18b stage/sc3mods_2026-12-18b.zip --repo nanofives/sc3kre
--clobber`, then the digest and download checks.

Importer page, only after the GitHub release shows the asset and the LAN build is served (this is the step that makes the
page write `.txt` names):

```bash
cd <repo>
py -3.12 re/tools/bldimport/sync_css.py --publish
git diff --stat docs/            # expect docs/buildings/importer/bldweb.js only (+61 -14)
git add docs/buildings/importer/bldweb.js
git commit -m "importer page: settings files as .txt (sc3kre#4), bricklane per-language names"
git push origin main
```

(If `docs/buildings/index.html` is not on origin yet, it goes out with the first push above. Wait for GitHub Pages, then
fetch nanofives.github.io/sc3kre/buildings/importer/bldweb.js and compare its SHA-256 with the local file.)

Then post `reply_issue4.md` on nanofives/sc3kre#4. SC3KU: its package carries its own copies of the mods, so the
maintainer needs the two DLLs (sc3mods.dll and sc3resize.dll from the zip) before its users install from the new page.

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1218b` (no commits on child/rel1218b beyond main). The extra
folders `dev/rel1218b/{tree_b,inst_b,work}` go with it. `stage/build_1218b`, `stage/bins_1218b` and `stage/zip_1218b` can
go. Keep `stage/release_1218_old` until the LAN build is confirmed.
