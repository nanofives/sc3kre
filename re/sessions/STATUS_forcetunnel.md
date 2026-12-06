# STATUS forcetunnel (round 2026-12-06)

Orchestrator: "SC3 round 12-06: build tools, styles, main menu". Workspace `dev\forcetunnel\{wt,tree,inst}`, branch `child/forcetunnel`.

## goal
Owner: "a button to force tunnel (which also terraforms around it on the parts where a tunnel won't fit".
Mode "force tunnel" on the road / rail / highway drag: the span becomes a tunnel wherever terrain allows after
terraforming; the mod raises / lowers cells around both portals with the game's own terrain calls, charges the
terraform cost, refuses with a reason where impossible. Export `sc3_force_span_set/get`, env `SC3NETMOD_FORCESPAN=1`,
temporary hotkey. Own file `sc3netmod_forcetunnel.c`.

## verdict + deciding RVA
Stock rule found (SIMNTWRK, static, decompilation + disassembly):
- The drag build is manager vt+0xf0 = `FUN_10014a23` (vtable 0x1002c7bc). After the bridge attempt (vt+0x144/0x148) it
  calls vt+0x13c = `FUN_1001c102` (road/rail) at `0x10014fa3` or vt+0x138 = `FUN_1001ca1a` (highway) at `0x10014f1a`,
  with the drag's first, last and second-to-last cells `[CONFIRMED @ 0x10014f44..0x10014fc2]`.
- `FUN_1001c102` tries a tunnel only at the LAST cell of the drag: its corners must rise >= 4 along the drag (sum of the
  two edge rises), then it walks forward while every corner of the next cell stays >= h + 4 (h = the entry cell's lowest
  corner); the first cell below that is the exit; entry..exit >= 3 cells. Cost price(0x3e86) x (cells - 1), question
  vt+0x140(0x253 "Do you want to construct a tunnel for %s?"), refusal 0x284. Portals: 10 vertex heights set with
  `FUN_10009613` (h / h+4, plus the 2 vertices past the exit at h), pieces from `DAT_10031fd8` (road) / `DAT_10031fe8`
  (rail) by direction {-x 0, -z 1, +x 2, +z 3} via `FUN_10008919(occ, cell, id, h, dir, length)` `[CONFIRMED @ 0x1001c102]`.
- On success the caller pops the last cell and pushes the cell past the exit, so the road continues beyond the hill.
- `FUN_10009613` = the game's own terrain call for networks: the 4 cells around the vertex must hold nothing, flora, or a
  piece this network may replace and that is not Protected (`FUN_1001a7f7`), then DirtBag SetVertexAltitude (vt+0x84)
  and flora removal `[CONFIRMED @ 0x10009613]`. DirtBag (manager +0x30): MaxAltitudeDelta = 4 (SIMDIRT 0x10006eb0),
  IsWater vt+0x54. Terraform prices: Raise/LowerTerrain charge units x BudgetLayer GetCost(9) / GetCost(10) / 4
  (SIMDIRT 0x1000bc90 / 0x1000c130).
- Highway (`FUN_1001ca1a`, 2 lanes, x2 cost) is not forced this round (stock).

## built
DONE 2026-12-06 (results `verify/forcetunnel/RESULTS.md`, rule `re/analysis/FORCE_TUNNEL.md`). Block FORCETUNNEL in
`sc3netmod_forcetunnel.c` (#included after sc3netmod_tmpl.c, installed after tmpl_install; off: SC3NETMOD_FORCETUNNEL=0):
- straight road / rail drag of >= 5 cells -> road, portal, tunnel, portal, road; portal level = the one of
  [lower portal corner - 4 .. higher portal corner] that moves the fewest vertices; cover h + 4; spread within
  MaxAltitudeDelta 4; at most 200 vertices / 24 cells; terrain through FUN_10009613, pieces through FUN_10008919.
- refusals with a reason in the game's Engineer's Report: water, water table, map edge, building / network where the
  ground must move, existing tunnel on the line, bent / short drag, money, too much spread. One question with the total
  (tunnel + earthworks + 2 road cells).
- hooks: manager slots +0xf0 / +0x13c (chained); dialog text via force_span_dialog (shared with forcebridge).
- exports: sc3_force_span_set/get (shared file), sc3_force_span_batch (one question per avenue, roadmenu),
  sc3_force_tunnel_blocked(net) (reason for the panel). Env SC3NETMOD_FORCESPAN=1, key F9 (temporary).
- multiplayer session: mode ignored (stock drags). Rail stays stock while SIMNTWRK+0x1c102 is detoured (MoonRail).
- highway: not forced.

## proven game-side vs static only
Game-side (Mount Herrang, dev tree): hill / slope / flat-mound / under buildings / under rail + road builds; refusals
(network where the mound rises, ES; existing tunnel, EN); question dialog (ES, EN); save/load identical; load with mods
off keeps the stock pieces; water-table flood found and fixed; tunnel-inside-tunnel found and fixed; road dead end
consumed on the run found and fixed. Static only: multiplayer block, MoonRail guard, undo coverage, traffic through it.

## blocked on
Nothing. Needs owner (real mouse): undo of a forced tunnel with the Road tool; a real drag in the window.

## files owned
NEW (re/harness is deny-by-default: `git add -f` these two):
- re/harness/src/sc3netmod_forcetunnel.c
- re/harness/src/sc3netmod_forcespan.c  (shared with forcebridge, byte-identical copies in both branches)
NEW: re/analysis/FORCE_TUNNEL.md, verify/forcetunnel/RESULTS.md, re/tools/netmod/ft_drive.py, ft_case.py, ft_shot.py
MODIFIED: re/harness/src/sc3netmod.c (+1 include line after sc3netmod_tmpl.c, +1 install line after tmpl_install),
re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (18 forcetunnel keys added; other streams also add keys: re-run
`sc3lang.py extract` after the merge), re/tools/netmod/nb_drive.py (NB_ISO_TIMEOUT env for isoinfo).
Not committed: verify/forcetunnel/owner_shots/*, verify/forcetunnel/*_heights.txt, cmp_*.png.

## game-harness need
Own tree only (devorcetunnel). Several children's games share one desktop spot: frame dumps of an occluded game show a
stale view; ft_shot.py raises the window in the NORMAL z-order (no focus, not topmost) for the shot and drops it to the
bottom after. A posted scroll nudge is needed after a camera centre for the view to repaint.

## asks of other sessions
- Agreed day one: forcetunnel owns `re/harness/src/sc3netmod_forcespan.c` (include-guarded; forcebridge includes a
  byte-identical copy). Exports `sc3_force_span_set/get`; added `sc3_force_span_batch(int begin)` for roadmenu (one
  question per avenue). Keys: F9 = tunnel (forcetunnel), F10 = bridge (forcebridge). roadmenu greys Force tunnel on the
  highway tool. Hooks: forcetunnel slots +0xf0 / +0x13c (chained), forcebridge slot +0x144 and sites inside
  FUN_1000122a, roadmenu slot +0x94 and path vtable 0x1002c3e8 +0xc.

## owner calls
1. Mound vs cut on flat land: the rule picks whichever moves fewer vertices. Flat land at 84 next to water 82 (all of
   Mount Herrang's flat land): mound (14 vertices) because a cut floods (picture c_flat_cut_after = the flood before the
   fix, f_flat_mound_after = the mound). On high flat ground the cut wins (8 vs 14).
2. Portals sit on the drag's 2nd and 2nd-to-last cells; the first and last cells are road (stock tunnel shape).
3. Minimum drag 5 cells; limits 200 vertices and 24 cells of spread.
4. In a multiplayer session forced mode is ignored (not replayable without the mode in the record).

## Round 2 (2026-12-06) - DONE
Tree fast-forwarded to main 638ce767; all 12 mods build. Results: MAIN `verify/forcetunnel/RESULTS.md` "Round 2".
- R2-0 smoke "Sí, nothing built": cause = our modal question before FUN_10014a23's highlighter filter; fixed (save /
  restore the drag highlighter); a Yes that still does not build now says why; treasury unchanged in that case.
- R2-1 undo: one step, flat byte-identical, hill exact except benign flammability; redo byte-identical.
- R2-2 traffic (Berlin): tunnel 56 on both halves after 29 months, the same gap without tunnel 0.
- R2-3 pictures on Seoul (green, zoom 3): hill, slope, flat ridge, plateau cut, avenue.
- R2-4 roadmenu panel / F9 drive the mode; Avenue = 2 tunnels, one question, row 2 keeps row 1's points. Crash fixed:
  modal refusal inside the tool Apply (Avenue row 2) -> refusals now shown after the drag (shared, forcebridge too).
- Open: later Avenue row refused leaves earlier rows built (needs rows + side from roadmenu); bridge Avenue with row 2
  refused not tested; highway still not forced.

### files changed since 7a27a04b (uncommitted, in dev\forcetunnel\wt)
- re/harness/src/sc3netmod_forcetunnel.c (`git add -f`: re/harness is deny-by-default)
- re/harness/src/sc3netmod_forcespan.c (`git add -f`; shared deferral added)
- re/harness/src/sc3netmod_forcebridge.c (2 lines: fb_refuse -> force_span_dialog_later, fb_wndproc hook; CRLF kept)
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (keys forcetunnel.notbuilt, forcetunnel.rows; es/en regenerated by
  `sc3lang.py extract`, which also reorders; check = 0 missing)
- re/tools/netmod/ft_r2.py (new)
- re/analysis/FORCE_TUNNEL.md (round-2 rules)
- MAIN verify/forcetunnel/RESULTS.md (Round 2 appended; pictures in owner_shots/r2, traffic saves in traffic/ not committed)
- not mine: verify/_forcetunnel_wtcopy/ (orchestrator's moved copy, untracked)

# Round 3 (2026-12-06): all forced rows planned before row 1

## goal
Owner: a forced Avenue where a later row is refused must build nothing, charge nothing, show one reason. Tunnels and
bridges. Workspace from main 560e084e.

## built
- NEW `re/harness/src/sc3netmod_forcerows.c` (block FORCEROWS, off `SC3NETMOD_FORCEROWS=0`), #included right after
  sc3netmod_forcebridge.c: export `sc3_force_span_rows(mgr, net, nrows, pts, rb, re, cell_cost)` (1 build, 0 nothing),
  mode 1 -> `ftr_plan_rows`, mode 2 -> `fbr_check_rows` (calls forcebridge statics, that file not edited).
- `sc3netmod_forcetunnel.c`: planned rows (FtRow store, overlay of the earlier planned rows' terrain while planning,
  one question with the total, ft_drag builds a stored plan per row), highlighter save for up to 32 cells.
- 2 new text keys (forcetunnel.ask_rows, forcetunnel.rowwhy) in all 7 tables (`sc3lang.py check`: 817 keys, 0 missing,
  0 format mismatches).
- Test-only: the call in `sc3resize_roadmenu.c` rdm_build94 (after bb(1)). roadmenu owns that file: snippet sent to
  the roadmenu child (cmxc22wcw...) to carry. Take my copy only if roadmenu does not.

## proven game-side
Real Road tool, Avenue, Mount Herrang: tunnel row 2 refused (nothing built, treasury, pieces, vertices, undo journal
unchanged), tunnel pass (one question with the total, charged exactly that), undo one step; bridge row 2 refused
(same checks), bridge pass (roadmenu asked once), undo one step. Results `verify/forcetunnel/RESULTS.md` Round 3.
All 12 mods + loader build.

## not covered
Bridge stock-builder refusals and column / under refusals on row 2+ (not predictable without the Bridges record).
Boulevard not run in game.

## files owned (round 3)
NEW (`git add -f`, re/ is deny-by-default): re/harness/src/sc3netmod_forcerows.c
NEW: re/tools/netmod/ft_r3.py
MODIFIED: re/harness/src/sc3netmod_forcetunnel.c, re/harness/src/sc3netmod.c (+1 include line),
re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (+2 keys each), re/tools/netmod/ft_r2.py (aim-miss refusals answered
in-process, FT_AIM_MODE / FT_FINAL_MODE), verify/forcetunnel/RESULTS.md, re/sessions/STATUS_forcetunnel.md.
TEST ONLY (roadmenu's file): re/harness/src/sc3resize_roadmenu.c (+13 lines in rdm_build94). roadmenu r4 carries the
same hunk byte-identical in dev/roadmenu/wt (confirmed 2026-12-06): either branch's copy merges cleanly.
Not committed: verify/forcetunnel/owner_shots/r3/*.jpg.

## asks of other sessions
- roadmenu: carry the sc3_force_span_rows call (sent 2026-12-06); keep rb/re in build order if rows are reordered.
- forcebridge: keep fb_blocked / fbx_keep / fb_vmin / fb_vmax / g_fb_axis/fixed/lo/hi / fb_refuse / FB_R_* as they are,
  or tell me if fb_prepare's rule changes (told 2026-12-06).
