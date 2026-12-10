# mpunder: Avenue / Boulevard under a bridge in a multiplayer session (round 2026-12-11, item 8)

Known issue in the 12-10 post: "In a multiplayer session an avenue or boulevard drag under a bridge is refused as before.
A single road passes." Child stream mpunder, branch child/mpunder (from main cb040560, fast-forwarded to main 17a6d581 with panelcost before the final build), workspace `dev/mpunder`.

## Verdict

Fixed. In a session an Avenue or Boulevard dragged with the Road panel under a bridge is built exactly as in single
player, on every PC: same crossings, same avenue / boulevard twins, same one-way band, same cut / fill. A drag that single
player refuses is refused on the recording PC only, and nothing is sent. One drag = one session record = one undo entry.
No record change, so the protocol stays 2. An older sc3netmod.dll is refused at join, and the refusal names the file.

Checks on the final build (main 17a6d581 + this diff): single-player reference 6 of 6, then one run of session 44, reload 13, off switch 6, older build 3: 66 of 66.

Found on the way and fixed: in single player too, an Avenue whose dragged row (row 1) is red on every cell under the
deck (an Avenida at x 104 under the stock arch) showed "ok" in the panel but built nothing (section 2, cause 2).

## 1. Cause

| # | where | what |
|---|---|---|
| 1 | sc3netmod `sc3_under_row_ok` | The Road panel asks this export, at record time on the recording PC, whether a red row may pass under a deck. It returned 0 whenever `force_span_mp_off()` was true, which in a session means "not inside sc3mp's apply". So the panel kept the stock refusal. Reproduced with `SC3NETMOD_MPUNDER=0`: `No se puede: fila 2, celda 114,37 (regla de la calle)`. A single road ignores the red colour, so it passed |
| 2 | sc3netmod `avu_plan_rows` | All rows or nothing ran only inside the apply, never on the recording PC |
| 3 | sc3netmod `avu_rows_want` | The drop whose avenue / boulevard twins are installed was off in any session (`sc3mp_running()`) |

The transport was already in place. The netrows record (class 32, stream mpforce) carries every row's cells and
highlight codes, and `netrows_apply` calls `sc3_force_span_rows(nrows)` on every PC before row 1, which sets the row
count.

## 2. Fix

| file | change |
|---|---|
| sc3netmod_forcebridge.c | `avu_mp_ok()`: AVUNDER's checks may run outside a session, inside sc3mp's apply, or (new) at record time in a session that replays rows (MPFORCE on, sc3mp with the netrows group). `sc3_under_row_ok` uses it. `avu_rows_want` applies the twin drop preference in a session only inside the apply, where the row count comes from the record on every PC. At record time the dry plan takes no preference: pass 1 accepts every drop that pass 0 accepts, so its yes / no matches the apply's. Switch `SC3NETMOD_MPUNDER=0` restores the old rule |
| sc3netmod_forcerows.c | `avu_plan_rows` uses `avu_mp_ok()`: the recording PC plans dry before sending (a refusal shows there, nothing is sent), and every PC plans again at apply on that boundary's city |
| sc3resize_roadmenu.c (rdm_compute, AVUNDER row-1 block only; panelcost OK'd, it does not touch rdm_compute) | The stock compute's low byte is "a cell of the row is 0x23" [SIMNTWRK 0x1000488d tail]. The Apply builds only when it is 1. When AVUNDER repaints a dragged row that was red on every cell, it now sets that byte too. Before, single player and sessions said ok and built nothing |
| re/analysis/MP_COMMANDS.md | 8.1, how the rows replay |

Not changed: the record format, `MP_PROTO_VERSION` (2), sc3mp.dll, text tables (`sc3lang.py check`: 894 keys, 0 missing).

## 3. Test setup

- City `mpunder_lab.sc3`: Roadless Paradise (land 82) with a statues bridge along x at z 42 and a stock arch along x at
  z 55, both x 100..118, built with `av_lab.py bridge --base 82` and the bridge type test answer (3 = "Puente monumental
  con estatuas", 4 = "Arco (original)"). The file is in `dev/mpunder/tree/Cities` (gitignored).
- The positions where every row passes came from sc3netmod's own answer (`avu_probe.py rows`, read only). Statues:
  Avenida only at x 113/114, no Bulevar position (the columns alternate with single deck cells, owner call 1 of avunder).
  Arch: Avenida at 104/105, 107..109, 112/113, Bulevar at 107..109, 112..114.
- Every drag uses the real Road tool and Road panel with posted messages (`roadover_drive.py drag`, TAB for the width,
  never the real mouse / keyboard / foreground). Refusal dialogs are closed with a posted click.
- Driver `re/tools/sc3mp/mpunder_test.py` (sp / mp / reload / off / proto). Cell reader `re/tools/netmod/avu_probe.py
  cells`: every occupant of both boxes (statues x 106..118 z 34..50, arch x 100..118 z 47..63) and every vertex height,
  one Frida attach, reads only.
- Single-player reference (`sp`): the same drags in the same order in one game of the same city. The session is compared
  with it cell by cell and vertex by vertex.
- Two games on this PC (`mplan.LoopbackGame`, windowed, `-multi`), host A + guest B, test slot, only my PIDs stopped.

## 4. Session results (host A, guest B)

| # | case (mayor) | single player | session, both games |
|---|---|---|---|
| 1 | Avenida under statues, x 113/114, z 37..47 (A) | built: twins 39000 / 39001, one-way 21700 band, column at (112,42) trimmed 35700, crossing cell levelled 82..83 -> 82 | one netrows record, `2 of 2 rows built`, APPLY lines equal, every cell and vertex equal to each other and to single player, hash_bad 0 |
| 2 | Bulevar under statues, x 109..111 (B) | refused before row 1: `drag across a bridge column at (110,42)`, Engineer's Report "No se puede cruzar aquí: una columna del puente está en el camino" | refused on B only, at record time. No record sent, nothing applied on either game, cells unchanged and equal to single player |
| 3 | Bulevar under arch, x 107..109, z 50..60 (B) | built: twins 39732 / 39714 / 39693, median noses 20702, column (106,55) trimmed 35844 | `3 of 3 rows built`, equal on both games and to single player, hash_bad 0 |
| 4 | Avenida under arch, x 104/105 (A) (the row-1 red case) | built after the roadmenu fix: twins 39650 / 39651 | `2 of 2 rows built`, equal on both games and to single player |
| 5 | session paused: Avenida under arch, x 112/113 (B) | built: twins 39650 / 39651 | built on both while paused, equal to single player (139 cells, 9 twin cells) |
| 6 | Ctrl+Z (B, `undo` through the session) | | `undo by player 1: undid entry 1 of 1 (player 1 network rows, 1247 op(s), 76 cells, $200)` on both. Every cell and vertex height equal to before the drag on both games |
| 7 | redo (B) | | `redid entry 1 of 1` on both. Every cell and vertex equal to after the drag |
| 8 | resume, 20 days at speed 3, `saveat` on both | | last boundary hash equal (B32E3762DB74CE56), host hash_bad 0 (hash_ok 65), 9 / 9 commands applied, saves at day 64 byte-identical (198,386 bytes) |

Reload (`reload`): A loads A's save, B loads B's own save, then joins.

| check | result |
|---|---|
| each game loads its own save with the mods | `load: all 112 variant tiles restored` on both |
| cells after each own load | every cell and vertex of both boxes as when saved, on A and on B (9 twin cells each) |
| session from the reloaded city | cells equal on both and as saved. After 10 more days the boundary hash is equal (4858B735F778D75C), hash_bad 0 |

Older build and off switch:

| check | result |
|---|---|
| a peer whose sc3netmod.dll is the staged 12-10 build (AVUNDER without MPUNDER; fakepeer with that file's hash in its manifest) | refused: `SC3NETMOD.DLL differs from the host's (host 2026.12.10.0, SHA-256 3AD09DBC, yours 2026.12.10.0, SHA-256 df65da1a)` |
| `SC3NETMOD_MPUNDER=0` on both, case 1 | the panel refuses as in the known issue (`No se puede: fila 2, celda 114,37 (regla de la calle)`), nothing applied. Log: `avunder: multiplayer rows under a bridge off` |

The mismatch message shows the same file version for both builds (the VERSIONINFO date is the same). The hash differs
and the file is named, so the player knows which file to update.

## 5. What a session does now

- The recording PC's panel accepts a row under a deck exactly as single player does. The other PCs never see the panel.
  They replay the record.
- A drag that single player refuses (a column on a row, no art for the look, the ground out of reach, the slope rule) is
  refused on the recording PC with the same Engineer's Report, and nothing is sent.
- If the city changed between the record and its boundary (another mayor built there first), the apply plans again on
  every PC and refuses on every PC alike. Only the recording PC sees the reason (MPFORCE rule).
- Session undo / redo: one entry for the whole drag, crossings, twins, trimmed columns and the cut / fill included.

## 6. Not covered / limits

- One-piece avenue bridges, decorated looks other than statues, the long suspension and rail decks were not run in a
  session. They use the same code path (cells and the record's row count only).
- A 1024 map in a session: not run (no coordinate limit in the changed code).
- Traffic through the crossings: not measured (unchanged from avunder).
- Pictures are at zoom 2 and the crossings are small in them. Cell tables are the proof: `work/run/cells_*.json`.

## 7. Pictures (`owner_shots/`, JPEG 1400 px, local only, never commit)

| file | what |
|---|---|
| sp_avenue_statues, sp_boulevard_statues, sp_boulevard_arch, sp_avenue_arch, sp_avenue_arch_undo | the single-player reference after each case |
| mp_avenue_statues, mp_boulevard_statues, mp_boulevard_arch, mp_avenue_arch | host A and guest B side by side after each case |
| mp_after_redo | both games after the undo and the redo of the paused avenue |
| mp_reloaded_arch, mp_reloaded_statues | both games after each loaded its own save and the session started again |

## 8. Commands

```
pwsh re/scripts/sc3dev.ps1 build mpunder -Mods sc3netmod; pwsh re/scripts/sc3dev.ps1 build mpunder -Mods sc3resize
# single player reference: a game on mpunder_lab.sc3 with SC3RESIZE_ROADMENU_MODE=1, SC3RESIZE_FRAMEDUMP=<out>\dump_SP_
SC3_PID=<pid> SC3RESIZE_ROADMENU_MODE=1 py -3.12 re/tools/sc3mp/mpunder_test.py --tree dev/mpunder/tree --inst dev/mpunder/inst --out <out> --shots verify/mpunder/owner_shots sp
py -3.12 re/tools/sc3mp/mpunder_test.py ... mp        # then: reload, off
MPUNDER_OLD_NETMOD=<older sc3netmod.dll> py -3.12 re/tools/sc3mp/mpunder_test.py ... proto
```
Logs: `verify/mpunder/work/run/mpunder_*.log` and `*_console.txt` (paths scrubbed).
