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
- The real `sc3_styles_open()` path waits for the stylesets merge. The stub path is what ran here.
