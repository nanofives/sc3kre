# mpactions: results (2026-12-05)

Stream mpactions, round `re/sessions/ROUND_2026-12-03_multiplayer.md` Phase 7. Workspace `dev/mpactions` (branch
`child/mpactions`). Code: `re/harness/src/sc3mp_cmd.c` (+ `sc3mp_fb.c`, `sc3mp_turn.c`, `sc3mp_int.h`,
`sc3netmod_stylepick.c`), chat lines in the 7 `re/harness/lang/*.txt`. Test: `re/tools/sc3mp/mpactions_test.py actions`.
Layouts and the per-action notes: `re/analysis/MP_COMMANDS.md` sections 4 and 7.

## Test

Two games on Frankfurt (host A "Ana", guest B "Beto"), windowed, every action through the game's own commit call, a
tool's Apply, posted input (On-ramp tool hover + click, terrain drags) or the exe's own command body (fire). Script 1:
days 1..28 running, then a pause; while paused, 8 more river drags (alternating A / B), the on-ramp, a petition answered
by both mayors; resume; script 2 to day 60 (raise drag, fire from B). Then save at day 60 on both and compare.

Run 6 (`actions_run6.log`, 2026-12-05 15:05-15:07): **PASS**, repeated on the final build as run 7 (PASS).

| check | result |
|---|---|
| boundary hashes | equal at all 61 boundaries the host compared (hash_bad 0), last F2D621FC55F6D02E on both |
| saves at day 60 | equal |
| APPLY lines | 32 / 32, equal entry for entry |
| props, land use 0..255, sample cells, petition queue + funds | equal |

## Per action

| action | record | proof (run 6, the same line in both games) |
|---|---|---|
| Airport zone | `zone` 1, type 14 | `zone 14 [232,108..237,113] ret 1 cost 18000` |
| Seaport zone | `zone` 1, type 15 (from B) | `zone 15 [219,219..222,222] ret 1 cost 4000` |
| Landfill zone | `zone` 1, type 17 | `zone 17 [143,13..148,18] ret 1 cost 1550` |
| Subway station | `building` 4, kind 3 (from B) | `building 207EDC0E:0000057E:000000E9 at 234,122 kind 3 ret 1 cost 500`. The mpcmds p9 refusal was the spot (a zoned industrial cell), not the class |
| 4-piece plop (Theme Park) | `multi` 30: coord, 4 keys, free | `4-piece plop 207EDC0E:0000057E at 245,136 pieces 1F5D 1F5E 1F5F 1F60 free 0 ret 1 cost 125000`. Military Base / University use the same slot with their keys (SIMGEOM 0x1000a896), not run |
| On-ramp | `ramp` 31: 3 points + cost word | `on-ramp (119,96) (118,96) (120,96) cost in 0 out 225 ret 1` (Frankfurt's interchange; the tool's own hover + click, posted) |
| Highway | `net` 3, net 4 | two rows, `net 4, 15 cells, ret 1` each |
| Bridge | `net` 3 with asks | 2 of 10 river drags built: `net 1, 18 cells, ret 1, 1 question(s)` and `net 1, 17 cells, ret 1, 1 question(s)`. The other 8: `ret 0, 2 question(s)` (0x28b then 0x285) on both PCs, the approach-cell refusal of FUN_1000122a |
| City name | `cityname` 29, field 0 (from B) | `city name = "Neustadt am Main" (16 chars)` |
| Mayor name | `cityname` 29, field 2 | `mayor = "Ana Maria" (9 chars)` |
| Building style | `scheme` 28 (from B) | `scheme landscape 00000000 flora 39EDF62B set E523F3FB progress 1 mix 0 ret 1 (STYLEPICK: as the dialog)` |
| Level | `stroke` 27, tool class 9 | `stroke level 1 step(s) from (251,115): 1 done ... height 65 read at (251,115)` (the height is read at apply from the live ground at the press vertex) |
| Water | `stroke` 27, tool class 8 (from B) | 3 water strokes, 2 steps done and 2 refused by the ground, the same in both |
| Raise (regression of mpfeedback) | `stroke` 27, tool class 6 | `stroke raise 2 step(s) ... 2 done` twice |
| Petition | `petition` 18, applied only while open | both mayors answered petition 193 (open, lifetime 1) in the same pause: `petition 193 answer 1 ret 1`, then `petition 193 answer 1: not open any more (answered or expired): refused` |
| Disaster from the guest | `msg` 21 (from B) | `message 0x6373D4E2 1646058035 0 0 (sent now: ok, mode 1)` = fire (0x621CDA33), lockstep, applied at the same boundary on both |
| Cheat code | none: refused in a session | B: `cheat code 0x62E8630B refused: a multiplayer session is running` + the chat line, through the game's own cheat manager (vtable 0x004D7900 slot 0x28, stock 0x0046AC27 before the hook); no cheat in the APPLY list |

## Findings on the way

- **Bridge refusals are the ground, not the session.** In both games the same 8 drags got the cost question (0x28b,
  answered yes) and then 0x285 and built nothing. FUN_1000122a validates the approach cells around the water run
  (sc3_ntwrk_validate_tile_placement 0x1000986f) after the cost question; any failure asks 0x285 and returns 0.
- **The On-ramp tool needs a two-lane highway.** A single-row highway (one direct net 4 commit) gives no selection: the
  hover found nothing and FUN_1000abde was never called. With two direct commits (rows 3 and 4, both `ret 1`) the
  occupant read at (113,4) still came back empty while (112,4) and (114,4) read highway, so the test aimed the strip at
  row 4 and found nothing `[UNCERTAIN: why (113,4) reads empty]`. Frankfurt's own interchange gave a selection at once,
  at the spot the netramp stream used.
- **The disaster menu's command is the exe's cSC3Cmd*::Execute.** cSC3CmdFactory::CreateCommand (0x00411523) makes
  cSC3CmdFireDisaster for 0xc26ce54d. Its Execute (0x00411ed8) ignores `this` and posts {0x6373D4E2, 0x621CDA33, 0, 0}
  through MessagePost, which the msg hook records. Posting 0xc26ce54d as a tool menu command (message 0x025F0A91) does
  nothing: that path is for SIMSPR tool menus.
- **Petition records.** The petitioner manager vt+0x1c fills a struct of 0x44+ bytes (FUN_10023539). Calling it with a
  4-byte out smashed the stack (run 2). The queue walk (mgr+0x28, sentinel **(queue+4), node {next, prev, rec}) is what
  the apply uses now.
- **Raising a petition by hand crashes.** FUN_100208ac(mgr, 215, 0, 1, 0, 6), test-only, crashed both games when the
  petition was answered (inside the 215 handler). Not used; the test answers a petition the city already had.
- **Cheat vtable.** The first build hooked 0x0042c98e + 0x28, which is inside .text
  (cSC3WinGraphicsViewer::update_list_of_album_directories 0x0042c790): it overwrote 4 code bytes, and the test line read
  the same address, so runs 3-5 proved nothing about cheats. Fixed to the .rdata vtable 0x004d7900 (PE scan: slots 0x28 /
  0x2c / 0x30 = 0x0046ac27 / 0x0046ac89 / 0x0046adbe); run 6 reaches it through the manager object the cheat dialog uses.

## Runs

| run | result | what changed after it |
|---|---|---|
| 1 | crash at the petition step (test-only petraise of id 215) | petraise removed |
| 2 | crash: petq called vt+0x1c with a DWORD out | queue walk |
| 3 | FAIL: level (clobbered by a raise drag still running), on-ramp (no selection), fire (wrong path) | site, order, execmd |
| 4 | FAIL: level refused by the tool on the raised cell | level before raise |
| 5 | PASS (cheat hook still at the wrong address) | cheat vtable fixed |
| 6 | **PASS** | the test-only `petraise` line removed from the source |
| 7 | **PASS** on the final build (`actions_run7.log`: 61 boundaries equal, last D9DBAFFF4D6FDE34, saves equal, 32 / 32 APPLY lines) | |

Regressions on the final build (`regress/`):

| test | result |
|---|---|
| `mpmodcmd_test.py modcmd` (with `verify/mpmodcmd/zz_mpmodcmd_test.txt` in the tree's netmod tables, as its RESULTS says) | PASS, 0 FAIL: saves equal at 60, template `1 "mpmodcmd_test/rot4 placed"` on both. A first run without the template file failed only that line (`modcmd_notemplate.log`: no templates loaded, not a code change) |
| `mpturn_test.py two60` | PASS: saves equal at 60, last hash 980D289C897DF184 on both |

Reproduce:

```
cd dev/mpactions/wt
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpactions_test.py --tree ../tree --inst ../inst --out ../../../verify/mpactions actions'
```

Saves (.sc3) and frame files were deleted after the comparison.
