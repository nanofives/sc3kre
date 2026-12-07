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

# Round 2 (stream spbridge2, round 2026-12-06 part 4)

Branch child/spbridge2 (from main 4823484c). Package `bridge_onepiece` 0.2.0. Pictures (local, never committed):
`verify/spbridge2/owner_shots/`. Session runs: `verify/spbridge2/mp*/` (IPs masked).

## Verdict

- **Ramp cells: done.** The bridge-end ramps 18051 / 18050 now have one-piece variants in their reserved slots
  31000..31002 / 31009..31011. The other pieces with an edge curb also have them: the arch ramps 18052 / 18053, the
  long suspension ramps 16067 / 16070 and the arch approach decks 18069 / 18070 (new slots 31120..31137, appended,
  nothing moved). A pair now reads as one deck to the end, with no median of inner railings or curbs. All 4 families,
  both axes, 4 views, 5 zooms, avenue and boulevard masks. The middle of the deck stays plain asphalt (owner). SPB
  writes them with no code change (its `spb` lines and `spb_stock_axis` / `spb_ramp` already knew these ids).
- **Long suspension deck at zoom 4: cause found and fixed in the art build.** Blocks: the deck fill took every removed
  pixel from one of three sources (the frame, the turned frame with a lighting gain, a shift along the deck), a
  different source per patch. Specks: hanger feet and cable pixels that the projection of the turned slot's layer 1
  does not hit exactly, plus lane pixels with red in them copied by the fill. The ten long deck pieces now take one
  source (the frame's own lane asphalt), red pixels are never a fill source, and small red remnants are filled.
  Result: the blocks are gone and the specks are fewer, with a handful of 1-2 px red dots left near the towers
  (owner_shots/02).
- **Test A, fresh non-forced Avenida pairs over water, built by drag in this run:** all 4 families built, 2 of 2 rows
  each, and SPB wrote them in the build's own edit pass. Lab town `bvb_grown.sc3` (Roadless Paradise).
- **Test B, two-game session:** both mayors built one-piece bridges and A demolished one. B built a pair while the
  session was paused and undid it. The two games stayed identical: every boundary hash equal (121 of 121), the bridge
  rows read the same after every step, and the saves at day 120 are equal except the camera record.
- **Mod check:** `SC3NETMOD_*` switches were already compared (env), netpack packages were not. A missing package
  desynced the session. Fixed with PACKCHECK (below).

## Ramp and curb variants: how they are built (`spbridge_art.py` `ramp_open_frames`, BRIDGE_TYPES.md 5.1)

Measured on the stock frames (zoom 4, all slots): the edge structure sits at 0..0.12 of the cell width, the white
edge line at 0.16, the lane asphalt at 0.20..0.44 and the yellow centre line at 0.44..0.56. The ramp deck climbs 16
zoom-3 px across the cell (yellow-line fit per slot). For an open side:
- the structure on that edge goes, and so does everything past an open back edge;
- each pixel whose line meets the deck between that edge and 0.24 takes the frame's own lane asphalt at the same
  point along the deck, mirrored about 0.24 so the texture continues;
- past an open back edge the deck runs on 0.12 of a cell, so it covers the twin's edge. In the slots where the deck
  climbs towards the viewer the two rows otherwise showed a slit.

## Game checks (dev\spbridge2\tree = hard-linked base + stage\src's netmod tables / overlay with 0.2.0 installed)

| check | result | evidence |
|---|---|---|
| load of the first stream's lab save | load pass: 7 runs, all paired, 242 cells written (0.1.0: 226) | sc3netmod.log |
| fresh non-forced Avenida pair over water, plain | along z, x 60 / 61, 5 water cells: 18050 / 11271 / 11265, 2 of 2 rows, SPB 14 cells | owner_shots/05 plain |
| arch | x 28..43 z 35 / 36, 6 water cells: 18052 / 18069..18057, 2 of 2 rows, 16 cells | owner_shots/05, 06 |
| suspension | x 78..96 z 1 / 2, 10 water cells: 18051 / 11268 11269 83 82 81 x2, 24 cells | owner_shots/05 susp |
| long suspension | x 9..36 z 4 / 5, 18 water cells: 16067 / 11304..11300 x2, 40 cells | owner_shots/05 long |
| spans 4 / 7 / 12 / 20 exactly | no raised-bank site of those lengths on this map. Built 5 / 6 / 10 / 18: the family depends only on the length band (1..5, 6..9, 10..17, 18+, BRIDGE_TYPES.md 2) | `spb_water.py` scan |
| save / reload with mods | 460 cells of the 7 pair sets read before and after: **0 differences**. Save: 505 variant tiles written as their base, section 0x4E56; load: 505 restored, 0 not installed | cells_before / cells_reload.json |
| SPB off (`SC3NETMOD_SPB=0`) | load pass put 312 variant cells back; the 460 cells equal the before-cells mapped to their base (0 differences) | cells_spboff.json |
| stock game (`-Stock`) | every bridge cell equal to the SPB-off game. 106 other cells differ: avenue variants of the other packages (21700..21747, 20700..20702, 27102..27109) load as their stock roads, as stock does | cells_stock.json |
| sc3undo (single player, paused, real Road tool GZ drag, arch pair) | one Apply = one entry for both rows (`entry 1 of 1`, SPB's 16 cells inside it); undo: 168 ops, 0 failed, $1,360 refunded, cells == before (0 differences); redo: cells == after (0 differences) | undo_*.json |
| traffic (first stream's town `avb_town_final.sc3`, 240 s at speed 4) | 6,882 trips, 83.2% arrived (first stream: 83.5%); row z 23: 1,198 crossings +x, 0 -x; row z 24: 420 -x, 0 +x; 0 side steps between the rows. The pair now carries ramp variants 31000 / 31001 at both ends | trips_spb2.json |
| demolish one deck cell of a pair | **stock behaviour, family dependent:** arch: both rows go whole; plain z pair: only the clicked cell, in both rows (a hole); long x pair: one row goes, the other keeps its ramp + 3 pieces. Identical with SPB off on stock pieces (control, same save, same cells). The first stream's "both rows removed" was one forced pair. SPB's next pass puts the broken runs' cells back to their base | verify/spbridge2/work/cells_cleared.json (SPB on); the SPB-off control read in the same save, same two cells |

## Two-game session (`re/tools/sc3mp/spb_mp_test.py build`, loopback, Roadless Paradise lab town `spbmp.sc3`)

The two games started from the same city with the four sites cleared, with the same mods, tables and env, and
`SC3RESIZE_ROADMENU_MODE=1`. The bridges were built with the real Road tool (GZ mouse events, the bridge question
answered Yes inside the call).

| step | result |
|---|---|
| join | B welcomed (same mod set, PACKCHECK on: `file NETPACK *.TXT` keys equal) |
| A builds the arch and the plain pair, B the suspension pair (running) | one `net` command per row: A +4, B +2. Both games ran the same SPB edit passes (16, 14, 24 cells) |
| cells after the builds | 116 cells read in both games, 47 of them one-piece: **equal** |
| A demolishes the plain pair (bulldozer on one span cell) | replayed as `demolish` on both; the plain rows read the same in both games |
| session paused, B builds the long pair (paused) | 40 one-piece cells, the same in both games |
| B undoes (paused) | `undid entry 2 of 2 (player 1 network, 172 op(s), 56 cells, $2000)` on both. **An avenue is 2 undo entries in a session** (one `net` record per row): one undo took back row z 5, row z 4 stayed as a stock bridge (no twin, SPB put it back to base). The same on both PCs |
| run to day 120 | host compared 121 boundaries, **0 mismatches**; both applied 13 commands; saves at day 120 equal except the camera record 620edfce (4 bytes) |
| pictures | owner_shots/03 (arch + plain pairs), 04 (suspension pair): each game's own frame dump, camera on the same cell |

Earlier runs, kept in `verify/spbridge2/mp_r*`:
- The first stream's `bvb_grown.sc3` loads with all four speed lights dark. Its date did not advance in 3 of 4 loads,
  and in a session no turn boundary came. A save made from a game whose date ran loads with speed 3 lit.
- My camera and drag tools refuse to attach while paused. The paused build now sets the camera before the pause and
  runs only the tool pick and fb_drive with `SC3_FORCE_PAUSED=1`.

## The session's mod check: netpack packages and `SC3NETMOD_*` switches

From the code (`re/harness/src/sc3mp_session.c`, `manifest_build`, before this round):
- **`SC3NETMOD_*` switches: compared.** The env loop takes every variable that starts with `SC3` (the
  `_strnicmp(e, "SC3", 3)` test). The only ones skipped are the `k_env_skip` list (`SC3MODS_DIR`, `SC3_PID` ...), the
  `SC3MP*`, `*_LOG*`, `*DIAG*`, `*TRACE*`, `*DUMP*` and `SC3AUTOSAVE_*` names (`env_skipped`), and `[mp] ignore_env=`.
  sc3mods.ini `[env]` (the mods page's off switches) lands in the same environment.
  - Measured: B with `SC3NETMOD_SPB=0` is refused at the join with "switch SC3NETMOD_SPB: yours is 0, the host does
    not set it" (mp_spboff).
  - Side effect: one PC with `SC3NETMOD_SPB=1` set explicitly and one without the variable are refused too,
    although both run SPB.
- **Netpack packages: NOT compared.** The `file` keys come from `Module32First/Next`: only images mapped from the exe
  folder or the mods folder. The `ini` keys come only from simrun / bigcity / landfill / perf.ini. sc3netmod reads
  `<root>\mods\netmod\tables\*.txt` (sc3netmod.c line 211), and nothing hashes those files.
  - Measured with that behaviour (`SC3MP_PACKCHECK=0` on both games, B's tree without `bridge_onepiece.txt`, mp_mis0):
    B was welcomed. From boundary 0, every boundary hash differed on record 206c6e7c:2147c2dd:1 (the surface network
    tiles: SPB wrote variant ids on A and not on B). The host resynced 3 times, then ran on with 42 of 42 boundaries
    mismatched, and 22 cells differed on the arch rows. So yes, it desynced. The only warnings were the resync
    notices.
- **Fix, built (local to the session's mod check, with an off switch): PACKCHECK.** Every
  `<root>\mods\netmod\tables\*.txt` becomes a `file NETPACK <NAME>=<sha256> <size> -` manifest key. The root is the
  parent of the exe's folder, as sc3netmod's `g_root`. Keys are compared like a module, with the same refusal texts,
  so it needs no new language keys. `SC3MP_PACKCHECK=0` leaves them out (set it on both PCs), and `[mp] ignore_files=`
  takes `NETPACK <NAME>`. The package art (`mods\netmod\overlay`) is not hashed, because the tables name every
  variant. Measured (mp_mis):
  - B without the package is refused at the join with "NETPACK BRIDGE_ONEPIECE.TXT: el anfitrión lo tiene cargado,
    tú no";
  - with the same tables on both, the join is accepted and the full session test above passes.
  - sc3mp.dll 506,368 bytes, built with `sc3dev build -Mods sc3mp`.

## Tool checks

- `netpack.py validate examples/bridge_onepiece`: exit 0. The warnings are the expected ones of round 1.
- `netpack.py install ... --tree dev/spbridge2/src` (a hard-linked copy of stage\src, never stage\src itself):
  179 files in mods\netmod\overlay, `bridge_onepiece.txt` with 138 `spb` lines.
- `spbridge_art.py build`: 138 variants in 64 s. Its command line, `build_piece(pid, axis, mask, frames0, frames1)`
  and the `art_pieces()` order are unchanged for the first 40 slots. bridgemat was told by message.
- Not run: `netpack.py selftest` (stream selftest runs it in this round), `sc3lang.py check` (no text added).

## Rebuilding

```
py -3.12 re/tools/netmod/spbridge_art.py build re/tools/netmod/examples/bridge_onepiece      # 64 s, art/ 19 MB
py -3.12 re/tools/netmod/netpack.py install re/tools/netmod/examples/bridge_onepiece --tree stage/src
py -3.12 re/tools/netmod/spb_preview.py re/tools/netmod/examples/bridge_onepiece out.png --family long --zoom 4
```
