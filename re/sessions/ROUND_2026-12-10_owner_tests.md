# Round 2026-12-10: owner's tests of sc3mods-2026-12-09

Rules: as `re/sessions/ROUND_2026-12-09_owner_feedback.md` (rules block). Workspaces from main. No release until the owner
asks. Owner pictures (local only, never commit): `verify/round1210/owner_NN.png`.

| # | owner, verbatim | picture |
|---|---|---|
| 1 | "try to create roads with avenues with diagonals, i ended up with this" | owner_01 (Boulevard (3 filas) drag: L-shaped stubs) |
| 2 | "or this" | owner_02 (diagonal attempt: broken mix of rows, yellow lines, plain grey) |
| 3 | "this intersection" | owner_03 (avenue crossing a diagonal avenue: plain grey crossing cells) |
| 4 | "changes when creating a road that's not touching adjacent junctions (marked)" | owner_04 (existing avenues turn into two-way roads with yellow lines, crossing cells change) |
| 5 | "entrance of 2 road bridge is not following avenue style" | owner_05 (avenue bridge ends: yellow lines, U-turn caps, no avenue markings) |
| 6 | "undo leave traces of bridges on the ground" | owner_06 (bridge fragments left after undo) |
| 7 | "same with 3 road / also the third lane and the median is not well-positioned" | owner_07 (boulevard bridge: trace after undo; lanes / median misplaced on the deck and ramps) |
| 8 | "two tunnels together have a dedicated texture, avenue tunnels included" | owner_08 (stock twin tunnel portal) |
| 9 | "can't place underneath tunnel rail" | owner_09 (rail lines under a rail bridge stop at the deck) |
| 10 | "this bridge doesn't let me place road underneath" | owner_10 (stock arch bridge on land) |
| 11 | "bridge pillar texture glitches when there's a road going underneath" | owner_11 (statues bridge pier over a road) |
| 12 | "simcity on D:\sc3_lan_test not launching" | fixed by the orchestrator 2026-12-10: the install was updated with the old updater (one update.bat run), so SC3U.exe was not patched and the old version.dll loader was still there; ran sc3mods_patch.ps1 (patched, old loader removed, -Check no warnings) |

| stream | items |
|---|---|
| diagpanel | 1, 2: Avenue / Boulevard from the Roads panel on diagonal drags |
| avjunc | 3, 4: avenue x diagonal avenue junction; avenues reverting to two-way roads when a road is built nearby |
| bridgeends2 | 5, 7 (lanes / median): avenue and boulevard bridge ends and deck markings |
| undotrace | 6, 7 (trace): undo of avenue / boulevard bridges leaves bridge pieces |
| avtunnel | 8: twin tunnel portal art for avenue / boulevard tunnels |
| underbridge3 | 9, 10, 11: rail under rail bridges, road under stock arch (and long suspension), pier art over a road |

## Follow-up 2026-12-10 (owner, after the merges)

Owner, verbatim: "did you fix underneath bridges avenues textures?" / "also you need to work on avenue tunnels, they should be wider and have a dedicated texture".

| stream | item |
|---|---|
| avunder | avenue / boulevard rows passing UNDER a bridge: the crossing cells draw as plain two-way road (no avenue markings, median, one-way lanes) |
| avtunnel2 | avenue / boulevard tunnels: one wider portal spanning the rows with dedicated painted art (tunnel_twin 0.1 only blanks the stock wings) |

Note for children: art in `dev/<name>/wt/re/tools/netmod/examples/*/art` is HARD-LINKED to MAIN except `bridge_underpass` and `tunnel_twin` (real copies). Never rewrite a hard-linked file in place: delete it first, or write to a new file.
