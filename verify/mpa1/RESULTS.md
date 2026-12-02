# mpa1: multiplayer experiment A1, real neighbours (2026-12-02)

Round `re/sessions/ROUND_2026-12-02_simtropolis_feedback.md`, plan `re/analysis/MULTIPLAYER_PLAN.md` option A / A1.
Dev tree `dev/mpa1` (main 2c0b763a base), windowed, posted input + Frida only, harness claimed and released.

## Verdict

**Partly as predicted.** Names, mayors and populations written from outside load cleanly (mods on and `-Stock`),
show in the game's "Mapa de vecinos" dialog exactly as written, and survive save + reload byte for byte. **But the
game rewrites all four populations itself every January** (`FUN_10018f14`, SIMMISC 0x10018f14), so the plan's
"no population writer" assumption is wrong. And **no deal offer happened in any run, test or control**, so offer
sizes could not be measured in game: they are given below from the decompiled formula and the shipped INI values.

## What the neighbour records hold

Save section `{type 0xc2910e7d, group 0x82937b60, inst 0}` (load SIMMISC 0x10014ae3, save 0x10015378). Per side,
in file order: `str name, str mayor, u32 population, u32 pop_cap, u8 land_neighbor, 6 x u32 connection counts,
6 x u8`, then the active / pending deals and the edge cell lists. In memory, record `i` is at
`mgr + i*0x54 + 0x50` (mgr = the SIMMISC deals manager, read live from the `ecx` of FUN_100169bf / FUN_1001701e):

| field | memory | evidence |
|---|---|---|
| name (cRZString) | +0x50 | setter FUN_100168f6 writes `side*0x54+0x50`; make_offer 0x100170e6 line 116 copies it into the deal |
| mayor (cRZString) | +0x64 | getter FUN_10016960 copies out `side*0x54+100` (0x64); read live = "Alcalde Uno".."Alcalde Cuatro" |
| population u32 | +0x78 | getter FUN_100169bf (side < 4, else 0); init 0x10016678 `RandomUint32Uniform(13000)+2000` |
| pop cap u32 | +0x7c | init writes 4,000,000 (0x10016678 line 45); the January pass clamps to it |
| land_neighbor u8 | +0x80 | load line 79 `iVar6+0x1c`; init clears it per side from a terrain test |
| 6 counts | +0x84..+0x98 | measured: memory holds file u32 #3 at +0x90 and #4 at +0x8c (side 1 file `0,1` -> memory `1,0`) |
| 6 flags u8 | +0x9c..+0xa1 | the side pick FUN_1001701e tests them per deal kind |

## Who reads and writes them

- **Writer, yearly: `FUN_10018f14` 0x10018f14** [CONFIRMED by hardware watchpoint: 3 hits on side 0 +0x78, pc
  SIMMISC+0x18f58, game days 2475287 / 2475652 / 2476017, 365 apart, `verify/mpa1/explore/popwatch2.jsonl`].
  Called from the monthly callback `FUN_100190a1` 0x100190a1 when the date's month field `+0x1fc == 1`
  (through FUN_10018f0c), from SIMCITY's tick (`FUN_1001908b`, message 4). Per side, mechanically:
  `pop += sum of 12 x (RandomUint32Uniform(3800) - 1200)` (each draw -1200..+2599), then with
  `RandomUint32Uniform(1000) < 15` `pop >>= 1`, then `while pop < 1000: pop += 500`, then
  `while pop_cap < pop: pop -= 10000`. Clock-seeded RNG (`GetElapsedTime`).
  - The sum is added to a `uint`: a neighbour below ~14,400 can wrap to about 4.29e9, which the cap loop then brings
    down to just under 4,000,000 [mechanical reading of 0x10018f14, not observed in these runs].
  - Measured: 5,000,000 became 3,990,868 / 3,991,379 / 3,992,704 at the first January (cap loop), 1,000 became
    10,580 / 4,141 / 7,438 (three runs, different RNG).
- **Load / save** copy all fields verbatim. The load does not clamp: 5,000,000 > cap showed and saved unchanged until
  January.
- **Readers of the population:**
  - Mapa de vecinos dialog (Presupuesto > Tratos con vecinos, or flyout item 4 of the review button) shows name +
    population per side. The mayor is not shown there.
  - `sc3_neighbordeal_compute_offer` 0x1001761c (lines 186, 212, 233) and `sc3_neighbordeal_make_offer` 0x100170e6
    (lines 185, 224, 246): deal types 1/3/5 (the city sells to the neighbour) size the deal from the neighbour's
    population. Even types use the city's own population.
  - `sc3_financegraph_tick_update` 0x100285bb (live caller SIMMISC+0x28703 of FUN_100169bf): sums the city's population
    and the 4 neighbours and compares the sum with a stat at `this+0xa4` that it grows by 1000003/1000000 per call;
    only a sum above it changes the stat (else-branch FUN_10028eb2, not read). The dialog's "Población 70,841,792"
    is the same number in the test and the control load, so it does not follow the neighbour records
    [UNCERTAIN: that the dialog figure is `+0xa4` is not proven, only that it does not change with them].
- **Side pick for an offer: `FUN_1001701e`**: random start side (`RandomUint32Uniform(4)`, clock-seeded), first side
  whose two kind flags at +0x9c.. are clear and whose vt+0x9c check passes. Population plays no part in WHICH
  neighbour offers. Its live callers are in SIMADV (`FUN_1001a85f`, returns at SIMADV+0x1af57 / +0x1b12e / +0x1b38d),
  the monthly advisor pass, not in SIMMISC.

## Dialog results vs control (pictures in `owner_shots/`)

| run | city | Mapa de vecinos at load |
|---|---|---|
| test, mods on | `mpa1_region.sc3` | Ciudad Test 0 1,000 / Test 1 50,000 / Test 2 500,000 / Test 3 5,000,000 (01, 02) |
| test, -Stock | same | identical (03) |
| reload of the game's own save | `mpa1_region_saved.sc3` (sc3autosave, pre-January) | identical (04) |
| after the first January | same game | 4,141 / 68,031 / 507,410 / 3,991,379 (05) |
| control, -Stock / mods on | `Frankfurt, Germany.sc3` | Jefferson Field 464,370 / Castillo 342,381 / Upper Marazan 456,161 / Coffers Corner 273,131 (06, 07) |
| 14 game years later | exploratory test game | Ciudad Test 0..3 = 119,342 / 160,296 / 644,772 / 3,995,740 (08) |

Screen layout: side 0 (x = 0) draws top right, side 1 top left, side 2 bottom left, side 3 bottom right.
Read back with the tool: the pre-January save holds the four names, mayors and populations as written; every save
after a January holds the drifted populations and the unchanged names and mayors (`dev/mpa1/inst/saves/`).

## Deal offers vs control

| run | game days watched | side picks (kind:side x n) | make_offer / compute_offer calls |
|---|---|---|---|
| test mods | 162 | power 0,1 -> side 2 x6 each; water 2,3 -> side 1 x6 each; garbage 4,5 -> sides 0,1,2 | 0 / 0 |
| control mods | 162 | same power / water pattern; garbage spread over 0,1,2 | 0 / 0 |
| test -Stock | 629 | same; garbage over 0..3 | 0 / 0 |
| control -Stock | 630 | same; garbage over 0..3 | 0 / 0 |
| reload mods | 88 | same | 0 / 0 |
| exploratory test | ~730 | same | 0 / 0 |

So in Frankfurt the monthly advisor pass runs the side pick for all 6 kinds and then stops: `FUN_1001a85f` only turns a
pick into a neighbour meeting petition (topics 0xb3 / 0xb4 / 0xb5) when its supply / use test passes (for example
a pick is dropped when `+0x134 * 4 / 10 <= +0x138` or `+0x144 < 1001`, decompiled lines 73-76), and Frankfurt never met it. "Reunión con los
vecinos" with no petition pending opened nothing and called neither offer function (watcher attached,
`reload_mods/reunion.jsonl`). The power / water picks always land on side 2 / side 1 because those are the only sides
with a power line / water pipe connection (file counts).

Offer size a neighbour would get (formula of 0x1001761c / 0x100170e6, values from `Apps/Sys/SYS.PAK`
`[BASE_DEAL_QUANTITIES] PercentPopForSell=25, PowerUnitsPer1K=500, WaterUnitsPer1K=200, GarbageUnitsPer1K=650`):
`n = max(1, pop * 25 / 100000)`, quantity = `n * UnitsPer1K`, rounded up to the type's step `DAT_10049e90[type]`,
capped for power / water by the city's available amount (`param_3`). NOT measured in game:

| neighbour pop | n | power | water | garbage |
|---|---|---|---|---|
| 1,000 | 1 (0 floored to 1) | 500 | 200 | 650 |
| 50,000 | 12 | 6,000 | 2,400 | 7,800 |
| 500,000 | 125 | 62,500 | 25,000 | 81,250 |
| 3,990,868 (5,000,000 after January) | 997 | 498,500 | 199,400 | 648,050 |

## What a region feature can do from this

Can:
- Show real players' city names and populations in the stock Mapa de vecinos, with no game code: rewrite the save
  offline (`neighbor_layer.py --set`) or the 4 records in memory (mgr + side*0x54 + 0x50 / +0x78; the name through the
  game's own setter FUN_100168f6).
- Carry a mayor name in the save (kept verbatim), even though this dialog does not show it.
- Size the city's SELL deals (types 1/3/5) by the real neighbour's population. Buy deals and which side offers do not
  depend on it.

Cannot, as the stock game stands:
- Keep a written population: the January pass `FUN_10018f14` rewrites it with random drift, clamps it to 4,000,000
  (+0x7c) and can wrap small values. A region mod must either rewrite the records after every January (the monthly
  callback `FUN_100190a1` is the hook point) or skip `FUN_10018f14` while the region is linked. Raising +0x7c is also
  needed for any neighbour above 4,000,000.
- Make offers appear on demand: offers come from the SIMADV advisor pass only when the city has a supply / use gap.
  A region mod that wants "a real neighbour offers you power" has to create the petition itself or call make_offer.
- Show both sides of a deal: deals live only in the city that holds them (active / pending lists in the same section).

## Files

- `re/tools/neighbor_layer.py`: `set_neighbor()`, `summary()`, CLI `--set SIDE:NAME:MAYOR:POP -o`, `--selftest`
  (17 of 17 shipped `.sc3` in the tree: identity rewrite equal, a 37-char name / empty mayor / new population parse
  back, deals and edges byte-identical). `parse()` now also returns `at`, `end`, `population`, `pop_cap`, `land`.
- `re/tools/mpa1_dealwatch.py`: Frida logger of the pick / offer path + the 4 live records.
- `re/tools/mpa1_popwatch.py`: hardware write watchpoint on a neighbour's population (found 0x10018f58).
- `re/tools/mpa1_a1.sh`: one A1 run (load, dialog pictures, unpause, watcher, autosave every 30 s).
- Runs: `test_mods/ test_stock/ reload_mods/ ctrl_mods/ ctrl_stock/ explore/`, `watch_summary.txt`.
