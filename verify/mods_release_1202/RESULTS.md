# RESULTS (DRAFT) - sc3mods release 2026-12-02, prepared, not published

Round 2026-12-01b, stream relprep1202. Source: main 6f71549e (5daf7b0d + the orchestrator's fix of the LMBUFF package
check). Not done (by the brief): stage/release swap, LAN deploy, push, GitHub release. Commands for those are at the end.

**Verdict: ready to publish.** No crash attributable to the mods, no new fault line beyond LMBUFF's caught start-up
probes (also in lmbuff's runs), Jotti 0/13 on both changed DLLs, every changed file explained. One harness incident
(section 3.1), not reproduced.

## 0. First pass (main 5daf7b0d): stopped on a release defect

With the shipped files LMBUFF logged `LMBUFF> off: the netpack package landmark_buffs is not installed
(mods\netmod\ledger.json) or sc3netmod is off`: `lmb_package()` read `mods\netmod\ledger.json`, which
`stage_lan_release.py` (`NETMOD_PARTS`, line 56) does not ship, and neither does the zip. lmbuff's test tree had the
stage source's ledger copied in. Fix by the orchestrator, main 6f71549e: `lmb_package()` looks for a `18111=` row
preceded by a 0 byte in `mods\netmod\overlay\Apps\Sys\SYS.PAK`. Logs of the first pass: `logs/r1_*`.

Same trap elsewhere (grep of `re/harness/src` for `ledger`, `packs\`, `mods\netmod\`): no other reader of ledger.json or
packs\. One latent gap: `sc3netmod_bridge.c:186` (XCROSS) reads `mods\netmod\cross\*.txt`, which netpack writes
(`netpack.py:94`, `:1663`), and `NETMOD_PARTS` does not ship `cross`. stage/src has no `cross\` folder today, so this
release loses nothing. A package with crossing tables would.

## 1. Stage source (stage/src)

- `stage/src/mods/netmod` backed up to `stage/src_netmod_backup_20261202` (robocopy, 39,121 files, 219.8 MB).
- `netpack.py install re/tools/netmod/examples/landmark_buffs --tree stage/src`: 260 s, exit 0, 165 overlay files
  (`netpack_buffs.log`).
- landmark_petitions: `install` alone refuses ("already installed (uninstall it first)", exit 2), so `uninstall`
  (249 s, exit 0) then `install` (303 s, exit 0), 165 overlay files.
- Against the backup (`netmod_vs_backup.txt`, `work/ovcmp.py`): 39,121 -> 39,122 files, **5 changed, 1 added, 0 removed**:

| file | why |
|---|---|
| ledger.json | landmark_buffs added, landmark_petitions re-entered |
| packs/landmark_buffs/manifest.json (added) | the new package |
| packs/landmark_petitions/manifest.json | the package's new text (lmpet 252abe69) |
| overlay/Apps/Sys/SYS.PAK | 150 lines added, 0 removed, 51 members before and after (`syspak_diff.txt`, `work/pakdiff.py`): SC3LandValue.ini +45, SC3Aura.ini +40, SC3ValveLayer.ini +40, SC3Crime.ini +20, SC3Pollution.ini +5 (= lmbuff's 150 rows) |
| overlay/langtwin/es/Apps/Res/Text/ENGLISH/SC3StringsNetpack_C26DD2AB.IXF | Spanish petition: "Ya se puede construir" -> "Ya puede construir", the only string change |
| overlay/Apps/Res/Text/ITALIAN/SC3StringsNetpack_C26DD2AB.IXF | Italian: "Ora si può costruire" -> "Ora puoi costruire", the only string change |

Every other file is byte-identical to the backup.

## 2. Build and stage

- `stage/build_1202` (`build_mod.ps1`, CL cleared; "vswhere.exe no se reconoce" is vcvars noise, as in 12-01). Mod
  sources changed since 76f752c8: sc3mods.c / .def and sc3resize*.c only.

| DLL | from | bytes | SHA-256 |
|---|---|---|---|
| sc3mods.dll | 5daf7b0d (unchanged in 6f71549e) | 127,488 | 8F91799DEB5EC27753A219364AB579A79226469418F5E450682AEE724F2D1C5A |
| sc3resize.dll | 6f71549e | 830,464 | 5997CDDA69BE54ABCAE62B47C5FF9D491206AFBD837B1012F49525603C970325 |

- Patch scripts: no change needed. `sc3mods_patch.ps1` imports the loader by `sc3mods_version` only, and the new export
  `sc3mods_lmbuff_types @6` comes after it.
- `sc3lang.py check`: 465 keys in all 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252.
- `stage/bins_1202` = bins_1201 + the 2 DLLs + the 7 lang tables (byte compare: exactly those 9 files differ).
- `stage_lan_release.py --game stage/src --bins stage/bins_1202 --stock-modules original/modules --menu-bg
  stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini --out stage/release_1202 --label 2026-12-02
  --community stage/community_1106`: 3,715 files, 790.3 MB (`stage.log`). DLLs in stage/release_1202/Apps byte-equal
  to stage/build_1202.
- Against the first-pass stage (`stage/release_1202_a`, `manifest_compare_vs_a.txt`): 1 changed (`Apps/sc3resize.dll`),
  0 added, 0 removed.
- Against LAN 2026-12-01 (stage/release manifest, `manifest_compare.txt`): **12 changed, 0 added, 0 removed**:

| file | why |
|---|---|
| Apps/sc3resize.dll | LMBUFF (retype, restamp on load, Effect line), mods page row "Destacados: efectos", 13 px rows |
| Apps/sc3mods.dll | declares the 45 types 18111..18195, export sc3mods_lmbuff_types |
| Apps/sc3lang/{de,en,es,fr,it,nl,sv}.txt | 465 keys (the Effect texts and the row) |
| mods/netmod/overlay/Apps/Sys/SYS.PAK | the 150 rows (LAN copy keeps the community lines) |
| mods/netmod/overlay/Apps/Res/Text/ITALIAN/SC3StringsNetpack_C26DD2AB.IXF | Italian verb fix |
| mods/netmod/overlay/langtwin/es/Apps/Res/Text/ENGLISH/SC3StringsNetpack_C26DD2AB.IXF | Spanish verb fix |

No ledger.json in the stage or the zip, by design. LMBUFF's check holds on both shipped SYS.PAK copies: `18111=` 4 times,
each after a 0 byte, in stage/release_1202 and the zip tree. 0 times in stage/release and the 12-01 zip.

## 3. Smoke test (dev/rel1202, `sc3dev new rel1202 -Base stage/release_1202 -NoBuild`)

Shipped files only: stage/release_1202's `sc3mods.dll` in the tree's Apps, the 11 mod DLLs, perf.ini, sc3natworld.bin
and sc3lang in inst (byte compare against stage/release_1202/Apps: equal). The tree's `sc3mods.dll` had been replaced
by a rebuild between the passes (only the PE timestamp differed). Put back to the shipped bytes before run 1. No
ledger.json in the tree. Windowed 800x600, posted input (sc3io) and Frida (reads, the camera, the Save command),
pictures by SC3RESIZE_FRAMEDUMP (no BMP left). Fresh copies of Madison and Berlin in the tree's Cities (`Madison,
WI.sc3` mtime 2026-10-27 unchanged). Harness claimed as relprep1202 and released. Every game started by
`work/launch.py` and stopped by its own PID. Logs `logs_6f71549e/<run>_*`, pictures `owner_shots/` (EA art, local only).

| check | result | picture |
|---|---|---|
| Madison start + load, defaults (r1) | `[+] 11 mod(s) loaded`, `landmark buff types: 45 declared`, `LMBUFF> 103 landmark(s) retyped (worship 19, government 13, culture 13, tower 7, business 19, palace 9, monument 17, square 3, venue 3; class 1..5: 5/16/31/32/19)`, `LMBUFF> on: package landmark_buffs installed`, no ledger.json present | |
| landmark window, Effect line | "Efecto, tamaño 1 (50 %): más valor para viviendas y comercios cercanos, aire más limpio y algo de demanda comercial." (Plaza de la Concordia) | 01 |
| place from the window | Kokkai (Pequeños, row 3): "Efecto, tamaño 1 (50 %): más valor para los comercios cercanos, mejor aprobación y mucho menos crimen." `RELOCATE> building placement (kind 0) at (51, 22): placed, price 30`. Crime stamp (`lmbuff_stamp_probe.py`): type 18121, mode 0, 2,650 cells, first delta low byte 0xF3 = -13 (lmbuff: -13; fewer cells than lmbuff's 2,809 because the radius is clipped at z = 0) | 02, 05, 05b |
| bulldoze | Demolish tool: crime stamp mode 1, same 2,650 cells, delta -2162675 (the opposite), Kokkai gone | 06 |
| keep one for the save | Washington Monument (Pequeños, row 2) at (52, 21), price 0 | 07, 08 |
| Rewards window | locked rows grey with condition, e.g. Contratista de Defensa "Se desbloquea con Base Militar en la ciudad y aceptando la petición que llega entonces." | 09 |
| save with LMBUFF on | np_drive Save command: 538,963 -> 540,149 bytes | |
| mods page, Spanish | "Opciones de los mods" and "Activar mods y funciones": "Destacados: efectos" last row of the left column, ticked, nothing overlapping | 10, 11 |
| LMBUFF off from the page row | unticked + OK: `MODTOGGLE> -SC3RESIZE_LMBUFF off at the next start`, sc3mods.ini `[env] SC3RESIZE_LMBUFF=0` | 12 |
| saved city reloaded with LMBUFF off (r2) | `[env] SC3RESIZE_LMBUFF=0 (sc3mods.ini)`, `LMBUFF> off ...: landmarks keep their stock types`. Loads, sim runs. Agent types the sim runs (`lmbuff_agent_probe.py`): landmarks only 18002 / 18030 / 18036 / 18043, no 181xx. Washington Monument in place | 13 |
| LMLOCK on (r3, `[env] SC3RESIZE_LMLOCK=1`, test rule `class2=year 2033` in inst/sc3resize.ini) | `LMLOCK> landmark list: 103 entries, 35 locked`. Medianos tab: "Se desbloquea con año 2033 (hoy 2032). Efecto (75 %): Palacio." OK clicked: dialog stays | 14 |
| unlock | 1/2033 at speed 4: `tick: 16 landmark(s) unlocked (pop 154943, year 2033, 103 unlocked in all)`, `LMPET> petition 0x4C4D5002 queued` | |
| petition in Spanish | Meet list "Aprobados nuevos edificios destacados: Medianos". Window "Comisión de Patrimonio Urbano": "Alcalde Maxis, Madison ha llegado lejos, y la comisión lo reconoce. **Ya puede construir** 16 edificios destacados, entre ellos Coit Tower." Descartar: gone from the list | 15, 16, 17 |
| after the unlock | `103 entries, 0 locked`, Medianos rows open with the long line "Efecto, tamaño 2 (75 %): ..." | 18 |
| 10 minutes at speed 4, all on (r3, LMLOCK on) | alive at every 30 s check, months 24411 -> 24526 (115 months), test slot | |
| Berlin start + load, English (r4, `SC3MODS_LANG=en`) | `11 mod(s) loaded`, LMBUFF on, city drawn, sim running | 20 |
| Effect line, English | "Effect, size 1 (50 %): homes and shops nearby gain value, cleaner air and some commercial demand." | 21 |
| mods page, English | "Turn mods and features on or off", row "Landmarks: effects" ticked, nothing overlapping | 22 |
| negative case (r5): the tree's overlay SYS.PAK replaced by stage/release's (12-01, no buff rows), then put back | `LMBUFF> off: the netpack package landmark_buffs is not installed (no landmark rows in mods\netmod\overlay\Apps\Sys\SYS.PAK) or sc3netmod is off`. Sim runs landmarks as 18002 / 18030 / 18036 / 18043 only. Landmark window without an Effect line | 23 |

Log lines (each run): `LMSEL> on`, `REWLOCK> on`, `LMLOCK> off` (defaults) / `LMLOCK> on` + `LMPET> on` (r3),
`ovstale: 0`, `ovmerge: 34 shadowed file(s) checked`, SYS.PAK PetitionerExtraInfo.ini "nothing to merge" (the community
lines), no `LMBUFF> fault`.

VEH against the 12-01 control (verify/mods_release_1201/logs: one `0xC0000096 at SC3U.exe+0x84122` per run):

| run | lines |
|---|---|
| r2 (LMBUFF off from the row) | 1 x `0xC0000096 at SC3U.exe+0x84122` = control |
| r1, r3, r4, r5 test s1 with LMBUFF on | the control line + 8 or 9 x `0xC0000005 at SC3U.exe+0x6334` + 4 x `0xC0000005 at KERNEL32.DLL+0x1CA9E`, all on LMBUFF's thread before "103 retyped" (about 2.5 s after start) |

The extra lines are first-chance faults LMBUFF catches itself: the retype walk calls exemplar getters inside `__try`
(`sc3resize_lmbuff.c` 206-256) and checks pointers with `IsBadReadPtr` (KERNEL32, `lmb_ok`, line 46). The same lines
are in lmbuff's runs (`verify/lmbuff/runs/B_madrid/resize.log`: 9 + 4, 79 lines over its runs). Not a crash: the game
runs on and the soaks below passed.

### 3.1 Harness incident (first run of the second pass)

Run 1 (PID 21248, Madison) ended silently at 01:09:47, about 175 s after start, with no VEH line in any log and no
Application event. That is the second a read-only Frida probe (`lmbuff_stamp_probe.py`, Interceptor on the SIMSERV /
SIMECO stamps) unloaded and detached. No placement had been made (Kokkai's footprint was red at the water's edge). The
next command found no game before it attached anything. Reported to the orchestrator at once. Discrimination:

| test | result |
|---|---|
| s1: Madison, defaults, no Frida at all, speed 4, 600 s (test slot) | alive at every check, months 24392 -> 24506 |
| same probe attached 40 s to an idle running game, detached | alive 30 s after |
| same probe detached while the landmark tool was armed with the red footprint (run 1's state) | alive 30 s after |
| 3 more probe sessions (placement, bulldoze) and agent probes in r1..r5 | no exit |

Not reproduced in 5 detaches. Classed as a harness event (Frida detach), not a mod crash. Evidence:
`verify/mods_release_1202/logs/r1_*` (first pass) and `soak_s1.out`.

Not checked here (lmbuff covered them on the same code, verify/lmbuff/RESULTS.md 4-10): one landmark per category,
valve passes per category, Seoul and Madrid, the stock-like start with nothing declared, the building suite (44 of 44).
Not run anywhere: the real unpatched exe on a buffed save, Maxis' landmark packs in game, languages other than Spanish
and English in game.

## 4. Jotti

| file | bytes | job | result |
|---|---|---|---|
| sc3mods.dll (stage/build_1202 = release_1202 = zip) | 127,488 | vu1qi8rzke | 0 of 13 |
| sc3resize.dll 6f71549e (stage/build_1202 = release_1202 = zip) | 830,464 | 99u0ogiq1p | 0 of 13 |
| sc3resize.dll 5daf7b0d (first pass, not shipped) | 830,464 | 3x8bvaun7s | 0 of 13 |

`jotti_results.json`, `jotti_results_5daf7b0d.json`.

## 5. Zip (built, not published)

`stage/zip_1201` copied to `stage/zip_1202`, then the 2 DLLs and `Apps/sc3lang` from stage/release_1202, the overlay
SYS.PAK and the 2 C26DD2AB text files from stage/src (the zip's SYS.PAK has no community lines, as in every zip, and it
was checked equal to stage/src's before the round), README.txt: header "Release 2026-12-02 (replaces 2026-12-01)", the
sc3resize line in WHAT'S INSIDE (+1 line "landmark effects by purpose and size"), and a "NEW IN 2026-12-02" section
(`readme_new_in.txt`: the 9 purposes with counts, what each does, the class factors, the Effect line, the switch, the
sc3netmod need, saves, the importer's Purpose, the petition text, not tested). `work/mkzip_1202.py`: 12-01 entry order,
**234 entries, `testzip` clean**. Against the 12-01 zip: 13 changed (2 DLLs, 7 lang tables, README.txt, SYS.PAK, the 2
text files), 0 added, 0 removed. Against the LAN manifest: 227 equal, SYS.PAK differs by design, README.txt and the 5
tools\bld_render files are zip-only (as in 12-01).

**`stage/sc3mods_2026-12-02.zip`, 111,418,811 bytes, SHA-256
BCF3FDEBAD8828C9618C3DF023DD8F2B50E5EDCD54C8C2AF60E1543A74D1CF94.**

Draft GitHub notes: `verify/mods_release_1202/NOTES.md` (same text as the README section, in Markdown). No em-dashes,
semicolons, emoji, ellipsis or intensifiers in either (the game's own strings quoted aside).

## 6. For the orchestrator (not run here)

Push first, so the release target exists (main 6f71549e + this record):

```bash
cd <repo>
git add -f re/sessions/STATUS_relprep1202.md verify/mods_release_1202/RESULTS.md
git commit -m "release record sc3mods-2026-12-02: prepared"
git push origin main
```

Swap the LAN stage and deploy (incremental: 12 of 3,715 files):

```bash
cd <repo>/stage
mv release release_1201_old && mv release_1202 release
bash ../re/scripts/lan_release/deploy_lan_release.sh            # default stage = MAIN/stage/release
```

GitHub release (target = the pushed main), then check the asset:

```bash
cd <repo>
gh release create sc3mods-2026-12-02 stage/sc3mods_2026-12-02.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-02" --notes-file verify/mods_release_1202/NOTES.md
gh release download sc3mods-2026-12-02 --repo nanofives/sc3kre -p sc3mods_2026-12-02.zip -D "$TEMP/rel1202chk" \
  && sha256sum "$TEMP/rel1202chk/sc3mods_2026-12-02.zip"   # expect bcf3fdeb...a74d1cf94
gh release view sc3mods-2026-12-01 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1201.md"
( echo "Superseded by sc3mods-2026-12-02."; echo; cat "$TEMP/n1201.md" ) > "$TEMP/n1201_new.md"
gh release edit sc3mods-2026-12-01 --repo nanofives/sc3kre --notes-file "$TEMP/n1201_new.md"
```

After publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1202` (branch child/rel1202 has no commits, its tree's Cities
hold only test copies rel_madison_a/b.sc3, rel_berlin.sc3). Its tree is hard-linked to `stage/release_1202_a` (the
first-pass stage, superseded): remove the tree first, then `stage/release_1202_a`. Keep
`stage/src_netmod_backup_20261202` until the LAN build has been played. The repo README.md already has lmbuff's text.

## Published 2026-12-02
Owner "do it". main pushed (target f9a6ba09). stage/release swapped (old: stage/release_1201_old), LAN deploy
incremental (12 of 3,715 files, 1.5 MB, nginx check OK). GitHub `sc3mods-2026-12-02`, asset downloaded back, SHA-256
BCF3FDEBAD8828C9618C3DF023DD8F2B50E5EDCD54C8C2AF60E1543A74D1CF94 matches. The 2026-12-01 notes start with a
"superseded" line.
