# Round 2026-12-03: multiplayer, investigation streams (no design decisions in them)

Orchestrator: "Simtropolis post + children on forum feedback". Owner 2026-12-03: "keep building, keep investigating,
ask me for planning". Rules: re/sessions/CHILD_PROTOCOL.md. Base: main c9d7ad60.
Read first: re/analysis/MULTIPLAYER_PLAN.md (sections A1 correction, E1, E2/E3), verify/mpe1/RESULTS.md,
verify/mpe2/RESULTS.md, tools re/tools/mpe1 + re/tools/mpe2 (twin harness, Seed hook, cross-PC bundle, e3.js replay).
Every stream: NO-GUESSING, windowed games, Frida rules (memory: paused-attach deadlock, NativeFunction steals), never
the real mouse or keyboard, test slot for batches, kill only PIDs you started, no .sc3 or absolute home paths in git
(the repo is public: derive paths from __file__ / env). STATUS re/sessions/STATUS_<name>.md, results verify/<name>/.

## Stream mpquake (opus / high): why earthquakes diverge
E1: seeds pinned, earthquake at day +10 -> 25-26 sections differ; seeds, command timing and the state machine
0x100029fe ruled out; the costs part (28,573 vs 28,613) after a different number of child fires. Run the three
experiments mpe1 listed in verify/mpe1/RESULTS.md, find the first divergent write with evidence (write log of both
games side by side, first differing event, the reading code and what it read). Propose the smallest fix (a hook that
makes it deterministic) and prove it with the twin harness (+60, two runs). Fire, flood, tornado, monster, riot too:
one twin run each with the fix, report which stay identical.

## Stream mpmods (opus / high): determinism with the mods on
E1: mods on + pinned + SC3PERF_TRAFFIC_MT=0 -> only the obj+0xb8 byte. Now: every mod one by one and all together at
+60 and +365 (twin harness), with their default switches; list each mod's run-time state that could differ (timers,
wall clock, threads, GetTickCount, frame-rate dependent code, autosave timing, rotation of buildings, sc3simrun
LOTGROW clock seed, MODTRAIN random picks, LMBUFF). Then sc3perf traffic: can the threaded routing be made
deterministic (fixed partition + ordered merge) without losing its speed? Measure both. Fix what is cheap behind a
switch (e.g. SC3MODS_LOCKSTEP=1 makes every mod deterministic), report the rest.

## Stream mpcmds (opus / medium): every player action as a replayable command
E3 proved zone / road / bulldoze. Inventory EVERY way a player changes the city: each tool (all zones, dezone, roads,
highways, rail, subway, bus stops, pipes, power lines, plants, pumps, civic, landmarks, rewards, plopped buildings,
terrain raise / lower / level / water / trees, our mods' tools: avenues, netmod pieces, rotation TAB, Mover,
landfill, picker), budget sliders and taxes, ordinances, neighbour deals, petitions, city properties, disasters menu,
query-window actions, our mods page switches that change the sim. For each: entry function (RVA / CodeView name),
the argument record a replay needs, and a replay proof like E3 for one per class (write log equal entry for entry).
Deliverable: a command table (re/analysis/MP_COMMANDS.md) and a recorder/replayer script covering the proven ones.

## Stream mphash (opus / medium): desync detection
A cheap hash of the sim state once per game day: which layers / lists (the save sections that differed in E1 runs),
read straight from memory, cost per day in ms on a 256 map and a 1024 map. Validate: identical runs give identical
hashes every day; the E1 earthquake run flags the first divergent day; the stock-seed run flags early. Exclude the two
known noise fields (petition ticker id, SIMDSTR obj+0xb8) or fix them. Deliverable: hash module (Frida script now,
note how it would live in a mod DLL) + results.

## Stream mpstep (opus / high): the day-locked turn engine
Both D and E need it: an external controller advances a game exactly N game days and stops, with the sim work queue
empty, then applies queued commands, then advances again (E1/E3: clock thread SIMCITY 0x10001675, pauses at 4 waiting
commands 0x1000155b; commands applied with the clock held AND the queue empty). Build it for two games on one PC
driven by one controller (no network yet): turn length 1 day, then 7 days; measure the cost (game days per real second
against free-running speed 3 / 4); commands from mpcmds' replayer applied in turns on both games; hashes (simple
section compare until mphash lands) equal after 365 days. Report the best turn length and where time goes.

## Owner decisions 2026-12-03 -> re/analysis/MP_DESIGN.md (read it first in every stream below)

## Stream mpnet (opus / high): sc3mp.dll net + session
Build sc3mp_net.c + sc3mp_session.c + sc3mp.h exactly as MP_DESIGN.md (frames, HELLO with the mod-set check, city
transfer of a real save the host writes through the game's own save, player list, chat, PING, BYE, drop handling).
Add sc3mp to the build (sc3dev build -Mods sc3mp) and the loader's mod list. No turn engine yet: after START every
peer loads the received city and runs normally. Tests: two games on this PC (host + guest, -multi, 127.0.0.1), a
third guest, a guest with one mismatched DLL (rejected with the file named), a guest killed mid-transfer, the host
leaving. A small test client in Python (re/tools/sc3mp/fakepeer.py) that speaks the protocol helps. Log to
sc3mp.log. Windows Firewall: do not change settings; loopback needs none, say what a LAN test would need.

## Stream mpui (opus / medium): the in-game Multiplayer window
Build sc3mp_ui.c against the API in MP_DESIGN.md (stub the session functions in a test build until mpnet lands, then
link the real ones). Window in the game's look (SIMUI window model, memory project-simui-window-model, the mods page
code in sc3resize as the model): Host (port, name) / Join (address, port, name) / player list with ping and ready /
Start (host) / Leave / status line / chat input. Open from: the globe button (exchbtn action table k_exb_act: add a
"multiplayer" row of kind EXB_K_FN and a fourth choice on the mods page row, or its own row) and a "Multiplayer" entry
on the mods page. Chat lines also scroll in the news ticker (MULTIPLAYER_PLAN: ticker message 0xa460ed02 path).
Spanish + English text in the 7 lang tables. Pictures at Normal and Auto scale.

## Implementation, phase 2 (main ca18a8be: sc3mp.dll = net + session + ui; prototypes mpstep / mpcmds / mphash merged)

## Stream mpturn (opus / high): commands, turns and hash inside sc3mp.dll
Port the three Frida prototypes into the DLL, per MP_DESIGN.md (topology, input delay T+2, star relay):
- sc3mp_cmd.c: record the local mayor's actions at their commit calls (mpcmds' table and the binary layout in
  re/analysis/MP_COMMANDS.md section 4; re/tools/mpcmds/mpcmd.js is the reference), swallow the local commit until the
  turn applies it (answer mpcmds' open question: does the tool UI stay consistent?), apply everyone's commands in the
  host's order. Start with the proven classes (zone, demolish, networks 1-6, plops, terrain, budget/ordinances).
- sc3mp_turn.c: mpstep's engine (re/tools/mpstep/step.js, verify/mpstep/RESULTS.md): clock hold, exact drain via
  marker command, message sync marker, 10 ms clock period + credit pacing, turn length from START (default 1 day).
- sc3mp_hash.c: re/tools/mphash/mphash.c linked in, hash per boundary, HASH frames, mismatch -> host RESYNC (save +
  CITY transfer + reload, which mpnet already has).
- Seed pinning stays a TEMPORARY copy of E1's hook (seed from START) until the mpdet stream lands the full det part.
Tests (two games on this PC, host + guest via the real window/session, posted input only): both mayors build through the
game's own tools (zone, road, plop, budget) during 60 game days; hashes equal every turn, saves equal at the end; a
forced mismatch (poke a byte in one game) triggers RESYNC and play continues equal. Max 2 games at a time.
Workspace dev\mpturn. Results verify/mpturn/RESULTS.md.

## Stream mpdecide (sonnet / medium): owner decisions + translations
1. sysmem in sessions (MP_DESIGN "Owner decisions after mpui"): find how sc3perf reads SYSMEM (start only or live);
   make an active session use it (export a run-time switch from sc3perf if needed, behind the usual switch rules);
   measure the window's frame time open/closed in a session with it.
2. Globe default = Multiplayer when sc3mp.dll is present (sc3resize MPUI / exchbtn block); an explicit choice saved on
   the mods page wins; without sc3mp the default stays Simtropolis.
3. Translate the 49 mp.* keys (and any mpui key still English) into de/fr/it/nl/sv; sc3lang.py check must show 0
   missing.
Pictures (PNG + 1400 px JPEG). Max 2 games. Workspace dev\mpdecide. Results verify/mpdecide/RESULTS.md.
Run a real check (build + the game) before reporting done, and keep working until the task is finished.

## Stream mpdet (opus / high): sc3mp_det.c, everything that keeps peers identical
Main 25d61972. Read MULTIPLAYER_PLAN.md sections E1, E2/E3, "Disasters and mods in lockstep"; verify/mpquake,
verify/mpmods, verify/mpstep RESULTS. Port into sc3mp.dll (own file sc3mp_det.c, API below), active only while a
session runs:
- Seed hook on all 21 cRZRandom::Seed copies with the session seed (from START), plus the static-initializer re-seed
  (mpquake pinStatics), applied before the city loads on every peer.
- Disaster fix A (0x637C0DAB delivered synchronously from non-game threads) and fix B (SIMDSTR instance walk in
  creation order) in C, from re/tools/mpquake/fix.js.
- Petition ticker counter: give petitions their own sim-only counter (or number filler messages from a separate range)
  so the Petitioner Manager bytes match (mpstep's recommendation), instead of masking.
- SIMDSTR obj+0xb8: zero it after its ctor (E1 --fix-b8).
- SC3MODS_LOCKSTEP=1 for the session: mods read it at start, so the host's START must say it and each peer must
  restart into the session or the switch must be live; find out which and implement the cheapest correct one.
- Disasters: earthquake / fire / toxic cloud run in lockstep; tornado, riot, UFO and untested ones run host-only (the
  host's disaster command, then RESYNC). Expose mp_det_disaster_mode(type) -> LOCKSTEP / HOST_ONLY.
API for mpturn (sc3mp_int.h): mp_det_begin(seed) before load, mp_det_after_load(), mp_det_end(), mp_det_disaster_mode().
mpturn currently has a TEMPORARY copy of E1's Seed hook: replace it with these calls (coordinate through
re/sessions/STATUS_mpdet.md; tell the orchestrator when the API is ready).
Tests: twin runs through the DLL (two games, one PC, session started from the window): no commands, 365 days, saves
identical with NO masking; earthquake at +10 identical at +60; tornado host-only then resync equal. Max 2 games.
Workspace dev\mpdet. Results verify/mpdet/RESULTS.md.

## Stream mplan (opus / high): first real LAN session, LIVING-PC (host) <-> MARIANO-PA (guest)
Main has sc3mp.dll with net, session, ui, turn, cmd, hash (mpturn, verify/mpturn/RESULTS.md). MARIANO-PA's game
folder (the Simcity project folder there) is an OLD LAN player install, not a repo: the E2 run needed a
bundle (verify/mpe2/PROTOCOL.md, re/tools/mpe2/mktree.py + mkbundle.py + run_pa.ps1 are the model). Phase 1 (you, on
LIVING-PC): build every mod from main, make a bundle that gives MARIANO-PA a tree identical to your host tree (game
files hash-checked, all 13 mod DLLs incl. sc3mp, configs, tools for posted input + Frida if the guest is driven, the
same test city), write verify/mplan/PROTOCOL.md (host steps, guest steps, what each side logs), then STOP and report
"ready for PA side" with the bundle path. The owner answers the Windows Firewall prompt himself: tell me in that report
exactly when it will appear (which exe, which PC) so I can warn him; never change firewall settings yourself.
Phase 2: host here, the PA child joins with the real window (posted input only), both mayors run mpturn's 60-day
script (mpturn_test.py adapted for two PCs), then pause, a forced mismatch + RESYNC, and a guest drop + rejoin.
Measure ping, turn wait, and days/s versus the one-PC run. Stock + sc3mp first, then all mods + LOCKSTEP. Results
verify/mplan/RESULTS.md. Workspace dev\mplan. Max 2 games on this PC.

## Stream mpmodcmd (opus / high): our mods' actions as session commands (owner order item 2)
Main 279e50ea. MP_COMMANDS.md section 3 lists mod actions that need their own record type: TAB rotation (ROTPLACE),
build-over (PLOPOVER / ZONEDEMO / ROADOVER), Mover, landfill empty, restore (ageing), undo / redo, network templates,
salt-water recompute. For each: where the action commits (the mod's own code path), the record it needs, how
sc3mp_cmd.c holds it and applies it on every peer (same pattern as the stock classes), and a proof: two games, one PC,
session started from the window, each action done by one mayor through the mod's own UI path, hashes equal and saves
identical after. Undo/redo in a session: decide with evidence whether undo stays local-and-blocked or becomes a command
(an undo of another mayor's action is a design question: report options, do not pick). Also fix the all-mods test
driver (posted menu command does not switch the city view's tool with all mods, only 7 of 14 script commands apply;
re/tools/sc3mp/mpturn_test.py, verify/mpturn/RESULTS.md open question 1). Bridges/tunnels: answer "yes" on every peer
in a session (owner decision). Max 2 games. Workspace dev\mpmodcmd. Results verify/mpmodcmd/RESULTS.md.

## Queued until mpdet merges (they touch sc3mp_turn.c / sc3mp_session.c / sc3mp_cmd.c)
- mprejoin: rejoin a running session (MP_DESIGN "add rejoin") + require sc3perf for sessions (window message) + the 5
  untranslated mp.* keys + ping with QueryPerformanceCounter (sc3mp_net.c net_rtt).
- mpundo: undo / redo of own actions as session commands (MP_DESIGN undo row), sc3undo journal at sc3mp's apply.
- then owner order items 3 and 4: smooth tool feedback, 1024 hash cost.

## Phase 3 (main 55466ade: sc3mp complete with det; verify/mpdet/RESULTS.md)

## Stream mprejoin (opus / high): rejoin, sc3perf required, ping, open resync items
1. Rejoin (MP_DESIGN "add rejoin"): a dropped or new player joins a RUNNING session: the host pauses at the next
   boundary, saves, sends the city (RESYNC path), the newcomer loads it with the session seed and det state, every
   peer resumes at the same boundary. Player list and chat show it. Test: two games, one drops at day 20, a fresh game
   rejoins and both run to 60 with equal hashes and identical saves; then a third player joins mid-session.
2. Sessions require sc3perf (MP_DESIGN): Host / Join refused with a readable message in the game's language when
   sc3perf.dll is not loaded.
3. Ping with QueryPerformanceCounter (sc3mp_net.c net_rtt; today GetTickCount shows 0/16/31 ms on a LAN).
4. mpdet open items in the resync path: tornado demolitions are recorded as host commands and re-applied after the
   resync (cost an extra resync once): host-only disaster effects must not become commands.
5. Translate mp.no_multi, mp.resync, mp.resync_host, mp.resync_loop into de/fr/it/nl/sv (mp.no_lockstep is unused
   now: remove it); sc3lang.py check 0 missing.
Files: you own sc3mp_session.c, sc3mp_net.c; keep sc3mp_turn.c / sc3mp_cmd.c edits small and listed in STATUS (mpundo
works in sc3mp_cmd.c at the same time). Workspace dev\mprejoin. Results verify/mprejoin/RESULTS.md.

## Stream mpundo (opus / high): undo / redo of own actions in sessions
MP_DESIGN undo row: each mayor undoes their own actions as a session command; sc3undo journals at sc3mp's apply
(tagged by mayor, same journal on every peer); an undo is refused with a message when a later action by another mayor
touched the same cells. Only while paused if that is what the journal needs (say why). Redo the same way. Test: two
mayors, A builds, B builds elsewhere, A undoes (applied on both, hashes equal, saves identical); A builds, B builds on
top, A's undo refused with the message on A's screen; redo after undo. verify/mpmodcmd/RESULTS.md has the current
"blocked" behaviour and why local undo cannot work. Files: you own sc3undo.c and the undo record in sc3mp_cmd.c;
keep sc3mp_turn.c / sc3mp_session.c edits small and listed in STATUS (mprejoin works there). Workspace dev\mpundo.
Results verify/mpundo/RESULTS.md.
Both: max 2 games at a time each (3 for the third-player join), posted input only, kill only your PIDs, no absolute
home paths in committed files. Run real checks before reporting; keep working until finished.

## Phase 4 (main 55145ab1)

## Stream mpstall (opus / high): Europolis 1024 sim stops at day +367
verify/mpmods/RESULTS.md: every 1024 timing game past a year (bench3, bench_ab, smooth1) stopped advancing at day
+367/+368, pause count 3, still drawing at 60 fps, until the 3000 s timeout. First decide with evidence whether a PLAYER
hits it: does it happen without Frida / twin harness (a plain sc3dev run with mods, autosave on, speed 4 or turbo, let
it run past a year), with stock (no mods) on a 1024 city, on a 256 city? Then the cause (who raised the pause count to 3
and why it never drops: a modal, a petition, a disaster, a mod) and a fix behind the usual switch rules. This can be a
real player bug: report as soon as the "does a player hit it" answer is known.

## Stream mpfeedback (opus / high): smooth tool feedback in sessions (owner order item 3)
In a session the local action is held and applied 2 turns later (330-500 ms at speed 4). (1) Show feedback at once: the
placed thing (or a ghost/placeholder) where the player clicked, the money shown as pending, without changing sim state
(hash must stay equal): find what the game can draw without touching the city (highlighter, ghost tiles, cost label;
memory notes project-ghosttiles-highlighter-push, project-placehints). (2) Terrain drags: each mouse move is recorded
against ground that has not changed yet, so more raises apply than the player saw: record a drag as one command with
the final shape. Tests: two games, one PC, posted input; hashes equal; pictures (PNG + 1400 px JPEG) of what the player
sees between click and apply. Owner hand check after.

## Stream mphash1024 (opus / medium): sync check cost on 1024 maps (owner order item 4)
verify/mphash/RESULTS.md: 500 ms per hash on Europolis 1024, 90% in three layers' own Save routines (buildings,
network, grid 406b1196). Read those three straight from memory into the hash (same coverage, no Save call), target under
50 ms per boundary on 1024; prove the new hash flags the same differences (identical runs equal, an earthquake run
flags day +10, a poked byte in each of the three layers is caught). In sc3mp_hash.c. Stay under +360 days on 1024 runs
(mpstall).

## Stream mpjoinfix (opus / high): extra resyncs after a late join
verify/mprejoin/RESULTS.md: a player joining a session that ran 128+ days causes two extra resyncs (newcomer differs
in crime ~13 days in, then everyone in traffic), then stable. Find what state the joining process does not get from
the save (process-lifetime caches, per-process layers, traffic routing caches, crime layer timers) and fix it in
sc3mp_det.c (mp_det_after_load) so a late join needs only its own load. Also confirm the tornado-demolition fix from
mprejoin with a tornado that actually demolishes.

All four: max 2 games each, posted input only, kill only your PIDs, windowed (build sc3winonly.dll for stock runs), no
absolute home paths in committed files. Files: mpfeedback owns sc3mp_cmd.c + UI; mphash1024 owns sc3mp_hash.c;
mpjoinfix owns sc3mp_det.c; mpstall touches whatever the cause needs (say which). Keep shared-file edits small and
listed in STATUS. Results verify/<name>/RESULTS.md.

## Phase 5 (main after 390851bb)

## Stream bigtax (opus / high): taxes do not scale on 1024 maps (owner: investigate + fix)
verify/mpstall/RESULTS.md: Europolis 1024 (4x4 copy of Europolis 256) has department costs exactly 16x but taxes only
12.0x residential, 4.1x commercial, 10.1x industrial, so it is fired for debt at its first year end. Find why tax income
does not scale with the map (property tax uses the land value AVERAGE (memory project-simtropolis-feedback-1114,
SIMMISC 0x100090a7) - check how it and the taxable counts are computed on 1024: caps, 8-bit packed coords (memory
project-1024-scaling-round), sampling that only covers part of the map, commercial supply 4.6x). Decide with evidence
whether every big city is hit (a player's own 512 / 1024 city), fix the cause in sc3bigcity behind a switch, and only if
the cause is the sample city itself, rebalance that city. Prove: Europolis 1024 budget at year end vs 16x Europolis 256,
a 512 city too. Workspace dev\bigtax. Max 2 games. Results verify/bigtax/RESULTS.md.

## Stream mpmodal (opus / medium): everyone waits for a holding dialog (owner decision)
In a session a dialog that holds the sim on one PC (SimHiddenPause callers, memory project-popslow-modal-pause; the
debt game-over, SIMUI 0x10004077 / msg 0x724a82e3, verify/mpstall/RESULTS.md) stalls that PC's clock, so every peer
waits at the next boundary. Make it explicit: the holding PC tells the host (new frame or a CMD), every peer shows who
is holding and which dialog (Multiplayer window status line + ticker), resumes when it closes. Game-over: when the debt
firing triggers in a session it triggers on every peer at the same boundary (same sim, check it), each mayor sees it;
define what Cargar / Nueva / Salir do in a session (leave the session for that player; the host's choice ends it) and
implement the simplest correct one, noting it for the owner. Tests: two games, A opens the budget window, B waits and
sees "A: Presupuesto"; game-over on a funded copy set to debt (re/tools/mpstall/city_funds.py). Workspace dev\mpmodal.
Results verify/mpmodal/RESULTS.md.

## Stream mpreload (opus / high): host reload crash at session start
verify/mpjoinfix/RESULTS.md: in 1 of 4 all-mods runs the host's reload of its own save crashed at SIMRCI.DLL+0x2C9F9,
the retry at SIMUTIL.DLL+0x33F5 (mpdet's open "host reload failing" item; guard of 1.5 s + one retry in
sc3mp_session.c). Reproduce (loop the session start with all mods; TTD record per memory/CLAUDE.md tooling), find the
cause (a mod racing the load? memory project-mod-startup-races, project-reload1024-refcount), fix behind a switch.
Workspace dev\mpreload. Results verify/mpreload/RESULTS.md.

All three: max 2 games each, windowed, posted input only, kill only your PIDs, no absolute home paths in committed
files, keep shared-file edits small and listed in STATUS. mpmodal owns sc3mp_session.c / sc3mp_ui.c changes; mpreload
keeps its sc3mp_session.c edit to the reload path.

## 2026-12-04 owner: replace the broken Europolis 1024
stage/src/Cities and stage/release/Cities "Europolis 1024.sc3" replaced by bigtax's repaired copy (sha256 7a89e1d1...;
old 9ce07478... kept in stage/backup_cities). Shipped by the next LAN deploy. Every 1024 hash / timing baseline taken
before this is not comparable with runs on new trees. Trees made before 12-04 keep the old linked copy.

## Phase 6 (owner 2026-12-04: final LAN rerun, then fresh window pictures, then a better chatbox + chat hotkey)

## Stream mplan2 (opus / high): final LAN rerun of the complete sc3mp on main + fresh pictures
Same setup as mplan (verify/mplan/PROTOCOL.md, re/tools/mplan/*): workspace name MUST be dev\mplan (the LIVING-PC
firewall Allow rules are bound to dev\mplan\tree\Apps\SC3U.exe; any other path gets a new prompt and Block rules).
Build every mod from current main, new bundle (MARIANO-PA install is an old LAN install), host on LIVING-PC, guest on
MARIANO-PA through a second child the orchestrator starts. Suite on the final build, stock + sc3mp and all mods +
LOCKSTEP: two60 (both mayors build), window join, pause, forced mismatch + RESYNC, drop + REJOIN (now supported), late
third-player join if a third game fits (else note), undo own action + refused undo, one mod action (TAB rotation,
Mover), holding dialog (budget) with everyone waiting, debt game-over on Europolis 1024 (the shipped copy is now
repaired: use re/tools/mpstall/city_funds.py to set debt), and the fast hash on 1024. Report a table, timings, every
failure with evidence. Then FRESH PICTURES of the final window (PNG + 1400 px JPEG), Spanish and English: no session,
host lobby with a guest, in game with chat and pings, waiting for a dialog, the mods page with the globe row and the
Multijugador button, the globe tab next to the RCI meter (crop). Results verify/mplan2/RESULTS.md.

## Stream mpchat (opus / medium): better chat box + Enter hotkey (owner 2026-12-04)
MP_DESIGN chat rows: in a session, Enter opens the game's own cheat-code panel (the same generic dialog class mpui
used, memory project-mpui-genDlg-window) with a chat input line under it and the last chat lines; Enter sends, Esc
cancels; the panel does not pause the city; cheat codes typed into the cheat field keep working as stock (outside
sessions Enter does what it does today; check what the game binds to Enter first and keep it where it matters, e.g. a
dialog's default button). Chat still scrolls in the news ticker. Also: fix "a 1 jugadores" plurals in mp.* texts
(1 jugador / 1 player), translate every mp.* key still missing in de/fr/it/nl/sv (sc3lang check 0 missing), and look
at the Multiplayer window's Close click that missed on MARIANO-PA twice (verify/mplan2/RESULTS.md open items).
Tests: two games, one PC, posted input: open with Enter, type, send, both see it in the panel and the ticker; Esc;
a cheat code still works; a dialog's Enter still works. Pictures (PNG + 1400 px JPEG), Spanish and English.
Workspace dev\mpchat. Results verify/mpchat/RESULTS.md.

## Stream lanmp (opus / medium): LAN-only release with multiplayer (owner 2026-12-04: test on LAN, NOT GitHub)
Owner wants to test multiplayer over the LAN; nothing on GitHub (no push, no gh release). Prepare and DEPLOY a LAN
build from current main, following verify/mods_release_1202b/RESULTS.md minus the GitHub / Jotti-for-zip parts:
- Build every mod from main (13 DLLs, sc3mp included). Add sc3mp.dll where the release tooling lists mod DLLs
  (stage_lan_release.py, $MODDLLS in sc3mods_patch.ps1 / .sh, the loader's default list already has it) and confirm
  the LAN manifest ships it.
- Pending items since 12-02b that must reach the LAN build: trainsound (`py -3.12 re/tools/netmod/trainsound.py
  install stage\src`, overlay VATTRIB.IXF + overlay_base.txt), agrilan's new sc3_update.ps1 + manifest "own" marks,
  the repaired Europolis 1024 (already in stage/src + stage/release Cities), all 7 lang tables (598 keys).
- Trap: stage_lan_release.py copies Apps\sc3lang from the repo it runs from: run it from MAIN after main is final.
- Smoke test with the SHIPPED files (as 12-02b): start + load, mods page (Multijugador button, globe row), a two-game
  session on this PC (host + guest loopback) for 30 days with hashes equal, the chat panel on Enter, a 10 minute solo
  run with all mods. Jotti the changed DLLs (a flag stops the deploy: report it).
- Swap stage/release (keep the old one as stage/release_1202b_old), run re/scripts/lan_release/deploy_lan_release.sh,
  verify the manifest through nginx. Label "2026-12-04-mp (LAN only)".
- Write player steps for the owner (update.bat on each PC, which PC hosts, the firewall prompt on the HOST PC the first
  time it hosts: Allow + Private, the address to type) into verify/lanmp/OWNER_STEPS.md.
Results verify/lanmp/RESULTS.md. Do NOT git push, do NOT create a GitHub release.

## Stream mpwinclose (opus / medium): Multiplayer window leaves its image on the main menu (owner report 2026-12-05)
Owner screenshot verify/mpwinclose/owner_report_mainmenu_ghost.png (LAN build 2026-12-04-mp): the Multiplayer window
was opened at the MAIN MENU (from Preferencias > Opciones de mods > Multijugador...), then closed; its pixels stay on
screen under the main menu's map buttons (no redraw of the uncovered area). In the city the view redraws every frame so
it does not show. Fix: on close (and on hide / move / resize), invalidate and force a full repaint of what was under
the window, on the main menu, in the city and anywhere else it can be open (cGZWin invalidate of the parent / top
window, or the main menu's own redraw; memory project-simui-window-model, project-repaint8-full-repaint,
project-mpui-genDlg-window). Check the chat panel (cheat panel) the same way. Also check opening the window at the main
menu makes sense at all (hosting needs a loaded city: the window should say so). Tests: open + close at the main menu,
in the city, at Normal and Auto scale; frame dump before / after (no ghost). Pictures PNG + 1400 px JPEG.
Workspace dev\mpwinclose. Results verify/mpwinclose/RESULTS.md. Max 2 games, windowed, posted input only.

## Stream ghostplace (opus / high): ghost preview + style key while placing (owner 2026-12-05; single player and sessions)
Owner: "add a ghost preview to a building I'm about to place, it should also display its rotation, and add another key
to switch between styles if available, and avoid opening a menu whenever I try to place a new building."
- Ghost: while a plop tool is active (civic, reward, landmark, power, water, any plopped building incl. importer ones),
  draw the building's own sprite semi-transparent at the cursor's lot, in the current view, with the TAB rotation
  (ROTPLACE: sprite slot (view+rot)&3, memory project-rotplace-tab-rotation / project-rotplace-tab-rotate) and the
  current style look. Red tint (or the game's refusal colour) where it cannot be placed, using the tool's own
  placement check. View only: no city state (sessions: hash unchanged, mpfeedback's pending highlight still works).
  Leads: placehints / stationwarn highlighter, SIMSPR draw path (memory project-ghosttiles-highlighter-push,
  project-placehints, project-lot-shapes for non-square lots, LOTBIG up to 12x12).
- Style key (key: owner to confirm, default below): cycles the looks the building has (NA / European / Asian, from
  CIVSTYLE / style_mix civic copies, reward looks / SPNEWSKIN, importer looks); the ghost and the cost label follow;
  a building with one look ignores the key. Remember the last look per button.
- No menu: the look-picker window (civic list / reward "which look" second window, verify/civicstyle, rewardlook)
  is no longer opened on button press: placement starts at once with the remembered look (else the city's style).
  Keep a way to reach the full list (mods page row "Look picker window" off by default, or a modifier).
- Sessions: the chosen look and rotation travel in the command record (mpmodcmd tail), test one ghost + style switch
  in a two-game session (hashes equal).
Switches per usual rules (one off switch per feature). Tests: posted input, frame dumps, pictures PNG + 1400 px JPEG
(ghost in 4 rotations, 3 styles, red refusal, at Normal and Auto scale, a 3x3 civic, a reward, a non-square importer
building). Workspace dev\ghostplace. Results verify/ghostplace/RESULTS.md.

## Stream zoomkeep (opus / medium): zooming drops the selected tool (owner report 2026-12-05)
Owner: "when zooming in/out the selected piece gets deselected and goes back to the default cursor". Find out with
evidence: stock (sc3dev run -Stock) vs mods; which zoom paths do it (wheel, +/- buttons, keyboard, sc3resize extra zoom
x2/x3 memory project-cityzoom-steps, overscroll); which tools lose it (plop/civic, zone, road, bulldoze, terrain,
ghostplace's plop tool once it lands). Fix so the active tool, its rotation (TAB) and style look survive a zoom, behind
the usual switch rules; if stock does it too, fix it anyway (owner wants it) and say so. Coordinate: ghostplace edits
the plop tool path in sc3resize at the same time: keep edits small and listed in STATUS. Tests: posted input, before /
after logs of the active tool after each zoom path. Workspace dev\zoomkeep. Results verify/zoomkeep/RESULTS.md.

## Stream avjunc2 (opus / high): avenue x road junctions draw wrong (owner report 2026-12-05)
Owner screenshot verify/avjunc2/owner_report_avenue_junctions.png (LAN build 2026-12-04-mp): (top) a tree-median avenue
crossed by a plain road: the junction cells are drawn as plain road crossings, the median stops a cell early with no
proper opening, a road's yellow centre line runs onto the avenue's carriageway on one side; (bottom) a boulevard
(3 lanes each way, dashed) crossed by the same road: same problems, the median ends on bare grass. Owner: "we need to
fix avenues in these junctions, investigate if similar things happen in other places".
Start from what exists: memory project-avenue-program, project-avenue-lanes, project-avpaint-cornert,
project-diagonal-avenue-feasibility, project-diagxnet-crossings, project-orthfix-1115b-crossing-art,
project-shortarm-dbvx-short-arms; verify/xsect/RESULTS.md (80-case sweep: orthogonal cases drew then); re/analysis
avenue notes. Reproduce the exact layout offline (netmod/tiler.py retiler, memory project-tiler-simulator) and in the game,
find which rule picks the plain crossing (netpack tables, sc3netmod blocks), fix with the existing junction art / rules
(avenue x road, boulevard x road, both axes, with and without median trees, T and X, avenue ends next to a junction).
Then rerun a widened cross-section sweep (orthogonal + diagonal, road / avenue / boulevard / highway / rail / street
crossings, T and X, ends, short arms) and list every case that still draws wrong, with pictures. Owner wants light
testing for netmod content (memory feedback-light-testing): a sweep with pictures, not exhaustive runs. Pictures PNG +
1400 px JPEG. Workspace dev\avjunc2. Results verify/avjunc2/RESULTS.md.

## Stream lanmp2 (opus / medium): LAN-only build of 2026-12-05 fixes (owner: deploy now, NOT GitHub)
Same recipe as lanmp (verify/lanmp/RESULTS.md): build all 13 mods from current main (zoomkeep, ghostplace, mpwinclose,
avjunc2 AVXCOL), install the avenue_junctions netpack into stage/src with its art rebuilt
(`py -3.12 -m netmod.avjunc_build build .` in the pack, per verify/avjunc2/RESULTS.md), stage from MAIN, smoke test with
the shipped files (start + load, ghost + Q on a civic button, zoom keeps the tool, the owner's two avenue junction
layouts draw, Multiplayer window opens + closes at the main menu, a two-game loopback session 30 days hashes equal),
Jotti the changed DLLs (a flag stops the deploy), swap stage/release (keep stage/release_1204mp_old), deploy, verify via
nginx. Label "2026-12-05 (LAN only)". Update verify/lanmp/OWNER_STEPS.md only if steps changed. No git push, no GitHub.
Results verify/lanmp2/RESULTS.md.

## Stream avsweep (opus / high): the old avenue drawing problems from avjunc2's sweep, in owner order
verify/avjunc2/RESULTS.md sweep table and pictures (verify/avjunc2/sweep/issues/). In this order, each fixed and checked
before the next: (1) yellow centre line baked into the avenue/boulevard x rail/highway crossing art twins 30233..30236
and 30200..30205 (cases 66, 67, 70, 71): repaint from the right base art (avenue / boulevard lanes, no stock centre line);
(2) diagonal avenue T into a diagonal boulevard with no junction (51) and the staggered diagonal avenue end (59);
(3) avenue-into-road merge box + curb bulb (62) and the dark corners on L bends into diagonals (15, 41, 45);
(4) the DAV loop at a diagonal bend (case 15 side finding: DAVBENDSTUB writes 22435, the next pass retiles it, later
edits end "post hooks still asking after 4 re-runs"). Light testing (owner rule): sandbox layouts + before/after
pictures (PNG + 1400 px JPEG), save + reload, one nearby edit; no exhaustive runs. Switches per usual rules. Report after
each item in STATUS. Workspace dev\avsweep. Results verify/avsweep/RESULTS.md. The art pipeline regenerates art from game
frames: never put EA art in git or docs.

## Stream lanmp3 (opus / medium): LAN-only build with the avsweep avenue fixes (owner: deploy now, NOT GitHub)
Same recipe as lanmp2 (verify/lanmp2/RESULTS.md). From main 82c42172: build sc3netmod (and all mods), rebuild the art
listed in verify/avsweep/RESULTS.md "What is left" (boulevard crossing twins `boulevard.py build . --only ...`,
`dbvx51.py build`, `davsq_paint.py build`, `avmerge_paint.py build`, `verify/avsweep/bendfill.py 41 15 45` against the
stage/src packs), install boulevard 0.6.0, diagonal_boulevard 0.4.0, diagonal_avenue 0.9.0, avenue_ends 0.2.0 into
stage/src (backup mods/netmod first), stage from MAIN, smoke test with shipped files (start + load, the four avsweep
cases + the owner's two junctions draw, a two-game loopback session 30 days hashes equal), Jotti changed DLLs, swap
stage/release (keep stage/release_1205_old), deploy, verify via nginx. Label "2026-12-05b (LAN only)". No git push, no
GitHub. Results verify/lanmp3/RESULTS.md.

## Phase 7 (owner 2026-12-05: remaining actions, then disasters, then internet play)

## Stream mpactions (opus / high): every remaining player action works in a session
From MP_COMMANDS.md (static-only / refused rows) and verify/mpmodcmd, mpfeedback RESULTS: prove or build, as session
commands with a two-game test each (hashes equal, saves identical, write journal equal): airport, seaport and landfill
zones; subway stations (the mpcmds attempt was refused inside placement: find why); 4-piece plops (rewards like the
theme park / military base, refused today); on-ramps (refused today); city name and style changes; petitions (answer a
real pending one: read the petition queue layout); bridge and tunnel: a road drag that really builds a bridge (answered
yes on every peer); the level and water terrain tools as stroke commands like raise/lower (class 27; level reads its
height at the press); disaster menu dispatch from a guest (goes to the host); cheats that change the city: block them
in sessions with a chat line, or route them as commands (pick the simpler correct one, say which). Owner-facing text in
the 7 tables. Workspace dev\mpactions. Results verify/mpactions/RESULTS.md. Max 2 games.

## Queued: mpdis2 (disasters) after mpactions; mpinet (internet play) after mpdis2.

## Stream mpdis2 (opus / high): disasters in sessions, round 2 (owner order item 2)
verify/mpquake/RESULTS.md, verify/mpdet/RESULTS.md: earthquake, fire, toxic cloud run in lockstep; tornado (SIMSPR
sprite, msg 0x62A343A0 from sc3spr_entity_tick_ground 0x1002fe84), riot (STRTSIM street actors start fires,
STRTSIM+0xe56c -> SIMDSTR+0xe334) and UFO run host-only + RESYNC; whirlpool, locusts, space debris, smite untested
(host-only by table); random disasters off in sessions (per-PC pref). Goals:
1. Test whirlpool, locusts, space debris, smite in twin / session runs: lockstep-safe as is, or after a small fix?
2. Make tornado, riot and UFO deterministic where the cost is reasonable: the sprite / street actor ticks on the game
   thread at frame rate decide positions; move their sim-affecting effects to the sim boundary or drive them from the
   turn clock. Report per disaster: lockstep now, or still host-only with the reason.
3. Random disasters in sessions: the host's setting decides for everyone (sent in START), so random disasters work in
   lockstep when every type they can pick is lockstep-safe (else host-only + resync).
Tests: two-game sessions, disaster at a fixed boundary, hashes per boundary, saves at +60. Workspace dev\mpdis2.
Results verify/mpdis2/RESULTS.md. Max 2 games.

## Stream mpinet (opus / high): internet play (owner order item 3)
Sessions work on the LAN (host IP + port 30300, TCP, star topology). For friends outside the LAN:
1. UPnP / NAT-PMP port mapping on the host, opt-in from the Multiplayer window ("Open the port on my router"), mapping
   removed on leave; show the public address to share (from the router's external IP, never from a third-party web
   service unless the owner approves one). No firewall changes by code: the Windows Firewall prompt still appears.
2. Connection check in the window ("waiting for players at <public ip>:30300", and a clear message when a guest's
   connect times out: probably no port forward).
3. Latency: test over a simulated WAN on one PC (added delay 50/150/300 ms and jitter on loopback, e.g. a small Python
   TCP delay proxy) and measure turn waits, input delay, resync time with a 1024 city; tune the input delay (T+2) or
   make it adapt to the measured ping if needed.
4. A short player guide (verify/mpinet/PLAYER_GUIDE.md, ES + EN): port forwarding by hand, UPnP, what to send a friend.
5. Relay server: DESIGN ONLY, no hosting: what a relay on mariano-server (or elsewhere) would need for players behind
   CGNAT, cost / privacy notes, for the owner to decide.
Never contact external services without the owner's OK; the router UPnP calls stay on the LAN. Tests: posted input,
loopback + the delay proxy; real UPnP only against this LAN's router (read-only discovery first, then one mapping
created and removed: report the router model and what was mapped). Workspace dev\mpinet. Results verify/mpinet/RESULTS.md.

## Stream mpgameover (opus / medium): game over, host decides for all (owner decision 2026-12-05)
Today (verify/mpmodal/RESULTS.md "Game-over behaviour chosen"): every mayor is fired on the same day; any pick leaves the
session for that mayor, the host's pick ends it. Owner wants instead: guests cannot pick, they wait for the host, and
the host's pick applies to the whole session.
1. Guests: the fired window shows its buttons disabled (or clicks swallowed) plus "Esperando al anfitrion"; Multiplayer
   window / ticker say the host is choosing. Holding stays as today (everyone waits).
2. Host picks Cargar Ciudad: the host's load dialog runs; the chosen city becomes the session city for everyone through
   the existing host reload + RESYNC path (mpreload, mprejoin). Cancel in the load dialog returns to the fired window.
3. Host picks Nueva Ciudad: the host goes through New City; when its new city is running, guests get it by the same
   reload/RESYNC path and the session goes on.
4. Host picks Salir: the session ends; guests get "El anfitrion salio" and their own fired window becomes active again so
   each picks on their own (the session is over, stock behaviour).
5. A guest disconnecting or the host dropping during the wait: no hang (guest's window becomes active again).
Keep SC3MP_HOLD=0 meaning "no game-over handling". Update MP_DESIGN / RESULTS wording, lang keys in all 7 tables
(sc3lang.py check). Tests: two-game sessions with the funded-copy-to-debt tool (re/tools/mpstall/city_funds.py,
fundsat), the endmodal control line; each of the 3 host picks, saves equal 20 days after the reload; guest click is
refused. Workspace dev\mpgameover. Results verify/mpgameover/RESULTS.md. Max 2 games.

## Stream relprep1205 (opus / medium): prepare sc3mods-2026-12-05c (do NOT publish, do NOT push)
Owner 2026-12-05: "Release prep, and then LAN deploy". Latest published: sc3mods-2026-12-02b (tag target 30d89f70 on
origin). Main has everything since then, never pushed: all of sc3mp (multiplayer, new DLL), sc3resize SIDEOOB (Load City
crash), sc3simrun LOTGROW uptime fix, trainsound (`trainsound.py install stage\src`), agrilan LAN updater + manifest
"own" marks, avjunc2 + avsweep (avenue junctions), ghostplace (GHOST / STYLEKEY Q / LOOKMENU), zoomkeep, mpwinclose,
mpactions, mpdis2, mpinet, mpgameover, the Europolis 1024 repaired copy (already in stage/src/Cities), new lang keys.
Follow verify/mods_release_1202b/RESULTS.md point by point (stage source, build + stage, smoke test, Jotti on every
changed DLL, sc3mods_patch -Check, notes). Label 2026-12-05c (LAN already used 2026-12-05 and -05b for dev builds).
1. Diff 30d89f70..main: list every change that reaches the zip; sc3mp.dll is new (mods page row, sc3mods.ini, the
   loader picks it up, sessions need sc3perf).
2. Lang: sc3lang.py check 0 missing; machine-translated de/fr/it/nl/sv stay marked "needs native review", say so in notes.
3. Stage with the stage_lan_release.py trap in mind (sc3lang comes from the SCRIPT's repo). Out: stage/release_1205c.
4. Smoke test with the SHIPPED files: usual list + multiplayer window opens from the globe (Spanish + English), a
   two-game loopback session for 30 days with equal hashes, ghost + Q, avenue junction picture, Load City twice
   (SIDEOOB), Europolis 1024 loads.
5. Notes: README "NEW IN 2026-12-05c" + GitHub notes verify/mods_release_1205c/NOTES.md, plain English, numbers only
   from RESULTS files, include the player guide (verify/mpinet/PLAYER_GUIDE.md) as a release doc if it fits.
6. Leak-scan everything between origin/main and main before any push: absolute home paths, public IPs (the owner's
   public address prefix appeared in mpinet logs, masked to x.x.x.x), LAN hostnames other than mariano-server, EA symbol
   data (original/retail_2.0.949 must never be committed), decomp exports, secrets. Report findings; fix only by new
   commits in the worktree (no history rewrite without the orchestrator).
Do NOT swap stage/release, deploy, push or create the GitHub release. Write the commands in RESULTS. C: has 141 GB free:
delete your own intermediate stages you do not need. Results verify/mods_release_1205c/RESULTS.md, STATUS
re/sessions/STATUS_relprep1205.md. Workspace dev\relprep1205. Max 2 games.

## Owner hand test 2026-12-05 (4 reports), three streams
Owner words (es): bus stop hover is red although placing it is valid; change the style key to the key left of 1
("º" on his Spanish keyboard) because Q is the residential zone hotkey; when placing a hospital show how many beds the
city has and how many this one adds (same for buildings with similar figures); Multiplayer window title in the Comic
font like Reunirse, Close button bottom right, chat a bit higher.

### Stream ghostfix (sonnet->opus / medium): bus stop red ghost + style key
1. Bus stop (and check every other small transit / civic plop: subway station, rail station, bus depot, toll booth,
   ports' small pieces) shows the red "cannot place" tint while the stock tool accepts the cell. Find why GHOST /
   placehints decide "invalid" (sc3resize_ghostplace.c, sc3resize_placehints.c, stationwarn): the ghost must use the
   stock tool's own verdict. Before/after pictures.
2. STYLEKEY: move from Q to the key left of 1, by SCAN CODE 0x29 (es: º, en-US: `, de: ^), not by VK, so it is the same
   physical key on every layout. Check Q goes back to the residential zone hotkey. Update lang keys / mods page text /
   README lines that say Q. Keep it a session command as before (two-game check).
Workspace dev\ghostfix. Results verify/ghostfix/RESULTS.md.

### Stream capacityhint (opus / medium): capacity figures while placing
While placing a hospital show "Camas: <city total> + <this building>" (beds in the city now, beds this one adds), next to
the cost label / placehints tooltip. Same for buildings with an equivalent figure: schools / colleges (students),
police (stations, jail capacity), fire, power plants (MW), water pumps / towers / treatment, landfill / incinerator /
recycling, prisons, ports / airports if a capacity exists. Read the figures from the game's own data (building
properties / the Ver datos / query numbers, cuadros.* keys already show patients/beds) and cite where each comes from;
skip a type with no real figure. Live update as the city changes. 7 lang tables. Pictures in es + en.
Workspace dev\capacityhint. Results verify/capacityhint/RESULTS.md.

### Stream mpui3 (sonnet / medium): Multiplayer window layout
Title "Multijugador" in the same Comic font the Reunirse (Meet) window uses for its title (find how SIMUI draws it);
Close button at the bottom right; chat block moved up (less empty space between players and chat). Spanish and English
pictures, nothing overlapping at 800x600 and 1600x900 Auto scale. Workspace dev\mpui3. Results verify/mpui3/RESULTS.md.
