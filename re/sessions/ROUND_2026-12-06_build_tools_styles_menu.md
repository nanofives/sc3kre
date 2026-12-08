# Round 2026-12-06: build tools, styles, main menu

Orchestrator: "SC3 round 12-06: build tools, styles, main menu". Rules: re/sessions/CHILD_PROTOCOL.md. Workspaces from
main 9ec361aa (`dev\<name>\{wt,tree,inst}`, made by the orchestrator). Latest published release: sc3mods-2026-12-06.
No release in this round: each stream ends at a merged-ready branch with results and pictures.

Rules for every stream: NO-GUESSING (cite RVA or ini line, CodeView names first: `original/retail_2.0.949/cv_*.tsv`,
`re/tools/vtname.py`), windowed game, posted input or Frida only, never the real mouse / keyboard / foreground, test
slot, harness claim, kill only PIDs you started, max 2 games per stream, delete BMP dumps, no git add / commit.
A change in a shared source (`sc3resize*.c`, `sc3netmod*.c`, `sc3mp*.c`) goes in its OWN new .c file or block with an
off switch (env + ini + a row on the mods page where a player would want it). Text in all 7 language tables
(`sc3lang.py check` = 0 missing). Works with the mod off, on old saves, on a 1024 map, in a multiplayer session where it
touches a tool (tool actions replay from Apply args: memory project-e2e3-crosspc-replay, re/analysis/MP_COMMANDS.md;
if your feature changes what a tool writes, say whether the session replays it, and stop there if it does not).
STATUS `re/sessions/STATUS_<name>.md` (write the skeleton first), results `verify/<name>/RESULTS.md`, pictures as JPEG
about 1400 px wide in `verify/<name>/owner_shots/` (never committed). Owner design calls you cannot settle from the
request: pick the sensible default, build it, list the call in STATUS under "owner calls".

Owner request, 2026-12-06, verbatim per stream below.

## Stream placehints5 (opus / medium): water building validity + rail-to-subway station indicator

Owner: "i want water installations to highlight whether the place where i will install them will be valid or not" and
"subway to train interchange should have an indicator when it's valid and will be useful".

1. Water buildings (pumping station, water tower, treatment plant, desalination plant, and any other water-supply
   building in the Utilities menu): while the tool is held, before the click, show whether this spot will WORK, not only
   whether the game lets you place it. Find the game's own rule first (SIMUTIL water layer: what a pump needs next to it
   to produce, fresh vs salt, how far; desalination and salt water with SALTFIX on and off: memory project-saltfix,
   project-gridcap-power-water-1024). Show it with the existing highlighter (green = will produce, red = placed but dry,
   and say why in the hint line: "no fresh water next to it", "salt water: needs a desalination plant", ...), plus the
   expected output where the game computes one (capacityhint did the cost label: verify/capacityhint). Decide and state
   whether it shows always or on Shift like the other hints (default: validity colour always, detail on Shift).
2. Rail-to-subway station (agent 12361, memory project-placehints-transit, project-stationwarn,
   project-railgap-station-adjacency, re/analysis/STATION_RULE.md): while placing, show valid (touches rail AND subway in
   the way the game needs: which sides, measured) and useful (trips can cross it: both networks reach stations /
   destinations, using the flood stationwarn already has). Three states with a reason line. Same indicator on an
   already-placed one through stationwarn if it is missing there.
Files: your own new source(s) next to `sc3resize_placehints.c`. Traps: highlighter push strands cells
(memory project-ghosttiles-highlighter-push), the game tooltip is one line by construction (TIPLINES).

## Stream roadmenu (opus / high): road width dropdown (road / avenue / 3-wide avenue)

Owner: "add dropdown to select multiple roads, create avenues or 3 wide avenues".

Today an avenue (2 cells) or boulevard (3 cells) appears when the player drags parallel roads by hand (memory
project-avenue-program, project-avenue-lanes, project-avpaint-cornert, project-diagonal-avenue-feasibility;
re/analysis/AVENUE_LANES.md). Wanted: on the Road tool, a dropdown (or flyout row, whatever fits the game's tool panel and
looks stock: memory project-simui-window-model, re/analysis/UI_STYLE.md) with Road / Avenue / Boulevard (3 wide). With
Avenue or Boulevard picked, ONE drag lays the 2 or 3 parallel rows so the avenue forms as if drawn by hand: straight,
corners, diagonals where our diagonal avenues exist, slopes, crossing other networks, cost label and preview highlight
for all rows, refusal when any row cannot be built (say which rule), undo as one step (sc3undo), ROADOVER, and the
multiplayer replay (one action per row is fine if it replays). Which side the extra rows go to: state the rule and keep
it stable along a drag. Leave room in the same UI for two toggle buttons, "Force tunnel" and "Force bridge": streams
forcetunnel and forcebridge build the behaviour and expose a setter; you draw the two buttons and call
`sc3_force_span_set(int mode)` / read `sc3_force_span_get()` (0 none, 1 tunnel, 2 bridge) through GetProcAddress on
sc3netmod.dll, greyed when the export is missing. Agree the export's home with those two streams by message on day one.

## Stream forcetunnel (opus / high): force a tunnel, terraform where it does not fit

Owner: "a button to force tunnel (which also terraforms around it on the parts where a tunnel won't fit".

Research first, then build. How the stock road / rail / highway drag decides to offer a tunnel (SIMNTWRK, the slope /
height test, the "build a tunnel?" prompt, portal pieces, length and cost limits: memory project-net-ramps,
re/analysis/NET_RAMPS.md, NETWORK_RULE_ENGINE.md, CodeView names of the network tool in the exe). Then a mode
"force tunnel": the drag between two points becomes a tunnel wherever the terrain between them allows one after
terraforming, and the mod raises / lowers the cells around the two portals (and anything else the stock test refuses)
with the game's own terrain calls so both portals fit. State exactly what terrain it changes and charge the game's
terraform cost. Where a tunnel is impossible even so (water, map edge, buildings above? measure what stock allows),
refuse with a reason. Cars / trains must use it (trips through it, one traffic check), save / load, load with mods off.
Mode switch: export `sc3_force_span_set/get` (see roadmenu; share one small file with forcebridge, agree who owns it),
plus env `SC3NETMOD_FORCESPAN=1|2` for tests and a temporary hotkey until roadmenu's buttons land. Own file
`sc3netmod_forcetunnel.c`.

## Stream forcebridge (opus / high): force a bridge, bridges over land

Owner: "a button to force bridge, be able to build bridges on land".

Research first. How the stock drag decides on a bridge (water span test, min / max length, height, the prompt, bridge
piece families and their pylons, which bridge type by length; re/analysis/NETBRIDGE.md, memory project-net-ramps,
verify/netbridge). Then a mode "force bridge": the dragged span becomes a bridge (viaduct) over land as well as water:
ramps at both ends, deck at bridge height, pylons on land cells. Decide and measure what may sit under it (other
networks crossing under = the valuable case; zones / buildings: default no, list as owner call). Rendering over land
(pylon sprites drawn on ground, terrain under the deck, draw order with buildings next to it), traffic uses it, the
crossing under it keeps working, save / load, load with mods off (what does stock do with a land bridge in a save?
measure). Mode switch shared with forcetunnel (`sc3_force_span_set/get`, mode 2), env `SC3NETMOD_FORCESPAN=2`. Own file
`sc3netmod_forcebridge.c`. If a full land viaduct is not reachable in this round, deliver the furthest working step
(e.g. bridge forced over shallow dips / dry valleys) and the measured blocker for the rest.

## Stream stylesets (opus / high): style checkboxes at New City + new styles beyond the three

Owner: "on game start there should be a checkbox for the styles i want to add in the game" and "be able to add new styles
in the game other than the 3 defaults".

Today: STYLEPICK + stylepairs (memory project-stylepick, project-building-styles-mixing, project-civicstyle,
verify/stylepick, verify/stylepairs, re/analysis/BUILDING_PICK.md): City Properties has one style / a pair / Mix all,
saved per city in our own record; style_mix package holds the copies.
1. New City (and City Properties): replace the radio row by one CHECKBOX per style, any combination, at least one
   ticked. Saved per city, old saves and the pair modes load as the equal set of boxes.
2. New styles: a style becomes DATA, not one of three hard-coded sets. Define what a style is for a player: a name
   (per language), an icon, and a list of building looks (growables per zone / wealth / stage, civic looks, optionally
   rewards) taken from importer packs (bldimport, SC4 conversions, .bld) or stock sets. A package format for it (netpack
   table or a small ini the importer page can write), loaded at start, any number of styles (state the limit you
   measure), shown as extra checkboxes. A building pack with no style keeps today's behaviour. Ship one worked example
   style built from art we may distribute (our own or already-shipped packs, never EA art from another game).
3. A "Styles" window (recipe: memory project-mpui-gendlg-window, must also work as a child of the main menu window:
   memory project-mpwinclose-mainmenu-modal) to see the installed styles, switch each on / off as default for new
   cities, and see what each contains (counts per zone). Export `sc3_styles_open()` from the DLL that owns it: stream
   menubtn puts the main-menu button on it. Editing a style's contents inside the game is out of scope for this round
   unless it falls out cheaply: say what it would take.
Check growth per ticked set in a test city (count new lots per style), save / load, mods off load, multiplayer (style
set must be the same on both sides: where it travels), Spanish and English text, pictures.

## Stream menubtn (opus / high): main menu buttons that look native (Multiplayer, Styles)

Owner: "let's add a new multiplayer button on the home screen/main menu, also a button to edit styles, investigate a way
to generate a texture and put them near the others so it looks like a seamless main menu instead of something added on
top".

Research the main menu first: cWinSC3::ActivateMainMenu 0x0043e9d8, pMainMenuWin 0x004faa3c, where its buttons and
their art come from (MAIN.IXF records, button states normal / hover / pressed / disabled, the background picture and
MENUBG / menu_bg.bmp / menucrop / MENUMASK / MENUSCALE: memory project-resize-postship-round, verify/menucrop,
verify/menumask, STATUS_menuscale.md), how a click reaches its command, and how the Multiplayer window opens today
(sc3mp_ui.c, verify/mpui3, verify/mpwinclose). Then:
1. Two new buttons placed with the stock ones (same column / grid, spacing re-flowed so six or seven buttons look
   designed together, at Normal, Auto and stretched menu sizes, custom menu_bg.bmp too): "Multijugador / Multiplayer"
   opens the Multiplayer window, "Estilos / Styles" calls `sc3_styles_open()` (stream stylesets; until it exists, a
   stub window with the title).
2. The art: generate button textures that match the stock ones. Decode the stock button art, measure its recipe (plate
   shape, bevel, gradient, palette / 16-bit colours, font, text effects, the hover and pressed variants), and write a
   generator (Python, in re/tools) that renders a new plate + label in the same recipe for any text in the 7 languages,
   or composes from stock pieces where that is closer. Output goes through our overlay, no stock file edited. Compare
   side by side with stock buttons at 100% and 200% zoom: the bar is that a player cannot tell which are new.
   No EA art copied from other games; reusing this game's own pieces at run time is fine (as MENUBG does).
3. With mods off or the feature off, the menu is stock. Check the exchbtn globe button and the SC3KU package's menu
   changes do not collide (verify/exchbtn).
Own file(s); the menu is modal, posted clicks need the traps in memory project-mpwinclose-mainmenu-modal.

## Stream sc3kuint (opus / medium): how to integrate further with thronekidd's SC3KU collection (plan, no code)

Owner: "check how we can further integrate the features thronekidd is implementing on his side" (Simtropolis topic
764547). Notes from the thread and GitHub: verify/sc3kuint/forum_2026-12-06_notes.md. On disk: `dev\_ext_sc3ku_1109`
(v2026.11.09 source + standalone). v2026.12.03 (monorail, brick / farm roads, agricultural zoning, Plymouth Arcology,
Hydro Dam, regional civic chooser, Super Demand, weather, Nano edition bundling our 2026-12-02b) is NOT on disk: the
orchestrator asks the owner before downloading it, you will be told when `stage\sc3ku_dl\v2026.12.03` exists. Start
with what is on disk and the notes.
Deliver re/analysis/SC3KU_INTEGRATION.md: per feature of his, (a) how it is built (DLL, hooks, data files, ids used:
network piece ids, occupant ids, text ids, save records), (b) collisions with ours (same hook sites, id ranges: netpack
ids 20400.., 28200.., 30000.., 37000.., overlay files, mods page, New City dialog, his split of sc3resize into
sc3native* DLLs and the stated 1080p Preferences overlap in the Nano edition), (c) what we can do: make ours a clean base
for his (stable exports, id registry, a packages / loader contract so his monorail and roads install as netpack
packages), port his feature into our pack with credit, or leave alone. Rank by player value and cost, with the first
three concrete steps and a draft note to thronekidd in plain English (the owner sends it). His licence terms per file
(MIT for his own code: check each third-party part). No redistribution decisions without the owner.

## Order and merges

roadmenu, forcetunnel and forcebridge share the road tool: message each other on day one (export home, hotkeys).
stylesets and menubtn share `sc3_styles_open()`. The orchestrator merges in the order results arrive, then a small
follow-up wires the buttons.

## Owner calls answered 2026-12-06

| # | call | answer |
|---:|---|---|
| 1 | Download thronekidd's v2026.12.03 zip for reading | yes. In `stage\sc3ku_dl\v2026.12.03` (zip SHA-256 7b9e3235...285a8f04, extracted in `x`, 1,447 files), untrusted, read only |
| 2 | What may sit under a forced land bridge | "Networks only, and then except if there's column or infrastructure that reaches ground": networks cross under the deck, not on a cell where a column reaches the ground. No zones or buildings |
| 3 | How far the Styles button goes | "Full editor in game": create / rename / delete a style and pick its buildings inside the game (stream stylesets, step c) |

## Part 2 (owner answers 2026-12-06 evening, main 0c2d06fc pushed)

| call | answer |
|---|---|
| road widths | "TAB when road is selected to switch between modes" (road / avenue / boulevard), no dropdown |
| avenue side | always centred |
| forced tunnel on flat land | fewest points (as built) |
| menu buttons | changes: animated like the stock ones, the Maxis logo at the bottom "the same way the others do", same font as the stock buttons (owner: closer to Times New Roman; RE the main menu font if needed) |
| water / interchange hint defaults | keep |
| style defaults | keep |
| note to thronekidd | not now |
| SC3KU follow-up | extra load list in sc3mods.ini only |
| reply to Blitzprog | wait for the release |
| push | main pushed |

Streams of part 2 (same rules as part 1; children never commit; one off switch per block):

| stream | who | what |
|---|---|---|
| packs | new child | install netpack `avenue_bridge`, `bridge_underpass` and the Brick Lane style into `stage\src`; combined smoke on main |
| roadmenu r4 | roadmenu child | TAB cycles road / avenue / boulevard while the Road tool is selected; rows always centred on the drag line; passes rows + side to the force-span code before row 1; boulevards at parallel bridges; AVB HOP past 64 deck rows |
| forcetunnel r3 | forcetunnel child | `sc3_force_span_rows`: plan every row before building any, so a refused later row builds nothing; forced-bridge avenue with row 2 refused tested |
| forcebridge r3 | forcebridge child | Europolis 1024 refusal at SIMDIRT CanPrepareForRoad: cause + fix; road under a road bridge (routing rule) |
| menubtn r2 | menubtn child | animation, Maxis logo strip, stock font on the two new buttons; RE of the main menu button font |
| loadlist | new child | `sc3mods.ini` extra load list so another package adds DLLs without replacing sc3mods.dll |

Then: merge all, combined smoke, release (owner asked for the release "after everything's done"; publishing is asked once more).

## Part 3 (owner answers 2026-12-07, main 0a4e3fb5; release sc3mods-2026-12-06b prepared, NOT published: "todavia no")

| call | answer |
|---|---|
| publish 12-06b | not yet. `stage\release_1206b` and the zip stay as prepared; this part's work goes into the next build |
| special bridges reusing game art | yes, start with the one-piece avenue bridge |
| MAXIS sheet in the new buttons' animation ("la hoja de maxis en la animacion no sigue el estilo de la hoja") | another round now |
| menu labels blurred at x1.5 | game font redrawn sharp (option A) |
| Brick Lane example style | ships to players in the next version: Spanish names + the stager ships `mods\styles` |
| firewall prompts on dev-tree game copies | leave as is |
| de / fr / it / nl / sv mod text | review pass by a child |

| stream | workspace | what |
|---|---|---|
| spbridge (opus / high) | `dev\spbridge` | Special bridges from game art. Step 1, study: how the game picks the bridge type (length, height, network; the 8 Bridges records; cite RVAs) and where a player choice could enter. Step 2: one-piece avenue bridge: where two parallel road bridges form an avenue (AVB, package `avenue_bridge`), ONE deck across both rows: middle railings and the gap removed, towers / arches / cables spanning the full width, built from the stock bridge sprites with the netart kit, all 4 rotations and 5 zooms, every stock road bridge type the game can pick, as a netpack package (or a new version of `avenue_bridge`), off switch, demolish, save / reload, mod-off load, 1024 map, traffic keeps its lanes. Boulevard (3 rows) only if it falls out of the same code; else list it. Owner calls (bridge type selector, more bridge kinds) go in STATUS, not built |
| menubtn4 (opus / high) | `dev\menubtn4` | (a) MAXIS sheet on the Multiplayer and Styles buttons follows the stock sheet's style in every animation frame: measure the stock buttons' stamp frame by frame against ours (right arc, double border line, ripple were the known differences in round 3) and close them; side-by-side frame strips for the owner. (b) MENUSCALE x1.5 and every other scale: button labels drawn sharp with the game's own font (SERIF17, slot 0x10) at the final size instead of a resized 800x600 frame, for stock AND new buttons, all 7 languages; off switch |
| bricklane (opus / medium) | `dev\bricklane` | Brick Lane style ready for players: Spanish names (and the other 6 tables) for the style and its 9 buildings (ids 38000..38008), `stage_lan_release.py` and the zip builder ship `mods\styles`, install into `stage\src`, check in game: style listed, picked in City Properties, buildings grow, mod-off load. Manifest compare vs `stage\release_1206b` |
| langrev (opus / medium) | `dev\langrev` | Review all 821 keys of `re/harness/lang/{de,fr,it,nl,sv}.txt` against en + es: wrong meaning, wrong game term (use the game's own localized terms from that language's game text where the stock game has the word), length that overflows the control (keep within the en / es length class), format specifiers and escapes untouched. Edit the tables, `sc3lang.py check` = 0 missing, a table of every changed key with old / new / reason in `verify/langrev/CHANGES.md`. No game run needed except 3 screenshots per language of the mods page |

## Part 4 (owner answers 2026-12-07 evening, main 2cd768df pushed; part 3 merged: langrev, bricklane, menubtn4, spbridge)

| call | answer |
|---|---|
| next release | not yet |
| push main | yes (done, 0c2d06fc..2cd768df) |
| bridge type selector | not now |
| middle of the one-piece deck | plain asphalt (as built) |
| ramp cells without the inner railings + specks on the long suspension deck | another round now |
| more special bridges | material variants, then long viaduct, then decorated bridges, then highway and rail (in that order) |
| MAXIS block size / Multijugador label | small as built / under its sheet as built |
| Brick Lane default | ticked |
| unreviewed text (Brick Lane names, 2 new mods page rows) | leave |
| tests before the next version | multiplayer with one-piece bridges, a fresh non-forced pair over water, netpack selftest to the end |
| R/C/I letters | leave as is |

| stream | workspace | what |
|---|---|---|
| spbridge2 (opus / high) | `dev\spbridge2` | `bridge_onepiece`: variants for the ramp cells 18051 / 18050 at both bridge ends (reserved slots 31000..31002, 31009..31011) so no inner railings remain, all 4 views and 5 zooms, no holes; specks and light / dark blocks on the long suspension deck at zoom 4. Then the two game tests: a two-game multiplayer session building and demolishing one-piece bridges (both games stay identical; does the session's mod check cover netpack packages and `SC3NETMOD_SPB`), and a fresh non-forced avenue pair over water for each of the 4 families |
| bridgemat (opus / high) | `dev\bridgemat` | Material / colour variants of the stock road bridges made from game art (e.g. the iron arch in stone, the red long suspension in grey steel, towers of one family on the deck of another). No type selector exists (owner: not now), so say how a player gets a variant with what exists (`example_bridge_style` netpack reskin, a per-city or per-install choice) and build that. Each variant must also have its one-piece forms (`spbridge_art.py`). Ids from a new grant 31200..31999 |
| selftest (sonnet / medium) | none (main, read only on sources) | run `netpack.py selftest` to the end, however long, with progress lines; report pass / fail per check and fix nothing |
| queued, in order, after bridgemat | | long low viaduct (repeated piers, no towers); decorated bridges (lamps, arches, towers from building art); one-piece highway and rail bridges |

## After the release (owner answers 2026-12-08; `sc3mods-2026-12-08` is on GitHub, target dbb361b9)

| call | answer |
|---|---|
| LAN | give LIVING-PC SSH access to mariano-server2 and deploy there |
| `deploy_lan_release.sh` | fix it: target server2, final check compares the served label with the local one |
| forum post | the owner posts it; HTML copy with the pictures handed over |
| optional bridge looks | build an in-game selector that survives updates (next round) |
| next round, in this order | forced bridges / tunnels in multiplayer; session undo of an avenue (one entry per drag); road under the stone decorated decks; Europolis 1024 forced span |
| rail | NO double / triple track drag ("no quiero la funcion de doble o triple en rieles") |
| stage cleanup | after the LAN is updated |
