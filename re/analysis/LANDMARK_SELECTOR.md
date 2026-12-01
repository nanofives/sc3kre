# LANDMARK_SELECTOR: landmarks by visual volume in the landmark window (lmselect, round 2026-12-01)

Owner 2026-12-01: "classify landmarks by VISUAL VOLUME, not by lot", then (milestone 1b) "rise plus footprint": keep
the height and add the building's own footprint, so a stadium or a palace counts as large and a plaza or a statue in a
garden stays small. Code: sc3resize LMSEL (`re/harness/src/sc3resize_lmsel.c`), offline twin `re/tools/lmvolume.py`.
Measurements: `verify/lmselect/RESULTS.md`. Every claim carries an address, a measurement or `[UNCERTAIN]`.

## 1. Why the lot does not sort them

103 stock landmark exemplars (prop 0x65 in 18000..18045, the set SIMADV `0x10008ef2` lists) plus 5 in the two Maxis
packs. Lots: 1x1 1, 2x2 4, 3x3 8, 4x4 12, 5x5 78 (orchestrator read of `BG.stock_buildings`). So 3 of 4 share 5x5, and
lot x prop 0x66 middle value (measure a) ranks a 5x5 plaza above Big Ben. The sprite's whole opaque area (measure b)
also ranks by lot first: a 5x5 frame is a 320 x 160 diamond of ground before any building. Spearman over the 108
landmarks: lot vs rise 0.195, (a) vs (b) 0.943.

## 2. The measure: rise + footprint, from the zoom-4 sprite

Chain, all read from the game's files (the same records the game draws):
exemplar `{0x207EDC0E, g, i}` prop 0x66 (lot X, Z) and prop 0x67 -> frame table `{0x6300, g, i}` (20 entries, 12..15 =
zoom 4, rotations 0..3) -> pixel record `{type 0, g, i}`, format 1, dword1 & 0x80000, QFS stream at +0x14
(`sc3_spr_decode_record` SIMSPR `0x1001de49`, `re/tools/qfs.py`) -> span block (`sprite_render.parse_span_block`).

- **rise**: opaque pixels (in the row's span, not the colour key) outside the lot's ground diamond (the bottom 32n rows
  of the 64n wide frame, n = the lot side; a zoom-4 cell is 64 x 32), mean of the 4 rotations. The building above the
  ground. It sorts by height alone and hides width: on its own it put Melbourne Cricket Ground, Schloss Schoenbrunn,
  Smithsonian Castle and Taiwan Presidential Building (all 5x5) in class 1 with The Alamo (2x2)
  (`owner_shots/classes_rise/`).
- **footprint**: the building's own share of the lot x 1024 n^2 (the diamond's pixel area). Three ways were tried to tell
  building pixels from ground inside the diamond:
  1. Ground colours from the lot's outer ring (`owner_shots/fp_try1_ring.png`): fails. A building that reaches the lot
     edge puts its own colours in the ring (Grand Central inside 0), and the stadium's stands match the ring.
  2. A ground palette learned across all 108 rings, a colour bin is ground when a quarter of the lots carry it
     (`fp_try2_global.png`): fails. Grand Central's grey facade reads as ground, the Palace of Fine Arts lagoon and
     trees read as building.
  3. **Kept: the 4 rotations as 4 views of one lot** (`fp_try3_views.png`, final masks `fp_masks.png`). The light is
     world-fixed (the stock wall shade follows the world axis, memory `project-wall-lighting-lit-twins`), so a bare ground
     point shows the same colour in every view, and a point under a building shows a different wall or roof part in each.
     Each frame is box-blurred (5 x 5 over its opaque pixels, integer division) to calm grass and paving texture; the
     lot is sampled 8 points per cell side; point (a, b) (1/16 cell units) in rotation k is turned k times by
     (a, b) -> (b, 16n - a) and read at u = 2(a - b) + 32n, v = h - 32n + a + b. A point is ground when some pair of
     views is opaque there and agrees within 12 on every channel. The turn direction was measured: 106 of 111 lots agree
     best with (a, b) -> (b, n - a), the 5 others include Place de la Concorde and Big Ben, whose lots look alike when turned.
- **volume = rise + footprint pixels.** Integer arithmetic throughout, so the C side gets the same numbers: measured
  equal to the Python on all 112 landmarks of the test tree (rise, footprint and volume, `RESULTS.md` 2).

Footprint shares, examples: Place de la Concorde 0.02, Trafalgar Square 0.07, Jefferson Memorial 0.30 (the rotunda and
its terrace marked, the lawn not), Melbourne Cricket Ground 0.33 (the bowl), Taiwan Presidential 0.35, The Alamo 0.56,
Grand Central 0.66.

### 2.1 Limits (known misses, visible on `owner_shots/fp_masks.png`)

- **Uniform roofs read as ground.** A flat roof of one colour agrees across views, so the points under it count as
  ground: Grand Central's back half.
- **Trees read as building.** Tree art differs between views: Schloss Neuschwanstein's forest gives footprint 0.78.
- **Thin wings come out low.** Long narrow buildings cover little of a 5x5 lot: Schloss Schoenbrunn 0.10, Smithsonian
  Castle 0.12 (both now class 2, out of class 1).
- For a single misfit the importer's `volume=class:N` line is the fix (section 4).

## 3. Classes

Edges on volume: **1 < 4500, 2 < 9000, 3 < 16000, 4 < 32000, 5 the rest** (orchestrator 2026-12-01). Stock 103 + Maxis 5:
**5 / 17 / 34 / 32 / 20**. Names Pequeños / Medianos / Grandes / Enormes / Gigantes (en Small / Medium / Large / Huge /
Giant), keys `resize.lms_c1..5`, `resize.lms_all`. Sheets: `owner_shots/classes/class1..5.png`; the 53 landmarks whose
class changed against the rise-only classes: `owner_shots/changed_class_00..02.png` (tile label "old>new").
No sprite (an unconverted 1999 LZO record, missing art): the class comes from the prop 0x66 middle value (2 -> 1,
3 -> 2, 4..5 -> 3, 6..9 -> 4, 10+ -> 5), logged. Not seen in practice: the converted packs and bldimport carry QFS art.

## 4. Override and API

`Apps\PlugIn\bldimport\bldimport_landmarks.ini`, lmlock's section per landmark `[0xGROUP,0xINST]` (8-digit hex), key
`volume=<integer, rise + footprint pixels>` or `volume=class:<1..5>`; missing = measured. lmimport writes only
`class:N` (a "Size class" choice in the panel). API in sc3resize (works with LMSEL off): `int lms_volume(const DWORD
key[3])`, `int lms_class(const DWORD key[3])` (1..5, 0 unknown), `const char *lms_class_name(int)`; `SC3_LMSEL` is
defined before the include so lmlock can key on it.

## 5. The prop 0x66 middle value (answer to lmimport, static)

= `cISC3OccupantAttrib::SizeInCellsY`, height in cells. SIMGEOM `sc3_building_occupant_load_props` `0x1002286f`
stores the middle value at attrib+0x28; getter attrib vt+0x48 `0x10022863` (`mov eax,[ecx+0x2c]`, ecx = the interface
at object+0x14); occupant vt+0xdc `0x1001d17b` returns it as a byte. Readers found: occupant GetBounds vt+0xcc (SIMGEOM
`0x1001d305`, identical copies in SIMMISC / SIMUTIL / SIMRCI / SIMSERV / SIMDSTR / SIMTRANSIT / SIMNTWRK / SIMECO):
bounds y1 = (alt + Y - 1) * 256, and the bounds readers read (SIMSPR `cISC3CitySpriteManager::ChangeCellAlignedSprite`
`0x10019899`, SIMSERV `0x1000cb58`, SIMTRANSIT `0x10006fe3`) use only x / z. SizeInAnimCellsY vt+0xe8 = Y << 8 (callers
not traced [UNCERTAIN]). SIMSPR `0x1002249b`: a per-building marker sprite at (Y - 1 + alt) << 8 over the lot centre
(what the sprite is [UNCERTAIN]). Written into the save stream by `sc3_serial_write_object_state` (SIMGEOM `0x1001d611`);
whether load reads it back [UNCERTAIN]. Open: SIMDSTR `0x10007d22` hands the whole bounds to a disaster object
[UNCERTAIN]. Verdict: the model's own height in cells is safe on every path read; lmimport now writes
ceil(height_m / 16) clamped 1..255. The volume measure uses lot X / Z only, so it does not move with it.

## 6. The window (hooks)

The landmark list is the stock catalog dialog (class `0xe3091435`, mode `0x22e92581`; `CIVIC_REWARD.md` 6.1).

| site | what | why there |
|---|---|---|
| SIMUI rel32 `0x100682e5` (the only call of `sc3_ui_catalog_build_picker` `0x10068603`) | `lms_build`: order the item vector obj+8..+0xc in place (class, volume, stable); for a class filter set obj+0xc = begin + k around the stock builder and put the end back | the items arrive inside the create message: `sc3_ui_build_catalog_picker_window` `0x10067620` asks the advisors at `0x100682e0` (obj vt+0x28 = `0x1006950a`, city message {0x2dc6d7f, mode}) right before this call. Measured with a Frida trace of the handler: 0 items at message 0xA2BF8ACE, 111 after it. So "items filled in Init" is wrong |
| catalog handler slot, dword `0x100ab4f0` (vtable `0x100ab4e4` +0xc = `0x1006751b`, `ret 0x14`; window-proc object at catalog object + 0x1c, ctor `0x10067397`) | after the stock create: the tab strip; message 3 / p3 1 / our ids: the filter (stock builder re-run, it starts with RemoveAllStrings listbox vt+0x18; row 0 selected, listbox vt+0x28 then `0x10069029`); destroy: forget the window | every other message and every other catalog mode goes to the stock handler |

Nothing is added, removed or released, and there are no heading rows: rows 0..k-1 are items 0..k-1 at every moment, so
the stock selection (`0x10069029`), GetSelected, WasOK, the saved selection index and "Ya existente" keep working, and
lmlock's marks (SIMADV `0x1000b0c9`, inside the advisor answer) and its selection wrapper (SIMUI `0x1006759f`, inside the
stock handler) run unchanged. The tabs are VDTABS' tab strip (`sc3resize_vdtabs.c`, small font 0x11) on the dialog
window, under the list and the picture (x 26..362, y 222, 18 high): there is room there in the stock layout
(`0x10067620`: picture rect y 0x26..0xdc, listbox y 0x38..0xdc, the name label at y 0xf6), so no SIMUI layout change
and no fallback to heading rows. An empty class has no tab (the builder would write its "no items" text, string 0x77).
The filter is kept between openings in one session.

Switch: `SC3RESIZE_LMSEL=0` / `sc3resize.ini [buildings] lmsel=0`: neither site is written (read back with Frida:
`e8 19 03 00 00` and the stock slot), the window is pixel-identical to the stock list.

## 7. Cost

First opening: file index 46..63 ms (107,531 index records of 127 containers: Res\Occupant, Res\Sprites, PlugIn\**),
then 112 landmarks measured in 307..366 ms (read + QFS decode 143..165, footprint 77..83). Cached for the session after
that. With `SC3RESIZE_LMSEL_LOG=1` (a line per landmark and per row) the first opening takes about 0.6 s.

## 8. Open

- Rewards list with the same tabs: not asked (round 2 is greyed rewards).
- A netmod overlay copy of a landmark exemplar or sprite (`mods\netmod\overlay`) is not read by the index: no
  package ships one today [UNCERTAIN whether one ever will].

## 9. Lots above 5x5 (lmbig, round 2026-12-01 round 2)

A landmark on a lot above 5x5 keeps a 5x5 core in prop 0x66 and its true lot in prop 0x5A3C0066 (LOT_SHAPES 13). The lot
side n of the measure (`lms_rise`, `lms_footprint`, lmvolume.py) is the longer side of 0x5A3C0066 when the exemplar has it,
else of prop 0x66, at run time and offline alike. Measured in game (`SC3RESIZE_LMSEL_LOG=1`, dev\lmbig\tree): an imported
12x12 hall volume 37409 class 5, a 6x9 hall 48150 class 5, an 8x8 hall 24977 class 4. The window's picture box shows the
12x12 whole (`verify/lmbig/owner_shots/08b`).
