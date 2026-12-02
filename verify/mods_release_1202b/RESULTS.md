# RESULTS - sc3mods release 2026-12-02b, prepared, not published

Round 2026-12-02 (Simtropolis feedback), stream relprep1202b. Source: main 3ed2f20b (d771f4e3 = steamfix, exchbtn,
stylepairs, moderntrain + compat3's ZONE12 in sc3resize.c) + 5 translated keys in 5 lang tables (this stream).
Not done (by the brief): stage/release swap, LAN deploy, push, GitHub release. Commands in section 6.

**Verdict: ready to publish.** No crash in any run (6 game runs + a 10 min soak), the VEH lines are the 12-02 set,
Jotti 0/13 on all 4 changed DLLs, `sc3mods_patch.ps1 -Check` clean on a patched copy of the stage, every changed
file explained.

## 0. Changes reaching the zip (`git diff 2c0b763a..3ed2f20b`)

sc3resize.c (+ sc3resize_exchbtn.c new, sc3resize_stylepick.c), sc3netmod_stylepick.c, sc3simrun.c (+
sc3simrun_modtrain.c new), sc3bigcity.c (one log line), sc3mods_patch.ps1 (-Check), the 7 lang tables. No sc3mods.c
change (sc3mods.dll ships as in 12-02), no netpack package change.

## 1. Stage source

No netpack package changed this round, so `stage/src` was not touched and no backup was made.

Lang: the 5 `resize.exb_*` keys added to de/fr/it/nl/sv with `sc3lang.py merge` (worktree `dev/relprep1202b/wt`).
`sc3lang.py check`: **475 keys in all 7 tables, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252.**

| key | de | fr | it | nl | sv |
|---|---|---|---|---|---|
| exb_label | Globus-Taste (Exchange): | Bouton globe (Exchange) : | Tasto globo (Exchange): | Globeknop (Exchange): | Globknapp (Exchange): |
| exb_site | Simtropolis | Simtropolis | Simtropolis | Simtropolis | Simtropolis |
| exb_hide | Ausblenden | Masquer | Nascondi | Verbergen | Dölj |
| exb_stock | Original | Original | Originale | Origineel | Original |
| exb_tip | SimCity 3000 Exchange auf Simtropolis besuchen | Visiter le SimCity 3000 Exchange sur Simtropolis | Visita il SimCity 3000 Exchange su Simtropolis | Bezoek de SimCity 3000 Exchange op Simtropolis | Besök SimCity 3000 Exchange på Simtropolis |

Machine translations, marked "needs native review" in the tables like the rest.

## 2. Build and stage

`stage/build_1202b` (`build_mod.ps1`, CL cleared, from the worktree = main + lang):

| DLL | from | bytes | SHA-256 |
|---|---|---|---|
| sc3resize.dll | 3ed2f20b | 841,216 | 1325196C48805977852DD981382238B96975C98FF1B5A4538F03B10246BE9CA4 |
| sc3netmod.dll | d771f4e3 (= 3ed2f20b) | 555,008 | B9449923E687A1BB8D695CE5E7A8A78A06F9A3DAD0318F9CAE75B206D474A1F6 |
| sc3simrun.dll | d771f4e3 (= 3ed2f20b) | 160,768 | B1DCD58321849EE408E9AC9EA57321204BD9FA792221D24C59839F0C1D4198DE |
| sc3bigcity.dll | d771f4e3 (= 3ed2f20b) | 144,384 | E2961CC5DA8EB67071BFA98EA7EF0B1C6962977B706B29339B96804CD8EFA226 |

(`sc3resize_d771f4e3.dll.old`, 840,704 bytes, built before main moved, not shipped.)

- `stage/bins_1202b` = bins_1202 + the 4 DLLs + the 7 lang tables (diff: exactly those 11 files).
- **Trap found:** `stage_lan_release.py` takes `Apps\sc3lang` from `re/harness/lang` of the repo the SCRIPT lives in,
  not from `--bins`. Run from MAIN it shipped MAIN's 470-key tables, and the German page showed the globe row in
  English (caught in r4). The final stage was run with the worktree's copy of the script
  (`dev/relprep1202b/wt/re/scripts/lan_release/stage_lan_release.py`, worktree = main + the 5 tables). The orchestrator
  commits the 5 tables to main first, after that MAIN's script gives the same result.
- `stage_lan_release.py --game stage/src --bins stage/bins_1202b --stock-modules original/modules --menu-bg
  stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini --out stage/release_1202b --label 2026-12-02b
  --community stage/community_1106`: 3,715 files, 790.3 MB. DLLs and sc3lang byte-equal to bins_1202b,
  `sc3mods_patch.ps1` byte-equal to main's.
- Against LAN 2026-12-02 (`stage/release` manifest, `manifest_compare.txt`): **12 changed, 0 added, 0 removed**:
  the 4 DLLs, the 7 tables, `sc3mods_patch.ps1` (21,706 -> 31,999).
- Earlier stages kept for the record: `stage/release_1202b_a` (d771f4e3 sc3resize, MAIN tables), `stage/release_1202b_b`
  (3ed2f20b sc3resize, MAIN tables). vs `_b`: only the 5 translated tables (`manifest_compare_vs_b.txt`).

## 3. Smoke test (dev/rel1202b, `sc3dev new rel1202b -Base stage/release_1202b -NoBuild`)

Shipped files only: the stage's `sc3mods.dll` copied into the tree's Apps, the 11 mod DLLs, perf.ini,
sc3natworld.bin and sc3lang in inst, byte-compared to the final `stage/release_1202b/Apps` before each run group (the
tree's game files link to `release_1202b_a`, identical to the final stage outside the mod files). Windowed, posted
input (sc3io) and Frida reads / camera only, pictures by SC3RESIZE_FRAMEDUMP (no BMP left).
`SC3RESIZE_EXCHBTN_TEST=1` in every exb_lab run (the click logs the address, no browser). Every game started and
stopped by its own PID. Cities: Craterville (1933), fresh copies `rel_pair_ne.sc3` and `rel_berlin.sc3` (2067).

| run | check | result | picture |
|---|---|---|---|
| r1 es, Craterville, 1600x900 Auto 1.5 | start + load | `11 mod(s) loaded`, `POLL> first per-frame heartbeat`, `GAMEWIN> subclassed window class "Gonzo"`, `BLT> ddraw Blt hooked`, `EXCHBTN> on ... mode simtropolis` | |
| r1 | globe hover, click | tooltip "Visitar la Bolsa de SimCity 3000 en Simtropolis"; `EXCHBTN> click: would open https://community.simtropolis.com/files/category/41-simcity-3000-files/` | 02 |
| r1 | mods page Spanish | row "Botón del globo (Bolsa):" Simtropolis / Ocultar / Original, nothing overlapping (radios end at x 441 of 480) | 01 |
| r1 | Hide from the page | `globe tab art cleared (rows 0..29 of the 59x88 RCI raster)`, button hidden, live | 02 |
| r1 | city before 1960 | `MODTRAIN> ... city year 1933, cut-off 1960: stock` (steam, as before) | |
| r2 en, Craterville, 800x600 | globe tooltip, click | "Visit the SimCity 3000 Exchange on Simtropolis", click logged the URL | 06 |
| r2 | mods page English, both pages | "Globe button (Exchange):" row; Turn mods on/off page: "Modern trains (1960+)" last of Features, nothing overlapping after the 14 px rows | 03, 04 |
| r2 | City Properties | "City Options" with Picked / All 3 / NA+EU / NA+Asia / EU+Asia; NA+EU + OK: `SPMIX> OK: style mode 2`, `SetCityScheme from City Properties ... style Asian + pair NA+EU` | 05 |
| r2 | save | sc3autosave #2: `stylepick: save: style Asian + pair NA+EU written`, copied to `rel_pair_ne.sc3` | |
| r3 es, rel_pair_ne, 800x600 | reload | `stylepick: load: the city has a saved style`; City Properties opens with NA+EU ticked, `SPMIX> City Properties 639x368: style row added at (245, 256), mode 2` | 08 |
| r3 | Activar mods page Spanish | "Trenes modernos (1960+)" last of Funciones, nothing overlapping | 07 |
| r4 es + mods de, rel_berlin (2067) | modern trains | `### MODTRAIN: on, from year 1960 ...armed=1`, 28 producer ticks all `city year 2067..2069, cut-off 1960: modern`, 0 stock. Camera on the station (138,123): electric units and freight trains led by the electric unit (boxcar, tanker, lumber cars), no steam engine | 09 |
| r5 de / r5 nl (final tables, 475 keys), Craterville 800x600 | globe row + Hide | de "Globus-Taste (Exchange):" Simtropolis / Ausblenden / Original, nl "Globeknop (Exchange):" Simtropolis / Verbergen / Origineel; tight but no overlap, last radio ends at 441 / 448 (no PAST THE DIALOG EDGE line); tooltips German / Dutch; Hide picked + OK applied | 10, 11 |
| s1, rel_berlin, defaults, no Frida, speed 4, 600 s (test slot) | soak | alive at every 30 s check, months 24810 -> 24925, `POLL> 10619 heartbeats in the first 10 s, window subclassed, Blt hook on`, `LMBUFF> 103 landmark(s) retyped`, `ovstale: 0`, 40 `modern` trains, sc3bigcity `### UI: first heartbeat tick` | |

Pictures `owner_shots/01..11` (EA art, local only). Logs `logs/<run>/`, soak `logs/soak/`.

`sc3mods_patch.ps1 -Check`:

| target | result |
|---|---|
| `stage/release_1202b/Apps` as staged (stock exe by design, the updater patches it) | "SC3U.exe: stock build 2.0.0.3, NOT patched", game DLLs all 30 known, mod DLLs all 12 present, no warnings (`check_staged_stock.txt`) |
| a scratch copy of that Apps (hard links, own SC3U.exe), patched with the staged script, then `-Check` | patch: install check printed after patching. `-Check`: "SC3U.exe: patched (imports sc3mods.dll)", 30 game DLLs known, 12 mod DLLs present, none from before 2026-10-27, **no warnings** (`check_patch_scratch.txt`, `check_patched.txt`). Staged exe untouched (SHA-256 still the anchor) |

Both print 3 notes, not warnings: `SC3KCivicDeals.dll`, `SC3KExtraCheats.dll`, `SC3KUApacheFlyover.dll` "is not part
of the current release". The LAN stage copies the community DLLs into Apps, and a zip player who runs
community_patch.ps1 will see the same 3 notes. Cosmetic, for a later -Check change.

VEH lines per run, against the 12-02 control (1 x `0xC0000096 at SC3U.exe+0x84122` + LMBUFF's caught start-up
probes `0xC0000005 at SC3U.exe+0x6334` and `at KERNEL32.DLL+0x1CA9E`, verify/mods_release_1202/RESULTS.md 3):

| run | +0x84122 | +0x6334 | KERNEL32+0x1CA9E |
|---|---|---|---|
| r1 | 1 | 10 | 4 |
| r2 | 1 | 16 | 5 |
| r3 | 1 | 13 | 4 |
| r4 | 1 | 9 | 4 |
| s1 | 1 | 9 | 4 |

Same three sites as 12-02 (8 or 9 + 4 there), no new site. r2's 16 + 5 includes the Frida-driven City Properties
session. The game ran on after every line.

### 3.1 Harness notes

- The game could not create files in folders this session made with `mkdir` (`verify/mods_release_1202b`,
  `dev/rel1202b/runs`): an explicit `SC3RESIZE_LOG` there produced no file, in 3 tries, while the same game wrote to
  `inst\` (made by sc3dev) and to the session scratchpad. Cause not found (same ACLs as `verify/exchbtn`, no Defender
  event). Run outputs went to the scratchpad and were copied here. Not a mod or release issue.
- The 1st r1 attempt (sc3resize d771f4e3) had that missing log. Its run itself was fine (sim to 1933, autosave).
- The harness claim taken as relprep1202b was found held by `mpa1` at the end (another session took it). Not forced.
  PID 13072 (SC3U, running at the end) is not mine.

Not checked here (covered by the stream RESULTS on the same code): the real browser click (exchbtn: owner check),
New City window radio row, pair growth counts (stylepairs: Sacramento), the steamfix candidates, compat3 with the
Agricultural Zone mod installed. Not run anywhere: the French, Italian and Swedish rows on screen (their words are
shorter than or equal to the Dutch ones that fit), the electric unit's sound.

## 4. Jotti

| file (stage = zip) | bytes | job | result |
|---|---|---|---|
| sc3resize.dll 3ed2f20b | 841,216 | dvilu2uonb | 0 of 13 |
| sc3netmod.dll | 555,008 | ue82lws2qh | 0 of 13 |
| sc3simrun.dll | 160,768 | q1vi49yksq | 0 of 13 |
| sc3bigcity.dll | 144,384 | 3nkhvcdzz3 | 0 of 13 |

`jotti_results.json`. sc3mods.dll unchanged (12-02: vu1qi8rzke, 0 of 13).

## 5. Zip (built, not published)

`stage/zip_1202` copied to `stage/zip_1202b`, then the 4 DLLs, `Apps/sc3lang` and `sc3mods_patch.ps1` from the
final stage, and README.txt: header "Release 2026-12-02b (replaces 2026-12-02)", WHAT'S INSIDE (+ "the globe button
opens Simtropolis" on sc3resize, + "trains look modern from 1960" on sc3simrun), INSTALL step 2 ("Running it again
does nothing" -> "only checks the install"), and the section "NEW IN 2026-12-02b" (`readme_new_in.txt`): changed
files, globe button, two of three styles, modern trains, install check (incl. sc3mods_patch.sh has no -Check yet),
Agricultural Zone line (figures from verify/compat3/RESULTS.md: 18 and 45 buildings, 6x6 minimum kept), not tested.
`work/mkzip_1202b.py`: 12-02 entry order, **234 entries, `testzip` clean**. Against the 12-02 zip: **13 changed (4 DLLs,
7 lang tables, README.txt, sc3mods_patch.ps1), 0 added, 0 removed.** `sc3mods_patch.sh` unchanged.

**`stage/sc3mods_2026-12-02b.zip`, 111,431,564 bytes, SHA-256
98E5E6080838695BC43C3A8B6208DABAA453E25B929F7A9ECE7FBC81C6A7380D.**

GitHub notes: `verify/mods_release_1202b/NOTES.md` (same text as the README section, Markdown). No em-dashes,
semicolons, emoji, ellipsis or intensifiers (checked by script). The globe text says "the game is not minimised"
(code fact), not "stays windowed" (the real-browser case is an owner check).

## 6. For the orchestrator (not run here)

Commit the 5 tables and this record first (the worktree `dev/relprep1202b/wt` has them; its `sc3resize.c` is a copy
of 3ed2f20b's, nothing to commit there), then push, so the release target exists and MAIN's stage script ships the
same tables:

```bash
cd <repo>
cp dev/relprep1202b/wt/re/harness/lang/{de,fr,it,nl,sv}.txt re/harness/lang/
py -3.12 re/tools/sc3lang.py check            # expect 475 keys, 0 missing in all 7
git add re/harness/lang/{de,fr,it,nl,sv}.txt
git add -f re/sessions/STATUS_relprep1202b.md verify/mods_release_1202b/RESULTS.md
git commit -m "release record sc3mods-2026-12-02b: prepared, exb_* keys in de/fr/it/nl/sv"
git push origin main
```

Swap the LAN stage and deploy (incremental: 12 of 3,715 files):

```bash
cd <repo>/stage
mv release release_1202_old && mv release_1202b release
bash ../re/scripts/lan_release/deploy_lan_release.sh            # default stage = MAIN/stage/release
```

GitHub release (target = the pushed main), then check the asset:

```bash
cd <repo>
gh release create sc3mods-2026-12-02b stage/sc3mods_2026-12-02b.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-02b" --notes-file verify/mods_release_1202b/NOTES.md
gh release download sc3mods-2026-12-02b --repo nanofives/sc3kre -p sc3mods_2026-12-02b.zip -D "$TEMP/rel1202bchk" \
  && sha256sum "$TEMP/rel1202bchk/sc3mods_2026-12-02b.zip"   # expect 98e5e608...c6a7380d
gh release view sc3mods-2026-12-02 --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1202.md"
( echo "Superseded by sc3mods-2026-12-02b."; echo; cat "$TEMP/n1202.md" ) > "$TEMP/n1202_new.md"
gh release edit sc3mods-2026-12-02 --repo nanofives/sc3kre --notes-file "$TEMP/n1202_new.md"
```

After publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1202b` and `remove relprep1202b` (no commits on either branch;
rel1202b's Cities hold only test copies rel_pair_ne.sc3, rel_berlin.sc3 and its autosaves). rel1202b's tree links to
`stage/release_1202b_a`: remove the tree first, then `stage/release_1202b_a` and `stage/release_1202b_b`.
