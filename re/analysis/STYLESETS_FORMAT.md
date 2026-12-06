# Building styles: save record, style files, exports (stylesets, 2026-12-06)

What the sc3mods building styles store and how another mod can read or set them. Code: `re/harness/src/
sc3netmod_stylesets.c`, `sc3netmod_stylepick.c` (state, filter, save), `sc3resize_stylepick.c` (dialog boxes),
`sc3resize_stylesets.c` (Styles window). Results: `verify/stylesets/RESULTS.md`.

## 1. What a city's style set is

A city ticks any combination of styles. A style is named by a 32-bit key:

| style | key |
|---|---|
| North American (the game's base buildings) | `0x53534E41` ("ANSS" little end first) |
| European set `e523f3fb` (style_mix copies `id + 400000`) | `0x53534555` |
| Asian set `6523f3d5` (style_mix copies `id + 1500000`) | `0x53534153` |
| an added style | its ini's `Id=`, else FNV-1a 32 of the lower-case file name (`brick_lane.ini`) |

At run time sc3netmod keeps a 32-bit mask: bit 0 NA, bit 1 EU, bit 2 Asia, bit 3 + i the i-th added style in file
name order. The mask is local; the save and the exports use keys.

## 2. The save record

One record next to the game's own scheme record `{0x0525A6B9, 0x4525A6E2, 1}` (building set, flora, landscape):

```
key   {type 0x0525A6B9, group 0x4525A6E2, instance 0x5354594C}
data  DWORD values, written with the game's stream (vt+0x88 per DWORD)
  v[0]  0x53505031   magic ("1PPS")
  v[1]  the picked style (building set id: 0, 0xE523F3FB, 0x6523F3D5)
  v[2]  mode: 0 picked style only, 1 all three, 2 NA+EU, 3 NA+Asia, 4 EU+Asia, 5 boxes (any other set)
        (stylepick 2026-11-21 wrote 0/1, stylepairs 2026-12-02 0..4; a build before stylesets reads 5 as 1)
  v[3]  0x32455353   "SSE2": the stylesets block follows (written by every build since 2026-12-06)
  v[4]  stock boxes: 1 NA, 2 EU, 4 Asia
  v[5]  count N (0..32)
  v[6 .. 6+N-1]  the ticked added styles' keys, including keys of styles not installed on the PC that saved it
```

Readers: a build that knows only v[0..2] reads the first three and stops. A city with no record (every save before
2026-11-21, a stock game's) loads as mode 1 with every added style ticked. The stock game never asks for this key.

## 3. A style file

One UTF-8 ini per style in `<game>\mods\styles\<name>.ini` (files starting with `_` are not styles). sc3netmod reads
them at game start (up to 29). `_defaults.ini [Defaults]` holds the Styles window's "ticked for new cities" choice
(`NA=`, `EU=`, `AS=`, `<key hex>=` 1 / 0), which beats a style's `Default=`.

```
[Style]
Name=Brick Lane
Name.es=Calle de ladrillo          es en de fr it nl sv: shown when the mods run in that language
Icon=brick_lane.bmp                optional, 32x32 24-bit BMP next to the ini (Styles window)
Default=1                          ticked for new cities
Id=0x20DA6061                      optional (see 1); keep it stable, cities save it
Author=...
Description=...
Description.es=...                 as Name.<lang> (the Styles window wraps it on two lines)
Source=stylepack                   stylepack = a package style, editor = made in the game's Styles window

[Residential]                      every value is an id list: 38000-38005, 36001
Ids=38000-38005
[Commercial]
Ids=38006-38008
[Industrial]  [Other]              more growables
[Civic]  [Rewards]                 civic / reward looks the style lists
```

Ids are building occupant instances `{0x207EDC0E, 0x57E, id}` of buildings already installed (bldimport 38000..,
bat_growables 37000.., netpack growables, stock ids). A style does not install art. Writer: `re/tools/styles/
stylepack.py` (`from-bldimport <folder>`: one style per `models.json` "style" name; `ids --name ... --res ...`).

## 4. What grows

Per BUILDFAM family, after the game parses it (SIMGEOM `0x10001250`, filter at the call `0x10001170`):

- stock looks (base ids, the style_mix copies, BAT Slots 36100..36121, which draw a stock building until used)
  follow the three stock boxes;
- a building listed in an added style grows while one of its styles is ticked (a stock look listed in a style: its
  stock box or the style);
- an added building in no style always grows (as before styles existed);
- no stock box ticked: where a ticked added style has a member the stock looks are left out, elsewhere they grow as
  the North American look;
- never left empty, and never without a filler lot: the residential rules register a family only when it holds both a
  building and a filler (attrib flag `0x100`) [CONFIRMED @ SIMRCI `0x100274bb`, `0x1002766f`], so fillers stay.

## 5. Exports (sc3netmod.dll, cdecl, game UI thread)

```c
int sc3_styles_list(DWORD *keys, int cap);                        /* installed styles' keys, stock first; returns the count */
int sc3_styles_get(DWORD *stock_mask, DWORD *keys, int cap);      /* the city's boxes; returns the number of added keys, -1 = off */
int sc3_styles_set(DWORD stock_mask, const DWORD *keys, int n);   /* set them now (no re-skin); returns keys not installed, -1 = off */
```

`sc3_styles_set` is what City Properties' OK does: the families are re-read when a city is loaded, the next save
writes the record. In a multiplayer session use the dialog (the session records City Properties with the keys and
applies it on every PC); a direct call is local only.

The window: `int sc3_styles_open(void)` / `int sc3_styles_available(void)` in sc3resize.dll.

## 6. Other mods' records

The SC3KU Regular edition's `SC3KUNativeStyleOptions.dll` (v2026.12.03) saves its own record of the three sets. No
source is published for it; read from its binary (`stage/sc3ku_dl/v2026.12.03`, payload `2346822B...`, image base
0x10000000):

```
key   {0x0525A6B9, 0x4525A6E2, 0x53544D32}     (.rdata 0x10059788; built at 0x10001def / 0x100022b9)
data  v[0] 0x4D534B31 magic ("1KSM"), v[1] 1 version, v[2] mask: 1 NA, 2 EU, 4 Asia  (save 0x1000224e..0x10002455)
```

On load, a city that has that record and no stylepick record starts from its mask (every added style ticked, as an
old save), log `stylesets: load: SC3KU style record ...`. sc3netmod never writes that record; the next save writes ours.
