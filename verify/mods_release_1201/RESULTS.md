# RESULTS (DRAFT) - sc3mods release 2026-12-01, prepared, not published

Round 2026-12-01 landmarks, stream relprep1201. Source: main 8984b9f3 (lmsmoke's release-ready 8a23e7c3 + lmlang part 2:
`lang_twin` on 21 packages, manifests only, no C change). Not done (by the brief): stage/release swap, LAN deploy, push,
GitHub release. Commands for those are at the end.

**Verdict: ready to publish.** No crash, no new fault line, Jotti 0/13 on the 3 changed DLLs, every changed file explained.

## Changes since 2026-11-27b

`git diff --stat a7832bee..main -- re/harness/src re/harness/lang`: sc3netmod.c + sc3netmod_langtwin.c (new), sc3perf.c +
sc3perf_lotbig.c (new), sc3resize.c + sc3resize_lmlock.c / sc3resize_lmsel.c / sc3resize_rewlock.c (new), the 7 lang
tables. sc3mods.dll (loader) source unchanged: not rebuilt, 11-27b bytes.

| record | what |
|---|---|
| verify/lmselect/RESULTS.md | sc3resize LMSEL: landmark window by visual volume, 5 class tabs (on) |
| verify/lmlock/RESULTS.md | sc3resize LMLOCK + LMPET: milestone locks (off by default), City Planner petition |
| verify/rewlock/RESULTS.md | sc3resize REWLOCK: locked rewards greyed with their condition (on) |
| verify/lmbig/RESULTS.md | sc3perf LOTBIG: landmark / reward lots up to 12x12 (on) |
| verify/lmlang/RESULTS.md | sc3netmod LANGTWIN: netpack text follows the game's text language, `lang_twin` on 22 packages |
| verify/lmsmoke/RESULTS.md | combined smoke test of all of the above on 8a23e7c3: release-ready |

## 1. Stage source (stage/src)

- `stage/src/mods/netmod` backed up to `stage/src_netmod_backup_20261201` (robocopy, 39,086 files, 219 MB).
- `netpack.py remanifest` of the 21 packages (STATUS_lmlang.md "release step" 1): 7 min 35 s, exit 0, one rebuild
  (`netpack_remanifest.log`). 2,945 WARNING lines, the same count as the 11-21 / 11-24 / 11-26 reinstall logs
  (package notes such as avenue_dbv_t's first-pass bit, not new).
  Against the backup: changed = `ledger.json` + the 21 `packs/<p>/manifest.json`, added = `overlay/langtwin/es/Apps/Res/Text/
  ENGLISH/SC3StringsNetpack.IXF` and `SC3StringsNetpack_029541F4.IXF`, removed 0, every other file byte-identical (= lmlang 6.2).
- `netpack.py install re/tools/netmod/examples/landmark_petitions --tree stage/src`: 4 min 17 s, exit 0
  (`netpack_petitions.log`). The style_mix report numbers are unchanged (lawn_soil 113 / 2,176, 118 / 2,064, lawn 133 / 2,880).
- Total against the backup (`netmod_vs_backup.txt`, `work/ovcmp.py`): 39,086 -> 39,121 files, 23 changed, 35 added, 0 removed.
  Overlay 131 -> 165 files.

| file | why |
|---|---|
| ledger.json, packs/<21 packages>/manifest.json | remanifest: `lang_twin` in each manifest |
| packs/landmark_petitions/manifest.json (added) | the new package |
| overlay/Apps/Sys/SYS.PAK | only 10 lines added (`work/pakdiff.py`, 51 members before and after): Default.ini `[DBSegments]` +4 (the 4 petition IXF below), PetitionerExtraInfo.ini +6 (`0x4C4D5000..0x4C4D5005=2,0`). Nothing else in it changed |
| overlay/Apps/Res/Text/<7 language folders>/SC3StringsNetpack_{026DD322,826DD2D0,C26DD29B,C26DD2AB}.IXF (28 added) | the petition text records (lmpet) |
| overlay/langtwin/es/Apps/Res/Text/ENGLISH/ (6 added) | Spanish twins: SC3StringsNetpack.IXF (piece names), _029541F4 (highway question), the 4 petition files |

The 6 pre-existing `Text\ENGLISH` overlay files are byte-identical to the backup (as are the other languages' existing files).

## 2. Build and stage

- `stage/build_1201` from main 8984b9f3 (`build_mod.ps1`, CL cleared; the "vswhere.exe no se reconoce" line is vcvars
  noise, present in a probe build too):

| DLL | bytes | SHA-256 |
|---|---|---|
| sc3netmod.dll | 554,496 | 1EBB4EA001B941878E02D11BDAAEDCA9BEF923B347F1EF331063AD4F872CBDBC |
| sc3perf.dll | 222,208 | 72C78A7B068D385FA1ECAFE06A4E115806F279AB08513D7801C70ACAB365E22C |
| sc3resize.dll | 818,176 | 12DB685C513AE5D7AF4EB6CB703480A6F91BD6442C00B9C155423D9016C3B9D1 |

- `sc3lang.py check`: 444 keys in all 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252.
- `stage/bins_1201` = bins_1127b + those 3 DLLs + the 7 lang tables (byte compare: exactly those 10 files differ).
- `stage_lan_release.py --game stage/src --bins stage/bins_1201 --stock-modules original/modules --menu-bg
  stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini --out stage/release_1201 --label 2026-12-01
  --community stage/community_1106`: 3,715 files, 790.3 MB (`stage.log`). The 3 DLLs in stage/release_1201/Apps are
  byte-equal to stage/build_1201.
- Against LAN 2026-11-27b (stage/release manifest, `manifest_compare.txt`, `work/mancmp.py`): **11 changed, 34 added, 0 removed.**

| file | why |
|---|---|
| Apps/sc3resize.dll | LMSEL, LMLOCK + LMPET, REWLOCK, mods page row "Destacados: por hitos" / "Landmarks: by milestones" |
| Apps/sc3perf.dll | LOTBIG |
| Apps/sc3netmod.dll | LANGTWIN |
| Apps/sc3lang/{de,en,es,fr,it,nl,sv}.txt | the round's keys (444 keys) |
| mods/netmod/overlay/Apps/Sys/SYS.PAK | the 10 petition lines above (the LAN copy also carries the community lines, as before) |
| mods/netmod/overlay/Apps/Res/Text/*/SC3StringsNetpack_{026DD322,826DD2D0,C26DD29B,C26DD2AB}.IXF (28 added) | petition text, 7 languages |
| mods/netmod/overlay/langtwin/es/Apps/Res/Text/ENGLISH/*.IXF (6 added) | Spanish twins (LANGTWIN) |

## 3. Smoke test (dev/rel1201, `sc3dev new rel1201 -Base stage/release_1201 -NoBuild`)

Shipped files only: stage/release_1201 `sc3mods.dll` in the tree's Apps, the 11 mod DLLs, perf.ini, sc3natworld.bin and
sc3lang in inst (byte compare against stage/release_1201/Apps: equal). Windowed 800x600, posted input (sc3io) and Frida
reads / camera calls only, pictures by SC3RESIZE_FRAMEDUMP (no BMP left). Fresh copies of Madison (`Madison, WI.sc3`, link
count 64 and mtime 2026-10-27 unchanged). Harness claimed as relprep1201 and released. PIDs 7332, 11408, 16392, 15336,
started by `sc3dev run rel1201` and stopped by PID. Pictures: `owner_shots/` (EA art, local only). Logs: `logs/r1..r4_*`.

| check | result | picture |
|---|---|---|
| Madison start + load (run 1, defaults) | `[+] 11 mod(s) loaded`, city drawn, sim running | 00 |
| landmark window with tabs | Todos + Pequeños / Medianos / Grandes / Enormes / Gigantes, `LMSEL> landmark window: 103 landmarks (5/16/31/32/19 by class)` (no packs in the release tree) | 01 |
| Rewards window, locked rows | locked rows grey, e.g. Contratista de Defensa "Se desbloquea con Base Militar en la ciudad y aceptando la petición que llega entonces." | 02 |
| mods page, Spanish | both pages, "Destacados: por hitos" unticked by default, nothing overlapping | 03, 04 |
| LMLOCK on from the page row | row ticked + OK: `MODTOGGLE> +SC3RESIZE_LMLOCK on at the next start`, sc3mods.ini `[env] SC3RESIZE_LMLOCK=1`. Next start: `[env] SC3RESIZE_LMLOCK=1 (sc3mods.ini)`, `LMLOCK> on`, `City Planner record read: 0 landmark unlock(s) restored` | 05 |
| locked row (run 2, test rule `class2=year 2033` in inst/sc3resize.ini, other classes default) | `103 entries, 35 locked` (16 Medium + 19 Giant: pop 148,844 < 150,000). Medianos tab: "Se desbloquea con año 2033 (hoy 2032)."; OK clicked: dialog stays, no placement line | 10 |
| unlock | 1/2033 at speed 4: `tick: 16 landmark(s) unlocked (pop 155545, year 2033, 103 unlocked in all)`, `LMPET> petition 0x4C4D5002 queued` | |
| petition in Spanish | Meet list "Aprobados nuevos edificios destacados: Medianos"; window "Comisión de Patrimonio Urbano", "Alcalde Maxis, Madison ha llegado lejos, y la comisión lo reconoce. Ya se puede construir 16 edificios destacados, entre ellos Coit Tower. ...", one "Descartar". Answered: back to the list, gone from it | 12, 13, 14 |
| after the unlock | `103 entries, 0 locked`, Medianos rows open | 15 |
| road piece name in Spanish (run 3, `verify/showcase/showcase_built.sc3` copy) | Query on (103,87): "Bulevar", 26 metros. netmod log: `langtwin: Res\Text\English Preferences title "Preferencias" -> es`, the 6 twins served from `langtwin\es` | 20 |
| Berlin start + load (run 4, `SC3MODS_LANG=en`) | `[+] 11 mod(s) loaded`, city drawn, sim running | 30 |
| mods page, English | "Mod options" and "Turn mods and features on or off", row "Landmarks: by milestones", nothing overlapping | 31, 32 |

Log lines (each run): `LMSEL> on: landmark list by visual volume, class tabs (...)`, `LMLOCK> off (...)` with defaults /
`LMLOCK> on: ...` from the row, `LMPET> on: petitions 0x4C4D5000..0x4C4D5005`, `REWLOCK> on: locked rewards listed greyed
with their condition (...)`, `LOTBIG> SIMGEOM 0x10022913 patched` + `LOTBIG> 9 SIMSPR placeholder reads patched`,
`langtwin: on, language from each text folder's Preferences title` (run 4: `langtwin: on, language en`), `ovstale: 0`,
`ovmerge: 34 shadowed file(s) checked: 33 stock, 0 merged`, SYS.PAK PetitionerExtraInfo.ini "nothing to merge, the overlay
copy already has it" (the community lines).

VEH: every run logged exactly one fault line, `0xC0000096 at SC3U.exe+0x84122` at start-up, the same line the 11-27b smoke
and lmsmoke's stage\release control logged. Nothing else in any mod log. No crash.

Text note (not a blocker): the Spanish petition reads "Ya se puede construir 16 edificios" (plural verb would be "se pueden").
It is the package's text (`re/tools/lmpet_pack.py`), for a later round.

Not checked here (covered by lmsmoke on the same source, verify/lmsmoke/RESULTS.md): imported and pack landmarks, the
12x12 / 6x9 lots, save / reload with locks, switches off, Mover, the 20-minute soak, the building suite. Not run anywhere:
the stock game on a save with locks on or a lot above 5x5, other languages than Spanish and English in game.

## 4. Jotti

0 of 13 engines for sc3netmod.dll (job rl2j2wanid), sc3perf.dll (4i00ca3tes), sc3resize.dll (8i00b2h8s9), the
stage/build_1201 bytes = stage/release_1201/Apps. `jotti_results.json`.

## 5. Zip (built, not published)

`stage/zip_1127b` copied to `stage/zip_1201`, then: the 3 DLLs and `Apps/sc3lang` from stage/release_1201, the overlay
SYS.PAK from stage/src (no community lines, as in every zip), the 34 new overlay files from stage/src, README.txt header
"Release 2026-12-01 (replaces 2026-11-27b)", the sc3resize line in WHAT'S INSIDE (+1 line), and a "NEW IN 2026-12-01"
section (`readme_new_in.txt`, 47 lines, numbers from the RESULTS files, locks off by default said plainly, known limits:
measure misses, draw order for sides differing by 2 or more, render memory, stock game not tried, 5 languages not run).
`work/mkzip.py`: 11-27b entry order, each new file after the last old entry of its folder (langtwin after the overlay):
**234 entries, `testzip` clean**. Against the 11-27b zip: 12 changed (3 DLLs, 7 lang tables, README.txt, SYS.PAK), 34
added, 0 removed. Against the LAN manifest: 227 equal, SYS.PAK differs by design, README.txt and the 5 tools\bld_render
files are zip-only (as in 11-24 / 11-27b).

**`stage/sc3mods_2026-12-01.zip`, 111,407,926 bytes, SHA-256
16ADC9A8C6F96A2DB6BB18CF49CC063E38DC6644057C66A5D489D67E3AD48AC5.**

Draft GitHub notes: `verify/mods_release_1201/NOTES.md`. Voice: no em-dashes, semicolons, emoji, ellipsis or
intensifiers. VOICE.md is not at `C:\Users\maria\Desktop\Proyectos\VOICE.md` (as relprep2 found).

## 6. For the orchestrator (not run here)

Push first, so the release target and the Pages content exist (main 8984b9f3 + this record):

```bash
cd <repo>
git add -f re/sessions/STATUS_relprep1201.md verify/mods_release_1201/RESULTS.md
git commit -m "release record sc3mods-2026-12-01: prepared"
git push origin main
```

Swap the LAN stage and deploy (incremental: 45 of 3,715 files):

```bash
cd <repo>/stage
mv release release_1127b_old && mv release_1201 release
bash ../re/scripts/lan_release/deploy_lan_release.sh            # default stage = MAIN/stage/release
```

GitHub release (target = the pushed main), then check the asset:

```bash
cd <repo>
gh release create sc3mods-2026-12-01 stage/sc3mods_2026-12-01.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-01" --notes-file verify/mods_release_1201/NOTES.md
gh release download sc3mods-2026-12-01 --repo nanofives/sc3kre -p sc3mods_2026-12-01.zip -D "$TEMP/rel1201chk" \
  && sha256sum "$TEMP/rel1201chk/sc3mods_2026-12-01.zip"   # expect 16adc9a8...e3ad48ac5
# "superseded" line on the 2026-11-27b notes, as done for 11-27 / 11-21:
gh release view sc3mods-2026-11-27b --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1127b.md"
( echo "Superseded by sc3mods-2026-12-01."; echo; cat "$TEMP/n1127b.md" ) > "$TEMP/n1127b_new.md"
gh release edit sc3mods-2026-11-27b --repo nanofives/sc3kre --notes-file "$TEMP/n1127b_new.md"
```

Repo README.md already has the round's text (lmdocs). After publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1201`
(branch child/rel1201 has no commits, its tree's Cities hold only test copies: rel_madison_a/b.sc3, rel_showcase.sc3).
Keep `stage/src_netmod_backup_20261201` until the LAN build has been played.

## Published 2026-12-01
Owner choice "Push and release" (after the language fix, the docs and the combined smoke test). main pushed
(061bf69e..76f752c8). stage/release swapped (old: stage/release_1127b_old), LAN deploy incremental (45 of 3,715 files,
2.9 MB, nginx check OK). GitHub `sc3mods-2026-12-01`, target 76f752c8, asset downloaded back, SHA-256
16ADC9A8C6F96A2DB6BB18CF49CC063E38DC6644057C66A5D489D67E3AD48AC5 matches. The 2026-11-27b notes start with a
"superseded" line. Known text slip shipped: the Spanish petition says "Ya se puede construir 16 edificios" (should be
"se pueden"), source `re/tools/lmpet_pack.py`.
