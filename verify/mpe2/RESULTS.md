# mpe2: multiplayer experiments E2 (two PCs) and E3 (replayed tool command), round 2026-12-02

Plan: re/analysis/MULTIPLAYER_PLAN.md (3.5, 5). E1 results: verify/mpe1/RESULTS.md. Protocol for E2:
verify/mpe2/PROTOCOL.md. Driver re/tools/mpe1/twin.py + twin.js (extended), E3 agent re/tools/mpe2/e3.js, PA side
re/tools/mpe2/{mktree.py, mkbundle.py, run_pa.ps1}. Every run: stock game (`SC3MODS_LIST=sc3winonly.dll`), windowed,
`Frankfurt, Germany.sc3`, every `cRZRandom::Seed` pinned, disasters off, speed 3, `--fix-b8`, games spawned by Frida,
under the test slot, only spawned PIDs killed. No BMP dumps were made.

## Verdict

| experiment | games | result |
|---|---|---|
| E2 LIVING-PC (Ryzen 7 5800X) | 2 | A = B at +60 and +365 |
| E2 MARIANO-PA (Core Ultra 9 285K), OS scheduling | 2 | A = B, and = LIVING at +60 and +365 |
| E2 MARIANO-PA, every game thread on the 16 E-cores only | 2 | A = B, and = LIVING at +60 and +365 |
| E3a: zone + road + bulldoze through the tools at day +10, same script in both games | 2 | A = B at +11 and +60, write journals equal (135 entries) |
| E3b: the same action recorded in A as (tool, settings, cells), B gets only the record | 2 | A = B at +11 and +60, journals equal, and = E3a |

**All six E2 games wrote the same two files**: +60 = 690,953 bytes, SHA-256
`a58b5fc022516ff373221e7ead1e71f4995da3b44629ad1d5a6fa7e516d64c7a`; +365 = 689,801 bytes,
`b0bd3bfca95abafdc478ba5a8704c039914b29e34775a0b60f4c529a92b61c22` (hashed here from the pulled files). The +60 file
is also byte-identical to E1's `verify/mpe1/run2_pin/A/twin.sc3` (2026-12-02). So there is no difference to explain:
on these two PCs, AMD vs Intel, hybrid vs not, E-cores only or not, the pinned stock sim gives the same saves over 365
days. **E3: a tool action applied on a held clock and a drained sim queue gives the same city in both games, and a
record of what reached the tools (tool class, zone type, rect, road cells, net type, cost) is enough to reproduce it
byte for byte in another game.**

## E2: what was the same and what was not

Same on both PCs (measured, `host.json` per run, SHA-256 of every module the game had loaded):
- every game binary (SC3U.exe, 26 game DLLs, MSVCP60, MSVCIRT, the loader, sc3winonly), and the whole tree
  (3,700 files; PA tree built by mktree.py, 0 mismatches, `e2_pa/mktree.out`)
- the C runtime the game actually runs: `C:\WINDOWS\SysWOW64\msvcrt.dll` `ee42755429a48f91...` (a KnownDLL, so not
  `Apps\MSVCRT.DLL`), plus ucrtbase, msvcp_win, DDRAW, GDI32 and the NVIDIA user-mode driver `nvd3dum.dll`
- Windows version string 10.0.26300, user LCID 0x0c0a, no `SimCity 3000 Unlimited` registry key in either hive
- FPU state at every read (`agent.log` `FPU` lines): x87 control word `0x27f` (53-bit precision, round to nearest,
  all exceptions masked) on the sim (clock) thread and the game thread; MXCSR `0x1f80` / `0x1fa0`, which differ only
  in the sticky precision flag (bit 5, status), in the same pattern on both PCs

Different:
- CPU: AMD Ryzen 7 5800X, 16 logical CPUs, one EfficiencyClass, vs Intel Core Ultra 9 285K, 24 logical CPUs, 8 of
  class 1 (P) and 16 of class 0 (E). The E-core run set the process affinity to `0x3fc3fc` (the 16 class-0 CPUs) before
  each game ran (`e2_pa_ecores.out`: "affinity pid ... mask 0x3fc3fc ok", both games)
- 33 system DLLs have different builds of the same Windows version (kernel32, kernelbase, ntdll, user32, winmm, gdi32full,
  combase, ole32, shell32, ws2_32 and others, list in `host.json`); PA also loaded apphelp.dll and oleacc.dll

Where x87 could still differ (static scan of the shipped binaries, not runtime): the CRT math the game imports
(`sin`, `cos`, `tan`, `atan2`, `acos`, `log`, `sqrt`, imported by SC3U, SIMBABLD, SIMDIRT, SIMDSTR, SIMMISC, SIMSPR,
SIMUI, STRTSIM, SIMSERV, SIMUTIL, SCENARIO; no module imports `pow` or `exp`) goes to the same msvcrt.dll on both PCs. Inline x87 transcendentals exist only in STRTSIM
(`fsin` 11, `fcos` 11, `fpatan` 9) and `fsqrt` in STRTSIM (10) and SIMDIRT (1). Whether those run in a sim pass was
not measured `[UNCERTAIN]`; this run shows their results, if they ran, did not differ between the two CPUs.

Not covered by E2: a different msvcrt.dll (another Windows release), disasters (E1 finding 3: earthquakes diverge on
one PC already), mods (E1: `traffic_mt` must be 0), and E1 finding 1 (the petition ticker id depends on wall time; it
did not show in any of the six games, which does not prove it cannot).

Bundle history (PROTOCOL.md 1.2): the first PA attempt stopped at the tree step because PA's install is an older LAN
update (7 `Apps/sc3lang/*.txt` and 38 other files). Bundle v2 carried those 45 files. A CreateFileA/W trace of a stock
run (`files_opened_stock.txt`) shows the stock game opens only `Apps\Res\**`, `Apps\Sys\` (`SYS.PAK`,
`sc3netmap.ini`, `sc3netmapoverload.ini`, `tickeradvertisements.html`), the three cfg/ini files and the save. The
SYS.PAK that differed on PA was the netmod overlay copy under `mods\`, which the stock game does not open.

## E3: replayed tool command

Action (`e3/action.json`), at day +10 inside a clock hold, after the sim queue was empty and idle for 2 ticks (E1's
drain rule), in this order:
1. **zone** Res Low: post menu command `{0x025F0A91, 0x10003101}` (MenuItem.INI), wait until the city view installs
   the tool (`SwitchHandler` SIMSPR 0x10048a2d, vtable SIMRCI 0x1004c06c), clear its flags +0x38..+0x3a as its
   mouse-up does (SIMRCI FUN_1003f5c8 at 0x1003f7ca), call its Apply vt+0x48 0x1000b7d0 with rect cells
   (166,5)-(171,9). Apply did CanZone, SimHiddenPause, PlaceZone, SimHiddenUnpause itself: cost 300, 30 zone cells.
2. **road**: network manager vt+0xf0 FUN_10014a23 (the call the road tool's drag makes; manager = city vt+0x140,
   vtable SIMNTWRK 0x1002c7bc) with net 1 and cells (166..171, 10), the cells marked in the drag highlighter as
   nb_drive.py does. Built: the cells became network pieces, returned box (161,5)-(175,14).
3. **bulldoze**: menu command `0x10002006`, bulldozer tool vtable SIMGEOM 0x10029458, Apply 0x10008ee8 with rect
   (167,12)-(169,14): cost 80, 37 occupants removed and 35 inserted (the retiled neighbours).

Write journal (e3.js): every occupant Insert / Remove (SIMGEOM 0x1000df50 / 0x1000e2c0, class, cell rect, resource
key), zone cell writes (SIMRCI 0x10032a96), budget Withdraw / Deposit (SIMMISC 0x10008946 / 0x100089a8) from the first
step until the +11 stop. 135 entries, all on the game thread: 60 zone cell writes, 37 removes, 35 inserts, 3
withdrawals. None from the sim thread in that day.

| run | +11 save | +60 save | journal |
|---|---|---|---|
| E3a A, B (script in both) | `93cb0ac3cddbbc2b...` both | `5ee0950cf1734dff...` both | equal, 135 |
| E3b A (script, recorder on), B (record only) | `93cb0ac3cddbbc2b...` both | `5ee0950cf1734dff...` both | equal, 135, = E3a |

The action is real: E3a's +60 save differs from the no-action E2 +60 save in 21 of 60 sections (382,410 bytes).

E3b's record (`e3/e3b_replay/record.json`) was captured by hooks in game A at the tools' own entry points, not taken
from the script: zone Apply received `{tool vtable SIMRCI+0x4c06c, zone type +0x124 = 1, rect6 (42496,1280,-,43776,
2304,-)}` (8.8 fixed point), vt+0xf0 received `{net 1, cost 60, cells (166..171,10,0)}`, bulldozer Apply received
`{rect6 (42752,3072,-,43264,3584,-)}`. B turned that into steps (zone type 1 -> command 0x10003101) and applied them
through the same tools 25 s of wall time later than A.

Found on the way (cost a run each):
- **Calls made from inside a Frida Interceptor callback do not trigger other Interceptor hooks on that thread.** The
  first E3 runs called the tools from the PeekMessage hook's onLeave: the zone and the bulldoze happened, the journal
  and recorder hooks saw nothing (0 hits). e3.js now arms a thread timer (`SetTimer(NULL, ...)` on the game thread)
  and runs the steps in its NativeCallback, which the game's own message loop dispatches outside any hook.
- The zone tool's Apply keeps a refusal from the hover preview: flags +0x38..+0x3a are only cleared by the mouse-up
  (FUN_1003f5c8) before it calls Apply. A direct Apply on a fresh tool came back refused until the driver cleared them.
- city vt+0x14c can return the zone layer's primary (vtable 0x1004d274, interface at +0x10) or the interface
  (0x1004d1e0) itself (zonedemo_probe.py handles both); using +0x10 on the interface faulted.
- Most empty-looking land in Frankfurt fails CanZone per cell (slopes): pick cells from a CanZone map
  (`e3/canzone_map.txt`, 15,524 of 65,536 cells pass), not from occupancy (`e3/probe_map.txt`).

## What this means for option E (lockstep)

- E2 removes the open "two different PCs" question for the normal sim on these two machines: same binaries, same
  msvcrt.dll, pinned seeds give byte-identical saves at +365 across AMD / Intel and P / E cores.
- E3 shows the command format a lockstep build needs: (tool class, tool settings, cells / rect) applied at a day
  boundary with the clock held and the queue drained reproduces the action exactly. For zones and the bulldozer the
  record is the Apply arguments, for networks the vt+0xf0 arguments (net, cost, cells).
- Still required (from E1): `traffic_mt=0`, mask or fix the ticker id and obj+0xb8, disasters host-only plus resync.
- Next checks worth running before a v1: a PC with another Windows release (different msvcrt.dll), and E3 with the
  action applied without the drain (to show the rule is needed, not only sufficient).

## Files

`e2_living/` (LIVING run), `e2_pa/` (pulled from MARIANO-PA: `e2_pa_default/`, `e2_pa_ecores/`, `compare.txt`,
`mktree.out`), `e3/` (`action.json`, `e3a_script/`, `e3b_replay/` with `record.json`, `probe_map.txt`,
`canzone_map.txt`), `files_opened_stock.txt`, `PROTOCOL.md`. Saves (`*.sc3`) stay out of git.

Reproduce:
```
test-slot bash -c 'py -3.12 re/tools/mpe1/twin.py --tree dev/<n>/tree --inst dev/<n>/inst --city "Frankfurt, Germany.sc3" \
   --out verify/<n>/e2 --days 60,365 --disasters 0 --pin --fix-b8 --games 2'          # E2, one PC (bundle for the other)
test-slot bash -c 'py -3.12 re/tools/mpe1/twin.py ... --days 11,60 --actions verify/mpe2/e3/action.json [--replay]'  # E3
py -3.12 re/tools/mpe1/cmpsec.py A.sc3 B.sc3
```
