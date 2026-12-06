# STATUS menubtn (round 2026-12-06) - DONE (merge-ready, not committed)

Stream: main menu buttons that look native (Multiplayer, Styles). Branch `child/menubtn`, worktree `dev\menubtn\wt`.

## goal
Two new main-menu buttons ("Multijugador / Multiplayer" -> Multiplayer window, "Estilos / Styles" -> `sc3_styles_open()`
or a stub) placed with the stock ones, with generated button art matching the stock recipe (generator in re/tools),
stock menu when mods/feature off.

## verdict + deciding RVA
Structure found (static, CodeView names):
- cWinSC3::ActivateMainMenu 0x0043e9d8 makes cSC3MainMenu (pMainMenuWin 0x004faa3c) and runs the modal loop (vt+0xa0);
  the loop's return value is the button id: 0x712bf5be New, bf New City command, c0 terrain, c1 starter, c4 quit, c5 scenario.
- cSC3MainMenu::Init 0x0043a8b9: per button create_main_menu_btn 0x0043b3b2 (cSC3WinMainMenuBtn, operator new 0xdc, id via
  vt+0xec, origin vt+0xcc) + get_buffer 0x0043b31b (cSC3Buffer of {0x82b9b75c, 0x22729930..38}, colour key 0xff00ff) +
  SetBuffer vt+0x1ec, ChildAdd vt+0x34. Label: create_main_menu_label 0x0043b436 (cSC3WinMainMenuLabel, id = button id +
  0x10000, string group 0x3c09aff), SetFontInfo vt+0x1f4 (font RZ::WCM vt+0x14(0x10), colours {0xffd778, outline per
  button, 0, ..., 0xffff20 hover, ...}), AutoSize vt+0x1f8, centred on k*LabelCenter.
- Art: 4x2 frame sheets, RGB565, magenta key (tImageInfo::SetBuffer 0x0043a124 cuts w/4 x h/2, SetFrame 0x0043a252),
  hover = capture -> state 0x65dcc509, GZPaint 0x00439ca0 advances a frame every 101 ms (loop of 8). Hit test =
  IsPixelTransparent 0x0043a1c7 (key). Label highlight = SendMsg {3, 0x35de5228, on/off} to id + 0x10000.
- Click: GZOnMouseDownL 0x00439ed1 SendMsg {3, 1, id} to the parent -> cSC3MainMenu::GZOnCommand 0x0043b51d: ids
  c2 (prefs) and c3 (credits) run inline inside the modal loop, the rest end_dialog(id). Unknown id: returns false.
- Sheets carry 3 px of stock background around the art, then one ring blended with the stock picture (MENUMASK).
- Labels are game-font text: a new button needs NO text in its art, so all 7 languages come from the label.

## built
- re/harness/src/sc3resize_menubtn.c (NEW, switch SC3RESIZE_MENUBTN=0 / ini [interface] menu_buttons=0, mods page row):
  wraps cSC3MainMenu Init (vt+0x24) + GZOnCommand (vt+0x1e0). Two cSC3WinMainMenuBtn (ids 0x712bf5c6 MP, c7 Styles) +
  labels by the stock recipe. Sheets = our BMPs, blended with the stock picture at the edge like Maxis' and registered with
  MENUMASK. Multiplayer -> mpui_open() (sc3mp mp_ui_open; button only when exported). Styles -> GetProcAddress
  "sc3_styles_open" in sc3resize.dll (agreed with stylesets: int __cdecl, 1 = opened; sc3_styles_available()), else a
  stub window. Positions in 800x600 frame coords (menu window = 640x480 at (80,60)).
- re/tools/menubtn_render.py: the generator (our own art, numpy renderer: blueprint paper, curl, flutter, 3D props).
- re/tools/menubtn_art.py: stock sheet decode / stats / preview (scratch output only).
- re/tools/mbt_lab.py: posted-input + FRAMEDUMP lab for the menu.
- Build clean (sc3dev build menubtn -Mods sc3resize). sc3lang check: 7 tables, 0 missing.

## proven game-side vs static only
Game-side (verify/menubtn/RESULTS.md): draw, hover animation + label highlight, Styles click -> stub, stub close (no ghost),
Multiplayer click -> sc3mp window in the menu, mods page switch live off/on, SC3RESIZE_MENUBTN=0 = 0 px differ from hidden,
English labels, owner menu_bg.bmp (no fringe), Auto scale click mapping (x1.4667).
Static only: CLOSEX passthrough, menu detection unaffected, exchbtn / SC3KU 11-09 no collision.
Follow-up 2026-12-06 (orchestrator): city -> menu -> load city -> menu -> Quit run (test-only trigger
SC3RESIZE_MENUBTN_TEST=1 + file mbt_tomenu -> cSC3CmdMainMenu::Execute 0x004119bc): no duplicates (19 children per menu),
MENUMASK once, switch off/on between visits, clean exit. Stale-stub bug found and fixed. Labels clamped inside the 640-px
menu window (it -10, sv -7, es -3 px), widths of all 7 languages measured (SC3RESIZE_MENUBTN_MEASURE).
Not run: the real sc3_styles_open path (waits for stylesets).

## owner calls
- Placement: the two empty top corners of the stock composition (Styles over the city top left, Multiplayer over the
  harbour top right), stock buttons untouched (the stock menu is a scattered scene, not a column).
- Props: Multiplayer = two 1999 desktop computers + cable; Styles = brick house, classical hall, glass tower.
- Title block glyphs are ours (two linked rings / three roof outlines), no MAXIS stamp.
- Label outline colours 0x405a78 (MP) and 0x786048 (Styles), in the range of the stock ones.
- The mods page checkbox is on by default.

## blocked on
nothing. Note: a Windows Firewall prompt for dev\menubtn\tree\Apps\SC3U.exe (sc3mp network) is on the desktop; not answered.

## files owned (dev\menubtn\wt, uncommitted)
- re/harness/src/sc3resize_menubtn.c (NEW, ignored like every harness source: git add -f)
- re/harness/art/menubtn_mp.bmp, re/harness/art/menubtn_styles.bmp (NEW, ignored: git add -f; our own art, generated by
  re/tools/menubtn_render.py render re/harness/art)
- re/harness/src/sc3resize.c (include, config + install, MENUMASK hook, mods page row)
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (6 keys each)
- re/scripts/build_mod.ps1 (copy art beside sc3resize.dll), re/scripts/lan_release/stage_lan_release.py (ship to Apps\)
- re/tools/menubtn_render.py, re/tools/menubtn_art.py, re/tools/mbt_lab.py (NEW)
- MAIN verify/menubtn/RESULTS.md, verify/menubtn/owner_shots/ (never committed), re/sessions/STATUS_menubtn.md

## game-harness need
own tree only, no game running.

## asks of other sessions
- stylesets: export sc3_styles_open / sc3_styles_available from sc3resize.dll as agreed; my button picks it up with no
  change. Its window must be a child of *(0x004faa3c) at the menu.

## round 2 (2026-12-06, owner: animated, MAXIS logo, same font) - DONE (merge-ready, not committed)

verdict: built + checked in game (verify/menubtn/RESULTS.md "Round 2").
- Animation: stock code already ran on our buttons (create_main_menu_btn, default flags 0x14 from the ctor 0x00439a74:
  loop while hovered, 101 ms per step in GZPaint 0x00439ca0, stop on the current frame when left; Salir clears 0x10 and has
  a click sheet, the MAXIS logo button sets flag 8). Our art barely moved (5 grey levels on 12% of pixels per step, stock
  7.6..16.8 on 27..49%): generator now ripples the paper 3x harder and animates the props (screens, LEDs, two packets on
  the cable; flag, tower glint, beacon, chimney smoke): 9..11 on 36..45%. In game: exact 8-step period, same cadence as stock.
- MAXIS stamp: block drawn by the generator at the stock screen size (Escenario 41 x 22 px), ring + letters copied at run
  time from MAIN.IXF Cargar 0x22729932 frame 0 (mbt_src_load / mbt_stamp, ink ratio per channel, 3 x 3 sub-samples),
  placed by the per-frame corners the generator appends to the BMP ("MBTS"). No EA pixels in our files.
  SC3RESIZE_MENUBTN_STAMP=0 = empty block. Labels: Styles ly 108 -> 80, Multiplayer 120 -> 128 (stays under "Jugar escenario").
- Font: labels are game text (cSC3WinMainMenuLabel::GZPaint 0x0043980b, font slot 0x10 = SERIF17.FBF), ours use the same
  calls: identical (ink colours equal, glyph IoU 0.959). At x1.5 / Auto both blur because MENUSCALE resamples the frame;
  sharp menu text = NATIVETEXT pass on MENUSCALE (option A, one child round), costed, not built (owner's call).
- Checks: 800x600 + x1.5 on the owner's menu_bg.bmp, both clicks (real Styles window now), city -> menu -> city -> menu ->
  Salir (19 children per menu, MENUMASK once), loader + 12 mods build, art byte-reproducible.

files owned (dev\menubtn\wt, uncommitted): re/tools/menubtn_render.py, re/tools/mbt_lab.py,
re/harness/src/sc3resize_menubtn.c, re/harness/art/menubtn_mp.bmp, re/harness/art/menubtn_styles.bmp,
re/sessions/STATUS_menubtn.md; MAIN verify/menubtn/RESULTS.md (Round 2 section), MAIN verify/menubtn/owner_shots/r2_*
(never committed).

blocked on: nothing. owner call: font option A / B / none.

## round 3 (2026-12-06, owner: "la hoja de maxis en la animación no sigue el estilo de la hoja") - DONE (merge-ready, not committed)

verdict: fixed + checked in game (verify/menubtn/RESULTS.md "Round 3").
- Measured: round 2's stamp slid 1.2..3.9 px inside its block per frame (3-corner affine on a curved paper), the near
  edge turned 8.6 deg over the loop (stock 2.5..3.4), the block sat 6.5 deg off the paper edges, 1..4 px off the border,
  1 px heavy sides of (74,84,190) (stock 2..3 px of (33..41,43..53,137..161)), a lighter fill greyed by Cargar's clouds.
- Generator: rigid near corner (plane + wave value at the block centre + rock + tilt 3.4/2.6), block on the border
  (TB_UV 0.535,0.680,0.934,0.934), stock weights and ink, no fill, grid cleared in the block, "MBTS" v2 = 17 x 9 mesh per
  frame (0.01 px from the drawn paper).
- Mod: trailer v2 reader, Cargar ink coverage (7x7 paper max, floor 0.11 span 0.45), mesh rasterized at 4x4 sub-samples,
  ink K = our block ink / our paper. 4.4 ms once + 1.7..6.2 ms per sheet.
- In game: stamp dy 2.6 px dx <= 0.3 (stock 1.9..2.6 / <= 0.4), edge turn 2.9 deg, ink (31,44,139). Checks: clicks on
  menu A and B (city -> menu -> city -> menu), 19 children each, MENUMASK once, Salir clean, STAMP=0 empty block,
  MENUBTN=0 stock menu, x1.5 picture, loader + 12 mods build.

files owned (dev\menubtn\wt, uncommitted): re/tools/menubtn_render.py, re/harness/src/sc3resize_menubtn.c,
re/harness/art/menubtn_mp.bmp, re/harness/art/menubtn_styles.bmp, re/sessions/STATUS_menubtn.md; MAIN
verify/menubtn/RESULTS.md (Round 3 section), MAIN verify/menubtn/owner_shots/r3_* (never committed).

blocked on: nothing.
