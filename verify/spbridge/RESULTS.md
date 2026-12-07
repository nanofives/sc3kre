# spbridge: one-piece parallel road bridges (round 2026-12-06 part 3)

Owner 2026-12-07: special bridges reusing and adapting game art, first one = the avenue bridge in one piece. Branch
child/spbridge (from main 5e586860). Study and method: `re/analysis/BRIDGE_TYPES.md`. Code: `sc3netmod_spbridge.c`
(block SPB). Art + package: `re/tools/netmod/spbridge_art.py`, package `bridge_onepiece` 0.1.0.

## Verdict

Two or three parallel road bridges built side by side (an avenue or boulevard drag across water or with Force bridge)
now draw as ONE bridge: one deck, no inner railings, no gap, towers / arch canopy / cables across the full width. All 4
stock road families, both axes, 4 rotations, 5 zooms. Built and checked in game: build, load of older saves, save /
reload, stock game load, off switch, demolish, sc3undo, traffic, a 1024 map. Boulevard (3 rows) falls out of the same
code (middle row open on both sides) and was checked in game.

Not done: the ramp cells 18051 / 18050 (plain and suspension families) keep the stock art: a short median of two inner
railings at each bridge end (their cut left holes in two of four views). Small leftovers on the long suspension deck
(a few red specks, a light / dark block pattern at zoom 4). Multiplayer not run (statement below).

## Package choice: new package `bridge_onepiece`, not `avenue_bridge` 0.4.0

- It works for ANY parallel road bridges (AVB avenue ends, BVB boulevard ends, hand-built pairs), not only where AVB
  converts the approaches.
- It is 114 variants x 40 frames of art (18 MB, rebuilt from the game by the script); `avenue_bridge` stays a small
  lanes package.
- Its own off switch and its own uninstall.
- Ids 31003..31119 (slots 31000..31119, 3 per deck piece; 31000..31002 and 31009..31011 reserved for the ramps). Not in
  any range of the brief's collision list, no installed package uses 31000..31199 (NETPACK.md 11 to be updated:
  grant asked).

## Game checks (dev\spbridge\tree, staged from a linked copy of stage\src + bridge_onepiece; posted input / game calls)

| check | result | evidence |
|---|---|---|
| older save, AVB forced pair (roadmenu `avb_lab_converted.sc3`) | load pass: 2 runs, 2 with a twin, 14 cells written; one deck in 4 rotations | work/forcedpair_z4.jpg |
| older save, 3-row boulevard + avenue pairs (roadmenu `bvb_grown.sc3`) | 7 runs, all paired, 230 cells written (later build: 226; outer rows mask 1 / 2, middle row mask 3, read with fb_probe) | owner_shots/05, 06 |
| new forced avenue pairs, Roadless Paradise | plain (span 4): 12 cells; arch (span 7): 12; suspension along z (span 12): 28; long (span 20): 40, each in the edit pass of the build itself | `spb: edit pass ... 2 with a twin` lines; owner_shots 01..04 |
| family picked | spans 4 / 7 / 12 / 20 built plain / arch / suspension / long, as `BRIDGE_TYPES.md` 2 predicts | cells read |
| save, reload with mods | 150 cells on the lab rows: 0 differences; save's variant section restored 92 tiles, SPB load pass wrote 0 | cells_before / cells_reload.json |
| load in the stock game (`sc3dev run -Stock`) | the 92 variant cells load as their stock pieces (31003.0 -> 88.0, ...), bridges intact | cells_stock.json |
| off switch `SC3NETMOD_SPB=0` | load pass puts all 92 back; cells then equal the stock game's (0 differences); mods page row "Puentes paralelos en uno" ([env] SC3NETMOD_SPB) in "Activar mods" page 2 | cells_spboff.json, owner_shots/09 |
| demolish one deck cell of a pair | both rows removed; the same with SPB off on stock pieces (control): the stock Collapse walk takes the parallel bridge too, not SPB | fb_drive demolish (51,24) |
| sc3undo (paused, real Road tool drag, forced avenue pair at z 61..62) | undo save == before save byte for byte; redo save == after save byte for byte; SPB wrote its 8 cells inside the same Apply | work/undo, `UNDO> entry 1 (road): 95 op(s), 0 failed, $1040 refunded` |
| traffic (roadmenu lab town `avb_town_final.sc3`, forced pair, 240 s at speed 4, `avbridge_trips.py --box 48,23,54,24`) | 5,366 trips, 83.5% arrived (roadmenu's AVB + HOP run: 83.5%); row z 23: 145 crossings +x, 0 -x; row z 24: 58 crossings -x, 0 +x; 0 side steps between the rows | work/trips_spb.json |
| 1024 map (Big One, forced avenue x 787..805, z 699 / 700) | suspension pair, 22 cells written in the build's edit pass, one bridge in 4 rotations | owner_shots/07 |
| old dev build ids | a save made with a renumbered dev build restored 92 tiles onto the wrong pieces (the variant section restores an id whatever its base is now); with the final numbering the ramp ids load as "not installed (stay base)": 84 restored, 8 stock | sc3netmod.log `load: variant section 92 entries, 84 to restore, 8 not installed` |

Static only:
- Build over water with force off: the pairs over water in `bvb_grown.sc3` were built by roadmenu's session and
  converted at load here. A stock water build goes through the same retile pass as the forced builds above (rb_pass ->
  spb_run), not re-run as a new drag.
- Multiplayer: SPB writes derived state in the retile pass from the cells, like AVL. A session replays each row's drag
  (`net` record, roadmenu: one per row) on every PC; each PC's own retile pass then writes the same variants from the
  same cells. Both PCs need the package and the same `SC3NETMOD_SPB` setting, else the cell ids differ there.
  roadmenu measured that the session's mod-set check compares `SC3RESIZE_*` switches; whether it also covers
  `SC3NETMOD_*` switches and netpack packages was not checked. Not run.

## Tool checks

- `netpack.py validate examples/bridge_onepiece`: exit 0. Warnings only, all expected: "no rule RESULT places 310xx"
  (SPB writes the pieces, not the tiler) and "Collapse.txt group N is full (29 entries)" (sc3netmod INHERIT maps the
  variants at removal; the demolish check above went through it).
- `netpack.py selftest` (test slot, hub off): 38 checks ok, 0 failures through U12, then stopped at the 1-hour
  background limit inside the U1 / U2 / U4 install round trips on a linked stock tree. Not rerun. My netpack change is
  one additive manifest key (`onepiece_lines`), compiled and installed for real 3 times in this round.
- `sc3lang.py check`: 7 tables, 822 keys, 0 missing.
- Builds: sc3netmod.dll 640,512 bytes, sc3resize.dll 988,160 bytes, 0 errors.

## Pictures (local, never committed)

`verify/spbridge/owner_shots/`: 01..04 stock pair vs one-piece per family (views 0 and 1, zoom 3), 05 Golden Gate
boulevard (3 rows) in 4 views, 06 stock pair over water (arch), 07 Big One 1024, 08 long suspension at zoom 4, 09 the
mods page row, 10 offline sheet of all families x 2 axes x 4 views (stock top, one-piece bottom). Raw frames in
`verify/spbridge/work/`.

## Rebuilding the art and installing

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece     # 45 s, art/ 18 MB
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_onepiece --tree stage/src   # ~5 min
```

The art lives (gitignored) in `dev/spbridge/wt/re/tools/netmod/examples/bridge_onepiece/art/` and, installed, in
`dev/spbridge/src/mods/netmod/packs/bridge_onepiece/`. Installed and tested only in `dev/spbridge/src` (a linked copy
of stage\src), not in stage\src.
