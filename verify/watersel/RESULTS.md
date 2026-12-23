# watersel: water colour list on "Opciones de mods" (2026-12-22)

**Verdict: done.** "Agua: <look>" on the mods page picks Original (default), Deep ocean, Clear blue or River teal. Applied at
once on OK in the loaded city, saved in `sc3resize.ini [water] look=`, no game file touched, no stock colour shipped or
copied. Works with Natural World on and off. Original writes nothing. Two players with different water join and stay in
lockstep. 88 of 88 in-game steps passed in the final runs plus 4 of 4 multiplayer checks (list below), and a C vs Python
check of all 768 colours.

## What was built
- `re/harness/src/sc3resize_watersel.c` (new block, `SC3RESIZE_WATERSEL=0` = no row, water stock, ini key ignored).
  The colours are computed at start from the same stops and monotone cubic as `re/tools/waterpal/waterpal.py`, plus the
  two map-edge wall ramps (waterpal `wall()`). Standalone compile of that code against `waterpal.py`: **0 differences in
  9 ramps x 256 depths**. Nothing is read from the player's palette files except NATWORLD's existing format check.
- Writes ride NATWORLD's palette-load hook (SIMDIRT 0x10016cce): palWater (id 6) all 256 rows, palEdgeL / palEdgeD
  (ids 7 / 8) rows 0..255 only (the water wall, SIMDIRT 0x10015acf; rows 256..511, the ground wall, stay the player's own
  or Natural World's). The write comes after the stock load and after Natural World's colours, so a chosen look wins over
  Natural World's water and Natural World's land stays.
- `sc3resize_natworld.c`: the hook now goes in without `sc3natworld.bin` (and with `SC3RESIZE_NATWORLD=0`) when WATERSEL
  is on; `nw_reload()` split out of `nw_set()` (the live switch for both); the format check runs on the first load even
  without Natural World data. Natural World's own behaviour is unchanged.
- `sc3resize_terrpanel.c`: the Natural World tick shows only when its data was read (1 line, it used to follow the hook).
- `sc3resize.c`: include, env switch, one init line (`nw_install()` after `tp_install`, a no-op when it already ran),
  page button / click / OK lines, control id `MP_WS_BTN` 0x02F95D80.
- Language: 5 keys in all 7 tables, `sc3lang.py check` clean (899 keys, 0 missing / unknown / format / cp1252).

## Where the list sits (deviation from "a list of 4 radios")
The mods page has no free row: every row from 34 to 434 is taken (page picture in `owner_shots/01`). Four radios need
about 400 px. So the list is a **button in the bottom row, the "Idioma" way**: "Agua: Original", each click shows the next
look, OK applies, Volver / Escape / close keep the old one. To make room, Volver went from 110 to 74 px and Idioma from 300
to 194 px (both back to the old sizes when the row is not shown). Spanish names are short so every caption is 17
characters or fewer in all 7 tables: ES Original / Oceano / Azul claro / Turquesa, EN keeps the owner's names
(Deep ocean / Clear blue / River teal).
**Trade, measured:** the Idioma button's caption after a click on it, "<language> (al reiniciar)", clips its last letters
for the longest name (Nederlands), in ES and EN (`owner_shots/08`, last row). The normal "Idioma: Automatico" fits.

## In-game checks (dev/watersel tree, 800 x 600 window, posted input, frame dumps, no Frida)
Runs in `verify/watersel/runs/<tag>/` (local only). One game at a time, test-slot, PROYECTOS_TEST_HUB=off.

| check | run | result |
|---|---|---|
| each look on grass (Roadless Paradise), switched one after another in one city | g2 | PASS, `owner_shots/02` |
| each look on snow (test land palette: ArcticLand for every climate, tree file restored byte-identical) | s | PASS, `owner_shots/03` |
| Natural World on with each look (land stays Natural World's) | n | PASS, `owner_shots/04` |
| back to Original pixel-equal to before | g2, s, n | PASS with one exception, see below |
| zoom x2 / x3, stock and Clear blue | g2 | PASS, `owner_shots/05` |
| second city in the same run (Big One) keeps the look | g2, s | PASS, `owner_shots/06` |
| pick, game restart: the look is back from sc3resize.ini | g2, r | PASS, `owner_shots/06` |
| `SC3RESIZE_WATERSEL=0` with clear_blue saved: stock water, no row, Idioma full width | o | PASS, `owner_shots/07` |
| no Natural World data (`SC3RESIZE_NATWORLD=0`, ini natworld on=1): list works, Natural World stays off | x | PASS |
| page in ES and EN, captions fit | p4es, p4en | PASS (Idioma trade above), `owner_shots/01`, `08` |
| two-game loopback session, host Deep ocean, guest River teal + Natural World | mp | PASS, see below |

Step counts of the final runs (launch included): g2 30/30, s 17/17, n 13/13, o 5/5, x 4/4, r 5/5, p4es 4/4, p4en 10/10
(88), mp 4/4. Earlier runs (base0, a1, a2, g, p, p2, p3) were lab fixes and layout rounds, superseded by these.

### Back to Original, measured
Inside one game (the shimmer dashes are re-seeded at each game start, so pictures of two games never match):
- n: Original after the 1st round trip vs after the 2nd: **0 pixels differ** outside the blinking no-power icons.
- g2 / s / n: Original before any switch vs after: the blinking icons (6,344 px, the same count as a 20 s control pair with
  nothing changed, run o), one animated power-line pixel at (354,122), and **a 6..19 pixel diagonal along one building's lot
  edge** at (570..575, 62..65), next to the power plant, off by one 16-bit colour step (8 in one channel). It is ground, not
  water. It changes at the first reload and then stays, and opening and cancelling the dialog alone changes nothing
  (s: 0 px). It comes from the reload + refresh path NATWORLD already uses (FUN_10016c45 sequence), not from a colour write:
  with Original nothing is written. `[UNCERTAIN]` why that strip is drawn one step different at the first draw after a
  city load; not read.
- Water pixels are equal in every pair.

### Zoom x2 / x3
Stock water at x2 and x3 sampled (40,68,120) / (32,56,112) in Roadless Paradise, blue, not the grey (48,56,56) waterlook
saw once in Liverpool. Clear blue at x2 (80,140,184), at x3 (88,144,184). The grey stays unexplained, it was not seen here.

### Second city, restart
A city load does not reload the palettes (log: no palette write at the Big One load), so the chosen look carries over. If
the game ever reloads them, the hook writes again. After a pick and a restart the log shows
`WATERSEL> look now clear_blue (sc3resize.ini [water] look=clear_blue)` and the three palette writes at the first load.

### Multiplayer (`re/tools/sc3mp/mpwater_test.py`, mptest.Game on 127.0.0.1, no Frida)
Frankfurt, all mods, SC3MODS_LOCKSTEP=1. B joined with no mismatch refusal, both ran, paused at the same boundary on
day 42: hash 1178969825CCD1B4 on both, host checked 43 boundaries, 0 bad, 0 resyncs. A wrote deep_ocean 3 times, B wrote
river_teal 3 times on top of Natural World. The first run's check read the two hashes at different days while running
(A 35, B 33): the test now pauses before comparing. `mplan.LoopbackGame` was not used: it spawns under Frida, and
`mptest.Game` joins 127.0.0.1 without it.

## Not covered
- Terrain editor: the Natural World tick hiding without its data was not opened in game (1-line change, static).
- Liverpool at x2 (waterlook's grey) was not re-shot. Deep-water maps were seen zoomed out only (Big One).
- A real two-PC session (loopback only), and game languages other than ES text with ES / EN mod tables.
- The lot-edge strip above.
- Pre-existing, not changed: after Escape, the Idioma button keeps the cancelled pick when the page is opened again.

## Repeat
```
pwsh re/scripts/sc3dev.ps1 build watersel -Mods sc3resize
py -3.12 re/tools/ws_lab.py --tree ..\tree --inst ..\inst --out <verify>\runs --tag g2 --city "Roadless Paradise" --water stock --natworld 0 --script "shot:g0_stock,page:g_page,pick:deep_ocean:g_page_deep,shot:g1_deep,pick:clear_blue,shot:g2_clear,pick:river_teal,shot:g3_teal,pick:stock,shot:g4_stock_back,in:1,shot:gz1_stock,in:1,shot:gz2_stock,in:1,shot:gz3_stock,pick:clear_blue,shot:gz3_clear,out:1,shot:gz2_clear,out:1,shot:gz1_clear,out:1,shot:g5_clear_after_zoom,load:Big One,shot:g6_city2_clear,restart,shot:g7_restart_clear,pick:stock"
py -3.12 re/tools/sc3mp/mpwater_test.py --tree ..\tree --inst ..\inst --out <verify>\mp --days 30
```
The inst needs `sc3natworld.bin` (from stage\release\Apps) for the Natural World runs and `overscroll.ini [edge] enabled=0`
(edge scroll moved the camera between pictures). Wrap each in `test-slot`.
