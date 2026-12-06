# STATUS stylesets (round 2026-12-06)

Child of "SC3 round 12-06: build tools, styles, main menu". Workspace dev\stylesets\{wt,tree,inst}, branch child/stylesets.

## goal
1. New City + City Properties: one checkbox per style (any combination), saved per city; old saves / pair modes load as the equal set.
2. Styles as data: name per language, icon, building looks, package format, loaded at start, extra checkboxes. One worked example style.
3. "Styles" window (also as child of the main menu), export `sc3_styles_open()` for menubtn; owner 2026-12-06: full editor in game.
Extra (orchestrator): public format note + exports for other mods; read the SC3KU style record.

## verdict + deciding RVA
ALL THREE PARTS DONE and checked in game: verify/stylesets/RESULTS.md (parts 1, 2, 3), pictures verify/stylesets/owner_shots/.
- Dialog: SIMUI 0x1005bb2e (build 0xa2bf8ace, OK 0x2552483d), dialog mode at dialog+0xec (ctor 0x1005b6f4).
- Filter after SIMGEOM 0x10001250 (call 0x10001170); save/load record {0x0525A6B9,0x4525A6E2,0x5354594C} (SIMCITY 0x10004458 / SIMINIT 0x10008f9c).
- New finding: a family is registered only with a building AND a filler lot [CONFIRMED @ SIMRCI 0x100274bb, 0x1002766f]; fillers never filtered.
- Window: cGZWinGenDlg 0x00444c61; list box GZCOM 0x598/0x4132242b and picture control 0x580/0x57f as SIMUI 0x10067620/0x10069029.
- SC3KU record {0x0525A6B9,0x4525A6E2,0x53544D32} = 0x4D534B31, 1, mask (his DLL .rdata 0x10059788, save 0x1000224e).

## built
- sc3netmod: sc3netmod_stylesets.c (mask model, ini loader, BUILDFAM scan + catalog, exports incl. reload, public API
  sc3_styles_list/get/set), sc3netmod_stylepick.c (mask filter with filler rule, v2 save block, SC3KU read, exports).
- sc3resize: checkbox row (sc3resize_stylepick.c, SC3RESIZE_SPCHECK=0 = radios), Styles window + editor
  (sc3resize_stylesets.c, SC3RESIZE_STYLESETS=0), sc3resize.c: include + per-frame tick + 2 env lines.
- sc3mp: City Properties record carries style keys (sc3mp_cmd.c); join manifest compares added styles (sc3mp_session.c, SC3MP_STYLECHECK=0).
- tools: re/tools/styles/stylepack.py, re/tools/styles/examples/brick_lane/{make_models.py,style.json,README.md},
  re/tools/netmod/styleset_count.py, re/tools/sc3mp/mpstyles_test.py. Note re/analysis/STYLESETS_FORMAT.md.
- 83 new text keys in 7 tables (sc3lang check clean); de/fr/it/nl/sv mine, for review.

## proven game-side vs static only
Game-side: dialog boxes (City Properties, New City), save v2 + reload, old save, mods-off load of a v2 save, MP record
(PASS x2) and MP missing-style refusal (PASS x2), growth per ticked set (3 arms + filler fix), SC3KU record load, Styles
window in a city and at the main menu (clicks, typing, capture release), duplicate / edit / save / rename / delete /
defaults -> New City, English at 200%, system-memory switch (1.4..3.1 ms/frame with the window open).
Static only: older build reading mode 5 as "all three"; edit refusal during an MP session; sc3_styles_set export.

## final round (after merge 5df43fb8)
Done, verify/stylesets/RESULTS.md "Final round" + "Round smoke". Real Estilos button path works; system-memory switch has
no effect at the menu (resurface needs a city view) - measured 57-66 -> 56.6 ms per redraw; Description.<lang> + wrap;
MP edit refusal PASS (two games); sc3_styles_set via Frida: dialog, filter, growth and save follow; mode-5 save on the
released 12-06 build: loads as "all three", no fault, box set lost on a round trip. Smoke: everything ran except Forzar
tunel on a gentle slope in a new city (question asked, Si, "### forcetunnel: the drag build returned 0" -> for forcetunnel).
Files changed since 5df43fb8 (worktree): re/harness/src/sc3netmod_stylesets.c, re/harness/src/sc3resize_stylesets.c,
re/tools/styles/stylepack.py, re/tools/styles/examples/brick_lane/style.json, re/tools/sc3mp/mpstyles_test.py,
re/analysis/STYLESETS_FORMAT.md. MAIN: verify/stylesets/RESULTS.md, re/sessions/STATUS_stylesets.md, owner_shots (not committed).
Not to commit: dev/stylesets/mp_out, smoke_logs*, relinst (logs carry paths).

## blocked on
(nothing)

## owner calls
- Icons keep stock meaning (New City skin); boxes decide growth. No box ticked = the picked icon's style.
- Old save = its stock mode + every added style ticked. SC3KU city = his mask + every added style.
- Dialog shows the added styles that fit one row (3-5); the rest keep their bit; all listed in the Styles window.
- BAT Slots count as stock looks (they draw a stock building until used).
- Package styles read-only in the editor (View, Duplicate); civic/reward lists kept and counted, not edited in the window.
- System-memory surfaces stay on after the Styles window opened once.

## files owned (worktree dev/stylesets/wt; (f) = gitignored, needs git add -f)
- re/harness/src/sc3netmod_stylesets.c (f, new)
- re/harness/src/sc3resize_stylesets.c (f, new)
- re/harness/src/sc3netmod_stylepick.c
- re/harness/src/sc3resize_stylepick.c
- re/harness/src/sc3resize.c (include line, ssw_tick line, SC3RESIZE_SPCHECK / SC3RESIZE_STYLESETS env lines)
- re/harness/src/sc3mp_cmd.c, re/harness/src/sc3mp_session.c
- re/harness/lang/{de,en,es,fr,it,nl,sv}.txt
- re/analysis/STYLESETS_FORMAT.md (new)
- re/tools/netmod/styleset_count.py (new)
- re/tools/styles/stylepack.py (f, new), re/tools/styles/examples/brick_lane/make_models.py, style.json, README.md (f, new)
- re/tools/sc3mp/mpstyles_test.py (f, new)
MAIN: verify/stylesets/RESULTS.md, verify/stylesets/mp/*.log, verify/stylesets/editor_example_mine_8d425c44.ini, re/sessions/STATUS_stylesets.md.
Not to commit: verify/stylesets/owner_shots/*.jpg (game art in some).
Release note: stage/src needs `mods\styles\brick_lane.ini` + `.bmp` and the 9 Brick Lane buildings (bldimport build from
make_models.py output) if the example ships.

## game-harness need
dev\stylesets tree only; no game left running.

## asks of other sessions
- menubtn: AGREED and unchanged: sc3resize.dll exports `int sc3_styles_open(void)` + `int sc3_styles_available(void)`.
- Note: a Windows Firewall prompt for the dev tree's SC3U.exe (sc3mp listening) sits on the desktop; owner may dismiss it.
