# garbgraph: the "Recycled" line in the garbage graph (round 2026-12-09 part 2)

Owner report (verify/mods_release_1208/NOTES.md): in Graficas > Ambiente > Basura the "Reciclada" line shows the garbage
that waste-to-energy plants turned into power, not the garbage that was recycled.

## Verdict

Confirmed and fixed. Line 26 ("Reciclada" / "Recycled") read the SIMECO month ring at base+0x388, which is "converted to
energy". The recycled ring is base+0x2c8. The garbage burnt for power now has its own line, 31, "A energía" / "Burnt for
power", in the same graph.

## The values the game keeps (SIMECO.DLL, base = pollution layer iface - 0x1c)

`sc3_pollution_roll_monthly_history` 0x10007b5d copies 7 month accumulators into 7 int64 rings of 12 months and then adds
each ring into a running total at base+0x170 + 8 x ring index (= iface +0x154.., getter slots 46..52) [CONFIRMED @
0x10007b5d]. The "last month" getters (iface vtable 0x1001b984, slots read from the PE) index the same rings.

| value | accumulator | ring | total getter | last-month getter | who writes it |
|---|---|---|---|---|---|
| produced (imports included) | +0x448 (minus abduction +0x480) | +0x1a8 | slot 46 0x1000a75d | slot 53 0x100091a5 | tick 0x10008249 |
| imported | +0x450 | +0x208 | slot 47 | slot 54 0x100091ec | tick, import deal (also added to produced) |
| exported | +0x458 | +0x268 | slot 48 0x1000a777 | slot 55 0x10009233 | router 0x100094a2, neighbour deal |
| recycled | +0x460 | +0x2c8 | slot 49 0x1000a784 | slot 56 0x1000927a | tick: produced per cell x float base+0x164, the recycling-centre ratio set by 0x10007fd4 |
| incinerated | +0x468 | +0x328 | slot 50 0x1000a7aa | slot 57 0x100092c1 | router, second reserve |
| converted to energy | +0x470 | +0x388 | slot 51 0x1000a7b7 | slot 58 0x10009308 | router, first reserve |
| landfilled | +0x478 | +0x3e8 | slot 52 0x1000a7d2 | slot 59 0x1000934f | GarbagePutInLandfill 0x1000a7ea |

The recycling ordinances (Trash Presort, Tire Recycling, Backyard Composting, Paper Reduction) lower the produced amount
per cell before any of this (tick 0x10008249, flags 0x42bf1e18 / 0xc2f6e81f / 0x22f6e814 / 0x22f6e81b) and go into no
ring, so no line can show them separately. They show as a lower "Basura producida".

The stock Cuadros > Basura pie (SIMUI 0x1002248d) uses the totals: Vertedero = slot 52, Exportada = slot 48,
Incineradores = slot 50 + slot 51 (incinerators and waste-to-energy in one slice), Reciclado = slot 49.

Why the old mapping was wrong: LANDFILL.md and SIMECO.md called the router's first reserve "recycling", and the graph
took its ring. The router's first reserve is the waste-to-energy one (ring +0x388 = slot 58 "converted to energy").
`sc3resize_caphint.c` had already flagged the mismatch in a comment. Both docs are corrected.

## The fix (sc3resize, GRAPHNEW block, `SC3RESIZE_GRAPHNEW=0` still turns all of it off)

- Line 26 "Reciclada" / "Recycled" reads ring +0x2c8.
- New line 31 "A energía" / "Burnt for power" reads ring +0x388 (amber), in the Basura graph. 32 lines now.
- Seeding at load fills all 6 garbage lines from the game's 12-month rings, as before for 5.
- `SC3RESIZE_GRAPHNEW_LOG=1` also logs the game's 7 "last month" getters every month, next to the pushed values (the check below).
- Text in all 7 tables (`sc3lang.py check`: 867 keys, 0 missing in every table). de/fr/it/nl/sv are machine translations, marked for review.

## Old saves' graph history

`<city>.sc3.graphs` keeps one record per line id. A file written before this fix has 31 records and no record 31. The
reader now detects that, moves record 26 (it held the converted-to-energy history) to line 31, and seeds "Reciclada" from
the game's recycled ring: the last 12 months are correct, the 10 / 100 year views of Reciclada start at that 12-month mean.
So after the fix an old history shows its burnt-for-power history under the right name and a correct recycled year.
Checked: a crafted 31-record file for Sacramento was read as `older history, record 26 (converted to energy) read as line
31, Recycled seeded` (picture 8). A new file is still `ver 2`. An older mod build reading it skips record 31 and reads
record 26 as recycled, which is now the right meaning.

Mod off: nothing changes (the stock graphs). Multiplayer: the graph is local display only, read from the sim rings,
which are identical on every PC of a session (E1 determinism), so every player sees the same lines. 1024 map: the rings
are city totals, no map-size code involved.

## Check in game (dev/garbgraph/tree, windowed 1600x900, posted input + place_direct game calls, test slot)

Driver: `re/tools/garbgraph_lab.py` (new). Each run: load, open Graficas once (the mod builds its lines then), speed 4,
let 2 to 7 months close, pause, Graficas (Ambiente, Basura) + Cuadros (Basura) shots. Every month below: the graph's value
= the game's own getter, all 7 values, in every run.

| case | city (garbage buildings, from the occupant dump) | game, one month | old "Reciclada" | new "Reciclada" / "A energía" |
|---|---|---|---|---|
| recycling, no WTE | Berlin (15 recycling) | 2067-08: produced 800,244, recycled 273,785, to energy 0, landfill 526,299 | 0 | 273,785 / 0 |
| WTE, no recycling | Sacramento (8 WTE) | 2057-03: produced 330,723, recycled 0, to energy 330,723 | 330,723 (picture 1) | 0 / 330,723 |
| both | Madrid (12 WTE, 3 recycling, 5 incinerators) | 2077-06: recycled 40,318, incinerated 225,000, to energy 492,450, landfill 171,628 | 492,450 | 40,318 / 492,450 |

Also matched: Frankfurt and London (recycling + incinerators), Moscow (incinerators), Seoul and Europolis (recycling + WTE,
1 month each). Berlin Cuadros pie 66 / 34 % = landfill / recycled, the graph's ratio. Madrid pie 85 % "Incineradores" =
incinerated + to energy. "Old" = the released 12-08b sc3resize.dll on the same city (picture 1, Sacramento, 4 months);
the other old values follow from the ring it read.

Moscow with 2 WTE plants placed by the game's own call: both placed, "to energy" stayed 0 for 7 months in the game's
getter and in the graph. The plants were not supplied (not connected); not looked into further, Sacramento covers the case.

Pictures (`owner_shots\`, dialog crops at 1.5x):
1 antes Sacramento (Reciclada = lo quemado), 2 después Sacramento, 3 Sacramento EN, 4 Berlín + 4b su pie del juego,
5 Berlín EN, 6 Madrid + 6b su pie, 7 Madrid EN, 8 historial viejo leído (A energía con la historia vieja, Reciclada 0).
Logs: `runs\<tag>\resize.log` (they hold local paths: do not commit `runs\`).

## Found, not fixed (pre-existing, not reported by the owner)

The graph group checkboxes (Basura and the other 13 mod graphs) come back unticked every time Ver datos is opened again:
`gn_pre_render` reads the new page's checkbox before `gn_layout` sets it, gets 0 and saves 0 to sc3resize.ini [graphs]
(log: `boxes ...|00000000000100` after the tick, `|00000000000000` at the next open). The lab ticks Basura by click.
