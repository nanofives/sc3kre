# STATUS forcebridge (round 2026-12-06) - round 2 DONE, merge-ready (round 1 merged as bea36d1e)

Orchestrator: "SC3 round 12-06: build tools, styles, main menu". Workspace dev\forcebridge\{wt,tree,inst}, branch
child/forcebridge (round 2 changes uncommitted on top of d73e5ad0). Results: verify/forcebridge/RESULTS.md ("Round 2"
R2-1..R2-4), pictures verify/forcebridge/owner_shots/ 09..19 (JPEG, not committed). Notes: re/analysis/FORCE_BRIDGE.md
(section 4 rewritten, 4b new).

## goal
Round 1: forced bridges over land. Round 2: (1) undo, (2) refusal reason shown to the player, (3) 1024 map,
(4) networks under the deck (owner call: networks only, never on a column cell).

## verdict + deciding RVA
1. Undo: works unchanged, one journal entry per forced bridge, undo exact except the benign flammability section.
2. Reasons: the game's Engineer's Report (vt+0x140, text hook 0x100060dc shared with forcetunnel in forcespan.c).
3. 1024: Big One high coordinates builds. Europolis 1024 refuses at SIMDIRT CanPrepareForRoad (0x1000add0) with the
   deck at lower end - 2, builds with FBRAISE=-4; refusals now put the terraformed vertices back.
4. Under: built for road-under-rail-viaduct and rail-under-road-bridge (suspension / plain), both orders. Blockers
   found: run split FUN_1000938b at vt+0x158 FUN_10014939, the tool's highlight path (FUN_10014a23 keeps only marked
   cells), the crossing pre-pass FUN_1001547b only offering straights to FUN_100167d4. Router: 12 of 12 Berlin trips
   through the crossing ran along the road, 0 turns. Road under road bridge: not built, measured blocker (same
   network = one ROAD piece = a junction to the router, which hops between road cells; CAR_TRIPS.md 4 / 6).

## built (round 2)
- sc3netmod_forcebridge.c: dialog reasons (6 keys), batch plan export sc3_force_bridge_batch (asked by roadmenu, wired
  there), terrain put back on a stock refusal, SC3NETMOD_FBTRACE diagnostics, UNDER block (slots +0xf0 and +0x158
  wrapped in forcebridge_xinstall after bridge_patch, layout prediction for order b, direct crossing writes).
- sc3netmod_forcespan.c: force_span_dialog_install / force_span_dialog (shared, forcetunnel adopted byte-identical;
  equals main's copy).
- package re/tools/netmod/examples/bridge_underpass (manifest; art/ is built from the game frames by fb_underart.py,
  ignored, not shipped), 12 variants of 69, ids 30100..30111.
- id grant 30100..30149 recorded in NETPACK.md section 11; xnet_build.py IDS narrowed to 30000..30099.

## proven game-side vs static only
Game: everything in RESULTS round 2 tables. Static only: r_edge reason (no off-map drag made); why Europolis' flat
clone fails CanPrepareForRoad (body not read further).

## owner calls
- ANSWERED 2026-12-06: networks only under the deck, never on a column cell -> built for road/rail across each other.
- Open (default built): a drag across a column of the other network is refused whole (not cut at the column).
- Open (default built): order b refuses the whole forced bridge when its layout puts a column on the existing network
  (the column is not moved; the stock layout is fixed by the record and the span length).
- Open: road under road bridge needs a router-side change (not built).
- Round 1 calls still open as listed in round 1 (short drags = road, drag = whole bridge, ridge refused).

## blocked on
(nothing)

## files owned (worktree dev\forcebridge\wt; harness sources need `git add -f` as before)
- re/harness/src/sc3netmod_forcebridge.c, sc3netmod_forcespan.c, sc3netmod.c (+1 line: forcebridge_xinstall after
  bridge_patch)
- re/harness/lang/{es,en,fr,de,it,nl,sv}.txt (+ r_occupied, r_edge, r_ridge, r_column, r_pier, r_under; CRLF kept,
  diff additive only)
- re/analysis/FORCE_BRIDGE.md, re/analysis/NETPACK.md
- re/tools/netmod/fb_drive.py (gzdrag, --real-ask, dezone, demolish --pipes/--subway), fb_trips.py (new),
  fb_underart.py (new), xnet_build.py (IDS)
- re/tools/netmod/examples/bridge_underpass/manifest.json (new; art/ ignored)
In MAIN: verify/forcebridge/RESULTS.md, re/sessions/STATUS_forcebridge.md. Not to commit: verify/forcebridge/*.png,
*.jsonl, *.json, owner_shots/.

## game-harness need
None running; claim released. Release note: bridge_underpass is installed in dev\forcebridge\tree only (its
mods\netmod got stage\src's ledger.json + packs\ copied first, as the trap note says). For a release it must be
installed into stage\src (`netpack.py install examples/bridge_underpass --tree stage/src` after building its art with
`py -3.12 fb_underart.py examples/bridge_underpass --game <tree>`). sc3dev remove will refuse dev\forcebridge\tree
because of that ledger: move it away first.

## asks of other sessions
- roadmenu: sc3_force_bridge_batch wired on their side; their round-2 commit should merge with or after this one.
- Needs owner: the Windows Firewall prompt over dev\forcebridge\tree\Apps\SC3U.exe (real mouse only).


## Round 3 (2026-12-06)
Done, uncommitted in devorcebridge\wt (main merged in at 8ee97190): Europolis 1024 refusal = water pipes under the
approach (stock validate 0x1000986f); FBPIPES names it before anything is built and runs per row in forcerows; road under
a road bridge (FBSAME, bridge_underpass 0.3.0 ids 30112..30121, straight-only lanes; Berlin traffic 147 deck / 110 under /
0 turns); drop-3 crossings 30122..30143 (packs smoke). Detail and release needs: verify/forcebridge/RESULTS.md "Round 3".
Harness claim released. devorcebridge	ree holds bridge_underpass 0.3.0 (ledger: move it away before sc3dev remove).
