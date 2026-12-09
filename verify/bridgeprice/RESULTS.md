# bridgeprice: bridges with more structure cost more (round 2026-12-09)

Owner, verbatim: "los puentes con mayor cantidad de estructura deberían ser más caros". Branch child/bridgeprice (from main
22cdd616). Analysis: `re/analysis/BRIDGE_TYPES.md` section 8.

## Verdict

Built and checked in game. Every bridge type now costs the stock price per water cell times a factor measured from its
art: 1.00 for the plain girder and the low viaduct, 2.75 for the suspension and long suspension families. The "Puente"
window lists each type with its own price and the question line follows the selected row. When the window does not open,
the game's own Engineer's Report shows the factored price. The amount taken from the treasury is that price in every case
measured (bands 1..5, 6..9, 10..17, 18+, both axes, avenue rows, forced span, 1024 map). Undo refunds it. Off switch brings
back the stock price.

## Where the price comes from (SIMNTWRK 2.0.949, disassembly)

| what | where |
|---|---|
| price | FUN_1000122a 0x100014b8..0x100014d0: budget (manager +0x38) vt+0x54 GetCost(0x3e82) x water cells -> `[ebp-0x94]`. Same for every family |
| funds test | 0x100014d6 GetTotalFunds (vt+0x10) against that price, else the no-funds message 0x2e0 |
| question (Engineer's Report) | 0x100014fc vt+0x140(0x28b, price) |
| returned | 0x1000266a `*param_6 = [ebp-0x94]` when the span was laid |
| charged | caller FUN_10014a23: 0x10014dce..0x10014dda bridge price + the drag's own cost -> `[ebp-0x5c]`; 0x100151bc budget vt+0x14 WithdrawFunds(`[ebp-0x5c]`) |
| monthly maintenance | none per bridge: SimTransit 0x10008e63 (Linux name RecalculateBudgetRoad) = NumRoadOccs (manager +0x10, counted by SIMNTWRK FUN_10013a2a on type bit 0x8000) x OptimalMonthlyFundingCostPerRoad, plus highways. A bridge cell is one road occupant like any road cell, so there is nothing to scale. Not changed |
| drag cost label | not changed and not checked over water. [UNCERTAIN] The commit takes the drag's own cost as a separate argument (`[ebp+0x14]`) from the bridge price, so a label built from that cost would not include the bridge; the label's source was not traced |

## Factor table (measured, `re/tools/netmod/bridgeprice_measure.py`, shipped as `mods\netmod\bridgeprice.ini`)

Measure: opaque pixels above the deck surface per span cell (view 0, zoom 3, layer 0), the span laid with the game's layout
rule for the band's picture length, plus what a look's ramps add over the stock ramp they replace (the decorated looks put
their towers, obelisks and statues on the ramps). The deck, its girders and the piers under it are in every look and are not
counted.

Formula: `factor = 1 + (2.75 - 1) x (px - 122) / (956 - 122)`, clamped 1..3, rounded to 0.05. 122 = the least structure
(plain girder, low viaduct), 956 = the stock long suspension. Top 2.75 = the middle of the asked range 2.5..3. The mapping is
linear, so the order and the ratios of structure are the art's. Rail has one family: 1.00.

| look | band (minLen) | span cells laid | ramps add (px) | px above the deck / span cell | structure (px - 122) | factor |
|---|---:|---:|---:|---:|---:|---:|
| Long suspension (stock) | 18 | 20 | 0 | 956 | 834 | 2.75 |
| bridge_mat_long_green | 18 | 20 | 0 | 956 | 834 | 2.75 |
| bridge_mat_long_grey | 18 | 20 | 0 | 956 | 834 | 2.75 |
| bridge_deco_lamps (lamp viaduct) | 18 | 20 | 0 | 141 | 19 | 1.05 |
| Suspension (stock) | 10 | 12 | 0 | 954 | 832 | 2.75 |
| bridge_mat_susp_concrete | 10 | 12 | 0 | 954 | 832 | 2.75 |
| bridge_mat_susp_redbrick | 10 | 12 | 0 | 954 | 832 | 2.75 |
| bridge_deco_towers | 10 | 12 | 1,372 | 267 | 145 | 1.30 |
| Arch (stock) | 6 | 8 | 0 | 687 | 565 | 2.20 |
| bridge_mat_arch_green | 6 | 8 | 0 | 687 | 565 | 2.20 |
| bridge_mat_arch_steel | 6 | 8 | 0 | 687 | 565 | 2.20 |
| bridge_deco_statues | 6 | 8 | 0 | 219 | 97 | 1.20 |
| bridge_deco_obelisks | 1 | 4 | 2,435 | 762 | 640 | 2.35 |
| Plain girder (stock) | 1 | 4 | 0 | 122 | 0 | 1.00 |
| bridge_viaduct (low viaduct) | 1 | 9 | 0 | 122 | 0 | 1.00 |
| Rail bridge (stock) | 1 | 6 | 0 | 91 | - | 1.00 |

One-piece forms (bridge_onepiece) are not records: they take the price of the record laid. A look not in the file takes
its band's stock family factor. Picture 10 shows the table on each look's thumbnail, picture 11 what is counted.

## What changed

| part | where | what |
|---|---|---|
| factors | `sc3netmod_bridgeprice.c` (NEW, BRIDGEPRICE block) | reads `[factors]` from `mods\netmod\bridgeprice.ini` at start, price = stock x factor in integer hundredths, funds test, stats line |
| apply | `sc3netmod_bridgepick.c` `bp_question` | every candidate gets its own price; the laid record's price goes into `[ebp-0x94]` (what is charged) and into the question; a picked type the city cannot pay gets the stock no-funds message and nothing is built. The site stays patched while either BRIDGEPICK or BRIDGEPRICE is on (bridgepick off = price only). The install also checks the 6 bytes at 0x100014d0 |
| window | `sc3resize_bridgepick.c` | each row its own price (x rows for an avenue), the question line follows the selected row, the note says "Más estructura, más caro." when prices differ (the old note when they are all equal) |
| mods page | `sc3resize.c` MODTOGGLE, page 2 | row "Puentes: precio por estructura" -> `[env] SC3NETMOD_BRIDGEPRICE` |
| text | `re/harness/lang/*.txt` | 2 keys (`bridgepick.note_price`, `resize.mt_bridgeprice`), 7 languages. `sc3lang.py check`: 855 keys in every table, 0 missing, 0 format mismatches, 0 not in cp1252 |
| data | `re/harness/data/bridgeprice.ini` (NEW), `stage_lan_release.py` | the table, staged as `mods\netmod\bridgeprice.ini` |
| measure | `re/tools/netmod/bridgeprice_measure.py` (NEW) | regenerates the ini and the table above from the art (`--top`, `--max`, `--zoom`) |
| test driver | `re/tools/netmod/bp_drive.py` | `funds` command (GetTotalFunds) |

Off: `SC3NETMOD_BRIDGEPRICE=0` (env, sc3mods.ini `[env]`, the mods page row): every type the stock price. No ini file or no
`[factors]`: the stock price (log line says so).

Multiplayer: the stock price in a session. `bpr_f100` returns 1.00 whenever `sc3mp_running()`, so every PC charges what the
stock game charges, whichever bridgeprice.ini each PC holds. The chooser is hidden in a session already (bridgepick), so the
session builds the stock pick at the stock price on every PC. Static only (no session run).

## Game checks (dev\bridgeprice\tree, the release stage's packages: four decorated looks + one-piece; Roadless Paradise copy; posted input + Frida game calls, no cursor)

Charged = funds before minus funds after (GetTotalFunds), drag cost = $10 per drag cell (bp_drive's commit) or the Road
tool's own.

| check | shown | charged | evidence |
|---|---|---|---|
| 18 cells x axis, window: 8 types, $1,800 (girder) .. $4,950 (suspension families); Colgante largo picked | $4,950 | 24,835 -> 19,625 = 4,950 + 260 | log, pictures 01, 02 |
| 10 cells, 6 types, Vigas picked | $1,000 | 19,625 -> 18,445 = 1,000 + 180 | picture 02 |
| 7 cells along z, 4 types, Arco picked | $1,540 | 18,445 -> 16,755 = 1,540 + 150 | cells 18058..18070, picture 03 |
| 4 cells, 2 types, default (obelisks) | $940 (girder $400) | 16,755 -> 15,695 = 940 + 120 | picture 03 |
| Force bridge on land, 20 cells, towers picked | $2,600 | 15,695 -> 12,815 = 2,600 + 280 | picture 04, 06 |
| avenue, real Road-tool drag (Avenue mode), English, paused: one window "Build the bridge for $6,600 (2 rows)", Suspension picked | $6,600 | 12,815 -> 5,815 = 7,000 (sc3undo entry $7,000) | log `later row ... $3300`, picture 05 |
| undo of that avenue | | `UNDO> entry 1 (road): ... $7000 refunded`, funds 12,815, both rows gone | picture 05 |
| chooser off (`SC3NETMOD_BRIDGEPICK=0`), 16 cells: the game's Engineer's Report | $2,080 (stock $1,600) | 12,815 -> 10,495 = 2,080 + 240 | picture 06 |
| same, two sites the stock builder refused after Yes (0x285, end cells next to earlier bridges) | $2,210, $1,080 | 0 (funds unchanged) | picture 07 |
| rail over water (one type, stock question) | $1,600 | 10,495 -> 8,655 = 1,600 + 240 | picture 07 |
| mods page row unticked + OK | | `MODTOGGLE> SC3NETMOD_BRIDGEPRICE off at the next start`, sc3mods.ini `[env] SC3NETMOD_BRIDGEPRICE=0` | picture 08 |
| off (next start): log `bridgeprice: off`, every row $1,600, note "Mismo precio para todos", Colgante picked | $1,600 | 12,815 -> 10,975 = 1,600 + 240 | picture 08 |
| save / reload (sc3undo test save, then load) | | 79 bridge cells, 0 differences, funds kept | cells_before / cells_reload |
| load in the stock game (`-Stock`) | | 79 cells, 0 ids >= 20000 (28 package cells load as their stock base, as before), funds kept | cells_stock |
| Big One (1024), forced 19 cells, Arco picked | $4,180 | 43,615 -> 39,165 = 4,180 + 270 | picture 09 |

Not run: a multiplayer session (static, above); the funds-short branch (a picked type dearer than the funds while the stock
price fits: it calls the game's own no-funds message and returns No, the same as the stock path at 0x1000150a); a boulevard
(the avenue's row path, 3 rows); the `extras\bridge_looks` packages installed (their factors are in the table, measured from
their art; the code looks them up by netpack name like the window's names and pictures).

## Owner calls

1. Top factor 2.75 (asked range 2.5..3). The suspension (10..17) measures the same per cell as the long suspension
   (954 vs 956 px), so both are 2.75. Change `--top` or edit the ini.
2. The obelisks look is 2.35 because its four tall obelisks stand on the ramps and the band's picture length is 4 cells. On a
   5-cell span it is still 2.35 (one factor per look). With the decorated packages installed it is the stock pick for 1..5
   cells, so short bridges there cost $235 per cell instead of $100 unless the girder is picked.
3. Monthly maintenance is per road cell in the game, not per bridge: unchanged. Scaling it would mean a new rule (an extra
   cost per bridge cell in the road budget), not a price change.

## Files (worktree dev\bridgeprice\wt; no git add / commit)

NEW: `re/harness/src/sc3netmod_bridgeprice.c`, `re/tools/netmod/bridgeprice_measure.py`, `re/harness/data/bridgeprice.ini`
(under the deny-by-default `/re/*`: needs `git add -f`).
Changed: `re/harness/src/sc3netmod.c` (+1 include), `re/harness/src/sc3netmod_bridgepick.c` (bp_question, install, BP_CAND
look / price), `re/harness/src/sc3resize_bridgepick.c`, `re/harness/src/sc3resize.c` (+1 MODTOGGLE row),
`re/harness/lang/{es,en,de,fr,it,nl,sv}.txt`, `re/scripts/lan_release/stage_lan_release.py` (+6, the ini),
`re/tools/netmod/bp_drive.py` (funds), `re/analysis/BRIDGE_TYPES.md` (section 8).
MAIN: `verify/bridgeprice/RESULTS.md`, `re/sessions/STATUS_bridgeprice.md`. Pictures (not committed): `verify/bridgeprice/owner_shots/`.

## Tool checks

- sc3netmod.dll 676,352 bytes, sc3resize.dll 1,040,896 bytes, 0 errors, 0 warnings (`sc3dev build bridgeprice -Mods ...`).
- `sc3lang.py check`: 855 keys in all 7 tables, 0 missing.

## Pictures (JPEG 1400 px, `verify/bridgeprice/owner_shots/`, local only)

01 window 18 cells, prices per row, default and long suspension picked. 02 long suspension built, 10 cells girder picked.
03 7 cells along z (arch), 4 cells (obelisks / girder). 04 built: forced towers, girder, arch, obelisks. 05 English avenue
window (2 rows), built, undone. 06 forced span window, the stock question with the factored price. 07 stock refusal (nothing
charged), rail at the stock price. 08 mods page row, off: every row the stock price. 09 Big One 1024 forced arch. 10 the
factor table on the looks. 11 the pixels counted.
