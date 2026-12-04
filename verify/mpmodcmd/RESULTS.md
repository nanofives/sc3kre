# mpmodcmd: our mods' actions as session commands (round 2026-12-03 multiplayer, owner order item 2)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpmodcmd. Base main 727b65a9. Code: sc3mp_cmd.c (record tails,
mod-command gate, applies, test driver), sc3mp_mod.h (new, shared by the mods), sc3resize_mpcmd.c (new) plus small gates in
sc3resize.c, sc3resize_rotplace.c, sc3resize_saltfix.c, sc3resize_restore.c, sc3landfill.c, sc3restore.c, sc3undo.c,
sc3netmod_tmpl.c. Record layouts: re/analysis/MP_COMMANDS.md section 5. Harness: re/tools/sc3mp/mpmodcmd_test.py.
Every run: two real games on LIVING-PC, host + guest through the real session (127.0.0.1), Frankfurt, all 12 mods,
SC3MODS_LOCKSTEP=1, SC3RESIZE_CIVDLG=0, windowed, one test slot, only our PIDs stopped. Saves compared with
re/tools/mpe1/cmpsec.py, then deleted (not for git). Transcripts in this folder.

## Verdict

**Every mod action listed in MP_COMMANDS 3.4 now runs as a session command: made by one mayor through the mod's own path,
recorded, swallowed, applied by sc3mp at the boundary on both games. Two full runs of `modcmd` PASS: 61 of 61 boundary
hashes equal, saves at day 60 byte-identical (711,293 and 710,968 bytes), the APPLY lines of both games equal entry for
entry (14 and 15), and every touched cell reads the same in both games.**

| action (mayor) | record | proof (modcmd.log, run 2) |
|---|---|---|
| TAB rotation, 1 press (A) | `building` + tail: tool context, rotation 1 | applied `at 131,7 ret 1 (tool: rotation 1)` on both; the police station read rotation 1 on both, then moved (below) |
| TAB rotation, 2 presses (B) | `building` + tail: rotation 2 | `at 131,11 ret 1 (tool: rotation 2)`; cell (131,11) rotation 2 on both |
| PLOPOVER: park over a zoned house (A) | `building` + tail: build over zones | `at 100,76 ret 1 cost 105`; cell (100,76) type 3700 house -> 14311 park on both |
| ZONEDEMO: industrial zone over a residential building (B) | `zone` + tail: from the zone tool, build over zones | `zone 9 [100,95..101,96] ret 1 (tool, build over zones)`; the 2x2 house is gone, the cells are zone 9 and by day 60 an industrial building (type 8100) stands at (100,95) in both |
| ROADOVER: road over 3 zoned buildings (A) | `net` + tail: build over zones | `net 1, 3 cells, ret 1`; (100,108) type 5100 -> 16000 road on both |
| Mover: B moves A's rotated police station | `building` + tail: Mover, the moved building's cells / type / key, price %, clearing switch | `at 134,11 ret 1 cost 300 (tool: rotation 1, Mover)`; (131,7) empty, (134,11) police station rotation 1 on both |
| netmod template (A) | `tmpl` 25: index, rotation, anchor, name hash | `template 0 rot 0 at (140,20): 1 placed` on both; the 2x2 cells read the same |
| Restore, "Restaurar" (B) | `restore` 23 op 1 | `restore op 1 at (252,32) type 12116: 1` (nuclear plant, $19,964) on both |
| Rebuild, "Reconstruir" (B) | `restore` 23 op 3 | the plant was set 2 months past its lifespan in both games while paused (test setup), died, and B's rebuild applied `op 3 ... 1 "Rebuilt for $50,000"` on both |
| Salt-water recompute (A) | `salt` 24 | `salt water recomputed: 0 salt cells` on both. Frankfurt has no sea, so this proves the path, not a change |
| Landfill "Vaciar" (A, while paused) | `landfill` 22 | Frankfurt's landfills hold no fill: a test poke set 300 units on one cell in both games while paused, then A's empty applied as a sub-turn `landfill empty at (223,0): 1 "30 tons for $2"` on both |
| Undo (A) / Redo (B) | none (refused) | `CMD> undo refused` / `redo refused` logged, chat line shown, city unchanged (decision below) |
| Bridge / tunnel questions | none (answered at apply) | the road over the Main asked 0x28B (cost 500) and 0x285 on both games, both answered yes without a prompt. That drag still built nothing (ret 0 on both), as in mpcmds p10: the answer path is proven, a built bridge is not |

Regression (mpturn_test.py two60, regress_*/two60.log): stock + sc3mp PASS (14 of 14 commands, 61 of 61, saves
identical); all mods PASS with **14 of 14 commands** (was 7 of 14, below), saves identical.

## Why the mod actions needed this (what a session did before)

- PLOPOVER, the Mover and ROTPLACE act only when the building layer call comes from a building tool (sc3resize rl_tool:
  key pointer - 0x108 is a tool). sc3mp swallowed the tool's Place and applied the record by calling SIMGEOM 0x10006ba6
  with its own key array, so at apply: a park over a house was refused (stock site check), a TAB rotation came out 0, and
  a Mover placement came out as a free copy with the original left standing (no context = not a move).
- ZONEDEMO acts only when PlaceZone's return address is in the zone tool (SIMRCI 0x1000b7d0..0x1000b9d2); at apply it
  was sc3mp's, so the zone skipped the building cells.
- ROADOVER sits on the manager's vt+0xf0 slot; sc3mp applied nets through SIMNTWRK 0x10014a23 directly, past it.
- REBUILD calls the layer's stock slots directly (g_rl_orig), so sc3mp never saw it: it ran on one PC only.
- Landfill, restore, salt and templates call no recorded commit at all: they ran on one PC only (desync).
- Stock on-ramps (manager vt+0xac): not a recorded class, ran on one PC only. Now refused in a session with a chat line,
  like the 4-piece plops; a netmod template on the same slot goes through and records itself.

## Undo / redo in a session: decided local-and-blocked, with the evidence

Evidence (`undo` test, same steps with two builds; undo_main/undo.log = sc3undo.dll from main 727b65a9, undo.log = this
stream's): both mayors in a session, B pauses (both held at the same boundary), A builds a park with the game's tool while
paused (applied as a sub-turn on both), A presses undo.

| build | sc3undo.log on A | park at (140,30) after undo | hashes / saves |
|---|---|---|---|
| main (undo left local) | `UNDO> nothing to undo` | still there on both | 21 of 21 equal, saves identical |
| mpmodcmd | `UNDO> refused: a multiplayer session is running` + chat line | still there on both | 21 of 21 equal, saves identical |

Why the journal is empty: sc3undo journals the writes made while a tool's Apply runs (tool_apply scope, paused only). In a
session that Apply's commit is swallowed (no writes), and the command is applied later from sc3mp, outside any tool scope.
So local undo can never undo a session action; it only looked like it worked (the player pressed Ctrl+Z and nothing
happened). Left local it is also a desync risk: a sub-turn applied while a terrain press scope is open (press_down ..
press_up) would be journaled on that PC only, and its undo would change that PC only (not run, read from sc3undo.c).
Decision: v1 refuses undo / redo while a session runs, says so, and journals nothing (scope_open returns 0).

Undo as a command (for the owner, not picked here). Any of them needs sc3undo to journal at sc3mp's apply (a scope around
each applied record, tagged with the mayor who made it) so every PC holds the same journal, and an UNDO record (class 26
reserved) applied at a boundary. sc3undo works only while paused and clears its journal on unpause, because a replay
against a city the sim has changed since is not safe; the same limit would hold in a session.
1. Shared stack: any mayor undoes the last action made by anyone (sc3undo's model, one history).
2. Own actions only: each mayor undoes their own last action, skipping others' later ones; needs a rule for actions that
   depend on it (B's road on A's zone).
3. Host only: only the host can undo (any action).
4. Stay blocked (current).

## The all-mods test driver (mpturn known limit 1): fixed

Cause: with all mods, the posted menu command DID install the tool (vtable SIMRCI+0x4c06c in the failing run), but
sc3undo replaces the Apply slot (vt+0x48) of every tool vtable in memory (tool_apply), so the driver's check "live Apply ==
SIMRCI+0xb7d0" never matched and it gave up after 10 s. Fix (sc3mp_cmd.c tool_is): compare against the slot as the DLL
file holds it (pe_file_dword: the vtable slot read from the PE on disk, at the file's ImageBase). Logged once per vtable:
`TEST> tool vtable 0x03ABC06C: live Apply slot is 0x5E092100 (wrapped), the file's is the stock Apply +0xB7D0`.
mpturn_test.py all mods: 14 of 14 commands applied (was 7).

Also found: `sc3dev build` does not build sc3winonly.dll, and a `--mods "sc3winonly.dll;sc3mp.dll"` run against an inst
without it started both games WITHOUT the windowed-only DLL (21:28, one regress_stock attempt, 7 of 14 commands, the tool
lines saw no city view). mpturn_test.py now refuses a --mods list naming a DLL missing from --inst. Build it with
`build_mod.ps1 -Mod sc3winonly -Src re\harness\src -Out <inst>`.

## Not covered / open

- A built bridge in a session: not shown (the driver's straight drag over the Main asks both questions and builds
  nothing, ret 0 on both, also with yes). The tool's own bridge drag needs the real cursor.
- Salt recompute on a city with sea: not run (Frankfurt has none). The apply is the same function the mods page calls.
- Landfill on real garbage: fill was poked (test setup); the empty itself is the stock path.
- Stock on-ramps and 4-piece plops stay refused in a session (no record class yet).
- Needs owner check (real cursor / keyboard, rule: no real mouse in tests): TAB from the keyboard while placing in a
  session, the "?" dialog's Mover / Vaciar / Restaurar / Reconstruir buttons in a session (the test driver calls the
  functions those buttons call; sc3resize_test_move skips the dialog and the reward / landmark filter), how the
  "En cola: proximo turno" line looks on each dialog.
- Mover pending on the applying PC: handled (set aside and put back, sc3resize_mp_begin / _end), not exercised by a run.

## Reproduce

```
cd dev/mpmodcmd/wt
cp ../../../verify/mpmodcmd/zz_mpmodcmd_test.txt ../tree/mods/netmod/tables/    # the test template (stock road T pieces)
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpmodcmd_test.py --tree ../tree --inst ../inst --out ../../../verify/mpmodcmd modcmd undo'
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst --out <out> --env SC3RESIZE_CIVDLG=0 two60'
```
New test lines (sc3mp_ctl_<pid>.txt, sc3mp_cmd.c cmd_test_ctl): rottool, move, landfill, lfpoke, restore, lifeleft,
rebuild, salt, tmpl, undo, redo, findzoned, occ.
