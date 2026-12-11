# matunder: crossings under the material bridge looks and the arch / long one-piece forms (round 2026-12-11, item 8)

Owner, 2026-12-11: "can you work on the known issues?" Two of the post's known issues are this stream's:

- (a) "The six optional material looks in extras\bridge_looks still refuse a road or avenue under them, with the reason."
- (b) "A one-piece avenue bridge in the arch or long suspension look shows the plain deck on a cell where a road passes
  under it."

Verdict: both fixed. Road, rail, avenue and boulevard now pass under every material look, on a single bridge and on a
one-piece avenue bridge. The crossing cells keep the look's colours and its one-piece forms. The game's own arch and long
suspension one-piece bridges keep their one-piece look over a crossing. Checked in game for 4 of the 6 material looks
(arch green, concrete suspension, grey long, red brick suspension) and the stock arch and long looks. The other 2 (arch
steel, long green) passed netpack validation. They are built by the same code from their own frames, with the same layout.

Two more bugs found on the way, both fixed, both affecting the release looks too:

- A boulevard under any one-piece avenue bridge stayed two-way (MUBVX).
- A one-piece road bridge with rail under it went back to plain pieces on every reload (SPBXB).

## 1. Causes

| issue | cause | evidence |
|---|---|---|
| (a) | Data only. sc3netmod's UNDER deck table (`fbx_build`, sc3netmod_forcebridge.c) takes every variant of a stock deck piece, so a material deck is already a deck, with itself as its look (for example 31401, base 88). `fbx_cross_id` then looks for a `ubx` line with that look and finds none: bridge_underpass 0.5.0 has lines for the release looks and the stock looks only. `fbx_check` refuses with `r_ulook` | code path; the refusal text quoted in the post; underbridge3 RESULTS section 6 |
| (b) | Data only. bridge_underpass 0.5.0 ships tier B (stock arch 18059..18070, long 11266 / 11301..11304 / 16048 / 16050..16053) without `spb` forms (`ub_art.py` FORMS_TIERS = {"A"}). SPB has no one-piece form for those crossings and leaves the m = 0 crossing, which shows the plain deck | ub_art.py, underbridge3 RESULTS section 6 |
| found: boulevard under a one-piece avenue bridge | `bvx_spans` (sc3netmod_bvx.c) reads the two deck rows beside a boulevard's two crossing columns as a 2-wide avenue arm. It refuses the run before avunder's crossing-column rule (`bv_xbridge`, kind 8) is reached, so the boulevard stays two-way on the stock tiler. A single-row bridge gives a 1-wide span, which that loop skips, so avunder's cases passed. Every look is affected | grey long one-piece, Bulevar x 119..121 under rows z 152 / 153: `bv: edit: run axis 1 from (121,149), 8 column(s) left to the stock tiler: an avenue arm that would stay two-way`; the concrete suspension one-piece showed the same |
| found: rail under a one-piece road bridge, then reload | `fbx_build` fills `g_spb_xdeck` / `g_spb_xst` (a crossing counts as its deck look and state), but only at the first drag of a session. The SPB load pass runs before that. A rail-under crossing (a variant of 69) then reads as "no bridge piece" (`spb_axis_n(1, 69) = 0`), the run ends there with no ramp, and SPB puts the whole bridge back to its plain pieces. Road-under crossings have the deck as their base, so they passed and hid it. Affects rail under any one-piece road bridge, the release looks included | stock long one-piece with rail under it at x 111 / 113: after reload `spb: load pass over (0,0)-(191,191): 44 bridge run(s), 2 with a twin, 0 cell(s) written, 36 put back`, forms 31087.. -> 11304.., crossing forms -> m 0 |

## 2. Fix

New table data, two code blocks, three tool changes. No UNDER rule changed.

| part | what |
|---|---|
| `re/tools/netmod/mu_art.py` (new) | Art kit. It draws the crossings exactly as ub_art.py does (the network under, then the deck frames of both layers shifted by the drop) and the twins exactly as ubav_art.py does (the painted avenue / boulevard surface, then the deck frames). It uses each material look's own frames and own forms, and writes the 7 packages below with their `ubx` / `ubp` / `ubv` / `spb` / `avlx` / `bvu` lines |
| `bridge_mat_<look>_under` x 6 (new packages) | Per material look: road and rail under every deck piece. That is 10 pieces; the long look also has its 9 mirrored halves at state 2. The drops are the family's tier B ones (suspension and arch 2 / 3, long 1 / 2); UBADJ cut / fill reaches the rest. Each comes with the look's 3 one-piece forms. Also the 5 avenue / boulevard twins of every road-under crossing at drop 2 (the level case: a forced deck sits 2 below the ground), with forms. Also the look's columns trimmed at cut 1..3 |
| `bridge_underpass_forms` (new package) | The one-piece forms of the stock arch / long tier B crossings (both drops, road and rail under), and the 5 twins of the road-under forms at drop 2. Its `spb` lines name bridge_underpass / avenue_underpass crossings as their looks |
| MUBVX in `sc3netmod_bvx.c` (own block; `SC3NETMOD_MUBVX=0` turns it off) | In `bvx_spans`, a crossing column under a bridge (`bv_xbridge`) is never an arm column |
| SPBXB in `sc3netmod_spbridge.c` (own block; `SC3NETMOD_SPBXB=0` turns it off) | Every SPB pass calls `fbx_build` first. It runs once per session, reads the tables only and makes no game call |
| `netpack.py` | An `spb` line may name another package's variant as its look. `merge()` checks that this look is installed and has the same base (the game's `spb_line` already asks only for the same base) |
| `ub_art.py` | `Frames.forms` reads masks 1..3 only. Since bvdeck, bridge_onepiece also has one-way masks 4..8, and a rerun of ub_art would have made form ids that collide ("id twice") |
| `ub_lab.py` | Its crossing id set includes 40000..42999 |

bvdeck (merged on main 8db4cb1f) added one-way deck forms with masks 4..8. A bridge with a crossing under it stays in
merge mode (`owb_group_forms`), so these crossings use the mask 1..3 forms. One-way crossing forms are not built: they
would need about 5 forms x every crossing and twin, far past the 26 ids left in the grant.

## 3. Ids and sizes (grant 40000..42999, NETPACK.md 11; slots never move)

| package | ids | pieces | sprite bytes added (netpack merge, measured) |
|---|---|---|---|
| bridge_mat_long_grey_under | 40000..40437 | 438 | 37.7 MB |
| bridge_mat_long_green_under | 40440..40877 | 438 | 39.4 MB |
| bridge_mat_susp_concrete_under | 40880..41245 | 366 | 32.4 MB |
| bridge_mat_susp_redbrick_under | 41250..41615 | 366 | 32.2 MB |
| bridge_mat_arch_steel_under | 41620..41991 | 372 | 34.0 MB |
| bridge_mat_arch_green_under | 42000..42371 | 372 | 36.0 MB |
| bridge_underpass_forms | 42380..42973 | 594 | 52.0 MB |

Sizes are the uncompressed `_netpack` sprite containers of a merge with the package, minus the same merge without it
(`verify/matunder/work/sizes.py`). They are uncompressed: the zip is smaller.

Layout inside a material block B:

- crossing `B + 16 e + 8 k + 4 di + m` (e = deck entry 0..9, k 0 road / 1 rail under, di = drop index, m = form 0..3)
- long state-2 halves `B + 160 + 8 s + 4 di + m` (rail under only)
- twin `TW + 20 e + 5 m + t` (TW = B + 160, long B + 232; t 0 / 1 avenue halves, 2 / 3 boulevard outer rows, 4 boulevard
  middle)
- trimmed column `TW + 200 + 3 p + cut - 1`

Stock forms package:

- crossing forms `42380 + 12 i0 + 6 k + 3 di + m - 1`
- state-2 forms `42620 + 6 i2 + 3 di + m - 1`
- twins `42674 + 15 i0 + 5 (m - 1) + t`

Free: 42974..42999 and the block tails.

What was cut to fit the grant. All crossings, forms and twins at every drop the release ships would take about 4,700 ids,
against 3,000 granted:

- The material suspension looks get single crossings at 2 drops, not 4.
- Twins exist at drop 2 only. An avenue / boulevard under a material bridge in a valley, or with its ends 1 apart, is cut
  or filled to drop 2, within UBADJ.
- Trimmed columns have no one-piece forms. A one-piece bridge's twin tower beside a crossing draws as two trimmed towers
  (pictures 05 and 12).

Where they ship:

- Each material look's package goes into that look's extras folder: install it after the look's bridge_mat_* package
  (`alt_build.sh`: `IN="bridge_mat_<look> bridge_mat_<look>_under"`). The main zip does not grow.
- bridge_underpass_forms is for the release's own stock arch / long looks, which the bridge chooser offers. Main zip
  (+52 MB uncompressed) or an add-on: the orchestrator's call.

## 4. Game checks (dev\matunder, Roadless Paradise, windowed, posted input and Frida game calls only, test slot)

Config 1: stage\src without the statues / towers / lamps packages, plus arch green, concrete suspension, grey long and
their crossing packages, plus bridge_underpass_forms. Config 2: the same base with the stock arch and long looks, plus red
brick suspension and its package. Each config was installed in one merge (`work/batch_install.py`).

| check | result |
|---|---|
| ub_lab, 3 material looks x level / ends 1 apart / valley x axes x / z x road / rail under (36 cases, `work/a_mat.json`) | 36 of 36 pass on the deck cell, all with material ids (e.g. grey long 31202 -> 40064 / 40068, concrete 31402 -> 40912, arch green 31705 -> 42032). Ends 1 apart is cut 1; a valley is filled to the nearest art drop. Every cross through a column is refused with the reason (`r_pier`) |
| config 2 lab: red brick + stock arch / long, level / valley, x / z, road / rail (24 + 4 cases, `work/a_c2*.json`) | 28 of 28 pass (red brick 41282 / 41290 / 41346 / 41354). 4 red brick z blocks hit a base-map occupant on the approach (11,113), as underbridge2 saw at (33,130). Moved to free blocks, they pass |
| road beside a column (each of the 3 looks) | the column is trimmed to the look's own trimmed piece (41241, 42361, 40433); pictures 01..03 |
| avenue (2 rows) and boulevard (3 rows), panel row sequence (`av_lab cross`), under grey long (incl. its mirrored state-2 halves), concrete, arch green | every row gets the look's twins (e.g. long 40313 / 40292, boulevard 40254 / 40276 / 40295; concrete 41080 / 41101, 41122 / 41144 / 41043; arch 42240 / 42221, boulevard 42242 / 42224 / 42203); the band is one-way on both sides; picture 08 |
| one-piece avenue bridges built with the real Road panel (posted messages): arch green, concrete, grey long, red brick, stock arch, stock long | road, rail, avenue and boulevard under each keep the one-piece forms on the crossing cells. Material: road 42018 / 42017, avenue twin forms 42250 / 42245, boulevard twin forms 41132 / 41154 / 41053. Stock (issue b): arch road 42513 / 42512, avenue 42889 / 42884; long road 42396 / 42395, rail 42426 / 42425 and 42641 / 42642 under a mirrored half, boulevard 42711 / 42728 / 42742. Pictures 04..07, 10..12 |
| boulevard under a one-piece bridge, MUBVX | before (main's DLL): two-way crossing forms, T / X pieces before the deck. After: boulevard twins on both rows, also in the load pass (the long one-piece's boulevard was converted when the save was loaded with the new DLL) |
| save, reload with the mods | config 1: `load: all 807 variant tiles restored`, cells identical. Config 2: `all 246` / `all 314 variant tiles restored`. Before SPBXB: the long one-piece with rail under it, 36 cells put back. With SPBXB: `30 bridge run(s), 6 with a twin, 0 cell(s) written, 0 put back`, 1,586 cells compared, 0 differences |
| the same saves in the stock game (`-Stock`) | both load. Every variant shows its base: the arch green bridge as the stock arch, crossings as the stock deck (a road under stops there), rail-under crossings as level crossings 69. Pictures 09, 13 |
| art rebuilt from main's art after the bvdeck merge (13 packages' art copied in as real files) | all 116,826 art files byte-identical to the art tested in game |
| netpack validate | all 7 exit 0 (bridge_underpass_forms with `--tree`). Only the known "Collapse.txt group full" warnings: sc3netmod INHERIT maps those at removal |
| texts | no new strings (refusals reuse `forcebridge.r_*`; piece names are netpack variant names with language twins) |

Not run:

- Undo / redo of a crossing on a material look. The writes are the same calls underbridge3 / avunder measured with sc3undo.
- A 1024 map. No coordinate change.
- A multiplayer session. MUBVX and SPBXB decide from cells and tables only, so every PC writes the same. The tables are
  data.
- The arch steel and long green looks in game: validated only.
- A boulevard under a one-piece ARCH (its 4 deck cells were used by the road and avenue tests). The single arch boulevard
  passed (picture 08), and the one-piece boulevard passed on long, concrete and red brick.

## 5. Pictures (`owner_shots/`, JPEG 1400 px, 4 views unless noted; local, never commit)

| file | what |
|---|---|
| 01_road_under_susp_concrete_beside_tower | two roads under the concrete suspension look, one beside a tower (trimmed) |
| 02_road_under_arch_green_beside_pier | roads under the green arch: two side by side became an avenue (twins), pier trimmed |
| 03_road_under_long_grey_beside_tower | two roads under the grey long suspension, tower trimmed |
| 04_road_and_avenue_under_onepiece_arch_green_avenue_bridge | one-piece green arch avenue bridge (real panel), road and avenue under it, zoom 4 |
| 05_road_avenue_boulevard_under_onepiece_susp_concrete | one-piece concrete suspension avenue bridge, road / avenue / boulevard under |
| 06_road_avenue_boulevard_under_onepiece_long_grey | one-piece grey long avenue bridge, road / avenue / boulevard under |
| 07_rail_under_onepiece_long_grey | the same bridge with two rail lines under it (one under a mirrored half) |
| 08_boulevard_under_arch_green | boulevard under a single green arch bridge |
| 09_same_save_in_the_stock_game | one view: config 1's save in the stock game (the green arch shows as the stock arch) |
| 10_issue_b_road_and_avenue_under_onepiece_stock_arch | issue (b): stock arch one-piece avenue bridge keeps its look over a road and an avenue, zoom 4 |
| 11_issue_b_road_rail_avenue_boulevard_under_onepiece_stock_long | issue (b): stock long one-piece, road / rail / avenue / boulevard under it |
| 12_road_rail_avenue_boulevard_under_onepiece_susp_redbrick | one-piece red brick suspension avenue bridge, road / rail / avenue / boulevard under |
| 13_config2_save_in_the_stock_game | one view: config 2's save in the stock game |

## 6. Install / stage

- Package folders with art: `dev\matunder\wt\re\tools\netmod\examples\<package>` (art gitignored).
  `py -3.12 re/tools/netmod/mu_art.py re/tools/netmod/examples --game <tree>` rebuilds them in about 2 min. It needs the
  material packages' and bridge_onepiece's art in the examples.
- Extras looks: copy `bridge_mat_<look>_under` WITH its art into the look's alt tree, after `bridge_mat_<look>`.
- Main release (if the orchestrator takes it): `bridge_underpass_forms` the same way into stage\src.
- DLL: sc3netmod.dll changed (MUBVX, SPBXB). Both blocks are on by default.
