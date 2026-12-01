# lmbig results (round 2026-12-01 round 2): landmarks and rewards on lots above 5x5

**Verdict: built and checked in game.** Landmarks and rewards take lots up to 12 cells a side in the importer, square or
not (8x8, 12x12, 6x9, 7x6). The game side (sc3perf LOTBIG) holds up to 16 a side (measured). A city saved with a big
landmark opens with the switch off on each building's 5x5 core instead of crashing. Analysis with RVAs:
`re/analysis/LOT_SHAPES.md` section 13. Pictures: `MAIN\verify\lmbig\owner_shots\` (local, the landmark window shows EA art).

## 1. The wall and the fix

- SIMSPR keeps 5 loading placeholder sprites (cell map `+0x490..+0x4a0`, init `0x10005b42` loop `< 5`) and indexes them
  by the lot side. Measured in a normal game: background loader on (`+0x3c9` = 1), slot 6 = the counter at `+0x4a4`
  (314055), slots 7 and 8 NULL. Placing an 8x8 probe with the true size in prop 0x66 and no fix: fault at SIMSPR
  `0x10007b8d` (read of 0), the game closed (PID 18032). The stock game runs the same code.
- **sc3perf LOTBIG** (`re/harness/src/sc3perf_lotbig.c`, `lot_big=1` default, `SC3PERF_LOT_BIG=0` off): the 9 placeholder
  reads send a side above 5 to the 5x5 placeholder; SIMGEOM `0x10022913` reads prop 0x5A3C0066 (w, d) into the attrib
  after prop 0x66. Log of every run: `LOTBIG> SIMGEOM 0x10022913 patched after 8 ms`, `LOTBIG> 9 SIMSPR placeholder reads
  patched`, then one `lot W x H from 0x5A3C0066` line per big exemplar.
- **Exemplar**: prop 0x66 = 5x5 core (s = min(5, w, d)), 0x5A3C0066 = (w, d) before the end token {1, uint32, 1}. First
  probe build appended it after the end token: GetProperty answered 0 for it (diag log, 400 calls) because GZResourceD
  `0x10004698` stops reading at that token. Moved before it: read.
- Default **on**, proposed: it acts only on exemplars that carry 0x5A3C0066 (none in the stock game or in any pack before
  this round) and on sprites with a side above 5 (none without it). Off = the stock behaviour, a big landmark on its core.
- Mods page: the row "Edificios no cuadrados" / "Non-square buildings" switches `SC3PERF_LOT_RECT;SC3PERF_LOT_BIG` together
  (a non-square big lot needs both). Label unchanged, so no text in 7 languages changed (`sc3lang.py check` clean).

## 2. In game (dev\lmbig\tree, Madison, windowed 800x600, posted input and Frida game calls only)

Probe plugin `verify/lmbig/work/make_lotbig.py` (diagnostic art, faces coloured by world side): 8x8, 6x9, 9x6, 12x12,
16x16. Imported with `bldimport.py build`: 12x12, 8x8 and 6x9 hall landmarks, a 7x6 reward.

| check | result | picture |
|---|---|---|
| place, probes | 8x8, 6x9 (x4), 9x6 (x16, one grid job), 12x12, 16x16 (x2) placed; occupant rects 8x8, 6x9, 9x6, 12x12, 16x16 | 01-03 |
| four rotations, zoom 2 | whole, each world face where it belongs | 01, 10 |
| zooms | probe 12x12 at zooms 1 to 4, probe 16x16 zoom 1 to 4, imported 12x12 at 1, 3, 4 | 02, 03, 11 |
| landmark window | lists the big ones (111 rows, LMSEL 5/16/31/35/24 by class); Gigantes holds the 12x12, the 6x9 and the probes; placed probes greyed ("Ya existente") | 07, 08a |
| picture box | the 12x12 hall shows whole in the window's picture | 08b |
| OK in the window | the stock tool armed, key 0x9470, `+0x116/+0x117` = 11 / 11, its highlight 12x12 | 09 |
| imported, placed | 12x12 at (42, 0), 6x9 at (190, 0), reward 7x6 at (10, 0): whole in 4 rotations | 10-12 |
| save | autosave records: 12x12, 6x9, 7x6, 8x8, 9x6 sizes true (`lab.py occsave`) | |
| reload, mods on | the same rects, drawn as before | 05, 14 left |
| reload, `SC3PERF_LOT_BIG=0` | every big one 5x5 at its origin, the rest of the lot bare plopped ground, picture cut, game kept running | 06, 14 right |
| demolish (posted click, Demolish tool) | probe 9x6 and imported 6x9: whole lot cleared, all 54 cells back to single ground cells, no ghost | 04a, 04b, 13 |
| volume classes (LMSEL on, `SC3RESIZE_LMSEL_LOG=1`) | imported 12x12: rise 23233, footprint 14176, volume 37409, class 5; 6x9: 9846 / 38304 / 48150, class 5; 8x8: 15393 / 9584 / 24977, class 4. `lmvolume.py` on the same tree: the same three numbers for all 8 big landmarks | |
| the stock game (no mods) | **not run**: the `-Stock` control sat paused at 59 MB without loading the city (it does not load unfocused, as lmlock found), and Frida must not attach to a paused game. On the owner check list (section 5) | |

Placements that failed at first were water (DirtBag vt+0x54 true on 97 of 345 cells for a 16x16 at (0, 140)) or
buildings in the footprint, not the size: the 16x16 placed on the first dry, building-free 16x16 window tried.

The thin pale sliver at the front corner in the probe and hall pictures is the stock "no power" bolt (the same one shows
on lotdraw's 2x3 probes), not part of the frames.

## 3. Importer

- `bldimport.py`, `bldweb.js`: BIG_KINDS (landmark, reward), BIG_MAX 12, BIG_PROP 0x5A3C0066. A lot with a side above 5
  takes the 5x5 base (San Francisco City Hall 9500, Country Club 8046), prop 0x66 the 5x5 core, BIG_PROP the true lot. Civic
  looks stay at 5 (their base's coverage and price, and the X <= Z stand-in rule). Up to 5x5 nothing changes. `check`
  verifies 0x66 and BIG_PROP.
- `classifier.html`: lot choices 6x6 to 12x12 and every non-square up to 12 when the selected cards are all landmarks or
  rewards, with "(about N GB more memory to render)" above 64 cells; notes for a big lot (needs the row, the 5x5 core
  without it), for |w - d| >= 2 (draw order), and the memory above 8x8.
- Page render memory (headless Chrome, `pagetest.mjs --no-compare`, test slot peak of Chrome + node): 2x2 0.71 GB (the
  page itself), 5x5 0.90, 8x8 1.14, 12x12 1.59 GB; time 2.6, 9.5, 20.3, 43.1 s. So 12x12 is +0.88 GB over the page.
  `renderMB` estimates 7 MB per cell. Python (`bldrender`, zoom 3+4): 5x5 238 MB / 8.5 s, 8x8 604 MB / 24 s, 12x12 1357 MB
  / 47 s, 16x16 2410 MB / 74 s.
- Out of memory: the same 12x12 under a 1 GB cap: "not enough memory to render hall_12x12.obj on a 12x12 lot (about 1008
  MB): Array buffer allocation failed. Close other tabs, or use a smaller lot", the building skipped, the page alive. A
  worker that dies on a big lot is not re-run on the page (it would take the tab with it).
- `sc4conv.py`, `sc4web.js`: an SC4 landmark or reward that does not fit 5x5 keeps its SC4 lot up to 12 and stays off,
  with a note saying how to turn it on. Anything that fits 5x5 takes exactly the old path.
- `lmvolume.py`, `sc3resize_lmsel.c`: the lot side comes from 0x5A3C0066 when the exemplar has it.
- Guide (`docs/buildings/index.html`): limits, stats, the SC4 rule, new section "Lots above 5x5". Edited in place: the
  shared `MAIN\verify\bldpack\work\guide_template.html` lacks lmimport's Milestone and pack sections, so `make_docs.py`
  would have dropped them (the template got the same edits, backup `.pre_lmbig`).

## 4. Python = page, and the goldens

- New golden case `lmbig` (`make_testmodels.py --lmbig`: 8x8, 6x9 landmarks, 7x6 reward, a 5x5 beside them, refused 13x2
  landmark and 6x6 police look) in `golden_setup.py`, `golden.mjs` and `pagetest.mjs` (suite.py).
- Case lotshape's refused "landmark 2x6" is now 2x13 (2x6 is a valid lot now), same OBJ.
- Python references, main's code (MAIN 79de6932, the importer as on e091736f) against mine, every case: **1975 files the
  same**; differ only `lotshape` `models.json` (twice) and `log.txt` (the 2x13 entry); 126 new files of case lmbig.
- Suite (normal mode): see section 6.

## 5. Owner check list

1. Stock game with a big landmark in the save: copy `MAIN\verify\lmbig\owner_check\lmbig.pin` and `lmbig.dat` into
   `Apps\PlugIn\lmbig\` of a game without the mods (or start with the mods off), copy `lmbig probes.sc3` into `Cities\`,
   load it. Expected: it opens, the probes stand on 5x5 cores with bare plopped ground around them (as `owner_shots/06`).
   Remove the folder afterwards.
2. Optional: lot_big off, build something on the bare cells of a big landmark, save, turn it on, load (section 13.4 of
   LOT_SHAPES: not run).

## 6. Suite

Normal mode, the six arguments, `SC4INSTALL`, `SC3PACK_PACKS`, `PROYECTOS_TEST_MEM_GB=6`, `PROYECTOS_TEST_HUB=off`, test
slot (`MAIN\verify\lmbig\suite_run1.log`, work `MAIN\verify\lmbig\work\suite`): **43 of 44 steps passed**, wall 1174 s.
New step 13 `pagetest.mjs lmbig` passed (53 s), `golden.mjs` with case lmbig passed. Step 42 (`pagetest.mjs
sc4baseprops_inst --sc4remember`) stopped at its 900 s timeout with the page still open; the same command alone right
after: **19 of 19 passed**. It is a growable SC4 download (JMyers homes) and reads no code path this change touched for
lots up to 5x5 (step 41, the same case with `--sc4with`, passed in 31 s in the same run). `sync_css.py --publish` ran after
the suite.
