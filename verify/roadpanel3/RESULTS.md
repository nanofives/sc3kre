# roadpanel3: Roads panel embedded in the bottom bar (round 2026-12-09, owner follow-up)

Branch child/roadpanel3 (from main 1b50228e). Code: `re/harness/src/sc3resize_roadmenu.c` only (a block headed "Round
2026-12-09 follow-up (stream roadpanel3)", off switch `SC3RESIZE_ROADPANEL_EMBED=0` = the roadpanel2 docked window).
No new text keys (`sc3lang.py check`: 0 missing in all 7 tables).

Owner, 2026-12-09: "cuando el panel está en la barra tiene que entrar en la altura de la barra sin el botón de X y que no
se pueda mover (incrustado en la barra justo a la izquierda del teleprompter".

## What it is now

In the docked case the panel is part of the bar:

- **Height** = the bar's console art (bar object +0x120 rect, 56 native px). Top and bottom on the art's top and bottom.
- **Place**: its right edge 4 native px left of the console art's left edge. The ticker is the art's top row, so the panel
  sits right left of the ticker and of the city name field under it.
- **No title, no X, no drag.** A press on it never moves it (the drag code only runs for the floating window).
- **Look**: background = the bar's own filler strip (bar +0xac, source rect +0xd0, the 16 px strip SIMUI FUN_10026841
  tiles across the bar), so the colour and the top highlight line continue the bar. Over it a recessed well like the
  info fields (dark line top and left, white bottom and right).
- **Scale**: 56 px is under the 80 px DLGSCALE dialog test, and its bottom is on the client's bottom edge, so HUDSCALE
  takes it as an edge-anchored HUD window with the bar's own map (enlarged about the client's bottom-right corner) and
  maps clicks back the same way. It is always at the bar's scale: x1, 125 %, 150 %, Auto.

**Layout** (native px):

```
Road tool  (W = 242 es, 256 en, 270 de)        Rail tool  (W = 214 es, 222 en, 270 de)
+--------------------------------------------+ +------------------------------------+
| (o) Calle  ( ) Avenida  ( ) Bulevar (3 filas)| |                                    |
| [ ] Forzar túnel   [ ] Forzar puente         | | [ ] Forzar túnel  [ ] Forzar puente |
+--------------------------------------------+ +------------------------------------+
  row 1 at y 8, row 2 at y 30 (18 px controls)   one row, centred (y 20)
```

Row 1 is a second radio group with height 18 (sc3_gzwin_flow_layout 0x1000337d then puts each option in its own
column). That layout steps every column by the widest option so far, which left an 11 px hole after "Allee" in German,
so the options are re-packed side by side after the flow. Option widths are read from the option windows (each is as
wide as its text, two trailing spaces give the gap). The box widths come from a straight-line fit of those widths against
their letter counts. If a reason line is shown (a multiplayer session greys the boxes with a reason), it goes on row 2
right of the boxes and the panel widens by its length.

**Width rule.** Embedded when the panel fits in the bar left of the console art at the HUD factor s:
native left x = A - 4 - W >= the bar's left, and the drawn left cw - (cw - x) x s >= 0. With the cluster layout
cw - A = 800 native px at every size measured (console 600 + RCI and minimap 200), so the **minimum client width is
s x (804 + W)**:

| | x1 | 125 % | 150 % | Auto 1920x1080 (1.8) |
|---|---|---|---|---|
| es Road (242) | 1046 | 1308 | 1569 | 1883: fits |
| en Road (256) | 1060 | 1325 | 1590 | 1908: fits |
| de Road / Rail (270) | 1074 | 1343 | 1611 | 1933: floats |

At HUD Auto on any 16:9 window, cw / s = 1066, so es and en are embedded at every 16:9 size (the 4K TV included) and de
floats by 8 px. 16:10 and 4:3 windows float at Auto. When it does not fit, the floating window (title 32, X, title drag,
spot in sc3resize.ini) is exactly as roadpanel2 left it.

**Resize**: after a resize the bar's rect, then its art, then the HUD factor follow one by one, 60 to 115 ms apart (log).
Deciding on each step gave a wrong spot or a 0.1 s float. The rule now decides once those values held still 200 ms: one
placement line per resize (measured over 1800 -> 1200 -> 1584 -> 1600 -> 1920x1080 -> 1800).

**Hidden**: the panel hides with the Road / Rail tool off. The ticker keeps its stock place and the bar's filler shows where
the panel was (a07).

## Checks in game (Mount Herrang, windowed, posted input and np_drive / ft_drive only)

| case | result | picture |
|---|---|---|
| es Auto 1800x900 Road | embedded, native [754 844 996 900], drawn [231 816 594 900] | a01 |
| clicks: Avenida, Forzar túnel, Bulevar, Forzar puente | `width picked: Avenida (embedded row)`, `force tunnel on`, `Bulevar`, `force bridge on` | a02, a03 |
| TAB | `TAB: width Calle`, the row follows | a04 |
| Rail tool, click Forzar túnel | embedded 214 x 56, box ticked | a05 |
| forced rail tunnel (22,23)-(34,23) through manager vt+0xf0 | `rail build ok with force tunnel on (13 cells)`, `force tunnel unticked` | a06 |
| bulldozer picked | panel hidden, ticker in its stock place | a07 |
| 1200x900 | floating, unchanged | a08 |
| 1584x900, 1920x1080 (s 1.8) | embedded | a09, a10 |
| en x1 1584x900 Road (Avenue clicked), Rail | embedded 256 / 228 x 56 | b01, b02 |
| en x1 1024x768 | floating | b03 |
| de 125 % 1600x900 Road (Allee, Boulevard, Straße, both boxes clicked), Rail | embedded 270 x 56, all 5 clicks logged | c01, c02 |
| en 150 % 1920x1080 Road (Boulevard), Rail | embedded | d01, d02 |
| en 150 % 1400x900 Rail, Road | floating | d03, d04 |

b01 to b03 were taken before the last box-width trim (boxes 4 to 8 px wider than now). Every other picture is the final
build.

## Static only (not run)

- Reason line in the embedded panel (multiplayer session, or sc3netmod missing): code path above, not seen in game.
- Multiplayer: local UI, nothing sent or saved. The boxes grey with the stream's reason as before.
- Mod off: `SC3RESIZE_ROADMENU=0` / `[roads] widthmenu=0` installs nothing. `SC3RESIZE_ROADPANEL_DOCK=0`: always floating.
  `SC3RESIZE_ROADPANEL_EMBED=0`: the roadpanel2 docked window. Old saves and 1024 maps: nothing here reads the city.
- BARSPAN off: the bar does not reach the client's left, so the rule never embeds and the panel floats.

## Owner calls

1. German at HUD Auto on 16:9 floats by 8 native px. Shorter labels ("Boulevard (3)", or shorter box labels) or a tighter
   box width would embed it. Kept as is.
2. The road title used to show "(TAB)". The embedded panel has no title, so the TAB hint is gone there (the floating
   window keeps it). A small "TAB" at the end of row 1 would cost about 30 px of width.

## Files

- `re/harness/src/sc3resize_roadmenu.c`: embedded layout, background from the bar filler, width rule, settle timer,
  second (one-row) radio group, box widths.
- `re/tools/roadpanel2_drive.py`: also reads the embedded placement line (5 lines).

Pictures (local, never committed): `verify/roadpanel3/owner_shots/` a01..a10 (es Auto), b01..b03 (en x1),
c01_*bridge, c02 (de 125 %), d01..d04 (en 150 %).
