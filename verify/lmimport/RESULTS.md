# lmimport: landmark packs in one go, the model's own height, a milestone per landmark (round 2026-12-01)

Stream lmimport of `re/sessions/ROUND_2026-12-01_landmarks.md`. Branch `child/lmimport` from main 061bf69e, LIVING-PC.
Importer only (page + Python). The files it writes are read by lmlock's and lmselect's mods. lmselect copied the
lmlock-case install below into its tree and reported that it loads and lists in game.

## 1. Bulk import of landmark packs

Already there before this round (read in the code, not rebuilt):

| source | already | where |
|---|---|---|
| SimCity 4 downloads | several .zip / .jar per pick, or a folder of them. Every SC4 landmark lot becomes kind `landmark` with its SC4 name and lot and the description "From SimCity 4" | sc4web.js `landmarkEntry`, `serviceFor` |
| Maxis landmark packs (.pin + .dat) | Open SC3 pack installs them as plugins, the 2000 art converted. They are landmarks as shipped | sc3pack.js, sc3plugin.py |
| Suggest for all | kind `landmark` only when the file or model name holds a landmark keyword | classifier.html `suggest` |

The gap: a folder of models named after the building ("eiffel.obj") stayed growable unless edited one card at a time,
and Open SC3 pack read one .zip per pick.

Built:

- Page, **Make landmarks** (beside Suggest for all). The selected cards, or every card when none is selected, become
  kind landmark: no class, lot from the footprint (each side `ceil(f / 16 - 0.15)`, 1 to 5, the rule the landmark
  suggestion already used, now `landmarkLot`), a `.bld` keeps its own lot, height from the model, on when the lot is
  1..5. Name, description, scale and rotation stay. SimCity 4 cards keep the converter's kinds (the status line counts
  them). The changed cards stay selected, so Description, Milestone and Size class are set once for all of them.
- Python, `bldimport.py landmarks <folder> [--files F ...] [--description T] [--milestone M] [--size-class N]`. It writes
  the same models.json the page saves after the same action, byte for byte. Card order = ICU `localeCompare(numeric)`
  (`page_sort_key`: the same order as Node's ICU on 161 names, from the game's Buildings, the pack samples and made-up
  names with digits, accents, case and punctuation). OBJ extents from face vertices stored as float32 (three.js),
  `Math.round`, missing keys filled as `makeRecord` / `entryOf` fill them, whole floats written as ints. Limits, stated
  in the code: glTF / GLB / FBX are measured by the page only (the command refuses them), and a file with no entry
  that is not made a landmark gets a page suggestion the command does not write.
- Page, Open SC3 pack: several .zip files in one pick, read as one, each under its own name. Python:
  `sc3pack.py report|install <pack> <pack> ...` (`open_packs`, install name = the names joined by ", ").

## 2. The model's own height (prop 0x66) and the size class

lmselect's answers (2026-12-01): prop 0x66's middle value is `SizeInCellsY` (SIMGEOM 0x1002286f, getter 0x10022863).
Footprint, placement, picking and sprite rects read X and Z only. The middle value feeds the bounds' y and a marker
sprite over the roof. `volume=` is a hand override only: the mod measures the installed pictures itself.

- Every OBJ / SC4 landmark now gets prop 0x66 middle = `ceil(rendered height m / 16)`, clamped 1..255 (`height_cells`,
  `tkb1_set_height`, the same in bldweb.js). A `.bld` keeps the base's value (it has no height). Orchestrator call:
  option A, always, the golden change is deliberate.
- models.json `"size_class"` 1..5 (panel "Size class": Measured / 1..5) -> `volume=class:N`. Missing = measured.

Golden change, measured: the full suite's Python outputs before and after the change (hashes of every .dat / .pin /
.ini / .ixf / .json in the work folder, 1,727 files) differ in the `bldimport.dat` of cases civic, landmarkdesc,
landmarks, lotshape, ports and the SC4 tower (sc4packs/goc), plus the two new cases and timing / page-dump files. No
other game file moved. `work/datdiff.py` compares every record of the two .dat files: in each case only landmark
exemplars (prop 0x65 = 18000) changed, and only the 4 bytes of 0x66's middle value (1 byte differs, the rest stay 0):

| case | exemplar | 0x66 offset in payload | before -> after |
|---|---|---|---|
| landmarks | 0x9470 Test obelisk 28.5 m | 48 (byte 52) | (2, 4, 2) -> (2, 2, 2) |
| landmarks | 0x9471 Test pavilion 22.4 m | 49 (byte 53) | (3, 4, 3) -> (3, 2, 3) |
| landmarks | 0x9472 Test pavilion 5x5 | 53 (byte 57) | (5, 6, 5) -> (5, 2, 5) |
| landmarkdesc | 0x9472 / 0x9473 / 0x9474 | 53 / 48 / 49 | the same three values |
| lotshape | 0x9470, 0x9471, 0x9474, 0x9475 | 49, 49, 50, 54 | (2,4,3)->(2,3,3), (3,4,2)->(3,3,2), (5,6,4)->(5,1,4), (2,4,3)->(2,3,3) |
| ports | 0x9476 Harbour obelisk | 51 | (2, 4, 2) -> (2, 2, 2) |
| civic | 0x9473, the case's one landmark | 49 | (3, 4, 3) -> (3, 2, 3) |
| sc4packs goc | 0x9472 Global Office Center landmark, 251 m | 67 (byte 71) | (4, 2, 4) -> (4, 16, 4) |

Every case: "0 unexpected". The civic case's civic look and rewards did not change: its .dat changed in that one
landmark record, and `bldimport_rewards.dat`, `bldimport_civic.ini` and the reward inis hash the same. Ports and
growables did not change: the ports case moved only because it holds a landmark. The `.bld` landmarks (Garvey Plaza in
cases landmarks, landmarkdesc, lmlock) are the same. Before for goc: the same pack run with the height line taken out.

## 3. Milestone per landmark

models.json `"milestone"` on a landmark, lmlock's rule syntax (`re/sessions/STATUS_lmlock.md`, "rule syntax"):
empty = the class default, `none`, or `<measure> <number>, ...` with pop, year, funds, rating (0..100), eq, le,
rewards, landmarks, landvalue (0..255), crime (0..255) and pollution (0..100) (these two hold at or below), and
`built <type> <count>` (type decimal or 0x hex). `milestone_rule` (Python) and `milestoneRule` (bldweb.js) give the
same answer on 14 test strings. The rule is written the canonical way (lower case, decimal, ", " between conditions):

```
[0xB1D10002,0x00009470]
; Test obelisk
lock=pop 50000, year 1960, crime 20, landvalue 120, pollution 30
volume=class:4
```

`Apps\PlugIn\bldimport\bldimport_landmarks.ini`: one section per landmark with a milestone or a size class (exemplar
group,instance, read by lmlock and lmselect with GetPrivateProfileString), CRLF, the name as a comment. Written only
when one of the two fields is set. A milestone that does not parse leaves that landmark out
(`skip [38002] landmark_5x5.obj: milestone 'rating 101': rating is 0 to 100`), and the page's card warning says the
same. Panel: Milestone box, shown when every selected card is a landmark.

## 4. Tests

| check | result |
|---|---|
| golden case `lmbulk` (new): 3 test houses, 4 landmark test models, Garvey Plaza.bld, no entries for them, one kept growable entry, one orphan entry. `bldimport.py landmarks --description --milestone --size-class --files`, then `pack`. pagetest.mjs lmbulk: the page selects the 7 cards, Make landmarks, types the description and the milestone, picks size class 3 | **20 of 20**: page models.json = Python's byte for byte, every installed file and ids.json identical |
| golden case `lmlock` (new): 5 landmarks with milestones (several conditions incl. crime / landvalue / pollution, `none`, empty with a size class, `rating 101` refused, a .bld with `built 0x3908 1, funds 100000, rating 60`), golden.mjs bldweb.js vs pack, every file + frame | PASS in the suite |
| sc3pack_golden: 3 test packs picked together, page report = sc3pack.py `open_packs` | **26 of 26** (1 new check) |
| full suite, normal mode, points 1 + 3 | **43 of 43** |
| full suite, normal mode, with the height change | **43 of 43** |
| full suite, normal mode, final (new measures, guide, published copy) | **43 of 43** (`dev\lmimport\inst\suite_final.log`, step 14 = pagetest lmbulk) |

## 5. Files

re/tools/bldimport/: bldimport.py, bldweb.js, classifier.html, sc3pack.py. webtest/: golden_setup.py, golden.mjs list
via suite.py, pagetest.js, pagetest.mjs, sc3pack_golden.py, sc3pack_golden.mjs, suite.py. docs/buildings/index.html
(Landmarks: pack at once, Milestones, Height and Size class rows), docs/buildings/importer/ (published with
`sync_css.py --publish`). This file. `work/datdiff.py` is gitignored (verify/*/work).
