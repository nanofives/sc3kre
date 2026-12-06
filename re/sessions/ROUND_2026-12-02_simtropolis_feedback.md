# Round 2026-12-02: Simtropolis feedback after sc3mods-2026-11-27b

Orchestrator: "Simtropolis post + children on forum feedback". Rules: re/sessions/CHILD_PROTOCOL.md. Workspaces from
main 2c0b763a (`dev\<name>\{wt,tree,inst}`, made by the orchestrator). Thread: Simtropolis topic 764540, page 3.
Latest published release: sc3mods-2026-12-02. The reply to the players goes out after the work.

Rules: NO-GUESSING (cite RVA or ini line), windowed game, posted input or Frida only, never the real mouse, test slot,
harness claim, kill only PIDs you started, delete BMP dumps, no git add / commit. STATUS file
`re/sessions/STATUS_<name>.md`, results `verify/<name>/RESULTS.md`.

## Stream steamfix (opus / high): Steam player, mods seem not to load

Blitzprog (2026-12-02, Windows 10.0.19045, Steam copy, tried sc3mods-2026-11-27b, sc3bigcity-2026-10-06, then
sc3mods-2026-12-01):
1. "Main menu only works in windowed mode when the window is not stretched. If stretched, the window does a low quality
   scale and does not scale the actual button coordinates, so I have to click at the original coordinates."
2. "Starting a new city doesn't let me select any of the new size options. I just see the normal options. (I am still
   able to load a 512x512 test city)"
3. "In mods options: none of the interface options seem to do anything at all, menu and in game (Auto, Normal, 125%,
   150%, 200%, Smooth, Extra zoom)"

Read together: the mods page shows (so sc3mods.dll and sc3resize's page code run), but resize, HUD scale and the big
city sizes look absent. Find every configuration that produces exactly this picture, with evidence, before any fix:
- Steam build (memory project-gog-2-0-949-build: Steam exe 38781BC3..., signed, patch script normalises it; no real
  Steam file on disk). What does the patched Steam exe load and in what order, and does DDrawCompat / Steam's own
  ddraw or compat layer change who owns the window (DDrawCompatPresentationWindow over Gonzo: stretched low-quality
  scaling with unscaled clicks is exactly what a presentation-layer stretch looks like).
- sc3bigcity-2026-10-06 unzipped over a newer release (old DLLs or ini winning, duplicate mods), mods from two releases
  mixed, an old sc3resize.ini (e.g. hud scale saved), a missing mods folder, Defender quarantine of one DLL.
- Windows 10 19045 specifics (DPI awareness, compat flags the Steam client writes, fullscreen optimisations).
Reproduce on this PC in a dev tree where you can (GOG exe + DDrawCompat as Steam ships it, the 10-06 zip over 12-02,
etc.) and compare log lines. Deliverables: (a) the cause(s) you can prove, fixed behind the usual switch rules where it
is ours; (b) a short list of what to ask the player for (which logs, which files, a dir listing command) to tell the
remaining candidates apart; (c) if install steps or the patch script should catch this (e.g. warn about old bigcity
DLLs), the change. No release.

## Stream exchbtn (opus / medium): the Building Exchange button

NicoMT (2026-11-29): the button for the old EA SimCity 3000 Building Exchange is dead since the servers closed. Hide it,
or better, link it to the SC3K Exchange on Simtropolis (https://community.simtropolis.com/files/category/56-simcity-3000/
: confirm the right landing page for SC3K files on simtropolis.com and say which one you picked). Find the button
(which window, which control id, what its click does today, CodeView names first), then: a mods page row with
Open Simtropolis (default) / Hide / Stock. The browser must open with ShellExecute on a fixed https URL only. Check it
on the main menu and wherever else the button shows, at Normal and Auto scale, Spanish and English. Pictures.

## Stream moderntrain (opus / high): a modern locomotive after 1960

Pitouk (2026-12-01): "the game keeps the old locomotive appearance even in the years past 2000. Seeing a steam
locomotive pass by a nuclear fusion power plant is pretty comical. Is there any way to get a more modern locomotive
after 1960?"
Research first: how the train automata pick their sprites (SIMSPR / automata tables, CodeView names, iOS hints), whether
the game already has a year or era switch for any automaton (cars, buses, planes), and which train art exists in the
game files (stock train, subway, El, the European / Asian sets, Unlimited additions). Then options with cost: reuse an
existing sprite set by year (no new art), recolour, or new art through the importer pipeline (our own or CC0, never EA
art from another game). Build the cheapest option that looks right with a year rule (default 1960, ini switch, mods
page row) only if it needs no new art; otherwise stop at the options and pictures. Pictures before / after.

## Stream stylepairs (sonnet / medium): two of three styles (owner 2026-12-02: yes)

thronekidd mixes two styles at once (EU+NA, Asia+EU) in his own package. Today Options > City Properties picks one
style or "Mix all three styles" (stream stylepick, memory project-stylepick, verify/stylepick/RESULTS.md). Add the
three pairs (NA+EU, NA+Asia, EU+Asia) as a choice there, saved per city like the mix box, with weights as the mix
uses them, and old saves loading as before. Check growth in a test city for each pair (count new lots per style),
save / load, mods off load, Spanish and English text. Pictures. Results verify/stylepairs/RESULTS.md.

## Stream mpplan (opus / high): multiplayer, plan only (owner 2026-12-02)

thronekidd and NicoMT (2026-11-29) would like multiplayer, maybe from the dead Exchange button. Owner: plan possible
multiplayer functionality. No code. Research what the game offers to build on, with evidence (RVAs, CodeView names):
the sim tick and its determinism (memory: LOTGROW clock-seeded RNG for lockstep VERIFY, perf A/B game-to-game noise),
the save format and how fast a city saves / loads, the tool / command path (how a placement or bulldoze reaches the
sim, the undo mod's write log as a model), neighbour-city deals (the game's own "neighbours"), GZWWWD.DLL and the
Exchange's network code. Then lay out options from small to large with cost and risk: shared region of neighbour
cities exchanging saves / deals asynchronously, a spectator or turn-based co-op mayor (one city, hand-off of the
save), lockstep co-op on one city (command replay, determinism needs), server-authoritative. For each: what must be
proven first, the smallest experiment that proves it, and what a player would see. Results
re/analysis/MULTIPLAYER_PLAN.md, STATUS re/sessions/STATUS_mpplan.md.

## Stream compat3 (after the owner approves downloads): Koodu's three mods next to the pack

Owner 2026-12-02: test, do not bundle. Agricultural Zone, Modern Camera, Ambient Sound Fix, downloaded by the
orchestrator into an untrusted folder. Install each next to sc3mods-2026-12-02 in a dev tree, run, list what breaks
(Agricultural Zone changes SIMECO.dll and SIMRCI.dll, where the landfill mod lives: check sc3landfill and every mod
hooking those two DLLs against the changed bytes), fix our side. No redistribution of their files anywhere.

## Not started (owner decision)

- Bundling Koodu's three mods: not planned (owner 2026-12-02).

## Stream relprep1202b (opus / medium): prepare sc3mods-2026-12-02b (do NOT publish)

Owner 2026-12-02: "merge all, then release". Main d771f4e3 has steamfix, exchbtn, stylepairs, moderntrain merged (no
conflicts, all 12 mods build clean in dev\mergecheck). Latest published: sc3mods-2026-12-02 (target f9a6ba09). Follow
verify/mods_release_1202/RESULTS.md point by point (same six points as "Stream relprep1202" in
re/sessions/ROUND_2026-12-01b_landmark_buffs.md). Label 2026-12-02b.

Changes that reach the zip (confirm with git diff 2c0b763a..main): sc3resize (exchbtn globe button, stylepairs radio
row, steamfix POLL/BLT/GAMEWIN lines + Gonzo-only takeover, mods page row spacing 15 -> 14 for the train row),
sc3netmod (stylepick modes), sc3simrun (MODTRAIN), sc3bigcity (one log line), sc3mods_patch.ps1 (-Check), the 7 lang
tables. Before staging, add de/fr/it/nl/sv text for the 5 resize.exb_* keys (sc3lang.py check must show 0 missing).
sc3mods_patch.sh is NOT updated for -Check: say so in the notes, do not block on it.

Smoke test with the SHIPPED files on top of the usual list: the mods page in Spanish and English with all three new rows
(globe button, modern trains, and nothing overlapping after the 14 px spacing), City Properties with the 5-radio row,
one pair (NA+EU) saved and reloaded, a city past 1960 showing an electric train, the globe click with
SC3RESIZE_EXCHBTN_TEST=1 logging the Simtropolis URL (no real browser), Hide mode, sc3mods_patch.ps1 -Check on the
staged tree (expect clean). README "NEW IN 2026-12-02b" and GitHub notes in verify/mods_release_1202b/NOTES.md, plain
English, numbers only from the RESULTS files (verify/{steamfix,exchbtn,stylepairs,moderntrain}/RESULTS.md).
Do NOT swap stage/release, deploy, push or create the GitHub release. Write the commands in RESULTS.
Results verify/mods_release_1202b/RESULTS.md, STATUS re/sessions/STATUS_relprep1202b.md.

## Stream mpa1 (opus / medium): multiplayer experiment A1, real neighbours (owner 2026-12-02: run A1 + E1)

Plan: re/analysis/MULTIPLAYER_PLAN.md, option A, experiment A1. Offline, no game code. Extend the neighbour tooling
(neighbor_layer.py, see the plan for where it is and what it rewrites today) so it can rewrite each of the 4 neighbour
records: name, mayor, population. Write a Frankfurt copy with populations 1,000 / 50,000 / 500,000 / 5,000,000 and
custom names / mayors. Load it in your dev tree (mods on, then -Stock) and check: the Neighbours dialog shows the new
names, mayors and populations; three game months of neighbour deal offers (which neighbour, size) against a control
run on the unmodified save (same seed if you can, else several months each); the game does not overwrite the values
(save, reload, read back with the tool). Cite the save fields and the SIMMISC readers (0x1001761c, 0x100170e6) you rely
on. Report what a "region" feature could and could not do from this. Results verify/mpa1/RESULTS.md, STATUS
re/sessions/STATUS_mpa1.md.

## Stream mpe1 (opus / high): multiplayer experiment E1, determinism

Plan: re/analysis/MULTIPLAYER_PLAN.md, option E, experiment E1. Do two games started from one save stay byte-identical?
Two -Stock games in one dev tree (-multi, SC3_PID per game), same save, same speed, no input. Stop both at the same game
day (+60 days from load) with Frida (memory: Frida attach while paused deadlocks, NativeFunction steals
OutputDebugString; read project-frida-paused-attach-deadlock and project-rblab-cam-zoom-deadlock first) and save each.
Compare the saves section by section (which sections differ, how much). Three runs: (1) stock seeds, (2) the
clock-seeded RNGs pinned to a fixed value by Frida (the plan lists the seed sites: time-based srand / GetTickCount /
timeGetTime callers; pin the shared source, say which you covered and which not), (3) run 2 with disasters on. Then the
same with mods on (perf's threaded traffic is the known risk: report it, do not fix it). If run 2 differs, find the
first differing section and the cause you can prove. Results verify/mpe1/RESULTS.md, STATUS re/sessions/STATUS_mpe1.md.

## Stream agrilan (opus / medium): Agricultural Zone follow-ups (owner 2026-12-02)

1. Re-measure "agricultural zoning costs $0" with EVERY mod off: dev\compat3\tree already has Neil_Fairbanks' mod
   installed; run it with `sc3dev run compat3 -Stock` (read how -Stock works in CHILD_PROTOCOL: it loads only
   sc3winonly.dll). Zone 6x6 of zone 9 and 6x6 of zone 12 on flat land, read treasury before / after, three times each.
   Cite the PlaceZone price path (RVA) and where zone 12 is missing from it (static evidence from compat3:
   verify/compat3/RESULTS.md). Verdict: their bug or ours.
2. LAN updater: it re-downloads all 19 files the Agricultural Zone mod changes and so reverts the player's install. Make
   the updater (find it: stage_lan_release.py manifest + the client updater) leave alone game files that a known
   third-party mod changed: keep a small table of known mods (name, files, how to recognise them: their backup files
   such as *.agrizone_backup, or known hashes), skip those files and log it. Our own files are never skipped. Test with
   a tree that has the mod installed: update runs, their 19 files untouched, our files updated; and a tree without it:
   unchanged behaviour. Workspace dev\agrilan. Results verify/agrilan/RESULTS.md, STATUS re/sessions/STATUS_agrilan.md.

## Stream ddcompat (opus / medium): older DDrawCompat versions (Steam report, owner 2026-12-02: yes)

Owner approved downloading DDrawCompat release DLLs from GitHub (github.com/narzoul/DDrawCompat releases only, verify
each zip against the release page's listed asset, own empty folder under stage\ddcompat_dl, never into git). Steam's
ddraw.dll build is dated 2024-03-02 (verify/steamfix/RESULTS.md): pick the releases around that date plus GOG's 0.5.3
and the newest. For each: dev tree with sc3mods-2026-12-02b code (main), the DLL in tree\Apps, run windowed: stretch
the main menu (scaled or not, clicks land), New City sizes (Enorme 512 / 1024 shown?), interface scale option effect,
and the new POLL> / BLT> / GAMEWIN> log lines. Table per version. If one reproduces Blitzprog's picture, find the cause
and fix our side behind a switch. Workspace dev\ddcompat. Results verify/ddcompat/RESULTS.md, STATUS
re/sessions/STATUS_ddcompat.md.

## Stream trainsound (sonnet / medium): sound for the modern train (owner 2026-12-02: yes, option B)

verify/moderntrain/RESULTS.md and re/analysis/TRAINS.md: the electric unit (vehicle 89, sound id 169) has its sound line
commented out in AUDIO.INI. Option B: a new VATTRIB record for the lead unit that uses the stock train's sound, through
the netmod overlay (link-safe, overlay rules in CHILD_PROTOCOL / memory project-overlaymerge), used only by MODTRAIN's
train list. Subway trains keep their own record. Check by ear is not possible: prove it by the sound id the game
requests for the lead unit (Frida or the AUDIO actor log) against a stock steam train, and that subways are unchanged.
Not for 12-02b: own branch, merged after that release. Workspace dev\trainsound. Results verify/trainsound/RESULTS.md,
STATUS re/sessions/STATUS_trainsound.md.

## Done after sc3mods-2026-12-02b (for the next release)

- trainsound merged (main 35fc18cd). Next release: `py -3.12 re/tools/netmod/trainsound.py install stage\src` before
  staging, ship the overlay VATTRIB.IXF + overlay_base.txt + sc3simrun.dll (verify/trainsound/RESULTS.md).
- agrilan merged (main 576214f7): new sc3_update.ps1 + manifest "own" marks. Reaches LAN players only after the next
  stage_lan_release + deploy (the updater self-updates on its next run). Players on the old updater lose the agri files
  once more; re-running Install_AgriculturalZone.bat restores them.

## Stream mpe2 (opus / high): multiplayer experiments E2 + E3 (owner 2026-12-03)

Plan + E1: re/analysis/MULTIPLAYER_PLAN.md (sections "Results of experiment E1" and the A1 correction),
verify/mpe1/RESULTS.md, tools re/tools/mpe1/ (twin.py / twin.js / cmpsec.py; Seed hook pins every cRZRandom::Seed).

E2, two PCs: does the same save, with seeds pinned, give byte-identical saves at day +60 and +365 on LIVING-PC (this PC,
Ryzen 5800X, Windows 11) and MARIANO-PA (Core Ultra 9 285K, hybrid P/E cores)? Stock behaviour only (mods off,
SC3MODS_OFF=1 / -Stock), same binaries: MARIANO-PA's game folder (<workspace>\Simcity) is a LAN
player install of sc3mods-2026-12-02b (no git, no re/ tools), so compare hashes of SC3U.exe and every Apps\*.dll/*.DLL
against this PC's stage\release first. Phase 1 (you, LIVING-PC): pick the test save (one that ships in Cities\ on both,
check its hash on MARIANO-PA with the happy remote_list/remote_pull tools), write verify/mpe2/PROTOCOL.md: exact
commands, env, speed, the Frida script, where the PA side writes its saves, and a one-file bundle of what the PA side
needs (stage\mpe2_bundle: the tools, the save, a README). Run the LIVING-PC half. Then STOP and report "ready for PA
side" to the orchestrator: a second child on MARIANO-PA runs the protocol there. Phase 2 (after the orchestrator tells
you the PA saves are in place): pull them with remote_pull, compare section by section (cmpsec.py), explain any
difference with evidence (FPU / x87 control word, SSE vs x87 paths, thread timing, timeGetTime, CPU-dependent code).

E3, replayed tool command: one tool action (zone a rectangle, then lay a road, then bulldoze) applied by Frida through the
game's own tool path at the same game day in two LIVING-PC games (seeds pinned), clock held and the sim work queue
empty (SIMCITY 0x10001675 command thread, 0x1000155b), as E1 describes. Same writes (the undo mod's write log, or a
section compare at +60 days)? Then the same action recorded in game A as (tool, settings, cells) and replayed in game B.
Results verify/mpe2/RESULTS.md, STATUS re/sessions/STATUS_mpe2.md. Workspace dev\mpe2.

## Forum check 2026-12-06 (owner: "look for more feedback to work on")
Two new posts after 2026-12-02b (owner's 12-02 reply draft is still unposted). Copy of both: verify/blitzfix/forum_2026-12-03.txt
(local only, never commit).

### Stream blitzfix (opus / high): Blitzprog's Steam copy, menu not scaled + no new map sizes
His check.txt (2026-12-02b, Steam 2.0.0.3 signed exe, patched): sc3resize logs `BLT> NOT hooked (menu): Blt slot points to
sc3perf.dll+0xB0B0 ... another DirectDraw wrapper or overlay owns it` and `Blt hook OFF`, so the menu scale path never
runs. Our own sc3perf owns the slot. Also `WINDOWED: 0x117D6 pattern mismatch (90 90 90 90)` and `FIX16: 0x19349 pattern
mismatch (E9 B2 6C B3)`, three SC3KU fork DLLs in Apps (SC3KCivicDeals, SC3KExtraCheats, SC3KUApacheFlyover, memory
project-sc3ku-fork), compat layers DWM8And16BitMitigation 16BITCOLOR 8And16BitAggregateBlts DISABLEDWM HIGHDPIAWARE,
and bigcity "size 512 selected 0" with no size row in New City.
1. Why sc3perf's Blt hook is in the slot before sc3resize looks (load order, SC3KU DLLs, Steam exe), and make sc3resize
   accept / chain through sc3perf's own wrapper (it is ours), with a log line saying so.
2. The two pattern mismatches: is 0x117D6 / 0x19349 already patched by something (SC3KU, our older patch, a compat
   shim)? Accept the known patched bytes or explain.
3. Why New City shows no size choice on his setup (bigcity armed but the row not shown).
Reproduce with the Steam exe copy (memory project-gog-2-0-949-build, verify/steamfix) + the 3 SC3KU DLLs if we have them
(else say so) + the same compat layers set on a COPY of the exe in a dev tree (never on the main install). Fix, test both
the Steam and GOG trees, results verify/blitzfix/RESULTS.md, a short forum answer draft in plain English in RESULTS.
Workspace dev\blitzfix. Max 2 games, windowed, posted input only.

### Stream netnames (sonnet / medium): road-mod piece names in the game's language
NicoMT (Spanish game): names of avenues, roundabouts and the other new network pieces show untranslated. 11-18 fixed
English (they were Spanish). Find where the piece names come from (netpack tables / sc3netmod name hook / lang keys),
make every new piece name follow the game's text language for all 7 tables, list any piece that still has no name.
Check in a Spanish and an English tree (query tool + build menus). Workspace dev\netnames, results verify/netnames/RESULTS.md.

## Stream relprep1206 (opus / medium): prepare sc3mods-2026-12-06 (owner 2026-12-06: "release y post")
Latest published: sc3mods-2026-12-05c (tag target f2589da1). Since then on main: blitzfix (sc3resize BLTSHIM through the
Windows 16-bit compat layer / sc3perf, sc3perf waits for sc3resize, second-pass patch lines, sc3bigcity, sc3mods_patch.ps1
-Check 16BITCOLOR note), netnames (re/tools/netmod/netnames.py + netpack.py: piece names in all languages; the release
overlay text containers must be REGENERATED from the packages with their art, netpack install/remanifest into stage\src,
back up stage\src first). Follow verify/mods_release_1205c/RESULTS.md point by point. Label 2026-12-06.
Smoke: usual list + Spanish and English (and one of fr/de) game showing translated piece names (diagonal boulevard,
cloverleaf, one-way avenue), 16BITCOLOR on the tree's exe copy: menu scaled + stretched click opens New City + HUD scale,
a 30-day two-game session, Load City x2. Jotti the changed DLLs. Leak-scan origin/main..main (never commit verify
owner_shots or any jpg/png: memory project-verify-shots-stay-local). Notes verify/mods_release_1206/NOTES.md.
This time the orchestrator publishes after your report: write the exact commands. Do NOT swap / deploy / push yourself.
Workspace dev\relprep1206. Results verify/mods_release_1206/RESULTS.md. Max 2 games.
