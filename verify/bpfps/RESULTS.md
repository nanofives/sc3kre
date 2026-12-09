# bpfps: the "Puente" window no longer slows the city (round 2026-12-09 part 2)

Known issue from verify/bridgepick/RESULTS.md: while the bridge type window is open the city redraws at 2 to 6 fps, the
stock Engineer's Report question at about 10. Branch child/bpfps (from main 743a9fba). One file changed.

## Verdict

Fixed and checked in game. The window's text was repainted glyph by glyph on every frame, about 826 glyph copies per
frame against 204 for the stock question. The text is now drawn once into the window's own background raster, so a frame
blits one picture. With the game drawing in video memory (sysmem=0): 4.0 fps -> 57.3 fps at x1 (window closed in the same
game: 58.1), 4.0 -> 86.8 fps at 150 %. The stock question runs at 7.9 and 13.9 fps there. The window looks the same: at
150 % the old and new windows are pixel-identical, at x1 the body text is identical and the title's anti-aliased edge differs
on 77 px (see owner call 1).

## Where the time went (SC3PERF_LOCKLOG=1, sysmem=0, Berlin, 18-cell span, 8 types, 800x600)

| per 10 s with the window open | Locks | ms in Lock |
|---|---:|---:|
| GZGraphicD+0x18ACC <- GZGraphicD+0x148F8 <- GZServiceD+0x6EA2 (glyph copy) | 33,077 (99.6%) | 9,636 |
| SIMUI+0x6D317, SC3U+0x446DA, SIMUI+0x43A6C (everything else) | 137 | 0.2 |

GZServiceD 0x10006ea2 is the surface copy inside sc3_gzsvc_draw_font_glyph 0x10006e54 [CONFIRMED @ GZServiceD 0x10006e54]:
one converting Blt per glyph, and in video memory each one waits for the GPU (the Reunirse finding, memory
project-dialog-overlay-scale). Every label (cGZWinText::GZPaint GZWIND 0x1000ef09 -> DrawTextPara) and every check box
caption repaints its text each frame the city under the window redraws. Per frame: Puente window 826 glyph Locks, stock
question 204, window closed 16. The window's own background (one raster blit), the picture (drawn into the raster once per
selection, no per-frame decode), the modal loop and sc3resize's DLGSCALE pass (0.55 ms per frame at 150 %: prep 0.31 + draw 0.24, its own log) were
not the cost.

## Fix (sc3resize_bridgepick.c, BPFPS block, off switch SC3RESIZE_BPFPS=0)

| part | what |
|---|---|
| fixed text | title, head line, the row names and prices, the note: drawn once into the background raster before the window opens, with the labels' own fonts (factory SystemFont vt+0x14: 0xd title, 0xf body) and cIGZFont::DrawTextA vt+0x8c (GZServiceD 0x1000736f), positions measured against the label build (line centred in the box, labels start 2 px in, check box captions 16 px right of the box) |
| changing text | the picture caption (2 lines) and the question line: on a selection change their boxes are copied back from a clean copy of the raster (g_bpw_R0) and redrawn. Nothing is drawn per frame |
| rows | check boxes without a caption (no glyphs), widened from their 18 px auto size to the row (318 px), so a click on a row's text still picks it, as before |
| Sí / No | unchanged buttons (5 glyphs, the remaining ~8 glyph Locks per frame) |
| colours | text colour as the labels; antialias end: the font's current one for body text (as a label gets it), the title plate colour for the title (GetFontAntialiasColor reads the shared font's palette entry 16, GZServiceD 0x10006e2d, so a label's edge colour is whatever the last user left) |
| scale | NATIVETEXT still draws the text sharp at the dialog factor: its glyph records follow the 1:1 Blt from the raster, as for the RCI letters |
| off | `SC3RESIZE_BPFPS=0`: the labels as before (used for the "old" rows below, same DLL) |

No new text keys (`sc3lang.py check`: 866 keys in all 7 tables, 0 missing). Multiplayer: unchanged, the window is never
shown in a session (bridgepick). Old saves, 1024 maps: the window's drawing only, nothing saved.

## Numbers (Berlin, dev\bpfps\tree, window 800x600 unless noted, medians of 15 one-second samples, sc3perf CSV)

| case | old (labels) | new | stock question | window closed |
|---|---:|---:|---:|---:|
| x1, sysmem=0 | 4.0 fps, 250 ms | 57.3 fps, 17.5 ms | 7.9 fps, 127 ms | 58.1 fps, 17.2 ms |
| x1, sysmem=0, last build | | 119.5 fps (cap 120) | | 120.2 fps |
| x1, sysmem=0, English | | 43.4 fps, 23.0 ms | | 79.3 fps, 12.6 ms |
| x1, sysmem=1, no fps cap | 477 fps, 2.10 ms | 931 / 1,214 fps, 1.07 / 0.82 ms | 895 / 1,039 fps | 706 / 794 / 923 fps |
| 150 % (1400x900), sysmem=0 | 4.0 fps, 250 ms | 86.8 fps, 11.5 ms | 13.9 fps, 72 ms | 120 fps (cap) |
| glyph Locks per frame, x1 | 826 to 859 | 8 to 9 | 204 | 16 to 22 |

The modal window pauses the sim (stock, memory project-popslow-modal-pause), so window-open frames can beat closed ones.
The two sysmem=1 "new" figures are two games. In the English game the 8 remaining glyph Locks (Yes / No) still cost about
10 ms a frame in video memory. Under the cap at sysmem=1 (the shipped perf.ini) the old window already held 120 fps on this
PC: the 2 to 6 fps shows in video memory (sysmem=0), which is what dev trees run when their inst has no perf.ini (the
bridgepick measurement), or a player who turned sysmem off.

## Behaviour checks (posted input and Frida only, no cursor)

| check | result | evidence |
|---|---|---|
| Berlin 18 cells: 8 rows with their BRIDGEPRICE prices, lamp viaduct ticked, picture, caption, "$1,890" question | as before | pictures 01, 02 |
| click on the box of row 6 | Arco ticked, arch picture, caption "Arco (original)", "¿Construir el puente por $3,960?" | log, picture 04 |
| click on the TEXT of row 6 (x 230) | first build: nothing (the caption-less box was 18 px). Widened: picked | log `row box [16 64 34 81] -> [16 64 334 81]`, picture 04 |
| 150 %: pick by text, caption and question redrawn | sharp, no trace of the old text | picture 04 |
| Sí on the Berlin pick | the stock builder refused after Yes (0x285, buildings around the site), funds unchanged: the site's stock rule, as in bridgepick | stock dialog |
| Roadless Paradise x 83..92 z 10 (6 types), Vigas picked by its text, Sí | built 18051 ramps + 87 / 88 alternating, funds 24,835 -> 23,675 = $1,000 + $160 drag | cells, picture 07 |
| Roadless Paradise x 65..74 z 3, No | nothing built (0 network cells), funds unchanged | log `No`, funds |
| English (SC3MODS_LANG=en) | "Bridge", rows, note, question, Yes / No in English | picture 06 |
| off switch SC3RESIZE_BPFPS=0 | labels path (`controls built: 10 of 10` without "text in the window raster"), the old numbers | logs |
| rail (one type) | the stock question, unchanged | picture 05 |

Not run: an avenue / boulevard drag (one window for every row, price x rows). The rows logic is sc3netmod's and ROADMENU's,
unchanged; the window takes the rows count from the same `g_rdm_inb` and the price strings use the same formula as before
(`cd_money(price * rows)`, `bpw_ask_text`). The posted Avenue drag (ft_r2.py drag with SC3RESIZE_ROADMENU_MODE=1) did not
aim on Roadless Paradise ("start not reached", then the pick search timed out). The pendtests stream has "boulevard with
the chooser and the price" on its list.

## Owner calls

1. Title edge: the old title's anti-aliased edge took whatever antialias colour the shared title font held at that moment
   (77 px a little lighter in the measured game); the new one blends into the title plate every time. Picture 01 shows both.
2. Test trees from `stage\release` have no `mods\netmod\bridgepick\` pictures and no `mods\netmod\bridgeprice.ini`, so a new
   tree shows "sin imagen" and one price for every type until they are staged (copied by hand into dev\bpfps\tree for these
   runs).

## Files (worktree dev\bpfps\wt; no git add / commit)

Changed: `re/harness/src/sc3resize_bridgepick.c` (+139 / -13: BPFPS block, `bpw_raster` split out of `bpw_bg`). No new
files. sc3resize.dll 1,067,008 bytes, 0 errors, 0 warnings (`sc3dev build bpfps -Mods sc3resize`).

## Pictures (JPEG, `verify/bpfps/owner_shots/`, local only)

01 x1 sysmem=1 old vs new (overlay fps). 02 150 % sysmem=0 old vs new. 03 150 % window old vs new (identical). 04 pick by
the row's text, x1 and 150 %. 05 the stock question, x1 and 150 %. 06 English. 07 Roadless Paradise girder pick before Sí.
