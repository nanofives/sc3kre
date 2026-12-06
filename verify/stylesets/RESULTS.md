# stylesets: style checkboxes, styles as data, Styles window (round 2026-12-06)

Owner: "on game start there should be a checkbox for the styles i want to add in the game" and "be able to add new styles
in the game other than the 3 defaults". Workspace `dev/stylesets` (branch `child/stylesets`).

## Part 1: one checkbox per style (done, checked in game)

New City and City Properties (same dialog class) show one checkbox under each of the three Buildings icons, the icon is
its label. Added styles (part 2) get a labelled box on the row below. Any combination, saved per city.

### How it works

| Piece | What it does |
|---|---|
| sc3netmod `sc3netmod_stylesets.c` (new, included by `sc3netmod_stylepick.c`) | The city's style set is a 32-bit mask: bit 0 North American, bit 1 European, bit 2 Asian, bit 3+i added style i. Loads the added styles (part 2). Exports for the dialog, the Styles window and sc3mp. Switch `SC3NETMOD_STYLESETS=0` = no added style loaded. |
| `sc3netmod_stylepick.c` | The family filter takes the mask instead of the 5 modes (rule below). SetCityScheme: City Properties / New City take the dialog's mask; a New City opened without our row takes the Styles window defaults; a load takes the saved mask. |
| Save record | Same record `{0x0525A6B9, 0x4525A6E2, 0x5354594C}`. The first three values are what every build since 2026-11-21 reads (magic, set, mode): mode 0..4 when the boxes equal an old mode, else 5, which an older build reads as "all three". Then a v2 block: `SSE2`, the stock boxes, a count and the added styles' keys. A key this PC lacks is kept and written back on the next save. |
| sc3resize `sc3resize_stylepick.c` | The radio row becomes the box row (`spx_add_boxes`). Icon positions are read from the dialog's children (ids `E558C35B..5D`, local `[249 205 296 249]` .. `[347 205 394 249]`), boxes at local y 256, added styles at y 273 from x 245, as many as fit before the panel edge. OK reads the boxes (`0x8810` vt+0x38) and calls `sc3netmod_styles_pending_mask` before the dialog's SetCityScheme. Dialog mode from the dialog object (`+0xec`, SIMUI ctor `0x1005b6f4`): 0 City Properties shows the city's boxes, 1..3 New City shows the defaults. `SC3RESIZE_SPCHECK=0` = the stylepairs radio row. |
| sc3mp `sc3mp_cmd.c` | The City Properties record carries the boxes as keys (u8 count + u32 keys after the mix byte, stock styles have fixed keys). The apply maps keys back to boxes on each PC. Test line `scheme cur boxes <hex>`; `props` prints `boxes`. |
| sc3mp `sc3mp_session.c` | The join manifest gets one `style <file>=<key> <id hash> <name>` line per added style. A guest whose styles differ is refused and the reason names the style (`yhost` / `yyou` / `ydiff`, 3 new texts). `SC3MP_STYLECHECK=0` leaves them out. |

Growth rule (`sp_filter`), per BUILDFAM family after the stock parse:
- Stock looks (base ids, the style_mix copies) follow the three stock boxes with the stylepairs rule per building.
- A building listed in an added style grows only while one of its styles is ticked. A stock look listed in an added
  style grows when its stock box or the added style is ticked.
- A building in no added style: a stock look follows the stock boxes, an added building (bldimport, bat_growables,
  netpack growables) always grows, as before.
- No stock box ticked: in a family where a ticked added style has a member, the stock looks are left out; elsewhere they
  grow as the North American look (the fallback the single-style rule already had). A family is never emptied.
- Old saves (no v2 block) load with their stock mode and every added style ticked: an added building grew in them before.

### Checks (dev/stylesets tree, windowed, posted input only)

| Check | Result |
|---|---|
| City Properties, Sacramento | 3 boxes under the icons, the added test style "Prueba ranuras" below (`p1_city_properties_untick.jpg`). Untick European + the test style, OK: log `SPMIX> OK: boxes 00000005 (opened with 0000000F)`, `SetCityScheme from City Properties ... boxes 00000005 = NA+Asia`, families re-read, no re-skin. |
| Save | sc3autosave: `stylepick: save: ... boxes 0000000D = NA+Asia+Slot test ... written`. `styleset_count.py` on the file: `mode 5 (boxes)`, `boxes: stock NA+Asia; added 64379a9e (Slot test)`. |
| Load | `SS boxes D.sc3` in a new game: `load: the city has a saved style with boxes (stylesets)`, `boxes 0000000D`; the dialog opens with those boxes (`p1_city_properties_boxes_loaded.jpg`). |
| Old save | Sacramento without the record: `boxes 00000007 = NA+EU+Asia` + every added style (log `0000000F` with the test style installed). |
| New City | From the running city (File > New City > No): the boxes show the defaults (`mask 00000007`, the test style has `Default=0`) (`p1_new_city_defaults.jpg`). Untick North American, tick the test style, OK: `boxes 0000000E`, `SetCityScheme from New City ... skin 00000000 -> E523F3FB ... boxes 0000000E = EU+Asia+Slot test`; the terrain editor opens (`p1_new_city_ticked.jpg`). |
| Mods off | `sc3dev run -Stock` loads `SS boxes D.sc3` (v2 record): no fault, the city runs (`p1_mods_off_load_v2_save_hud.jpg`, HUD crop). |
| Multiplayer, boxes | `re/tools/sc3mp/mpstyles_test.py boxes` (Frankfurt, host + guest, SC3MODS_LOCKSTEP=1): host `scheme cur boxes D` -> recorded `3 style box key(s)`, applied on both `3 key(s) -> mask 0000000D`, `props` boxes `0000000D` in both games. PASS (`mp/boxes.log`). |
| Multiplayer, missing style | `mpstyles_test.py mismatch`: guest without the added style refused, B's text "The host refused: building style slot_test.ini: the host has it installed, you do not; switch SC3NETMOD_STYLESETS: yours is 0, the host does not set it", host log `MISMATCH> yhost slot_test.ini`. PASS (`mp/mismatch.log`). |

### Limits measured

- Dialog: the added styles take the row under the stock boxes, x 245 .. 625 (local) at 800x600, about 22 + 7 px per
  character each, so 3 to 5 names. A style that does not fit keeps its bit (New City: its default, City Properties: the
  city's value) and is listed in the Styles window (part 3). Log `row full: the rest keep their bit`.
- Runtime: 29 added styles (32-bit mask). `### stylesets: more than 29 styles` past that.

### Owner calls (defaults built)

- The three icons keep their stock meaning (the skin of a New City, SPNEWSKIN), the boxes decide what grows.
- No box ticked on OK = the picked icon's style.
- An old save ticks every added style (what grew in it before).

## Part 2: styles as data, worked example (done, checked in game)

### Format and tools

- A style = one UTF-8 ini in `<game>\mods\styles\<name>.ini`: `[Style]` Name / Name.<lang> / Icon / Default / Id /
  Author / Description / Source, then `[Residential] [Commercial] [Industrial] [Other] [Civic] [Rewards]` id lists.
  Full spec and the save record: `re/analysis/STYLESETS_FORMAT.md` (public note).
- sc3netmod reads them at start (`sc3netmod_stylesets.c`), up to 29, in file name order; a BUILDFAM scan counts what
  each lists and what is not installed. Log line per style, e.g.
  `stylesets: style 3 brick_lane.ini "Brick Lane" key 20DA6061: R 6 C 3 I 0 ... 9 in families, 0 not installed`.
- `re/tools/styles/stylepack.py`: `from-bldimport <folder>` writes one style per `models.json` "style" name (the field
  was already in the classifier format, unused until now), `ids`, `list`, `remove`. Icon = 32x32 BMP from the first
  model's render. Never overwrites a style made in the game (`Source=editor`).

### Worked example "Brick Lane" (art we may ship)

`re/tools/styles/examples/brick_lane/`: `make_models.py` writes 9 models from code (boxes, gable roofs, windows, trees:
no game art), `style.json` the 7 names. Built with bldimport into ids 38000..38008 and grouped by stylepack.
6 residential (3100 x2, 3300, 3500, 3700 2x2, 3900 2x2), 3 commercial (5100, 5500, 5700 2x2), **no industrial**.

### Growth per ticked set (Sacramento, speed 4, churn anarchy 5000 for R/C/I, autosave every 120 s)

`re/tools/netmod/styleset_count.py <before> <after> --by-class` ("new" = not on that cell with that key before).

| Boxes | Interval | Brick Lane | European | Asian | stock NA look | notes |
|---|---|---|---|---|---|---|
| Brick Lane only | 0 -> 1 | 1,532 (all R) | 0 | 0 | 3,652 R (fillers + 4100) / 319 C / 1,812 I | |
| Brick Lane only | 1 -> 2 | 1,467 (all R) | 0 | 0 | 3,461 R / 298 C / 1,504 I | |
| NA + Brick Lane | 0 -> 1 | 125 (22 R, 103 C) | 0 | 0 | 3,044 | |
| NA + Brick Lane | 1 -> 2 | 180 (104 R, 76 C) | 0 | 0 | 4,365 | |
| NA + EU + Asia (Brick off) | 0 -> 1 | 0 | 2,603 | 2,251 | 4,637 | save writes mode 1 (old builds read it) |
| NA + EU + Asia (Brick off) | 1 -> 2 | 0 | 2,349 | 1,932 | 4,365 | |

"A family is never emptied", with numbers (Brick Lane only, interval 1 -> 2, per lot class):

| Class | Brick Lane | stock building | stock filler lot |
|---|---|---|---|
| 3100 res light low | 199 | 0 | 384 |
| 3300 res light mid | 1,076 | 0 | 2,525 |
| 3500 res light high | 72 | 0 | 96 |
| 3700 res medium low | 40 | 0 | 109 |
| 3900 res medium mid | 80 | 0 | 312 |
| 4100 res medium high (no Brick building) | - | 4 | 31 |
| 6100 com medium high (no Brick building) | - | 47 | 251 |
| 8100 / 8300 / 8500 / 8700 / 8900 / 9100 / 9300 industrial (Brick has none) | - | 162 / 32 / 4 / 213 / 24 / 0 / 11 | 216 / 67 / 5 / 503 / 172 / 6 / 89 |

So: in the classes Brick Lane covers, only Brick Lane buildings grow (plus the filler lots); classes it does not cover,
industry included, keep growing the game's North American buildings. No commercial lot of 5100 / 5500 / 5700 was rebuilt
in this run (an earlier run of the same arm grew 201 / 129 Brick commercial in class 5500). `p2_city_only_brick_lane.jpg`.

### Found and fixed on the way: a family needs its filler lots

First run of "Brick Lane only": 0 Brick buildings and almost no residential growth (17 R in 6 min). Cause
[CONFIRMED @ SIMRCI 0x100274bb, 0x1002766f]: the residential rules' AddFamily sorts members into buildings (attrib
flag 0x100 clear) and filler lots (flag set) and registers the family **only when both lists hold one**. The filter had
dropped the stock fillers (Playground ...), so every family Brick Lane covers was rejected. Fix: fillers are never
left out (`sp_filler`, attrib +0xbc), and a family is never left without one. Log line per family:
`stylesets: family LandUse 3100: 41 member(s), 2 in added styles (1 ticked), 7 filler(s), 7 kept`.
Also: BAT Slots (36100..36121) count as stock looks (they draw a stock building until used); before that they grew in
the Brick-only families as "unstyled added buildings".

### Other checks

- Save / load: the v2 record (part 1) holds the added style keys; `styleset_count.py` names them.
- A style missing on the PC that loads a city: the key is kept and written back (`### stylesets: the city ticks N
  style(s) not installed on this PC`), not grown.
- SC3KU (thronekidd) cities: his `SC3KUNativeStyleOptions.dll` record `{0x0525A6B9, 0x4525A6E2, 0x53544D32}` = magic
  0x4D534B31, version 1, mask (read from his v2026.12.03 binary). A save holding only that record (mask 6) loaded as
  `stylesets: load: SC3KU style record ... mask 6 -> boxes 0000000E`. His record is never written.
- Other mods: exports `sc3_styles_list` / `sc3_styles_get` / `sc3_styles_set` on sc3netmod.dll (format note, section 5).

## Part 3: the Styles window and its editor (done, checked in game)

`sc3resize_stylesets.c`, export `int sc3_styles_open(void)` / `int sc3_styles_available(void)` (agreed with menubtn),
switch `SC3RESIZE_STYLESETS=0`. The exe's cGZWinGenDlg (the Multiplayer window's recipe), the game's list box (GZCOM
0x598 / 0x4132242b) and the game's building picture control (GZCOM 0x580 / 0x57f, fed an occupant attrib) as the
catalog window builds them (SIMUI 0x10067620 / 0x10069029).

| Check | Result | Picture |
|---|---|---|
| In a city (root child) | 4 styles, detail with icon, counts, source, "Ticked in new cities", "This city: ..." | `p2_styles_window_city_brick.jpg` |
| At the main menu (child of pMainMenuWin 0x004faa3c) | opens, takes clicks and typing; after Close the first menu click ("Nueva Ciudad") works (capture released) | `p3_styles_at_main_menu.jpg` |
| Duplicate a package style | `mine_273d3eec.ini` written (6 R, 3 C), Source=editor, new Id, styles re-read | |
| Editor, filters | Origin Imported -> 9 Brick buildings with the game's picture of each; zone / class / size filters | `p3_editor_imported_filter.jpg`, `p3_editor_view_stock_picture.jpg` |
| Remove one + Save | file `38000-38001, 38003-38005` + commercial; `styles re-read`, open city's families re-read (~100 ms) | `p3_editor_removed_one.jpg`, `p3_after_save.jpg` |
| Rename (typed "loft" at the main menu) | `Name=loft`, list shows "loft (mio)" | `p3_rename_at_main_menu.jpg` |
| "Ticked in new cities" off for European, Delete loft | `_defaults.ini [Defaults] EU=0`, file deleted; New City from the menu then opened with mask 0000000D (NA + Asia + Brick) | `p3_after_delete_eu_default_off.jpg`, `p3_new_city_uses_defaults.jpg` |
| New style, assembled by filter (English) | New -> editor; Game: European + Residential + class 3100 -> 7 buildings, All shown, Save: 7 European ids written | `p3_editor_new_style_european_low.jpg`, `verify/stylesets/editor_example_mine_8d425c44.ini` |
| English at 200% (SC3RESIZE_HUDSCALE=200, client 1584x1000) | DLGSCALE 1.667x, text fits after shortening the count line | `p3_styles_english_200pct.jpg` |
| Responsiveness | the catalog (506 growables, 157 filler lots left out) builds in under 20 ms; a text window over a city cost 111..251 ms/frame on video surfaces, so opening the window switches sc3perf's live system-memory surfaces on (as sc3mp does for a session): 1.4..3.1 ms/frame with the window open | |

Texts: 82 new keys in all 7 tables, `sc3lang.py check` 0 missing / 0 format mismatches (de / fr / it / nl / sv are
mine, for review).

### Owner calls (defaults built)

- Package styles are read-only in the editor (View, Duplicate); styles made in the game can be renamed / deleted.
- The editor lists zoned buildings (the BUILDFAM growables) by zone / source / lot class (density + wealth) / size. Civic
  looks and rewards listed in a style are kept and counted, not edited in the window (they do not change what grows).
- Changes apply at once (styles re-read, families of an open city re-read); a city keeps its own boxes (City Properties).
- System-memory surfaces stay on after the window opened once (sc3mp may hold the same switch for a session; no shared
  count to turn it off safely).

### Not checked

- Multiplayer: New / Duplicate / Rename / Delete / Save are refused while `sc3mp_session_running()` says a session runs
  ("Styles cannot be edited during a multiplayer session"); built, not run in a session (static only). The join check
  compares styles when a player joins. Final-build rerun of `mpstyles_test.py mismatch boxes`: both PASS
  (`mp/*.log`, 15:02-15:04).
- The window over the SC3KU package's menu changes.
