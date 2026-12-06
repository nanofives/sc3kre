# RESULTS - sc3mods release 2026-12-05c, prepared, not published

Round 2026-12-03 multiplayer, stream relprep1205. Source: main **09dcdd14** (= b63c83aa + the orchestrator's two leak
fixes, which touch no shipped file) in `dev/relprep1205/wt`, plus 1 uncommitted file (section 6). Recipe:
verify/mods_release_1202b/RESULTS.md. Not done (by the brief): stage/release swap, LAN deploy, push, GitHub release.
Commands in section 7.

The brief's base was 373fd2ce. Main moved during the run (ghostfix, mpui3, capacityhint: sc3resize, sc3mp, 7 tables).
The first build and tests used 373fd2ce. Everything below marked **final** is b63c83aa / 09dcdd14 and is what ships.
The orchestrator was told (default taken: include the three streams).

**Verdict: ready to publish once the orchestrator's history scrub (section 5) has run.** Notes mention the º key (not Q),
the capacity figures, the station preview change, and as a known issue the garbage graph's "Recycled" line (reads
base+0x388, the waste-to-energy amount, the game's recycled is base+0x2c8: orchestrator note from capacityhint). No crash in any run, the
VEH lines are the 12-02 set, Jotti 0 of 13 on every shipped DLL, `sc3mods_patch.ps1 -Check` clean on the stage and on a
patched copy, every changed file explained.

## 0. Changes reaching the zip / the LAN (`git diff 30d89f70..09dcdd14`)

- **New `Apps\sc3mp.dll`** (multiplayer, `sc3mp*.c`, 13 sources). The loader's default list already ends with
  `sc3mp.dll` (`sc3mods.c` line 35), `sc3mods_patch.ps1 -Check` counts 13 mod DLLs with it, the globe button opens its
  window by default when it is loaded (MPDEFAULT, `sc3resize_exchbtn.c`), the mods page has the "Multijugador..."
  button. Sessions need sc3perf (sc3mp refuses Host / Join without it). No new ini ships: sc3mp writes `sc3mp.ini`
  itself, the loader needs no `sc3mods.ini` change.
- sc3resize (SIDEOOB, ghostplace + ghostfix, zoomkeep, mpwinclose hooks, MPUI, CAPHINT, civic / restore / saltfix /
  rotplace touches for session commands), sc3netmod (avjunc2 AVXCOL, avsweep DAVSQEND / AVMERGE / DAVSTUBKEEP / DBVX,
  stylepick), sc3simrun (LOTGROW uptime fix, modtrain lead 8900), sc3perf, sc3undo, sc3autosave, sc3landfill,
  sc3restore, sc3bigcity (session commands / sync switches), sc3mods (loads sc3mp). sc3dataview and sc3overscroll: no
  source change, rebuilt bytes from lanmp2.
- 7 lang tables: **655 keys each** (were 475), `sc3lang.py check` 0 missing, 0 unknown, 0 format mismatches, 0 outside
  cp1252. de / fr / it / nl / sv new keys are machine translations, marked "needs native review" (said in the notes).
- `mods\netmod`: avenue_junctions / boulevard / diagonal_avenue / diagonal_boulevard / avenue_ends packs (lanmp2,
  lanmp3 art), the trainsound VATTRIB.IXF overlay (new), 4 tables. `sc3mods_patch.ps1` (13-byte change, knows sc3mp).
- LAN only (not in the zip, as in every release): `sc3_update.ps1` (agrilan updater + "own" marks) and
  `Cities\Europolis 1024.sc3` (the repaired copy, already in stage/src).

## 1. Stage source

Nothing changed in `stage/src`. Checked: trainsound record present (`trainsound.py check stage/src`: 67 stock records,
68 in the overlay, new 8900 sound 150), Europolis 1024 repaired copy dated 2026-12-04.

## 2. Build and stage

| DLL (final) | from | bytes | SHA-256 |
|---|---|---|---|
| sc3resize.dll | b63c83aa (`stage/build_1205c_b`) | 868,352 | d0ea9f125e845726d6dc821ef87ec577eb47c4ea04543645d1dad0b562eb82c5 |
| sc3mp.dll | b63c83aa (`stage/build_1205c_b`) | 503,808 | ef800bb9be380209642c1b06b34ef892c9bb392267e8a71b018cc7fc1ac2901d |
| sc3netmod.dll | 373fd2ce (`stage/build_1205c`, no sc3netmod change after) | 564,736 | 32e077e1db851f75dbeed6db6104ad6b0f5b38e53048b0bf8adb1b6b5d083fb9 |
| the other 10 | lanmp2 bytes (2941d00c, no source change after) | as verify/lanmp2/RESULTS.md 2 | same |

`stage/bins_1205c` = bins_lanmp3 + those 3 DLLs + the worktree's 655-key tables. (`stage/bins_1205c_a` = the 373fd2ce
set, not shipped.) Staged with the WORKTREE's script (the sc3lang trap):

```
py -3.12 dev/relprep1205/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1205c \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1205c --label 2026-12-05c --community stage/community_1106
```

**3,718 files, 791.7 MB (5 seed, 282 own)** (`stage.log`). Against the LAN 2026-12-05b manifest
(`manifest_compare_vs_lan1205b.txt`): **10 changed, 0 added, 0 removed**: sc3resize, sc3mp, sc3netmod (same size, new
bytes) and the 7 tables. Against 2026-12-02b (`manifest_compare_vs_1202b.txt`): 127 changed, 3 added (sc3mp.dll,
VATTRIB.IXF, `4E3D004F_netpack.DAT`), 0 removed.

## 3. Smoke test (dev/rel1205c, `sc3dev new rel1205c -Base stage/release_1205c -NoBuild`)

Shipped files only: the stage's `sc3mods.dll` in the tree's Apps (tree exe patched by sc3dev, stage exe still the
anchor), the 12 mod DLLs + perf.ini + sc3natworld.bin + sc3lang in inst, byte-compared to the stage before each group.
Windowed, posted input (sc3io / mpui_drive), Frida game calls only, at most 2 games, every PID mine. Harness note:
`sc3wait.launch_game` sets `SC3MODS_LIST` to its own list without sc3mp, so every launch passed the loader's full list
(`12 mod(s) loaded`). Tests marked (a) ran on the 373fd2ce DLLs only, the rest on the final DLLs.

| check | result | evidence |
|---|---|---|
| start + load, Craterville, es | **PASS** final: `12 mod(s) loaded`, LANG 655 keys es + en, `EXCHBTN> no explicit choice and sc3mp.dll is loaded: default = multiplayer`, HUD up in 5 s | `logs/` |
| Multiplayer window from the globe, Spanish | **PASS** final: `globe button clicked (mode multiplayer)`, `MPUI> Multiplayer window requested`, window [190 52 610 515] with mpui3's title font and Close bottom right | `owner_shots/r4_mpwin_es_final.jpg` |
| Multiplayer window from the globe, English (SC3MODS_LANG=en) | **PASS (a)**: "Multiplayer", Host / Join / Close / Open port / Send in English. Not repeated on the final mpui3 layout (same code path, the es run covers the layout) | log in `logs/r3_en_soak` |
| ghost + style key on the Police button (hotkey 0x18) | **PASS** final: `CIVDLG> base 0xD2: no window`, ghost drawn (`GHOSTPLACE> ghost key ... ok`), posted WM_KEYDOWN scan 0x29: `GHOSTPLACE> style key: base 0xD2 look 2 of 3`, label "Aspecto 2 de 3: Norteamericano (º)" | `owner_shots/r4_ghost_look1.jpg`, `r4_ghost_stylekey.jpg` |
| capacity figure (CAPHINT) | **PASS** final: the same label ends "Comisarías: 8 + 1" | `r4_ghost_stylekey.jpg` |
| owner avenue junctions (`repro.py build jog avbv`, sandbox) | **PASS (a)**, sc3netmod bytes are the final ones: every step's grid equal to lanmp3's (`avjunc_gridcmp.txt`: 0 differing cells), column pieces 21779 / 21782, 0 `stays two-way`, refused=0 | `avjunc/`, `owner_shots/r2_owner_junctions.jpg` |
| two-game loopback session (`work/lb.py mpturn_test two60`, Frankfurt, all mods) | **PASS** final: 60 days in 13 s, 61 of 61 boundaries hash-equal, 0 bad, 14 / 14 commands, saves at 60 byte-identical (711,413 bytes). (a) run: same, 710,679 bytes | `two60_run.log`, `two60/` |
| Load City twice (SIDEOOB), Frankfurt | **PASS** final: 2 of 2 loads ok, `SIDEOOB> ... +0x8c ... is not written` | `reload_run.log`, `reload/frankfurt_resize.log` |
| Europolis 1024 loads, then Load City twice | **PASS** final: city loaded, 2 of 2 loads ok | `reload_run.log`, `reload/europolis1024_resize.log` |
| soak (Craterville, speed 4, no Frida, 10 min) | **PASS** final: alive at every 15 s check, 122 months simulated, VEH set as 12-02 (3.1) | `logs/r4_soak` |
| hospital cost label (orchestrator ask) | **PASS** final: hospital tool (0xD1) armed by the game's call, hover: label "Aspecto 1 de 2: Asiático (º) \| §836 / Camas: 6.000 + 1.500 (pacientes 12.322)", log `CAPHINT> type 13310 ... (4 buildings of group 13310)` | `owner_shots/r5_hospital_beds.jpg`, `logs/r5_extra` |
| bus stop on open ground not red | **PASS** final: bus stop (0x1F96) at (83,252), no road: `PLACEHINTS> station ... links 0 dest 0`, tool flags 0 0 0 (stock accepts), ghost `ok`, footprint in the tool colour, no red | `owner_shots/r5_busstop_open_crop.jpg` |
| º key cycles looks | **PASS** final: Police, scan 0x29 three times: look 2 of 3 (Norteamericano) -> 3 of 3 (Europeo) -> 1 of 3 (Asiático) | `logs/r5_extra` |
| Q gives residential | **PASS** final: Esc, then Q (VK 0x51 posted): the city view's tool is the zone tool (SIMRCI vtable +0x4c06c) with zone type 1 at tool+0x124 (ZONEDEMO.md: zone type field, GHOSTPLACE.md: Q = type 1) | `owner_shots/r5_q_residential.jpg` |

### 3.1 VEH lines (against the 12-02 control: 1 x `0xC0000096 at SC3U.exe+0x84122`, 8 or 9 x `SC3U.exe+0x6334`, 4 x `KERNEL32.DLL+0x1CA9E`)

| run | +0x84122 | +0x6334 | KERNEL32+0x1CA9E | other |
|---|---|---|---|---|
| r2 sandbox (a) | 1 | 9 | 4 | |
| r3 en (a), 3 min soak at speed 4 | 1 | 8 | 13 | |
| Europolis 1024 reload (a) | 1 | 9 | 131 | 1 x `ucrtbase.dll+0x973FE` on Frida's thread (dbghelp on the stack, during the bind hook's backtrace): harness |
| r4 final: MP window, ghost, style key, then 10 min soak at speed 4 (21:28 to 21:38), alive at every 15 s check, months 23205 -> 23327 | 1 | 8 | 13 | |
| r5 final: hospital label, bus stop, º cycle, Q | 1 | 8 | 4 | |

The extra `KERNEL32+0x1CA9E` lines in the 1024 reload are 127 caught faults on the game thread at 42..44 s, during the
second Load: KERNEL32+0x1CA70 (IsBadReadPtr) called from `sc3resize.dll+0x6B13F` on stale pointers, each caught, the load
finished ok. The 13 in r3 are the same site. sc3resize's probe, not new in this release (that sc3resize build is the
one on the LAN since 12-05). The game ran on after every line.

## 4. Jotti (`jotti.log`, `jotti_results.json`, `jotti_b63c83aa.log`, `jotti_results_b63c83aa.json`)

| file (stage = zip) | job | result |
|---|---|---|
| sc3resize.dll b63c83aa | 72y8ixio0e | 0 of 13 |
| sc3mp.dll b63c83aa | 817dzjn39y | 0 of 13 |
| sc3netmod.dll | l6nirrxqld | 0 of 13 |
| sc3mods, sc3perf, sc3simrun, sc3bigcity, sc3overscroll, sc3undo, sc3autosave, sc3landfill, sc3dataview, sc3restore | lanmp2's jobs (same bytes, Jotti returned the same job ids) | 0 of 13 each |

(The 373fd2ce sc3resize / sc3mp scanned 0 of 13 too: wlxq937bd8 is lanmp2's sc3resize, tcbbannrml the first sc3mp.)

## 5. Leak scan, origin/main (97e6ca32) .. main (09dcdd14), 114 commits, 401+ files

| finding | where | status |
|---|---|---|
| **94 game-screenshot files added in history** (91 at the tip: 85 JPEG, 6 PNG) | `verify/capacityhint/owner_shots` 34 (b63c83aa), `verify/ghostfix/owner_shots` 18 incl. 6 PNG (494e8d33), `verify/mpgameover/owner_shots` 18 + `verify/mpgameover/explore/shots` 7 (both 369fc4ce), `verify/mpinet/owner_shots` 13 added in 128e1578 (10 at the tip, 3 deleted later but in history), `verify/mpui3/owner_shots` 4 (529527f5). origin/main tracks none. Publish policy: game screenshots stay out of git | orchestrator scrubs origin/main..main with a filter before the push (its call, 12-05). Scrub paths: `verify/*/owner_shots/**`, `verify/mpgameover/explore/shots/**` |
| owner's public address first octet "<first octet>.x.x.x" | `verify/mpinet/PLAYER_GUIDE.md` lines 39 / 141, added in **128e1578** | tip fixed (106859fc -> 203.0.113.45). In history at 128e1578..106859fc^: scrub (mask) |
| home path `C:\Users\<name>\...` | `re/sessions/ROUND_2026-12-03_multiplayer.md:124`, added in **f941e665** | tip fixed (09dcdd14). In history at f941e665..09dcdd14^: scrub (mask) |
| owner's router gateway `<gateway>;` (with the 2 semicolons) | `verify/mpinet/PLAYER_GUIDE.md` 53 / 154, added in **128e1578** | fixed in the worktree, **uncommitted** (section 6). LAN-only address, low risk, listed so the scrub list is complete |
| PLAYER_GUIDE text: "about 450 ms" (RESULTS say 480), "2.0.949" (Steam exe differs) | `verify/mpinet/PLAYER_GUIDE.md` 11, 95, 113, 196 | fixed in the worktree, uncommitted. Not a leak. The zip ships the fixed copy |
| private LAN addresses 192.168.68.x (82 x .124 and others), hostnames LIVING-PC (71) / MARIANO-PA (54) / mariano-server | docs, results, the mpinet pictures (LAN addresses only, checked 04 and 05) | same kind as 42 files already public on origin. Not a new class. No public IP: the others are 127.0.0.1, 0.0.0.0, 239.255.255.250, TEST-NET 203.0.113.x, 100.64.0.0 |
| EA symbol data / decomp | no file from `original/`, `re/ghidra_export*`, `cv_*.tsv` in the range. 0 lines of Ghidra-style decomp (`undefined4`, `unaff_`, `extraout_`) | clean |
| secrets / work identity | 0 matches for tokens, keys, passwords, private keys, "accenture", "account2", e-mail addresses | clean |
| pre-existing (already public, outside the range) | `PROMPTS.md:11`, `re/sessions/CHILD_PROTOCOL.md:6, 78` carry `C:\Users\<name>` | for a later cleanup |

Not committed (checked): the lanmp2 / lanmp3 `work/*.py` with scratchpad home paths are under ignored `verify/*/work`.

## 6. Files for the orchestrator to commit

- `verify/mpinet/PLAYER_GUIDE.md` (worktree `dev/relprep1205/wt`): the guide fixes above. Must match the zip's copy.
  Kept in the worktree on purpose (orchestrator 12-05). Apply it after the history scrub, which masks lines 39 / 141 too.
- `verify/mods_release_1205c/RESULTS.md`, `NOTES.md`, `readme_new_in.txt`, `avjunc_gridcmp.txt`,
  `manifest_compare_*.txt`, `check_*.txt`, `jotti*.json`, `jotti*.log`, `mkzip.log`, `stage.log`, `two60_run.log`,
  `reload_run.log` (MAIN; the `owner_shots/`, `avjunc/*.png`, `two60/*.sc3`, `reload/`, `logs/` stay local: EA art /
  city data / logs with local paths), `re/sessions/STATUS_relprep1205.md`.

## 7. Zip (built, not published)

`stage/zip_1202b` copied to `stage/zip_1205c`, then every `Apps\sc3*.dll` (sc3mp new), `Apps\sc3lang` and
`sc3mods_patch.ps1` from the final stage, `mods\netmod` synced from the stage (105 changed, 2 added) except SYS.PAK
(the zip keeps stage/src's copy without community lines, as in every zip), `PLAYER_GUIDE.md` (worktree copy) at the
root, README.txt: header "Release 2026-12-05c (replaces 2026-12-02b)", WHAT'S INSIDE (+ sc3mp line, + PLAYER_GUIDE line,
+ sc3resize "or the Multiplayer window, building ghost and look key while placing, capacity figures in the cost label,
zooming keeps the tool"), "NEW IN 2026-12-05c" section (`readme_new_in.txt`). `work/mkzip_1205c.py`: 12-02b entry order,
**238 entries, `testzip` clean**. Against the 12-02b zip: **126 changed, 4 added (sc3mp.dll, PLAYER_GUIDE.md,
VATTRIB.IXF, 4E3D004F_netpack.DAT), 0 removed.** 229 shipped files byte-equal to `stage/release_1205c` (README,
PLAYER_GUIDE, tools\ and SYS.PAK are zip-only by design).

**`stage/sc3mods_2026-12-05c.zip`, 111,785,371 bytes, SHA-256
E6674894FBF749B75F10BDB792A54217B9D67D1BC2AD1301711CC72D48B16F74.**

GitHub notes: `NOTES.md` (same text as the README section). No em-dashes, semicolons, ellipsis or intensifiers (script
check). The README and notes contain "º" (UTF-8, as the rest of the README).

`sc3mods_patch.ps1 -Check`: on `stage/release_1205c/Apps` as staged: "stock build 2.0.0.3, NOT patched" (by design),
30 game DLLs known, **13 mod DLLs present**, no warnings. On a hard-linked scratch copy patched by the staged script:
"patched (imports sc3mods.dll)", 30 known, 13 present, none from before 2026-10-27, **no warnings**. Both print the 3
community-DLL notes as in 12-02b. Staged exe untouched (SHA-256 still the anchor).

## 8. Commands (not run here)

Commit (after the orchestrator's history scrub, section 5):

```bash
cd <repo>
cp dev/relprep1205/wt/verify/mpinet/PLAYER_GUIDE.md verify/mpinet/PLAYER_GUIDE.md
cmp verify/mpinet/PLAYER_GUIDE.md stage/zip_1205c/PLAYER_GUIDE.md
git add verify/mpinet/PLAYER_GUIDE.md
git add -f re/sessions/STATUS_relprep1205.md verify/mods_release_1205c/{RESULTS.md,NOTES.md,readme_new_in.txt,avjunc_gridcmp.txt,manifest_compare_vs_lan1205b.txt,manifest_compare_vs_1202b.txt,check_staged_stock.txt,check_patch_scratch.txt,check_patched.txt,jotti_results.json,jotti_results_b63c83aa.json,jotti.log,jotti_b63c83aa.log,mkzip.log,stage.log,two60_run.log,reload_run.log}
git commit -m "release record sc3mods-2026-12-05c: prepared, player guide fixes"
git push origin main
```

LAN deploy (incremental, 10 of 3,718 files):

```bash
cd <repo>/stage
mv release release_1205b_old && mv release_1205c release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1205c/work/nginx_check.py Apps/sc3resize.dll Apps/sc3mp.dll Apps/sc3netmod.dll \
  Apps/sc3lang/es.txt Apps/sc3lang/en.txt Apps/sc3lang/de.txt Apps/sc3lang/fr.txt Apps/sc3lang/it.txt \
  Apps/sc3lang/nl.txt Apps/sc3lang/sv.txt     # served manifest == local, 10 of 10 SHA-256 OK expected
```

(`dev/rel1205c/tree` links to the current `stage/release_1205c` files: the rename keeps the links valid.)

GitHub release (target = the pushed main), then check the asset:

```bash
cd <repo>
gh release create sc3mods-2026-12-05c stage/sc3mods_2026-12-05c.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-05c" --notes-file verify/mods_release_1205c/NOTES.md
gh release download sc3mods-2026-12-05c --repo nanofives/sc3kre -p sc3mods_2026-12-05c.zip -D "$TEMP/rel1205cchk" \
  && sha256sum "$TEMP/rel1205cchk/sc3mods_2026-12-05c.zip"   # expect e6674894...48b16f74
gh release view sc3mods-2026-12-02b --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1202b.md"
( echo "Superseded by sc3mods-2026-12-05c."; echo; cat "$TEMP/n1202b.md" ) > "$TEMP/n1202b_new.md"
gh release edit sc3mods-2026-12-02b --repo nanofives/sc3kre --notes-file "$TEMP/n1202b_new.md"
```

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1205c` (Cities got only `rel_sandbox.sc3`, a copy of
the xsect sandbox, plus autosaves) and `remove relprep1205` (no commits on child/relprep1205 beyond main; the guide file
must be committed first). `stage/build_1205c`, `stage/build_1205c_b`, `stage/bins_1205c_a` can go.
