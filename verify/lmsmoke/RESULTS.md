# lmsmoke: combined smoke test of the landmark round (2026-12-01)

**Verdict: release-ready on these steps.** Nothing failed and nothing broke between streams, so no file was changed.

Build: main 8a23e7c3 (lmselect, lmlock + lmpet, lmimport, rewlock, lmbig, lmlang, lmdocs), every mod built into
`dev\lmsmoke\inst`. Tree `dev\lmsmoke\tree` = stage\release, plus:

- `mods\netmod` = a copy of stage\src's (ledger + packs) with `landmark_petitions` installed by main's netpack
  (`netpack.py install ... --tree`): 163 overlay files, Spanish twins in `overlay\langtwin\es\...\ENGLISH`.
- Importer plugin built by main's `bldimport.py build` from `dev\lmsmoke\work\mk.py` (make_testmodels.py's lmbig halls
  plus the plop obelisk / pavilion): Test hall 8x8, Test hall 6x9, Test court 5x5, Smoke hall 12x12, Smoke obelisk
  (`lock=year 2033`), Smoke pavilion (`volume=class:4`), Test reward 7x6 (population 1,000), Smoke locked reward
  (population 100,000,000). `bldimport_landmarks.ini` holds the two sections.
- Both Maxis landmark packs (lmselect's converted `LandmarkPack1`, `LandmarkPack2`).
- Window: 114 landmarks = 103 stock + 5 pack + 6 imported.

Driving: windowed 800x600, posted input (sc3io), Frida game calls on the game thread only for the camera, reads and
the Save command, pictures by SC3RESIZE_FRAMEDUMP (no BMP left). Cities: fresh copies of `Madison, WI.sc3` (its mtime
Oct 27 and link count checked unchanged). Pictures: `MAIN\verify\lmsmoke\owner_shots\01..21` (EA art, local only).

## Pass / fail / not run

| # | step | result | evidence |
|---|---|---|---|
| 1 | defaults (LMLOCK off): tabs, stock + pack + imported rows, nothing locked | PASS | 01: 6 tabs, 114 rows 6/17/35/34/22, Transamerica and Palace of Fine Arts (pack) in their tabs, imported rows in theirs, only placed rows grey |
| 1 | `volume=class:4` read with LMLOCK off | PASS | log `row 54: 0xB1D10002:0x00009476 class 4 volume 3683` (measured 3683 = class 1) |
| 1 | Rewards: locked rows grey with condition | PASS | 03, 04: 1 open (7x6), 11 locked incl. 38007 "100.000.000 habitantes (hoy 155.686)", OK refused |
| 1 | place a stock landmark and the 12x12 (window + stock tool, posted click) | PASS | 05-07: tool 12x12 (+0x116 = 11), placed (48,9)-(59,20); Eiffel placed (42,26) |
| 1 | four rotations | PASS | 08: both whole in rotations 0-3 |
| 1 | save, reload | PASS | 09: occupants 12x12 and 5x5 at the same cells, both "Ya existente" |
| 2 | LMLOCK on: locked rows grey with condition inside tabs | PASS | 10: 56 of 114 locked, "Se desbloquea con año 2033 (hoy 2032)", "10.000.000 habitantes (hoy 148.844)" |
| 2 | OK and double click on a locked row refused | PASS | dialog stays, tool NULL, no placement line |
| 2 | per-landmark rule and class override read | PASS | 11, log: obelisk class 1 locked "year 2033" (class 1 default is open); pavilion class 4 locked "year 2033" |
| 2 | run to an unlock | PASS | 1/2033: 35 unlocked incl. obelisk and pavilion |
| 2 | petition arrives in Spanish with the landmark name | PASS | 12, 13: "Aprobados nuevos edificios destacados: Pequeños", "Comisión de Patrimonio Urbano ... Ya se puede construir Smoke obelisk locked." |
| 2 | answer, save, reload, no repeat | PASS | answered record +0x13 = 1, gone a month later; save stock-safe (`lmpet_savecheck.py`: 0 landmark ids in the petitioner record); reload "92 landmark unlock(s) restored", answered one not raised, unanswered class-4 one raised again |
| 2 | place an unlocked landmark | PASS | 14: obelisk placed with the stock tool at (48,9) |
| 2 | Mover on a placed stock landmark | PASS | 15, 16: Lincoln Center (110,152) moved to (56,13), original cells removed, cost 150 logged |
| 3 | saved city with LMSEL, LMLOCK, REWLOCK, lot_big (page row), LANGTWIN off | PASS | 17, 18: each "off" log line; stock list order, no tabs, Rewards 1 open row only, Meet list without the landmark petition; moved Lincoln Center and the obelisk in place |
| 3 | city with the 12x12, lot_big off | PASS (as designed) | 19: 12x12 on its 5x5 core (48,9)-(52,13), bare ground around, no crash (lmbig RESULTS 2) |
| 3 | mods page rows back on | PASS | 20, 21: page wrote `[env] SC3RESIZE_LMLOCK=1` and dropped the LOT switches; with `sc3resize.ini` `on=0`, LMLOCK came on from the row; tabs, locked rows, locked rewards, 12x12 whole |
| 4 | 20 min at speed 4, all on, both windows 10 times | PASS | `work\run4\soak.csv`: 1225 s, 2033 -> 2052, 20 openings all shown, game alive, private 171.2 -> 173.0 MB, no new fault line |
| 4 | handle count | not a fault | 926 -> 1056, rising only at window openings (flat with none). Release control (stage\release DLLs, same city, 5 openings): 893 -> 960, the same +12 per pair. Most likely the lab's Frida attach per opening (not isolated) |
| 5 | building suite, normal mode | PASS | 44 of 44, 1021 s (`work\suite.log`) |
| 5 | `sc3lang.py check` | PASS | 444 keys x 7, 0 missing / unknown / mismatches |
| 5 | `netpack.py selftest` | PASS | 0 failure(s), 47 checks, `--stock` = a hard-linked copy of stage\release without `mods\` (as lmlang ran it). A first run with no `--stock` took MAIN as the stock root, linked about 1 million files of the live workspace and failed U4 "tree unchanged" while other sessions wrote under MAIN: a setup error, stopped |

## Fault lines

Every run (9 with main's mods, 1 control) logged exactly one fault line, `VEH FAULT code=0xC0000096 at
SC3U.exe+0x84122` at start-up. The release control (stage\release DLLs) logs the same line. Nothing else in any mod log.

## Notes (not faults)

- The "Activar mods" page reads only `sc3mods.ini`: with LMLOCK on through `sc3resize.ini [lmlock] on=1`, the row
  "Destacados: por hitos" shows unticked (17). This is the page's documented behaviour (memory project-modtoggle).
- LMSEL, REWLOCK and LANGTWIN have no page row. They are off by env or ini only.

## Not covered here

- lmlang's later change (owner: "All 22 packages", uncommitted in dev\lmlang\wt after this base): 21 more packages get
  `lang_twin`. Not in this build. lmlang checked it in game in Spanish and English (its RESULTS 6.3); the release step
  after the stage\src reinstall is lmlang's before / after overlay comparison (2 new `langtwin\es` files, nothing else).

## Not run

- The stock game (no mods) on these saves: the `-Stock` control does not load unfocused (lmlock, lmbig), and focus is
  not allowed. Owner check lists in STATUS_lmlock.md and STATUS_lmbig.md cover it.
- Mover on a landmark that is placed but still locked.
- Other languages than Spanish in game, a real mouse.

## Game PIDs

20288, 20560, 21380, 14680, 15760, 10548, 6524, 16580, 7052 (`sc3dev run lmsmoke`), 15208 (release control, started
by this session). All stopped by PID.
