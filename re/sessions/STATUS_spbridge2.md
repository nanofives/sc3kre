# STATUS spbridge2 (round 2026-12-06 part 4)

Workspace `dev\spbridge2\{wt,tree,inst}`, branch child/spbridge2 from main 4823484c. Extra: `dev\spbridge2\src`, a
hard-linked copy of stage\src with `bridge_onepiece` 0.2.0 installed. Its `mods\netmod\{overlay,tables}` are
hard-linked into `tree`. stage\src is untouched. Results: `verify/spbridge/RESULTS.md` "Round 2". Pictures:
`verify/spbridge2/owner_shots/` (16 JPEGs, local).

## goal

1. Ramp cells 18051 / 18050 one-piece variants in the reserved slots (avenue + boulevard, 4 views, 5 zooms, no
   holes), written by SPB.
2. Long suspension deck at zoom 4: red specks and light / dark blocks.
3. Test A: a fresh non-forced avenue pair over water per family.
4. Test B: two-game session; does the mod check cover netpack packages and `SC3NETMOD_*`.

## verdict + deciding evidence

1. **Done.** Done for 18051 / 18050 in their reserved slots 31000..31002 / 31009..31011, and also for the other
   pieces with an edge curb (18052, 18053, 18069, 18070, 16067, 16070), in new slots 31120..31137 appended after
   the 40 old ones. Package 0.2.0, 138 variants. The art path is `ramp_open_frames` (`spbridge_art.py`). SPB needed
   no code change.
2. **Cause found, fixed in the art build** (`spbridge_art.py`). The deck fill drew from three sources, a different
   one per patch: the blocks. Hanger and cable remnants plus red lane pixels used as a fill source: the specks. The
   long decks now use one source; red pixels are never a source; `despeckle` and `tower_deck_restore` clean the rest.
   A few 1-2 px red dots remain near the towers (owner_shots/02).
3. **Done.** All 4 families built over water by one Avenida drag each, 2 of 2 rows, with SPB in the build's own edit
   pass. The spans are 5 / 6 / 10 / 18: lengths of exactly 4 / 7 / 12 / 20 with raised banks do not exist on the
   lab map, and the family follows the length band (BRIDGE_TYPES.md 2).
4. **Done.** Both mayors built, one demolish, one undo while paused, run to day 120. The bridge rows read the same
   in both games after each step, every boundary hash was equal (121 of 121), and the saves at day 120 are equal
   except the camera record.
   - Mod check (`sc3mp_session.c` `manifest_build`):
     - `SC3NETMOD_*` switches were already compared (env loop, every `SC3*` name). Measured: refused at the join.
     - Netpack packages were not compared. Measured: joined, then every boundary mismatched on record
       206c6e7c:2147c2dd:1, 3 resyncs, then 42 of 42 mismatched.
   - Built **PACKCHECK**: every `mods\netmod\tables\*.txt` is a `file NETPACK <NAME>` key, off with
     `SC3MP_PACKCHECK=0`. Measured: a PC without the package is refused at the join with a readable reason.

Also found (stock behaviour, not SPB, control with SPB off): demolishing one deck cell of a pair removes both rows for
an arch pair, only the clicked cell for a plain z pair, and one row plus 4 remnant pieces for a long x pair.

## built

- `re/tools/netmod/spbridge_art.py`: `ramp_open_frames`, `_reflect`, `_grow`, `back_image`, `despeckle`,
  `tower_deck_restore`, `fam_of`, `_reddish`; `RAMPS`, `CLEAN_DECKS`, `LONG_TOWERS`, `CURB_PIECES`; `STOCK_RAMPS`
  emptied; version 0.2.0. Command line, `build_piece` signature and the first 40 `art_pieces` slots unchanged.
- `re/tools/netmod/examples/bridge_onepiece/manifest.json`: regenerated (138 variants, 138 `spb` lines, LF as before).
- `re/harness/src/sc3mp_session.c`: PACKCHECK block in `manifest_build` + header comment.
- `re/tools/netmod/spb_build.py`: `--gz` (engine GZ drag, the question answered inside the call).
- New `re/tools/netmod/spb_preview.py`: offline sheets, stock vs package, every family / axis / view / zoom.
- New `re/tools/netmod/spb_water.py`: water map and avenue water-span finder.
- New `re/tools/sc3mp/spb_mp_test.py`: tests build / nopack / spboff. It is hidden by `.gitignore` (`/re/tools/*`):
  `git add -f`.
- `re/analysis/BRIDGE_TYPES.md` 5.1: ramps, curb pieces, long decks, ids.
- `verify/spbridge/RESULTS.md`: Round 2.

## proven game-side vs static only

All game-side:
- the ramps on load and on fresh water drags, 4 families;
- save / reload (0 differences over 460 cells);
- SPB off (equal to base), stock game (bridge cells equal);
- sc3undo in single player (undo == before, redo == after);
- traffic (each row one direction, 0 side steps, 83.2% arrived);
- demolish (stock behaviour, with control);
- the session: build, demolish, undo, hashes, saves;
- PACKCHECK refusal and the old desync, spboff refusal.

Static: the 5 zooms (art built and checked offline at zooms 3 / 4, in game at 2 / 3 / 4); boulevard masks (mask 3 art
built for every piece; in game only the first stream's 3-row boulevard, not rebuilt with the new ramps).

## blocked on

nothing

## files owned

Modified: `re/tools/netmod/spbridge_art.py`, `re/tools/netmod/spb_build.py`,
`re/tools/netmod/examples/bridge_onepiece/manifest.json`, `re/harness/src/sc3mp_session.c`,
`re/analysis/BRIDGE_TYPES.md`, `verify/spbridge/RESULTS.md`.
New: `re/tools/netmod/spb_preview.py`, `re/tools/netmod/spb_water.py`, `re/tools/sc3mp/spb_mp_test.py` (`git add -f`),
this file (in MAIN\re\sessions).
**Art (gitignored, the only built copy):** `dev/spbridge2/wt/re/tools/netmod/examples/bridge_onepiece/art/` (138
folders, 19 MB). Installed: `dev/spbridge2/src/mods/netmod/packs/bridge_onepiece/`. Rebuild in 64 s with
`py -3.12 re/tools/netmod/spbridge_art.py build <package dir>`. A release needs `netpack.py install ... --tree stage/src`.
Test cities: `dev/spbridge2/cities_keep/` (`spbmp_start.sc3` = the session start city; `KEEP` not set).

## game-harness need

none (claim released, no game of mine running).

## owner calls

1. **Avenue undo in a session takes 2 undos** (one `net` record and one journal entry per row; single player is one
   step). It is the same on both PCs. A fix belongs to roadmenu / mpundo (group the rows of one drag into one entry),
   not SPB.
2. **Demolishing a parallel pair leaves pieces for plain and long pairs** (stock collapse walk). SPB could clear the
   remnants of a broken run, which would change what the bulldozer removes, so I did not build it.
3. **`SC3NETMOD_SPB=1` set on one PC and unset on the other is refused** (the env check compares names). Harmless,
   but a player who ticks the mods page row both ways can hit it.
4. A few 1-2 px red dots remain near the long suspension towers at zoom 4 (owner_shots/02).

## asks of other sessions

- bridgemat: done by message: `build_piece` routes the ramps and curb pieces itself; the slots run to 31137; recolour
  after the cut. They confirmed and cite the demolish control.
- Orchestrator: `sc3netmod_spbridge.c` header still says "the ramps ... stay as they are" (comment only; I left the
  file alone because bridgemat edits it). NETPACK.md 11 grant 31000..31199: 0.2.0 uses 31000..31137.
