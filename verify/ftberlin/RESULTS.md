# ftberlin results (round 2026-12-09, item 1)

Owner: "intenté forzar tunel en berlin en una zona plana donde hay arboles y siempre tira error".

Verdict: the trees are not the cause. In sc3mods-2026-12-08b Force tunnel switches itself off for the whole session
whenever sc3resize's road panel hooks the game's question slot before sc3netmod installs Force tunnel (a start-up
race). The box is then greyed with "Túnel forzado desactivado" and nothing can be forced, on any map. Fixed in
`re/harness/src/sc3netmod_forcetunnel.c` (block FTSLOTWRAP, off `SC3NETMOD_FTSLOTWRAP=0`). With Force tunnel on,
road, rail and Avenue tunnels build over flat ground covered in trees in Berlin, and the trees on the moved ground are
cleared, as the stock tunnel does. Rule and RVAs: `re/analysis/FORCE_TUNNEL.md` section 4.

Tree: `dev\ftberlin` from main 92e108a3 (= the released build), Berlin (stock city, 256 x 256), windowed, posted
input and Frida only. Pictures: `owner_shots/` (JPEG, not committed).

## Cause

| step | evidence |
|---|---|
| repro, first start of the round | `sc3netmod.log`: `### forcetunnel: manager vtable 0x1002c7bc does not hold the shipped +0x138 / +0x140 - FORCETUNNEL OFF` |
| who held the slot | live read: manager vtable +0x140 = `sc3resize.dll+0x82e0` (roadmenu `rdm_ask`, one question per avenue); +0x138 stock |
| why only sometimes | roadmenu (`rdm_install`, sc3resize thread) and the sc3netmod watcher both wait for SIMNTWRK; the install guard took only the stock address. Lost on 2 of 6 starts on 2026-12-09, one of them the first (cold) start |
| what the player sees | Road / Rail panel: "Forzar túnel" greyed, "Túnel forzado desactivado" (`a_before_box_greyed`, same state forced with `SC3NETMOD_FORCETUNNEL=0`); F9 does nothing |
| why round 3 passed | sc3netmod won the race in those runs |

## Trees (measured with Force tunnel on)

Occupant scan of the whole map (`re/tools/netmod/ftb_scan.py`): 8,048 tree cells, occupant type 5 on manager layer
+0x3c (SIMGEOM flora class +0x29bcc), ids 7..12 and 7001..7056. Ground 32, water table 30 everywhere on these sites, so
every plan is a mound (+4 over the tunnel).

| case | drag (cells) | way | result | moved | charged | pictures |
|---|---|---|---|---|---|---|
| A road | (52,35)-(52,44), 10 trees on the run, 75 in the box | slot build | built, portals 36 / 43, h 32 | 14 vertices +56 | 7,350 + road 20 | |
| B road | (28..37, 59), all trees | Road tool, posted drag | built, portals 29 / 36 | 14 vertices | 7,350 + 20 | b_road_before / after |
| C rail | (51..60, 55), all trees | Rail tool, posted drag | built, portals 52 / 59 | 14 vertices | 7,350 + 20 | c_rail_before / after |
| long road | (10..49, 250), 40 cells | slot build | built, tunnel 38 cells | 74 vertices +296 | 38,850 + 20 | d_long_after |
| short road | (50, 240..246), 7 cells | slot build | built, tunnel 5 cells | 8 vertices | 4,200 + 20 | |
| Avenue | (51..60, 55) rows z 55 / 56 | Road tool, real dialog, posted click on Sí | rows planned first, ONE question "¿Construir 2 túneles de 8 celdas por §14,565? ... 21 puntos", both rows built | 14 + 7 vertices | 14,565 | e_avenue_before / question / after |
| road, real dialog | (31..40, 31) | Road tool, real dialog | built | 14 vertices | 7,350 + 20 | f_road_question / after |
| losing-order start, fixed build | menu only | | `forcetunnel: slot +0x140 already wrapped (0x63C082E0 in ...\sc3resize.dll), calling through it` then `forcetunnel: on, 3 of 3 patches` | | | |

The cover band in the pictures is bare: `FUN_10009613` removed the trees of the cells around each moved vertex. Nothing
is charged for them (the stock tunnel and road builders charge nothing for trees either).

## Must still hold

| check | result |
|---|---|
| undo one step (tunnel over trees, (31..40, 31), sc3undo test saves) | "UNDO> entry 1 (road): 39 op(s), 0 failed, $7370 refunded"; before vs after-undo save byte-identical, after-build vs after-redo byte-identical (trees come back too) |
| save / reload, mods on (Avenue save) | vertex heights and every network piece of the box 49..62 x 29..58 identical |
| load in the stock game (`-Stock`, same save) | loads and runs; heights and pieces identical (portals piece 64, road ends 11203: stock ids) |
| avenue rows planned first | yes (above) |
| round 1-3 cases | code paths unchanged: the fix only changes which slot values the install accepts |
| Big One 1024 | not run: the change is in the install, before any city loads, and touches no map-size code |
| text | no new text; `sc3lang.py check` 0 missing |
| multiplayer | unchanged: Force tunnel is still ignored inside a session (`sc3mp_running`) |

## Seen, not fixed (outside item 1)

After a forced **Avenue** the tunnel cells of both rows keep the Road highlight colour until the city is reloaded
(`e_avenue_after`; zoom 2 and back does not clear it; reloaded: `g_avenue_reloaded`, clean). The drag highlighter grid
(`FUN_10021b37()->vt+0x8c`, grid at [[[+0x6c]+0xc]+0xc]) reads 0 on those cells, so the colour comes from somewhere
else [UNCERTAIN: which object draws it]. Already in round 3's `verify/forcetunnel/owner_shots/r3/t_pass_after.jpg`.
Single-row forced tunnels are clean, so it comes with the multi-row path (roadmenu's row loop in `sc3resize_roadmenu.c`, file of stream roadpanel2) [UNCERTAIN: the exact writer].

## Test notes

- The game sometimes stops dispatching the Frida job message for a minute or more; a full-map scan in one job never
  returned. `ftb_scan.py` scans 32 x 32 boxes and reattaches on a timeout.
- A Preferences dialog opened during the aimed drags and blocked every later drag; closed with a posted click on its
  check button (610, 513 at 800 x 600).
