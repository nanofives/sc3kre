# Round 2026-12-11: owner review of sc3mods-2026-12-10 and its Simtropolis post

Pictures: `verify/round1210b/owner_0N_*.png` (local only, never commit). Rules: the rules block of
`re/sessions/ROUND_2026-12-09_owner_feedback.md` and `re/sessions/CHILD_PROTOCOL.md`.

| # | owner, verbatim | stream |
|---|---|---|
| 1 | "remake this picture ... it shows a road on a hill, the second one doesn't, it's not the same comparison" (post picture 01, bv_diag3) | postfix |
| 2 | "the X button is not aligned to the light blue part of the box with message" (Calles (TAB) panel, floating) | panelcost |
| 3 | "3 road avenue on uphill should have trees anyway" (boulevard slope cells before a bridge: no median trees) | bvdeck |
| 4 | "all these pieces have 2 lanes and lanes without markings, is not matching the flat 3 road avenue regular" (boulevard bridge deck pieces, plain / long, vs the flat boulevard) | bvdeck |
| 5 | "tunnel texture looks good but i feel it has lost a little bit of the feel of the original sc3 textures" (wide portal) | tunart |
| 6 | "this image of a road avenue under a bridge looks broken, is it updated?" (post picture 11) | postfix |
| 7 | "make sure to indicate everything new in one section instead of providing update after update" (post structure) | postfix |
| 8 | "can you work on the known issues?" (the post's Known issues list) | matunder (material looks + arch / long one-piece forms), mpunder (multiplayer avenue under bridge), bvdeck (one-piece avenue bridge lanes), panelcost (partly red road charged for the whole drag) |

The machine-translation known issue needs native speakers and is not a stream.

## Owner calls answered 2026-12-11

- `bridge_underpass_forms` ships in the main zip.
- matunder's cuts accepted.
- Boulevard decks keep the median trees.
- **Convert at load:** existing cities' qualifying bridges switch to the one-way forms when the city loads (stream owload).
- boulevard_slopes 27108..27111 lanes: not now.
- Wide tunnel portal: the game's light strip on top of the headwall instead of the grey ledge (stream tunstrip).
- Prepare the next release, `extras` as a second GitHub asset (after owload and tunstrip merge).
- 2026-12-11 later, owner: "don't put trees on avenues on bridges": the boulevard deck middle row (OWDECK forms, every look) is grass only, no trees (stream decknotree). Slope cells on land before the bridge keep their trees.
