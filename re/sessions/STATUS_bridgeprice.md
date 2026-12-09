# STATUS bridgeprice (round 2026-12-09)

Owner, 2026-12-09: "los puentes con mayor cantidad de estructura deberían ser más caros". Branch child/bridgeprice (from main
22cdd616), workspace `dev\bridgeprice\{wt,tree,inst}`.

## goal
Each bridge type costs the stock per-cell price times a factor measured from its art (more structure, more expensive):
in the "Puente" chooser rows, the stock question, the amount charged, avenue rows, forced spans. Off switch to the stock
price. Same charge on every PC in a session.

## verdict + deciding RVA
DONE, merge-ready. SIMNTWRK 2.0.949 (disassembly):
- price: FUN_1000122a 0x100014b8..0x100014d0 `budget(mgr+0x38) vt+0x54 GetCost(0x3e82) x L` -> `[ebp-0x94]` (local_98);
  funds test 0x100014d6 (vt+0x10 GetTotalFunds vs EDI); question 0x100014fc vt+0x140(0x28b, price); no funds 0x2e0.
- returned: 0x1000266a `*param_6 = [ebp-0x94]` when the span was laid.
- charged: caller FUN_10014a23: 0x10014dce..0x10014dda `[ebp-0x5c] = [ebp+0x20] (bridge price) + [ebp+0x14] (drag cost)`,
  0x100151b4..0x100151bc `budget vt+0x14 WithdrawFunds([ebp-0x5c])`.
- maintenance: none per bridge. SimTransit 0x10008e63 (Linux name RecalculateBudgetRoad) = mgr vt+0xc4 (NumRoadOccs,
  mgr+0x10, counted by SIMNTWRK FUN_10013a2a on type bit 0x8000) x OptimalMonthlyFundingCostPerRoad + highways.
- BRIDGEPRICE writes the laid record's price into `[ebp-0x94]` and passes it to the question, from bridgepick's thunk on
  the 0x100014fc call.

## built
- `sc3netmod_bridgeprice.c` (NEW): factors from `mods\netmod\bridgeprice.ini`, price = stock x factor (hundredths), funds test.
- `sc3netmod_bridgepick.c`: per-candidate price, `[ebp-0x94]`, funds re-test, site patched while either block is on.
- `sc3resize_bridgepick.c`: each row its own price, question follows the selected row, new note when prices differ.
- mods page row "Puentes: precio por estructura" (`SC3NETMOD_BRIDGEPRICE`), 2 text keys in 7 languages.
- factor table measured from the art (`bridgeprice_measure.py` -> `re/harness/data/bridgeprice.ini`), staged by
  stage_lan_release.py. Factors: suspension / long suspension 2.75, obelisks 2.35, arch 2.20, towers 1.30, statues 1.20,
  lamp viaduct 1.05, girder / low viaduct / rail 1.00.
- multiplayer: factor 1 in a session (`sc3mp_running`): the stock price on every PC.

## proven game-side vs static only
Game-side (charged = shown price + drag cost, every time): 18 / 10 / 7 (z) / 4 cells in the window, forced 20 cells on
land, avenue (real Road-tool drag, 2 rows, English) + undo refund ($7,000), chooser off -> the Engineer's Report at the
factored price, two stock refusals after Yes charge nothing, rail at the stock price, mods row -> sc3mods.ini, off -> stock
price on every row, save / reload (0 differences), stock-game load, Big One 1024 forced. Static: multiplayer, the
funds-short branch, a boulevard. Details: `verify/bridgeprice/RESULTS.md`.

## blocked on
none

## files owned (worktree dev\bridgeprice\wt)
NEW: re/harness/src/sc3netmod_bridgeprice.c, re/tools/netmod/bridgeprice_measure.py, re/harness/data/bridgeprice.ini
(needs `git add -f`, `/re/*` is deny-by-default).
Changed: re/harness/src/sc3netmod.c (+1 include), re/harness/src/sc3netmod_bridgepick.c, re/harness/src/sc3resize_bridgepick.c,
re/harness/src/sc3resize.c (+1 MODTOGGLE row), re/harness/lang/{es,en,de,fr,it,nl,sv}.txt,
re/scripts/lan_release/stage_lan_release.py (+6), re/tools/netmod/bp_drive.py (funds), re/analysis/BRIDGE_TYPES.md (section 8),
UNCERTAINTIES.md (U-090).
MAIN: this file, verify/bridgeprice/RESULTS.md. Pictures (not committed): verify/bridgeprice/owner_shots/ (11 JPEG).

## game-harness need
own tree only. Harness claimed as `bridgeprice` for the runs, released. Every game was my PID, stopped by PID.

## asks of other sessions
- release: the stage needs the repo's `re/harness/data/bridgeprice.ini` (stage_lan_release.py copies it to
  `mods\netmod\bridgeprice.ini`); without it the game charges the stock price and logs so.
