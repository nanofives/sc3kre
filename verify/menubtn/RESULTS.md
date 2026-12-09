# menubtn: Multiplayer and Styles buttons on the main menu (round 2026-12-06)

Verdict: built and checked in game. Two new buttons sit in the two empty top corners of the stock main menu: "Estilos /
Styles" (top left) and "Multijugador / Multiplayer" (top right). Each one is a floating blueprint sheet with a 3D prop,
an 8-frame hover flutter and a game-font label, made the same way as the stock buttons. Multiplayer opens the
Multiplayer window. Styles calls `sc3_styles_open()` (stream stylesets) and shows a stub window until that export is
in the build. When the feature is off, the menu is stock.

## How the stock menu works (static, CodeView names)

| what | evidence |
|---|---|
| menu object | `cWinSC3::ActivateMainMenu` 0x0043e9d8 makes `cSC3MainMenu` (vtable 0x004d2c20, `pMainMenuWin` 0x004faa3c) and runs the modal loop (vt+0xa0). The loop returns the button id. |
| menu window | 640x480 at (80,60) on the 800x600 frame (measured: log `window [80 60 720 540]`). Button coordinates are local to it. |
| buttons | `cSC3MainMenu::Init` 0x0043a8b9: per button `create_main_menu_btn` 0x0043b3b2 (`cSC3WinMainMenuBtn`, vtable 0x004d2a20), `get_buffer` 0x0043b31b (cSC3Buffer of `{0x82b9b75c, 0x22729930..38}`, colour key 0xff00ff via vt+0x18c / vt+0xc8), SetBuffer vt+0x1ec, ChildAdd vt+0x34 |
| art | MAIN.IXF sheets, 4 x 2 frames, RGB565, magenta key. `tImageInfo::SetBuffer` 0x0043a124 cuts w/4 x h/2, `SetFrame` 0x0043a252 (0..3 top row, 4..7 bottom row). Registry section `kGZSECTION_MMBMP` can swap keys (`get_main_menu_buffer_info` 0x0043a31e). |
| hover | the button takes the mouse capture. `GZPaint` 0x00439ca0 steps one frame every 101 ms, a loop of 8. `set_label_highlight` 0x0043a069 sends `{3, 0x35de5228, on}` to the window with id + 0x10000 |
| label | `cSC3WinMainMenuLabel` (vtable 0x004d2824) from `create_main_menu_label` 0x0043b436 (id + 0x10000, string group 0x3c09aff), `SetFontInfo` vt+0x1f4 (font `RZ::WCM()` vt+0x14(0x10), tFontColors {0xffd778, outline, 0, outline, 0xffff20, outline}), `AutoSize` vt+0x1f8 |
| click | `GZOnMouseDownL` 0x00439ed1 SendMsg `{3, 1, id}` to the menu, then `cSC3MainMenu::GZOnCommand` 0x0043b51d (vt+0x1e0). Preferences (c2) and Credits (c3) run inline in the modal loop. The other ids end the loop. Unknown ids return false. |

## Recipe of the stock art (measured on the 9 sheets, `re/tools/menubtn_art.py stats`)

- Paper: a square seen from above at an angle. Yaw is about 28 deg, vertical squash about 0.77 (Terreno: T->R (98,39),
  T->L (-52,77)), with mild perspective.
- Colours: over-exposed white with a blue cast (230..255, 240..255, 255), blue clouds down to (173,186,255), a faint grid
  (165,178,247), a heavy inset border (115,130,231), and a title block with the MAXIS stamp in the near corner.
- Flutter: the corner extremes move 0..3 px across the 8 frames.
- Edges: 3 px of the stock picture are copied around the art, then one ring blended with the stock picture (rings 1..3
  equal the background exactly, ring 4 mixes, ring 5+ is art).
- The text is never in the art. All 7 languages come from the label, so the generator draws no text.

## What was built

- `re/tools/menubtn_render.py`: renders our own sheets with numpy, reading no stock pixel. It draws a blueprint paper
  with soft print, a centre-bright violet gradient, a curl, the corner lift and 8 flutter frames, and our own title-block
  glyph (no EA mark). The props are 3D: two 1999 desktop computers with a cable, and a brick house, a classical hall and
  a glass tower. They have lambert shading lit from the left like the stock props, a darker base on each wall, contact
  shadows and occlusion on the paper, and light grain. Output: `re/harness/art/menubtn_mp.bmp`,
  `menubtn_styles.bmp` (32-bit BGRA, 600x276 = 4 x 2 frames of 150x138).
- `re/tools/menubtn_art.py`: decode, stats and preview of the stock sheets. Its output goes to a scratch folder only,
  because it holds stock pixels.
- `re/harness/src/sc3resize_menubtn.c` (switch `SC3RESIZE_MENUBTN=0`, ini `[interface] menu_buttons=0`):
  - Wraps `cSC3MainMenu` Init (vt+0x24) and GZOnCommand (vt+0x1e0). After the stock Init it adds two
    `cSC3WinMainMenuBtn` (ids 0x712bf5c6 / c7) and their labels with the stock recipe (our caption, outline 0x405a78 /
    0x786048).
  - The sheet is loaded from the BMP beside the DLL. Covered pixels are blended with the stock picture under them (the
    exact Maxis recipe), the rest is keyed. The 5,606 edge pixels are registered with MENUMASK (hook at the end of
    `rz_mk_build`), so a custom `menu_bg.bmp` re-blends them like the stock buttons.
  - Our ids run inline, like Preferences. Multiplayer calls `mpui_open()` (sc3mp `mp_ui_open`, a child of the menu). The
    button exists only when sc3mp.dll exports it and MPUI is on. Styles calls `GetProcAddress(sc3resize.dll,
    "sc3_styles_open")` (contract agreed with stylesets). When that export is missing or returns 0, it opens a stub
    window ("Estilos", "Disponible con el mod de estilos.", Cerrar).
  - Mods page: the checkbox "Botones Multijugador y Estilos en el menú" applies live at the menu (hide / show or add).
  - Positions are set in 800x600 frame coordinates and converted to menu-local. `SC3RESIZE_MENUBTN_POS="x1,y1,x2,y2"` is
    there for layout tests.
- `re/harness/src/sc3resize.c`: include, config and install in DllMain, the MENUMASK hook, and the mods page row
  (`MP_MBT_BOX` 0x02F95D40).
- Text: 6 keys in all 7 tables (`sc3lang.py check`: 0 missing, 0 format mismatches, 0 outside cp1252).
- `re/scripts/build_mod.ps1` copies `re/harness/art/menubtn_*.bmp` beside sc3resize.dll. `stage_lan_release.py` ships
  them to `Apps\` and marks them as ours.

## Game-side checks (dev\menubtn tree, posted input + SC3RESIZE_FRAMEDUMP, `re/tools/mbt_lab.py`)

| run | case | result |
|---|---|---|
| r2..r3, r7 | es, Normal 800x600, stock picture | both buttons and labels drawn. Hover steps frames and turns the label yellow (0xffff20) like stock. The Styles click opens the stub. Its Cerrar closes it with no ghost and releases capture. The Multiplayer click opens sc3mp's window inside the menu (log `MPUI> Multiplayer window requested`) |
| r3 | mods page: untick, OK | our buttons and labels hidden at once. Tick again, OK: back. Ini written `menu_buttons=1/0` |
| r6 | `SC3RESIZE_MENUBTN=0` | log `MENUBTN> off`. Our two regions are pixel-identical (0 px differ) to the live-hidden menu of r3 |
| r4 | en text (English-UK swap in my tree only, restored) + owner `menu_bg.bmp` | "Styles" / "Multiplayer" in game font. Edges re-blended on the custom picture with no stock-colour fringe (300% crop) |
| r5 | Auto scale (MENUSCALE x1.4667, client 1180x880) | posted clicks at scaled points reached both buttons (`Styles clicked`, `Multiplayer clicked`). The picture is a desktop grab, because FRAMEDUMP is not written under MENUSCALE |
| static | CLOSEX (our own) calls the menu's vt+0x1e0 with 0x712bf5c4 | passes through the wrapper unchanged. Menu detection by the object's vtable pointer (SC3U+0xd2c20) is unaffected (only slots are patched) |
| static | exchbtn | the RCI globe, not the main menu: no shared hook |
| static | SC3KU 2026-11-09 | no main-menu hooks of its own (its sc3resize is an older copy of ours). v2026.12.03 is not on disk |

## Pictures (`owner_shots\`, JPEG about 1400 px)

01-02 generator output on the stock menu (before the game wiring). 03 in game, Spanish, 100%. 04 English on the owner's
picture. 05 new sheets next to stock ones from the same in-game frame, 200%. 06 hover frames, 200%. 07 switch off / on
and the Styles stub. 08 the mods page row. 09 the Multiplayer window opened from the button. 10 Auto scale (desktop grab,
see below).

## Honest read against the stock art

At 100% the two sheets sit in the composition and read as part of the menu. Paper, grid, border, curl, flutter, edge
blending and labels match the stock recipe. At 200% the props give them away to a careful eye: they are clean low-poly
shapes, and the Maxis props are detailed pre-renders (dithered textures, specular highlights). The generator can take
richer models later. The pipeline (render, BMP, runtime blend, MENUMASK) does not change for that.

## Follow-up 1: city -> menu -> city -> menu, then Quit (orchestrator, 2026-12-06)

The stock game offers no way from a city back to the main menu that posted input can reach. `cSC3CmdMainMenu` (command
0xc124039a) is made only by `cSC3CmdFactory::CreateCommand` 0x00411523, no hotkey binds it, and the options flyout has
Save, Load, New City and Quit, nothing else (checked item by item). So the test uses a test-only trigger:
`SC3RESIZE_MENUBTN_TEST=1` arms a thread timer on the game thread. When the file `<mods dir>\mbt_tomenu` appears, the
timer runs `cSC3CmdMainMenu::Execute` 0x004119bc (prologue bytes checked). It is never set for players.

Run c3 (`dev\menubtn\inst\shots\c3`, picture `11_cycle_city_menu_city_menu.jpg`), log lines:

```
TEST: back to the main menu (cSC3CmdMainMenu::Execute)
menu Init 0x1685EE10:
5784 of 6145 edge pixels registered with MENUMASK
2 button(s) added; menu 0x1685EE10 has 19 children        <- 15 stock + our 2 buttons and 2 labels
Styles clicked / styles stub window opened / styles stub closed
menu buttons off from the mods page; menu 0x1685EE10 has 20 children   <- + the hidden stub
(Load City from the menu, Craterville, then back to the menu)
TEST: back to the main menu (cSC3CmdMainMenu::Execute)
stub of an earlier menu released at the new menu Init      <- the second menu is a new object
menu buttons on from the mods page; menu 0x1685FA70 has 19 children    <- no duplicates
Styles clicked / styles stub window opened / styles stub closed
Multiplayer clicked / MPUI> Multiplayer window requested
```

- Duplicates: none. Each menu object has exactly our 2 buttons and 2 labels (19 children with no stub).
- MENUMASK: registered once (a single "edge pixels registered" line). The second menu reuses the same entries.
- Switch between the visits: turned off on menu A, so menu B was built without our buttons (its Init adds nothing when
  off). Turned on at menu B, the buttons were added live.
- **Bug found and fixed:** in the first cycle (run c2, older build) the Styles stub from menu A was still held. On
  menu B the Styles click re-showed that orphan window and nothing appeared (`c2\menuB_stub.png`). Now the stub is
  released at the next menu Init (when its parent is not that menu) and again at open time if its parent is not the
  current menu.
- Hover and clicks on menu B: the frames step and the label highlights. Styles opens the stub, Multiplayer opens sc3mp's
  window.
- Quit from menu B (Salir, OK, "save the game?" No): the process exited in about 4 s with no fault from our code. The log
  holds 24 `VEH FAULT` lines against 16 in a run without these steps. The 8 extra are the same first-chance READ fault
  inside KERNEL32+0x1CA9E (the IsBadReadPtr probe) with `sc3mp.dll` on the stack, at the moment the Multiplayer window
  opens (4) and closes / shuts down (5). They are handled, and the same signature is in every child's startup log.
- A stock oddity of this command path: a menu reached from a city is drawn over the city view, not over the menu
  picture, and the stock sheets show their 3 px background margins there. This is stock behaviour, the same with our
  buttons hidden.

## Follow-up 2: labels stay inside the menu window in every language

The label is centred on its point and then clamped to [4, 636] in the 640-px menu window (`MBT_LBL_MARGIN` 4). A shift
is logged. Widths measured in the label font in game (test-only `SC3RESIZE_MENUBTN_MEASURE`):

| lang | Multiplayer label | px | shift | Styles label | px |
|---|---|---|---|---|---|
| es | Multijugador | 141 | -3 | Estilos | 70 |
| en | Multiplayer | 126 | 0 | Styles | 62 |
| fr | Multijoueur | 130 | 0 | Styles | 62 |
| de | Mehrspieler | 127 | 0 | Baustile | 85 |
| it | Multigiocatore | 156 | -10 | Stili | 43 |
| nl | Multiplayer | 126 | 0 | Stijlen | 69 |
| sv | Flerspelarläge | 149 | -7 | Stilar | 57 |

The es and sv shifts are from the game log. The Italian shift is computed from its measured width (the label would end at
568 + 156/2 = 646, past 636). en, fr, de and nl fit without a shift. The Styles labels never reach the left limit (the widest, "Baustile", starts at local 35). Picture
`12_labels_sv_de_200.jpg` (sv and de in game, 200%).

## Not covered / needs owner check

- A Windows Firewall prompt for `dev\menubtn\tree\Apps\SC3U.exe` (sc3mp asks for network access) came up during run r5
  and stays on the desktop. I did not answer it. It covers part of picture 10.
- The real `sc3_styles_open()` path waits for the stylesets merge. The stub path is what ran here. (Round 2: stylesets is
  on main, the real window opens.)

# Round 2 (2026-12-06): animation, MAXIS stamp, font

Owner, verbatim: "I want changes, and then also make sure they are animated, they have the maxis logo at the bottom the
same way the others do, and use the same font, which i believe it's closer to times new roman, maybe we need to RE and
optimize font on main menu".

Verdict: built and checked in game. The two sheets now move as much as the stock ones on hover, carry the MAXIS stamp in
the stock place and size (copied at run time from the game's own sheet, so nothing of EA's ships in our files), and their
labels were already the stock font: same face, size, colours, shadow and draw call, measured identical in game. The
"optimize font" part is costed below, not built. Both buttons still open their windows (Styles now opens the real
stylesets window), the city -> menu -> city -> menu cycle has no duplicates, the owner's `menu_bg.bmp` blends, and all 12
mods build.

## 1. Animation: what the stock button plays, and what was missing in ours

Stock code (exe, CodeView names):

| what | evidence |
|---|---|
| timer | `cSC3WinMainMenuBtn::GZPaint` 0x00439ca0: when `GetTickCount() - this+0xd4 >= 0x65` (101 ms) it calls `tImageInfo::AdvanceFrame` 0x0043a2ae, so one step per 101 ms, only while a repaint happens |
| frames | `tImageInfo::SetFrame` 0x0043a252: frame > 7 wraps to 0; 0..3 top row, 4..7 bottom row of the sheet |
| states (this+0xd8) | 0x65dcc508 idle (no stepping), 0x65dcc509 hovered (steps, loops), 0x65dcc50a mouse left without flag 0x10 (keeps stepping until frame 0, then idle), 0x65dcc50b / 0x65dcc50c click sheet playing / done. The constructor 0x00439a74 sets flags (this+0xd0) 0x14 and state 0x65dcc508 |
| hover | `GZOnMouseMove` 0x00439f5f takes the capture; `GZOnCaptureChanged` 0x00439fa3 sets 0x65dcc509 and `set_label_highlight(1)` 0x0043a069. On release: with flag 0x10 idle at once, the frame stays where it is (with flag 8 it jumps to 7); without 0x10 state 0x65dcc50a |
| click | `GZOnMouseDownL` 0x00439ed1: without flag 1 it sends `{3, 1, id}` at once (no pressed picture). With flag 1 it plays the click buffer (`SetClickBuffer` 0x00439b66, vt+0x1f0) frames 0..7 and posts the command at frame 7 |
| per button | `cSC3MainMenu::Init` 0x0043a8b9 (flags through vt+0x1f8 `SetMainMenuBtnFlag` 0x00439bd3): Salir gets a click sheet (0x22729931, the door, vt+0x1f0, which also sets flag 1) and flag 0x10 cleared, so it plays on to frame 0 after the mouse leaves; the MAXIS logo button (0x712bf5c3) gets flag 8 set and 4 cleared (plays once and holds frame 7). The other six keep the default 0x14: loop while hovered, stop on the current frame when left. `DoMessage` 0x00439c24 `{3, 0x15de1735, id}` -> `reset_animation` 0x0043a03c puts frame 0 back |

Our two buttons are made by the same `create_main_menu_btn` 0x0043b3b2 and keep the default flags 0x14, so they already
ran the exact stock behaviour of the six regular buttons (round 1). What was wrong was the art: our eight frames barely
differed.

Frame-to-frame change, per step, mean grey difference / share of pixels changing more than 8 levels (paper and props, the
transparent edge excluded):

| sheet | per step |
|---|---|
| stock (6 paper sheets) | 7.6..16.8 / 27..49% (Terreno 9.5..10.8 / 28%, Escenario 12.5..16.8 / 41..49%, Cargar 10.2..11.9 / 35..37%) |
| ours, round 1 | 4.8..5.8 / 11..14% |
| ours, round 2 | Multiplayer 8.9..11.4 / 36..45%, Styles 9.2..10.5 / 40..43% |

What moves on the stock sheets (looked at frame by frame): the whole paper ripples (a bend travels across it, corners move
0..3 px), the light on it shifts with the bend, and the props are animated (Escenario: fire, green smoke and cars on the
road). Round 2 generator (`re/tools/menubtn_render.py`):
- paper: a travelling wave (1.4 crests across the diagonal, 3x round 1's slope, same 0..3 px corner travel), stronger
  diffuse light and a moving sheen;
- Multiplayer: both screens scroll their map and blink a cursor, the drive LEDs blink out of phase, the cable now lies on
  the paper (round 1 drew it 0.3 px above it and the flutter hid it on some frames) with two data packets running along it,
  one each way;
- Styles: the flag on the hall waves, a glint runs down the glass tower, the red beacon on its mast blinks, the chimney
  smokes (four puffs, drawn past the paper edge like Escenario's smoke).

In game (posted hover, 60 presents per button, `r2_03`, `r2_04`): stock Jugar escenario and both new sheets step on the
same presents, and every sequence repeats exactly after 8 steps (0 pixels differ between step i and step i+8, all three).

## 2. The MAXIS stamp

What the stock art has (looked at Cargar, Escenario and Inicial frame 0 at 8x and 12x): in the paper's near corner, inside
the inset border, a block whose two short sides (along the paper's depth axis) are heavy dark blue strokes and whose two
long sides are thin lines. Inside the block a thin ellipse (a circle on the paper, seen at a slant), and five small dark
blue letters M A X I S spaced along the block's centre line, crossing the ellipse. The block keeps about the same screen
size on every sheet, not a share of the paper: Cargar 46 x 26 px, Escenario 41 x 22, Inicial 36 x 19.

Built:
- The generator draws the block in that place and size (40 x 22 px, `TB_UV` 0.505..0.905 x 0.650..0.905 of the paper,
  heavy short sides, thin long sides) and leaves its inside empty. It appends the block's three corners per frame after the
  BMP pixels ("MBTS" trailer, ignored by image readers), and stops with an error if any prop pixel lands inside the block
  (props were moved back 8..10 px for that).
- sc3resize (`mbt_stamp`, `mbt_src_load`) reads `MAIN.IXF {0x82b9b75c, 0x22729932}` (Cargar, 1092x436) once, takes frame 0's
  logo window (block corner (155.5,160.5), long side (41,20.5), short side (-13.5,22.5) px, window s 0.05..0.96 by
  t 0.12..0.90 so the stock block's own strokes stay out) and, for each of our frames, maps every pixel of our block back
  into it (3 x 3 sub-samples, bilinear). Our colour is multiplied by stock / paper white per channel (white = the 90th
  percentile of the window, measured (214,223,255)), so only the ink comes over and our paper keeps its tint. Log: `stamp
  source ... read in 2.1 ms`, `MAXIS stamp copied into 5302 pixels in 3.3 ms`. A whole menu Init with both sheets takes
  about 15..21 ms.
- Nothing from EA is in our BMPs: without `MAIN.IXF` (or with `SC3RESIZE_MENUBTN_STAMP=0`) the block stays empty.
- Labels moved so the stamp shows, the way stock Escenario places its label just above its block (6 px over it): Styles
  `ly` 108 -> 80. Multiplayer cannot go up (its label would run into "Jugar escenario", screen y 144..173, x to 576, ours
  from 572), so it goes under the letters: `ly` 120 -> 128 (label over the block's bottom edge only). Label x positions and
  the 7-language widths of round 1 do not change.

## 3. Font

The stock labels are not in the art. They are drawn by the game:
- `cSC3WinMainMenuLabel::GZPaint` 0x0043980b draws the caption twice through the font's vt+0x98: first at +1,+1 with the
  colours [2] (black) / [3] (the button's outline colour), the shadow, then in place with fore / back, or with the
  highlight colours while hovered (`get_flag(1)`).
- `SetFontInfo` 0x004398c1 stores the font and turns the six `tFontColors` into display colours (vt+0x184); the menu passes
  `RZ::WCM()` 0x0047037b vt+0x14(0x10), font slot 0x10, which `cSC3App::ctrlmgr_setup` 0x0040efd8 fills from SERIF17.FBF
  (`re/analysis/UI_STYLE.md`): a 640x145 8-bit sheet, 29 px line, 15 coverage levels, drawn glyph by glyph by GZServiceD
  `FUN_10006e54` with the palette ramp from the text colour. The seven language folders carry byte-identical FBF files.
- Ours use the same calls, the same slot and the same colour table (fore 0xffd778, highlight 0xffff20, shadow 0), so they
  are the same face, size, colour, shadow and baseline. Measured in game: idle ink (248,212,120) on stock and ours, hover
  (248,252,32) on both; the stock "uga" of "Jugar" against ours in "Multijugador": ink IoU 0.959 (the anti-aliased edges sit
  over different backgrounds). Picture `r2_02`.
- The owner's "closer to Times New Roman" matches the font study: of 21 serif families, Times New Roman scores closest to
  SERIF17 (0.670, `UI_STYLE.md`).

Why it can look worse than it should: at the owner's scaled menu (MENUSCALE, x1.5 at 1200x900, Auto at other sizes) the
whole 800x600 frame is resampled bilinear (`g_ms_filter` 1), so every label, stock and ours alike, is a magnified bitmap
and blurs (picture `r2_01`, right half). NATIVETEXT, which redraws text sharp at the factor, runs only in the city HUD pass
(`nt_hud` / `nt_dlg`); the menu path has no such pass.

Options to "optimize font on main menu" (not built, owner's call):

| option | result | cost |
|---|---|---|
| A. NATIVETEXT on the scaled menu, look B (SERIF17 rebuilt at the factor) | the same letters, sharp at x1.5 and Auto | one child round: the glyph records already follow the pixels into the menu frame (`nt_blt`); add a pass to the MENUSCALE compose that erases each label's ink from the scaled image and draws its records at the factor, reusing `nt_*`. Risks: hover repaints only the button's rect (partial presents must redraw the label too), the highlight colour swap, labels over the sheets' blended edges. Test x1.5, Auto, 7 languages |
| B. Same plumbing, look A (a TrueType serif, Times New Roman the closest) | sharper still, but different letter shapes from SERIF17 | A plus picking the face; looks less like the stock game |
| C. Nothing at 800x600 | | there the font is drawn 1:1 and is already pixel exact |

## 4. Checks (dev\menubtn tree, posted input + FRAMEDUMP / MENUSCALE_DUMP, `re/tools/mbt_lab.py`)

| run | case | result |
|---|---|---|
| r2e, r2f | es, 800x600, owner `menu_bg.bmp`; then 1200x900 (x1.5) | both sheets, stamps and labels drawn; edges blend on the owner's picture (6432 of 8118 edge pixels registered with MENUMASK); hover steps and the label turns yellow; picture `r2_00`, `r2_01` |
| r2f | x1.5, posted clicks at scaled points | `Styles clicked` -> `sc3_styles_open() opened the Styles window` (stylesets is on main now, the stub no longer shows); `Multiplayer clicked` -> `MPUI> Multiplayer window requested` |
| r2c | start in Craterville, test trigger to the menu (A), Cargar ciudad, No, Craterville, back to the menu (B), both clicks, Salir, OK, No | menu A and B each 19 children (no duplicates), MENUMASK registered once, B's hover animates, Styles and Multiplayer open their windows on B (`r2_05`), exit 3 s after the last No |
| static | `SC3RESIZE_MENUBTN=0` | unchanged since round 1: the install returns before any hook |
| build | `sc3dev build menubtn` | loader + 12 mods built, no warning from the MENUBTN block |
| art | `menubtn_render.py render` again | byte-identical BMPs |

Log of run r2c: 392 handled first-chance faults, 369 of them in 4 s while the city loaded from the menu. Their callers are
sc3resize.dll+0x763DD / +0x765B0, the core city-view resize code (its strings there: "fresh city view", CLOSEFLY, UITOGGLE),
probing 0x7F7F7F7F and a freed address through IsBadReadPtr. Not the MENUBTN block; attributed by code location, not by an
A/B run.

## Pictures (`owner_shots\`, JPEG about 1400 px, GIF)

`r2_00` full menu at x1.5 on the owner's picture. `r2_01` stock Jugar escenario next to the two new buttons, 1:1, at
800x600 and at x1.5, idle and hover (the "pressed" note: no stock button has a pressed picture, only Salir's click sheet).
`r2_02` 2x zoom of the stamps and labels, with Ciudad Inicial. `r2_03` the hover loop as a GIF, 2x, 101 ms per step.
`r2_04` the same 8 steps as a strip. `r2_05` both clicks on the second menu reached from a city.

## Files (dev\menubtn\wt, uncommitted)

- `re/tools/menubtn_render.py`: animation, block, stamp map trailer, stamp check
- `re/harness/art/menubtn_mp.bmp`, `menubtn_styles.bmp`: regenerated (with the trailer)
- `re/harness/src/sc3resize_menubtn.c`: stamp copy (`mbt_src_load`, `mbt_stamp`, `SC3RESIZE_MENUBTN_STAMP=0`), trailer read,
  label positions, QPC timings in the log
- `re/tools/mbt_lab.py`: steps `burst:`, `size:`, `msdump:`
- `re/sessions/STATUS_menubtn.md`
- MAIN `verify/menubtn/RESULTS.md` (this section), `verify/menubtn/owner_shots/r2_*` (never committed)

# Round 3 (2026-12-06): the MAXIS stamp follows the sheet

Owner, verbatim: "la hoja de maxis en la animación no sigue el estilo de la hoja".

Verdict: fixed and checked in game. The stamp on our two sheets was not part of the paper. It slid inside its block
by up to 3.9 px during the hover, its corner of the paper twisted 3x more than stock, the block floated off the border
with pale thin strokes, and the copied letters carried Cargar's paper blotches. Now the block sits on the border with
the stock stroke weights and ink, the near corner moves as one piece like stock, and the ring and letters are mapped
through the same surface the paper is drawn with (0.01 px apart). Pictures `r3_00` to `r3_03`.

## 1. Measured first (stock sheets from MAIN.IXF, ours = round 2 as the game showed it)

Tools (scratch, they read stock pixels): per-frame sub-pixel match of the block's ink, paper-edge line fits at the near
corner, cross profiles through the block. Stock = Cargar, Jugar escenario, Ciudad inicial, Nueva ciudad.

| what | stock | ours, round 2 | ours, round 3 (in game) |
|---|---|---|---|
| stamp travel over the 8 steps | dy 1.9..2.6 px, dx <= 0.4 px, one smooth rise and fall | dx 0.9..1.1, dy 1.4..1.5 px | dy 2.6 px, dx <= 0.3 px, same shape as stock |
| near edge turn over the loop | 2.5..3.4 deg | 8.6 deg (both sheets) | 2.9 deg |
| stamp position against the paper corner, spread over the loop | 2.1..4.5 px across, 1.3..2.9 px down | 4.6..8.9 / 5.4..7.4 px | 4.3..4.4 / 2.4..2.5 px |
| ring and letters against the paper under them | printed on it (0 px) | 1.2..3.9 px off, a different amount every frame (3-corner affine copy on a curved surface) | 0.01 px (the paper's own surface) |
| block sides against the paper edges beside them | Cargar 0.8 / 0.5 deg | 6.5 / 6.6 deg (the corner curl lifted the edges, the block lay flatter) | 0.2..0.4 deg (bottom side), 1.4..1.5 deg (right side) |
| block corner angle on screen | 94..112 deg (paper's own projection: Cargar 93, Escenario 107.5, Nueva 112.5) | 111 deg | 105..106 deg |
| where the block sits | its bottom side IS the inset border, its right heavy side lies on the right border | 1 px inside the faint inner line, 4 px inside the border | on the border (u1 = v1 = border centre) |
| heavy short sides | 2..3 px of (33..41, 43..53, 137..161) | 1 px of (74..75, 83..84, 190..193) | 2.8 px, ink (31, 43..44, 138..139) |
| thin top side | 1 px, visible | 0.4 px, erased by the blur | 1 px |
| paper inside the block | the same paper (Cargar inside (192,205,255), beside (198,214,255)), no grid lines | filled lighter (240,245,255), then darkened 19..23 levels and greyed by Cargar's clouds (inside (192,200,233), beside (211..215,218..222,255)) | the same paper (Estilos inside (198,202,235), beside (205,213,248) and (198,205,233)), grid stops at the block |

Cause of the slide: round 2 sent the block's three corners per frame and copied the stamp with one affine map, but the
paper under the block was curved (the travelling wave crosses the block, wavelength 0.63 of the paper against a block of
0.40 x 0.25), so the inside of the block moved differently from its corners every frame. Cause of the grey look: the
ink was transferred as "stock pixel / Cargar paper white", which also brought Cargar's paper variation across.

## 2. Fix

Generator (`re/tools/menubtn_render.py`, our own art, no stock pixel read):
- **Rigid near corner.** Within the block plus 0.05 of the paper, out to the edges, the height is a plane (the curl's
  least-squares plane there) that rises and falls with the wave's value at the block centre, plus the slow rock and a
  small tilt (3.4 / 2.6, tuned to the stock 2.5..3.4 deg edge turn). A smooth step over 0.22 of the paper hands over to
  the free ripple (`RIGID_M`, `RIGID_FALL`, `RIGID_TILT`, `rigid_weight`).
- **Block on the border.** `TB_UV` (0.535, 0.680, 0.934, 0.934): bottom side on the border, right heavy side on the right
  border, heavy sides 14/512 of the paper (2.8 px) in (36,46,150), thin top side 5/512 (1 px). No fill. The grid and the
  faint inner line are drawn on their own layer and cleared inside the block.
- **Mesh trailer.** "MBTS" version 2: per frame the block as a 17 x 9 grid of frame-pixel points, from the same
  projection and height the paper is drawn with (`TB_MESH`). Measured against the paper as drawn (22 x 22 piecewise
  linear): 0.01 px in every frame.
- Animation strength after the change: 7.8..12.2 grey levels on 30..42% of the pixels per step (stock 7.6..16.8 on
  27..49%, round 2 8.9..11.4 on 36..45%).

Mod (`re/harness/src/sc3resize_menubtn.c`):
- Reads trailer v2 (`MBT_MESH`). A v1 trailer is logged and ignored.
- Source: Cargar frame 0 is still the source (the largest stock block, 46 x 26 px). It is rectified through its own
  block corners, so its tilt does not come over, and turned into ink coverage once: a = (P - R) / (P - 41), P = the
  brightest red in the 7 x 7 neighbourhood, then (a - 0.11) / 0.45 clamped. The median coverage of its paper is 0.10.
  A 0.16 floor also cut the faint right arc of the ring, 0.08 let haze through (compared on the same frames).
- Copy: every grid triangle rasterized at 4 x 4 sub-samples, (s, t) interpolated, coverage read there. Ink = our
  pixel x (1 - a (1 - K)), K = our block ink over our paper (36/244, 46/248, 150/255), so the letters are the same ink as
  the strokes and take the paper's light like them.
- Cost in game: coverage built in 4.4 ms once, 1.7..6.2 ms per sheet. No EA pixels in our files, as before: with
  `SC3RESIZE_MENUBTN_STAMP=0` the block stays empty.
- The C copy against the Python model of it, in-game idle frame: identical apart from RGB565 rounding and the labels.

The run-time copy from Cargar warps well enough: once rectified through Cargar's block and mapped through our mesh, the
letters and ring land on our surface with no visible residue of Cargar's perspective. Copying from the stock sheet
closest in tilt was not needed.

## 3. Checks (dev\menubtn tree, posted input + SC3RESIZE_FRAMEDUMP / MENUSCALE_DUMP)

| run | case | result |
|---|---|---|
| r3a | 800x600, stock picture, hover bursts on our two and on Cargar, Escenario, Inicial, Nueva | all six play their 8 steps. Measurements above taken on these in-game frames |
| r3c | start in Craterville, test trigger to menu A, Styles (real stylesets window opens, Cerrar), Multiplayer (window opens, Cerrar), Cargar ciudad, No, Craterville, trigger to menu B, hover, both clicks again, Salir, OK, No | menu A and B each 19 children, MENUMASK registered once, the stamp copied again on B (1.7 ms per sheet), both windows open on both menus, exit 2 s after the last No |
| r3c faults | 42 handled first-chance faults | 41 are the KERNEL32+0x1CA9E IsBadReadPtr probe seen in every run, 1 is C0000096 at SC3U.exe+0x84122, 59 ms after start, before any menu (stock startup). None in the MENUBTN code |
| r3d | fresh start at the menu, client 1200x900 (MENUSCALE x1.5) | picture `r3_02`. Note: a menu reached from a city does not go through MENUSCALE (it draws over the city view), so x1.5 needs a fresh start |
| r3_stamp0 | `SC3RESIZE_MENUBTN_STAMP=0` | log `stamp copy off`, 0 pixels copied, blocks empty, both buttons there |
| r3_menubtn0 | `SC3RESIZE_MENUBTN=0` | log `MENUBTN> off`, stock menu |
| build | `sc3dev build menubtn` | loader + 12 mods built, no warning |

## Honest read

At 2x, next to Cargar and Nueva, our block now reads as printed on our paper: it shares the border, the ink and the
motion. Remaining differences a careful eye can find:
- our ring's right arc is fainter than Cargar's (it is faint in the source too, and the haze floor trims it);
- our paper has a heavy border plus a faint inner line, stock has one line (round 1 design, unchanged here apart from the
  block);
- our block's right side is 1.4..1.5 deg off the paper's right edge, Cargar's 0.5 deg;
- outside the near corner our paper still ripples harder than stock (round 2's animation request).

## Pictures (`owner_shots\`)

`r3_00` GIF, the hover loop in game: stock Jugar escenario next to Estilos and Multijugador at 2x, then the block of all
four stock sheets and of ours at 3x. `r3_01` the 8 steps as a strip, block crops at 2x, six rows (four stock, two ours).
`r3_02` full menu at x1.5. `r3_03` round 2 vs round 3 vs `STAMP=0` at rest, 3x, with stock Cargar and Escenario.

## Files (dev\menubtn\wt, uncommitted)

- `re/tools/menubtn_render.py`: rigid near corner, block on the border, stock weights and ink, no fill, grid cleared in the
  block, trailer v2
- `re/harness/art/menubtn_mp.bmp`, `menubtn_styles.bmp`: regenerated (trailer v2), byte-identical on a second render
- `re/harness/src/sc3resize_menubtn.c`: trailer v2 reader, coverage source, mesh rasterizer
- `re/sessions/STATUS_menubtn.md`
- MAIN `verify/menubtn/RESULTS.md` (this section), `verify/menubtn/owner_shots/r3_*` (never committed)

# Round 4 (2026-12-07, child menubtn4): the sheet follows the stock style, sharp menu labels

Owner, verbatim: (a) "la hoja de maxis en la animación no sigue el estilo de la hoja"; (b) picked "game font redrawn
sharp" for the labels that blur at x1.5.

Verdict: (a) fixed and checked in game: the two new sheets are now built like the stock sheets of the same paper size
(Terreno de ciudad real, Preferencias) in every frame and at rest. (b) built and checked in game: at any MENUSCALE factor
every main menu label, stock and new, is drawn with SERIF17 at the final size. Switch, mods page row, 7 languages.

## (a) Measured first, frame by frame

Stock = the 6 paper sheets decoded from MAIN.IXF (all 8 frames each); ours = the generator output with the run-time stamp
applied by a Python model of `mbt_stamp` (the round 3 C copy matched it), then confirmed on in-game frames (run r4a,
`r4_01`, `r4_02`). Scratch tools only (they read stock pixels).

| what | stock | ours, round 3 | ours, round 4 |
|---|---|---|---|
| title block size | 0.21..0.24 of the paper's near-left edge: Cargar 46 of 202 px, Terreno 24 of 103, Preferencias 23 of 108, Nueva about 45 of 185. Escenario is the exception (34 of 85, 0.40: its paper is small in the frame). Block corners fitted per sheet (`reg.py`, Cargar fit = round 3's hand numbers within 0.8 px) | 0.40, 40 x 22 px | 0.24, 24 x 14 px (Terreno 23 x 13, Preferencias 24 x 14 from the fitted corners, whose frames and papers match ours: 103 / 108 px edge, ours 100) |
| inset border | ONE line, 1 px of (123..148, 142..162, 222..255), 2..3 px inside the paper edge | 2.2 px of (92,104,222) plus a faint second line at 0.085 of the paper (the "double border") | one line, drawn 1 px (128,146,236); after the print blur it measures 2 px of (153..155, 165, 220..225), 3 px inside the edge |
| board edge under the two near sides | a dark slate band on every sheet: 5.1..5.4 px tall (vertical, with its anti-aliased row), (41..49, 60..85, 66..90). Ring 1 of every sheet is the copied background, rings 2+ are art (`ring.py`), so the band is paper art | none (1.3 px of light (150,160,205)) | 4.7..4.8 px of (44, 63, 79) |
| the stamp's "right arc" | NONE on any sheet: rectified through their own blocks, Cargar, Terreno, Preferencias and Nueva all show the same mark: crescent on the left, a top arc that ends at 0.7 of the block, no right arc (`rect4.png`) | fainter than the screen look of Nueva / Terreno | same as stock: there is nothing to add |
| stamp ink (rectified, mean coverage: crescent / letters / top arc) | Terreno 0.234 / 0.231 / 0.149, Preferencias 0.232 / 0.246 / 0.152 | 0.305 / 0.297 / 0.177 at the new block size (copy curve (a - 0.11) / 0.45) | Estilos 0.240 / 0.230 / 0.144 (curve ((a - 0.10) / 0.70)^1.4). Multijugador's copy is the same pixels (`rect_t5.png`); its zone means read 0.201 / 0.330 / 0.241 because its paper under the block is lit differently (zone paper reference 0.168 vs 0.205) |
| heavy block sides | 2 px wide at Terreno / Preferencias, read on the 8x and 7x pixel grids (`g_ter.png`, `g_pref.png`); a row-darkness integral was tried and dropped, the crescent falls in its window | 2.8 px | 1.7 px (9/512 of the paper) |
| corner travel over the loop (lowest silhouette point) | Terreno y 119..121, Preferencias 130..132: 2 px | 4 px (133..137) | 2 px (134..136 / 135..137) |
| near-left edge turn over the loop | 2.5..3.2 deg | 4.3..4.4 deg | 3.0..3.1 deg |
| edge off its straight line (ripple bending the edge) | 1.0..2.4 px | 0.9..3.5 px | 1.4..2.5 px |
| paper-only change per 101 ms step (props excluded) | 6.3..11.8 grey levels on 21..37% of the paper | 7.2..11.5 on 29..47% | 5.9..7.8 on 21..31% |
| stamp travel | dy 1.9..2.6 px, dx <= 0.4 (round 3) | dy 2.8 px | dy 2.0 px, dx 0.1 |
| paper brightness (grey percentiles p2 / p10 / p50 / p90) | 135..153 / 158..184 / 202..230 / 239..247 | | 156..158 / 175..184 / 210..215 / 237..238 |

So round 2's ripple (made to match the WHOLE stock frame change, which on the stock sheets comes mostly from the props:
fire, smoke, cars) bent our paper into S-curves; the stock paper bends as a whole and the light moves on it.

## (a) Fix

Generator (`re/tools/menubtn_render.py`, our own art, reads no stock pixel):
- `TB_UV` (0.722, 0.790, 0.955, 0.955): the stock share of the paper (24 x 14 px), still on the border in the near corner.
- `BORDER` one 1 px line 0.045 in, `INNER_LINE` False (the second line is gone), `TB_THIN` top side in the border's weight,
  `TB_HEAVY` 9/512.
- `EDGE` the board edge: 6.5 px deep, (46,66,82) facing the viewer, (40,58,72) facing right, lit along its top lip.
- `AMP, WAVE_K` 2.2, 6.0 (was 2.6, 10.0): one long bend instead of 1.4 crests.
- Art re-rendered: byte-identical on a second render.

Mod (`sc3resize_menubtn.c`): copy curve ((a - 0.10) / 0.70)^1.4 (`MBT_A_LO`, `MBT_A_SPAN`, `MBT_A_GAM`); label points: Estilos
6 px over its block (ly 87, like Escenario), Multijugador under its sheet's corner (ly 150, screen y 198..227, like Salir's
label under its door): with the block now in the corner its old place (ly 128) covered the stamp.

In game (r4a, 800x600, posted hover bursts): `MAXIS stamp copied into 1822 / 1840 pixels`, all six sheets play 8 steps.

## (b) Sharp labels: what the game has, and what was built

- `cSC3WinMainMenuLabel::GZPaint` 0x0043980b (vtable 0x004d2824 slot 0x144) draws its caption twice with font slot 0x10
  (SERIF17): the drop shadow at +1,+1 with the drop colours, then the caption with the normal or (get_flag(1)) highlight
  colours. Each glyph goes through GZServiceD 0x10006e54 from the text loops 0x100072e2 / 0x1000736f (x steps by the glyph
  advance, font vt+0x64). Partly covered pixels are opaque and mix fore with back (palette ramp 1..16).
- **SERIF17 has no larger size**: the game ships 8 FBF fonts (MAIN9, MAIN10, SYSTEM9, TITLE9, TITLE12, SERIF17,
  systemloadsave, systemloadsavebat), byte-identical in all 7 language folders; SERIF17 (29 px line) is the only serif and
  the largest (`re/analysis/UI_STYLE.md`). So the glyphs are rebuilt at the factor from their 15 coverage levels (NATIVETEXT
  look B: bicubic, contrast x 0.9 factor), plus an opacity mask so the dark rim (back colour) comes out as in the game.
- Measured in game: each label paints into ITS OWN buffer (draw-to [0 0 w 29]); mAreaAbsolute (+0x14) is its frame box.

New block `re/harness/src/sc3resize_menulbl.c` (MENULBL):
- wraps GZPaint: while the menu is presented scaled, the NATIVETEXT glyph detour takes each glyph (char, frame position,
  fore / back) and does not draw it, so the label's buffer has no ink and the frame under it is the clean art;
- after every MENUSCALE compose (`g_ml_post`) draws the labels of the live menu that are visible children, at the final
  size, sub-pixel placed; a label that changed (hover highlight) widens the next present's box (`g_ml_dirty`);
- at every present (`g_ml_present`) the labels follow the state: first scaled present, back to 800x600, a menu over a city
  view, the switch, or any window over the menu (the menu hidden by Preferencias, a non-button child such as the Styles or
  Multiplayer window, a later root window that overlaps it) -> every label is invalidated and repaints in the other mode,
  so a window over the menu hides the labels exactly as in the stock game. The city view window (id 0x6104489A, in the
  menu tree too, draws nothing at the menu) is not counted;
- `pMainMenuWin` is cleared after the menu's Shutdown / Release [CONFIRMED @ 0x0043e9d8], so the per-present read is safe.
- Switch: `SC3RESIZE_MENULBL=0`, `sc3resize.ini [interface] menu_sharp_labels=0`, mods page row "Textos del menú nítidos /
  Sharp menu text" under the menu buttons' row (live on OK). Hooks into shared code, each marked MENULBL: three function
  pointers in the MENUSCALE block (`rz_ms_full`, `rz_ms_partial`, `rz_mb_present`), one in NATIVETEXT's `nt_glyph`.
- Text: 1 key, 7 tables (`sc3lang.py check`: 822 keys, 0 missing, 0 format mismatches, 0 outside cp1252).

## (b) Checks (dev\menubtn4 tree, posted input, MENUSCALE_DUMP / FRAMEDUMP)

| run | case | result |
|---|---|---|
| r4a | 1200x900 (x1.5), es | 9 labels taken (7 stock + 2 new), drawn sharp (`r4_05`); hover highlight follows (Multijugador yellow, `r4_04`) |
| r4a / r4off | same frame, switch on vs off | edge sharpness (mean of the top 10% luminance gradients in each label box) +26..37% on all 9 labels; position: sub-pixel registration of the sharp label against the resized one, offset 0.00 px on all 9 (search step 0.25 px) |
| r4a / r4off | 1180x880 (x1.4663 / x1.4667, the Auto case) | sharp, highlight on a stock label while its sheet animates (`r4_08`) |
| r4a / r4off | 800x600 | labels drawn by the game: 0 pixels differ between switch on and off outside the two sheets that rest on another hover frame |
| r4a | back to 800x600 from x1.5, then x1.4667 | log `labels drawn by the game`, then `drawn sharp`, masks rebuilt for the new factor |
| r4a | Preferencias open at x1.5, then closed; Styles window open | menu hidden -> labels back to the game (none over the dialog); sharp again after Esc (`r4_11`). First build drew them over Preferencias: fixed by the menu-visible rule |
| r4en | English text (English-UK swap in my tree only, restored) + `SC3MODS_LANG=en`, x1 and x1.5 | "Start New City" .. "Exit", "Multiplayer", "Styles" sharp (`r4_07a`, `r4_07b`) |
| r4sv | `SC3MODS_LANG=sv` | "Flerspelarläge" (non-ASCII glyph) and "Stilar" sharp (`r4_09`) |
| r4en | mods page row, untick + OK at the menu | `sharp labels off from the mods page`, labels resized again at once (`r4_10`). First layout put the row beside the menu buttons' one, which overlapped its English caption: moved to its own row |
| r4c | start in Craterville, client 1200x900, test trigger back to the menu | menu drawn over the city view (stock path, not scaled): labels drawn by the game, all present |
| build | `sc3dev build menubtn4` | loader + 12 mods, no warning |
| cost | 10 s with the FPS overlay forcing a compose every frame | 4,912 glyphs drawn, 22 ms in total (about 4.5 us per glyph) |

## Residual differences (numbers above)

- Paper top brightness p90 237..238 against stock 239..247, and the violet cast toward the edges (round 1 design) stays.
- Per-step paper change at the low end of the stock range (5.9..7.8 against 6.3..11.8); edge bend up to 2.5 px (stock 2.4).
- Border after the print blur: 2 px of B 220..225 against stock 1 px of B 247..255. Board edge (44,63,79) against
  (49,71..85,74..90).
- Labels: one or two frames after the menu first appears scaled they are still the resized ones (the switch to sharp
  needs the first scaled present). Under a window over the menu they are the resized ones (the game's paint), by design.
- Not run: MENUSCALE nearest filter (`SC3RESIZE_MENUSCALE_FILTER=0`); game text in de / fr / it / nl / sv (the stock
  labels come from the game's own text; the drawing does not depend on the language, sv mod text checked).

## Pictures (`verify/menubtn4/owner_shots/`, JPEG about 1400 px)

`r4_00` GIF hover loop 2x (Terreno, Estilos, Multijugador, Preferencias). `r4_01` the 8 hover steps of the two new sheets
between stock ones. `r4_02` the near corner with the stamp, 4x, all 8 steps. `r4_03` round 3 vs round 4 at rest, 3x, with
stock Terreno and Preferencias. `r4_04` labels at x1.5 switch off vs on, 2x. `r4_05` / `r4_05b` full menu x1.5 on / off.
`r4_06` x1 Spanish. `r4_07a/b` English x1 / x1.5. `r4_08` Auto. `r4_09` Swedish mod text. `r4_10` mods page row.
`r4_11` windows over the menu.

## Files (dev\menubtn4\wt, uncommitted)

- `re/tools/menubtn_render.py`; `re/harness/art/menubtn_mp.bmp`, `menubtn_styles.bmp` (regenerated, ignored: `git add -f`)
- `re/harness/src/sc3resize_menubtn.c` (copy curve, label points)
- `re/harness/src/sc3resize_menulbl.c` (NEW, ignored: `git add -f`)
- `re/harness/src/sc3resize.c` (MENULBL hook pointers and calls, include, config + install, mods page row `MP_MLB_BOX`)
- `re/harness/src/sc3resize_ntext.c` (capture hook in `nt_glyph`, install condition)
- `re/harness/lang/{es,en,fr,de,it,nl,sv}.txt` (1 key: `menulbl.page_box`)
- MAIN `re/sessions/STATUS_menubtn4.md`, MAIN `verify/menubtn/RESULTS.md` (this section), MAIN `verify/menubtn4/owner_shots/` (never committed)

# Round 5 (2026-12-09, child menulbl2): sharp labels drawn over New City Options

Player report (Blitzprog, 12-08 release, `verify/forumread/FEEDBACK_2026-12-09.md`): with the New City Options dialog open
over the main menu (window 1829 x 1141), all nine main menu labels are painted on top of the dialog.

Verdict: fixed and checked in game. The labels now follow the game's own window stacking, per label, with no list of
known windows.

## Cause (measured in dev\menulbl2 at x1.5, then the 12-08 DLL at the player's size)

- While New City Options is open the game UNLINKS the menu from the root window: `cGZWin::ChildRemove` 0x00440848 ->
  `child_remove_absolute` 0x0044096a erases it from the root's list and calls its vt+0x30 with 0, so its parent pointer
  (+0x3c) reads 0. The menu still reports visible. The dialog is root child 0 (vtable SIMUI+0xAA8E8, [80 104 719 493]).
  Load City, Starter Town, Play Scenario, Real City Terrain and the Exit box do the same; Preferences and Credits hide the
  menu (vt+0x100 = 0); Styles and Multiplayer are children of the menu.
- Round 4's test read the menu's parent list, which was now empty, so it reported "no window over the menu" and kept
  drawing the captured glyphs. In stock nothing draws the labels at that moment (the menu is out of the tree).
- Round 4 also had the stacking order reversed. A child list is front first: `child_add_absolute` 0x00440892 pushes at
  the head, ChildToFront 0x00440a86 moves to the head, ChildToBack 0x00440b24 to the tail, the hit test walks from the
  head (0x00440d55), and `cGZWin::Plot` 0x004413ef (GZWIND copy 0x1001ed43) paints a window, then its children from the
  tail to the head. Round 4 looked for windows after the menu, which are under it.

## Fix (`sc3resize_menulbl.c`, MENULBL block only)

Per label, at every present, paint and compose (`mlb_state`):
- the path root -> ... -> menu -> label must exist in the live tree, found top-down from the root (no freed window is
  read), and every window on it must be visible. Otherwise the label is "not shown" and is not drawn;
- no visible window earlier in any list along that path, nor any visible window inside one, may overlap the label's box.
  At the menu's own level its buttons and labels do not count. Otherwise the label is "covered" and the game paints it,
  so the window hides it exactly as it hides the stock ink;
- a label whose wanted paint (sharp or the game's) differs from its last paint is invalidated alone. A window covering
  part of the menu (Multiplayer) leaves the labels outside it sharp.
- `SC3RESIZE_MENULBL_LOG=2` logs the root's children (front first) every 2 s. Each state change logs one line with
  the counts and the deciding window.
- Switches unchanged (`SC3RESIZE_MENULBL=0`, `[interface] menu_sharp_labels=0`, mods page row). No new text.

## Checks (dev\menulbl2 tree, posted input, MENUSCALE_DUMP / FRAMEDUMP)

| case | result (log) |
|---|---|
| 12-08 DLL, English, 1829x1141 (Auto x1.90), New City Options | the player's picture: 9 labels over the dialog (`menulbl2_01`, left) |
| fix, same | no label over the dialog (`menulbl2_01`, right). `9 not shown`, `menu unlinked` |
| fix, x1.5, es and en: New City, Load City, Starter Town, Play Scenario, Real City Terrain, Exit box | `9 not shown` (menu unlinked) |
| fix, x1.5: Preferences, Credits | `9 not shown` (menu hidden) |
| fix, x1.5: Styles | `9 under a window` (menu child [100 65 700 535]) |
| fix, x1.5: Multiplayer | es `8 under a window`, Salir sharp; en `7 under`, Exit and Styles sharp (window [190 60 610 523]) |
| back to the menu after each | `9 on top (sharp)`; hover highlight sharp (es and en) |
| x1 (800x600) | labels drawn by the game (no capture), New City and Preferences clean |
| build | sc3mods + sc3resize, no warning |

Not run: the off switches (code path untouched), de / fr / it / nl / sv (drawing does not depend on the language), a
separate `-Stock` control (at x1 the labels are the game's own paint).

## Pictures (`verify/menulbl2/owner_shots/`, JPEG about 1400 px, never committed)

`menulbl2_01_newcity_before_after.jpg` New City Options at 1829x1141, 12-08 build vs fix. `menulbl2_02_windows_en.jpg`
every window in English. `menulbl2_03_windows_es.jpg` every window in Spanish, plus 1829x1141 and x1.

## Files (dev\menulbl2\wt, uncommitted)

- `re/harness/src/sc3resize_menulbl.c` (ignored: `git add -f`)
- MAIN `re/sessions/STATUS_menulbl2.md` (NEW), MAIN `verify/menubtn/RESULTS.md` (this section)
