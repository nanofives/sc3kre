# lmselect results (round 2026-12-01): landmarks by visual volume, class tabs in the landmark window

**Verdict: built and checked in game.** The landmark window lists landmarks by class, then by volume inside the class,
with 6 tabs (Todos + 5 classes) in the game's look under the list. Picking from a tab places that building, "Ya
existente" rows stay greyed, the window scales at 200%, and the switch off gives the stock list. Volume = rise + the
building's own footprint, measured at run time from the game's files for any landmark (stock, Maxis packs, bldimport).
Static evidence and method: `re/analysis/LANDMARK_SELECTOR.md`. Pictures: `MAIN\verify\lmselect\owner_shots\` (EA art,
local only).

## 1. Classes (offline, `re/tools/lmvolume.py`, stage\release + both Maxis packs, 108 landmarks)

| class | volume | count | examples |
|---|---|---|---|
| 1 Pequeños | < 4500 | 5 | Place de la Concorde 1250, Daibutu 1484, Washington Monument 2904, Kokkai 2928, The Alamo 4306 |
| 2 Medianos | < 9000 | 17 | Schloss Schoenbrunn 4713, Smithsonian Castle 5411, Big Ben 6544, Jefferson Memorial 8513 |
| 3 Grandes | < 16000 | 34 | Melbourne Cricket Ground 10769, Taiwan Presidential 11322, Shedd Aquarium 13279, MOMA 14654 |
| 4 Enormes | < 32000 | 32 | Sydney Opera House 20627, CN Tower 21840, Tokyo Tower 26843, NamSam Tower 31775 |
| 5 Gigantes | >= 32000 | 20 | Eiffel Tower 35611, Grand Central 41920, Transamerica 47539, One Canada 134552 |

Sheets: `owner_shots/classes/class1..5.png`; landmarks whose class changed against the rise-only classes (53 of 108):
`owner_shots/changed_class_00..02.png`; the rise-only sheets of milestone 1: `owner_shots/classes_rise/`,
`owner_shots/sorted/`. Footprint methods tried: `fp_try1_ring.png` (fails), `fp_try2_global.png` (fails),
`fp_try3_views.png` and `fp_masks.png` (kept).

Limits of the measure, from `fp_masks.png`: uniform roofs read as ground (Grand Central's back half), trees read as
building (Neuschwanstein footprint 0.78), thin wings come out low (Schoenbrunn 0.10, Smithsonian 0.12). For a single
misfit the importer's `volume=class:N` is the fix.

## 2. Run time = offline

`dev\lmselect\tree` (base stage\release, both Maxis packs converted with `sc3plugin.py convert`, lmimport's test set in
`Apps\PlugIn\bldimport\`), `SC3RESIZE_LMSEL_LOG=1`: the 112 per-landmark lines "rise R footprint F -> volume V" equal
the `lmvolume.py` CSV of the same tree on all 112 (rise, footprint and volume), 0 differ.

First opening of the window, log off: index 46..63 ms, measuring 307..366 ms (read + decode 143..165, footprint 77..83).

## 3. In game (windowed 800x600, Madison, posted input only, pictures by SC3RESIZE_FRAMEDUMP)

Pictures 01..13 are of the rise-only build (the window code is the same; only the classes moved), 20..23 of rise + footprint at the first edge 4000, 24 of the final build.

| check | result | picture |
|---|---|---|
| stock list before (hooks not acting) | San Francisco City Hall first, stock order | 00 |
| window, Todos | ordered by class then volume, 6 tabs under the list, row 0 selected with its picture | 01, 10, 20 |
| tab Gigantes (rise build) | 19 of 111, Transamerica (Maxis pack) inside, Eiffel first | 02 |
| tab Grandes | Quincy Market selected, Lincoln Center greyed | 03 |
| placed row | Lincoln Center (already in Madison): "Ya existente", OK greyed | 04 |
| pick from a tab + OK | the stock building tool armed ("Giro 0 grados (TAB)", price §0 tooltip); placed at (182, 214), price 30 (RELOCATE log); Quincy Market stands on the map | 05 |
| reopen | the filter is kept (Grandes), the saved row selects Quincy Market, now "Ya existente" | 06 |
| imported landmarks | Test pavilion / obelisk in their classes; `volume=class:4` moved Test obelisk to Enormes | 07, 09 |
| 200% (SC3RESIZE_HUDSCALE=200, client 1600x1000) | window and tabs at 2x (DLGSCALE), tab click at its scaled spot filters (Enormes, 18 of 111) | 11, 12 |
| switch off (SC3RESIZE_LMSEL=0) | log "LMSEL> off"; SIMUI+0x682e5 reads `e8 19 03 00 00` and slot +0xab4f0 the stock 0x1006751b (Frida read); the window crop is pixel-identical to picture 00 (PIL difference bbox None) | 13 |
| final measure (rise + footprint, edges 4500...) | 112 landmarks 6 / 19 / 34 / 33 / 20 in the test tree; Pequeños: Concorde, Daibutu, Washington Monument, Kokkai, Test pavilion, The Alamo; Grandes holds Melbourne Cricket Ground | 20..24 |

Every game run logged the usual start-up line `VEH FAULT 0xC0000096 at SC3U.exe+0x84122` and nothing else from LMSEL.
Game PIDs 8908, 14676, 18228, 2736, 3164, 4100, 4184, 12432, 4892: started by `sc3dev.ps1 run lmselect`, stopped by PID.
BMP dumps: none left.

## 4. Not checked

- The other 6 languages in game (tables checked with `sc3lang.py check`: clean).
- LMSEL together with lmlock's LMLOCK in one build: the branches are separate; the hooks were agreed and do not share an
  instruction (LANDMARK_SELECTOR.md 6).
- A real mouse on the tabs (posted clicks only).
