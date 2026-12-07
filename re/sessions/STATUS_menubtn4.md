# STATUS menubtn4 (round 2026-12-06 part 3) - DONE (merge-ready, not committed)

Stream: (a) MAXIS sheet on the Multiplayer and Styles buttons follows the stock sheet in every frame; (b) sharp menu
labels at MENUSCALE (game font SERIF17, slot 0x10, drawn at the final size). Branch `child/menubtn4`, worktree
`dev\menubtn4\wt` (from main 5e586860). Detail: `verify/menubtn/RESULTS.md` "Round 4".

## goal
(a) measure stock vs ours frame by frame in the stamp area, close every measurable difference, side-by-side strips.
(b) labels drawn sharp at x1.5 / Auto for stock and new buttons, 7 languages, off switch (env + ini + mods page row).

## verdict + deciding RVA
(a) Fixed. Measured on the 6 stock paper sheets (all 8 frames) against ours: the stock title block is 0.21..0.24 of the
paper's near-left edge (ours 0.40), one 1 px border (ours 2.2 px + a second line), a dark slate board edge under the near
sides (ours none), the stamp has NO right arc on any stock sheet (rectified), and the stock paper bends as a whole (corner
2 px, edge turn 2.5..3.2 deg, edge bend <= 2.4 px; ours 4 px, 4.3 deg, 3.5 px). All closed; numbers in RESULTS.
(b) Built. cSC3WinMainMenuLabel::GZPaint 0x0043980b (vtable 0x004d2824 slot 0x144), glyphs via GZServiceD 0x10006e54.
SERIF17 is the largest and only serif font of the 8 FBF files: no larger size exists, so glyphs are rebuilt at the factor
from their coverage levels (NATIVETEXT look B) plus an opacity mask for the dark rim. pMainMenuWin cleared after
Shutdown/Release [CONFIRMED @ 0x0043e9d8].

## built
- `re/tools/menubtn_render.py`: TB_UV (0.722,0.790,0.955,0.955), BORDER one line, INNER_LINE False, TB_THIN, TB_HEAVY 9/512,
  EDGE board edge 6.5 px, AMP/WAVE_K 2.2/6.0. Art re-rendered, byte-reproducible.
- `sc3resize_menubtn.c`: stamp copy curve ((a - 0.10)/0.70)^1.4; labels Estilos ly 87, Multijugador ly 150.
- `sc3resize_menulbl.c` (NEW, MENULBL): label paint wrapper + glyph capture, post-compose sharp draw into the MENUSCALE DIB,
  dirty box on label change, per-present mode switch (scaled / 1:1 / city view / window over the menu / switch).
  SC3RESIZE_MENULBL=0, [interface] menu_sharp_labels=0, mods page row MP_MLB_BOX 0x02F95D41 (live). _LOG=1/2 diag.
- `sc3resize.c`: 3 hook pointers (g_ml_dirty, g_ml_post, g_ml_present) + calls in rz_ms_full / rz_ms_partial /
  rz_mb_present, include, config + install, mods page row. `sc3resize_ntext.c`: g_nt_capture in nt_glyph, install condition.
- 1 text key in 7 tables (sc3lang check 0 missing). Loader + 12 mods build, no warning.

## proven game-side vs static only
Game-side (dev\menubtn4 tree): hover strips of all six sheets at 800x600; x1.5 and x1.4667 sharp labels (9/9), hover
highlight, 800x600 labels pixel-identical on vs off, back-to-800x600 and resize transitions, Preferencias and Styles window
over the menu, English and Swedish captions, mods page row + live switch, city -> menu (unscaled, game paint).
Static only: MENUSCALE nearest filter; game text in de/fr/it/nl/sv (drawing does not depend on the language).

## owner calls
- Title block now the stock share of the paper (24 x 14 px, as Terreno / Preferencias), not Escenario's 40 x 22.
- Multijugador label under its sheet (screen y 198..227), like Salir's; Estilos 6 px over its block like Escenario.
- Sharp labels on by default; under a window over the menu the labels are the game's (resized) ones, as stock.
- de/fr/it/nl/sv text for the row is machine-made ("needs native review" header; stream langrev can take it).

## blocked on
nothing. Harness claim showed `bricklane` holding re/harness (sc3probe); this stream never built or injected sc3probe,
only its own dev tree (multi-instance), at most one game at a time.

## files owned (dev\menubtn4\wt, uncommitted)
- re/tools/menubtn_render.py
- re/harness/art/menubtn_mp.bmp, re/harness/art/menubtn_styles.bmp (regenerated; ignored: git add -f)
- re/harness/src/sc3resize_menubtn.c
- re/harness/src/sc3resize_menulbl.c (NEW; ignored: git add -f)
- re/harness/src/sc3resize.c, re/harness/src/sc3resize_ntext.c
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt
- MAIN re/sessions/STATUS_menubtn4.md, MAIN verify/menubtn/RESULTS.md (Round 4), MAIN verify/menubtn4/owner_shots/ (never committed)

## game-harness need
own tree only; no game running now.

## asks of other sessions
none
