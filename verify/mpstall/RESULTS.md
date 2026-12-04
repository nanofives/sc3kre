# mpstall: Europolis 1024 "stops at day +367" (2026-12-04)

Stream mpstall, round `re/sessions/ROUND_2026-12-03_multiplayer.md` Phase 4, from main 55145ab1.

## Verdict

**Not a hang and not a mod bug. It is the stock game-over: the mayor is fired for debt.** Europolis 1024 cannot pay
for itself. At the first year-end budget settlement its treasury drops from 364,671 to about -3.3 million. The stock
finance advisor then opens "¡Quedas despedido!" (Cargar Ciudad / Nueva Ciudad / Salir de SimCity 3000). That dialog is
modal, holds SimHiddenPause twice and parks the sim thread until the player answers. The timing harness never answers,
so the date stays at +367 and the frame rate stays at 60.

**Who hits it:**
- **A player:** yes, as normal gameplay. Any city, stock or modded, 256 or 1024, that ends a year deep in debt gets the
  same dialog (stock control below). A player sees it and chooses Load / New / Quit. Nothing waits silently.
- **Our lab and timing runs on Europolis 1024:** every run past day +365 (bench3, bench_ab, smooth1, and the plain runs
  here). Frankfurt (r5) did not show it because Frankfurt is solvent.
- **Europolis 256:** no. Same starting funds, it gains +198,793 at its year end and runs on (eu256, eu256b: PASSED).

Picture of the dialog at the stall (modded 1024 game, no Frida): `verify/mpstall/owner_shots/fired_dialog_1024_day367.png`
(+ `.jpg`), date 1/3/2101, population 28,535,088, treasury -§3,303,154.

## Evidence chain

1. **Plain game, no Frida, no twin** (`re/tools/mpstall/run_plain.sh`: sc3dev run with all mods, speed 4 by posted key,
   measured from outside with ReadProcessMemory): runs mods1, mods2, mods3, mods4 all stop at day +367 with clock pause
   count 3 = UI hold (city+0x144) 2 + throttle bracket (city+0x148) 1, user pause 0. Same signature as the twin runs.
2. **UI thread** (`re/tools/mpstall/threadpeek.py`, SuspendThread + Wow64GetThreadContext, no debugger): nested modal
   loop under SIMUI `0x10004077` (return `SIMUI+0x412d`), called from the message handler `0x100032ea` (return
   `+0x3456`), case `0x724a82db + 8` = message **`0x724a82e3`** -> vtable `0x100a2674` slot `+0x40`. `0x10004077` calls
   city `vt+0x21c` (SimHiddenPause) before the dialog and `vt+0x220` after it, and maps the 3 buttons to messages
   `0x635d7e4a` / `0xc35d7e35` / `0x635d7e57` `[CONFIRMED @ SIMUI 0x10004077]`.
3. **Sim thread** parked in SIMCITY `0x100015fb` (stack `SIMCITY+0x1976` inside `sc3_simcity_iterate_registry`): it
   sleeps while city `vt+0x228` is non-zero, which is the hidden pause the dialog holds `[CONFIRMED @ SIMCITY 0x100015fb]`.
4. **Who posts `0x724a82e3`** (text group `0x628d0c45`, id `0xce`): the finance advisor SIMADV `0x10005052` ->
   `0x10004e4d`, when its funds copy (+0xb4, int64) is at or under minus its +0x114 limit, and at load SIMCITY
   `0x10007a6d` / `0x10007b28` when funds are under -100,000 `[CONFIRMED @ SIMADV 0x10005052, SIMCITY 0x10007a6d]`.
   The exact advisor limit (+0x114) was not read: `[UNCERTAIN]`, it fired at -3,303,154 and did not fire at 364,671.
   No mod source patches SIMADV's advisor code, the SIMCITY debt checks or SIMUI `0x10004077` (grep of re/harness/src).
5. **The treasury.** Funds = budget layer +0x38 (`cISC3BudgetLayer::GetTotalFunds` SIMMISC `0x10005204`). SC3 books the
   whole year at the settlement in `sc3_budget_layer_tick` SIMMISC `0x10007d88` (month index 11: adds the R/C/I property
   tax totals at +0xf0/+0x178/+0x200 and the other income, subtracts departments and the other costs). So the funds sit
   at 364,671 all year and jump once:

| run | city | funds before | after the settlement | then |
|---|---|---:|---:|---|
| mods2 | Europolis 1024 | 364,671 | -3,303,154 | FIRED, day +367 |
| mods3 | Europolis 1024 | 364,671 | -3,281,667 | FIRED, day +367 |
| mods4 | Europolis 1024 | 364,671 | -3,289,551 | FIRED, day +367 |
| reload | E1024 settled (mods5 autosave, day +193) | 364,671 | -3,304,336 | FIRED |
| eu256b | Europolis 256 | 364,671 | 563,565 | PASSED +427 |
| funded | Europolis 1024 funded (50,000,000) | 50,000,000 | 46,344,736 | PASSED +433 |

6. **Why Europolis 1024 is in debt** (`re/tools/mpstall/budget_peek.py`, `tax_inputs.py`, read live):
   - Its budget section is a byte-for-byte copy of Europolis 256's (1981 bytes, funds 364,671 at offset 0 in both
     files). The 1024 city is a 4x4 copy of the 256 one, so its departments cost exactly 16.0x (647,879 against
     40,490 a month) but it starts with the 256 city's treasury.
   - Property tax `(rate x n / 100) x max(avg LV, 35) x factor` (SIMMISC `0x100090a7`, LAND_VALUE.md) with rates 4/4/4%:

| input | Europolis 256 | Europolis 1024 (settled) | ratio |
|---|---:|---:|---:|
| land value average | 132 | 118 | |
| n residential | 2,069,432 | 27,716,790 | 13.4x |
| n commercial | 1,044,713 | 4,778,978 | 4.6x |
| n industrial | 244,936 | 2,767,390 | 11.3x |
| R / C / I tax a month | 38,242 / 24,822 / 6,466 | 457,881 / 101,505 / 65,310 | 12.0x / 4.1x / 10.1x |

   - The 1024 monthly tax ramps up over the first 6 months after this save's first load (R 143k, 84k, 163k, 182k, 421k,
     449k...), then stays at 456k-491k. A reload of the settled autosave did not ramp again (reload run: 456k, 474k,
     478k, 489k, 491k), so the ramp belongs to this freshly tiled save, not to loading.
   - Even settled it loses money: over 5 months income +3.37M against costs +4.16M, about -158k a month.
   - Commercial supply at 4.6x for 16x the map is the largest gap. Not investigated further (see open items).

## Stock control

`Europolis debt.sc3` = Europolis 256 with funds -5,000,000 (`city_funds.py`), run with `sc3dev run -Stock` (no mods,
only the windowed test shim sc3winonly.dll): the same modal at load, UI thread under SIMUI `0x10004077` /
`0x10003456`, UI hold 2, clock pause 3 (stock_debt run). The stock game shows the same dialog; here it comes from the
load-time debt check instead of the year-end advisor.

## Fix

No game change. The game behaves as stock and the owner did not report a player problem, so per CHILD_PROTOCOL 5 there
is no new switch. What changes is the lab:

- **`re/tools/mpstall/city_funds.py`** reads or sets a save's treasury offline (the first int64 of section type
  `0xe11bcc69`, group `0xa11bcc54`, read first by SIMMISC `sc3_budget_layer_serialize` `0x10006fb0`). Writes a copy,
  never in place (base-tree cities are hard links). Proven: the game loads the edited 1024 save with funds 50,000,000 and
  runs to day +433 (funded run).
  ```
  py -3.12 re/tools/mpstall/city_funds.py "<tree>/Cities/Europolis 1024.sc3" --set 50000000 -o "<tree>/Cities/Europolis 1024 funded.sc3"
  ```
  At the measured -3.65M in the first year and about -1.9M a year settled, 50M lasts well past 10 game years.
- **Use `Europolis 1024 funded.sc3` for any 1024 run that must pass a year end** (timing, lockstep, mphash1024), or stay
  under +360 days as before. The funded save changes no other section, so two PCs loading it stay in lockstep like the
  original.
- `re/tools/mpstall/stall_run.py` now ends with verdict **FIRED** (not STALL) when the date stops with UI hold 2 and funds
  under -100,000, so a harness can tell this game-over from a real hang.

## Open items (not done, not asked)

- Why commercial supply on the 1024 copy is only 4.6x the 256 city's (C demand ceiling on a bigger map, see
  project-ports-demand-cap, or abandonment after load). It decides whether a real player's 1024 city earns less per
  area than a 256 one.
- The advisor's fire limit (+0x114 of the SIMADV finance object) was not read.

## Tools (all outside the game: ReadProcessMemory, posted input, no Frida)

| file | what |
|---|---|
| `re/tools/mpstall/run_plain.sh` | `run_plain.sh <name> <label> <city> <days> [-Stock]`: sc3dev run + stall_run, kills its own PID unless the run stopped |
| `re/tools/mpstall/stall_run.py` | day / clock pause / holds / funds / budget / busiest threads every 5 s; verdict PASSED / STALL / FIRED / TIMEOUT |
| `re/tools/mpstall/threadpeek.py` | per-thread EIP + stack return addresses (module+offset) of a running game, no debugger |
| `re/tools/mpstall/budget_peek.py` | the budget layer's year-to-date income and cost fields |
| `re/tools/mpstall/tax_inputs.py` | the property tax inputs (land value average, n R/C/I, rates, factors, floor) |
| `re/tools/mpstall/city_funds.py` | read / set a save's treasury |

Reproduce (from MAIN, one game at a time per 1024 run):
```
PROYECTOS_TEST_MEM_GB=6 test-slot bash dev/<name>/wt/re/tools/mpstall/run_plain.sh <name> mods1 "Europolis 1024.sc3" 420        # FIRED at +367
PROYECTOS_TEST_MEM_GB=6 test-slot bash dev/<name>/wt/re/tools/mpstall/run_plain.sh <name> funded "Europolis 1024 funded.sc3" 430 # PASSED
STALL_ARGS="--play-at 519,563" test-slot bash dev/<name>/wt/re/tools/mpstall/run_plain.sh <name> stock_debt "Europolis debt.sc3" 400 -Stock
```
Run folders (logs gitignored): verify/mpstall/{mods1..5, reload, eu256, eu256b, eu256c, funded, stock_debt}.
