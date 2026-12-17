# Tree styles: how the game picks tree art, and the mix (treemix, 2026-12-17)

Request: Simtropolis NicoMT 12-12, "the ability to mix tree styles, much like you can already do with building styles".
Code: `re/harness/src/sc3netmod_treemix.c` (TREEMIX), `sc3resize_stylepick.c` (TREEBOX), `sc3mp_cmd.c` / `sc3mp_session.c`,
`re/tools/netmod/netpack_florasets.py` + `treemix_build.py` (package `tree_mix`). Results: `verify/treemix/RESULTS.md`.

## 1. Stock: one tree style per city

The city scheme is (landscape, flora set, building set) [CONFIRMED @ SIMINIT 0x10006589]. The flora set is the tree
style and has nothing to do with the building set or the terrain:

| flora set | folder | art |
|---|---|---|
| `00000000` | none, `Res\Sprites\00000009_Landscape.DAT` (sprite group 9) | the base trees (palms) |
| `39edf62b` | `Res\Sprites\FloraSets\39edf62b\Flora_North West.dat` | conifers |
| `79ef435a` | `...\79ef435a\Flora_Jungle.dat` | jungle |
| `c55a6d62` | `...\c55a6d62\Flora_Desert.dat` | desert |
| `c55a6d84` | `...\c55a6d84\BlackForest.dat` | broadleaf + conifer |

New City and City Properties show one icon per set in the "Trees" row: children `E558C351 + landscapes + i` =
`GetFloraSetIds()[i]` (scheme vt+0x54, vector at scheme +0x38, stride 32) [CONFIRMED @ SIMUI 0x1005da98, 0x1005dfe5].
On this install the order is base, Desert, Black Forest, Jungle, North West (`verify/treemix` log: boxes 0E -> styles 1C).

- A tree is a flora occupant `{type 0xFFD30C03, group 0x80F48961, id}`, 29 ids in `Res\Occupant\OccupantAttribs.IXF`:
  6..12, 7000..7006, 7040..7046, 7052..7057, 9200, 9201. Each set DAT carries 27 of them (not 7054 / 7055) at the same
  keys, differing from the stock record in prop 0x67 (frame table: `{0x6300, set group + 1, n}`), prop 0x6d (name key)
  and for some prop 0x66 / 0x64 / 0x6e. Frame tables and pixels of each set use groups no other container uses
  (`0x257C90E7` NW, `0x556105FA` Jungle, `0x4562073E` Desert, `0x45576AE7` Black Forest). [CONFIRMED, offline read]
- SetCityScheme with a new flora set: old set unregistered (`0x10006b7d`), new set DATs registered FRONT
  (`0x100068a7`, `Res\Sprites\FloraSets\%08lX\`, type 0x55a65b5), then every live occupant of those keys re-Init
  (`0x10006f69`): all trees of the city change at once. [CONFIRMED @ 0x10006589]
- SIMGEOM `cSC3FloraLayer` (vtable `0x10029abc`, Linux names from `libSimGeom.so`):

| slot | RVA | Linux name | what |
|---|---|---|---|
| +0x1c | `0x1000bc49` | Init(city, segment) | load: one byte per cell from section `{0x406b1196, 0x80ab8ab0}`, CreateOccupant(byte >> 4, byte & 15) per non-zero cell, x outer, z inner |
| +0x28 | `0x1000beec` | Save(city, segment) | GetOccupants(&it, NULL, cSC3OccTestFlora) -> byte per cell = SubTypeInfo (type << 4 \| density) |
| +0x48 | `0x1000c882` | CreateOccupant(int type, int density, iid, out) | id = ushort table `0x100303c8` [type 0..4][density 0..9][RandomUint32Uniform(2)] (100 entries, count `0x100303c4`), then vt+0x50 |
| +0x50 | `0x1000c767` | CreateOccupant(key, iid, out) | new cSC3Flora, Init(key) |
| +0x58 | `0x1000c4a7` | PlaceFlora(coord) | the tree tool: cost, IncreaseFlora |
| +0x60 / +0x64 | `0x1000c181` / `0x1000c1c0` | IncreaseFlora / DecreaseFlora | density +1 (max 6) / -1 (min 2) through vt+0x6c |
| +0x6c | `0x1000c250` | SetFloraDensity(coord, density) | removes the cell's tree, SelectFloraType (`0x1000c4f5`) when there was none, CreateOccupant(type, density) |

- `cSC3Flora::Init(key)` `0x1000c93e` (occupant-interface thunk `0x1000ccfe`, vtable `0x10029bcc` + 0x18): looks the id
  up in the same table (first match) and packs density at +0x10 bits 16..19, type at bits 20..23. An id outside the
  table gets neither. [CONFIRMED]
- No tree id is saved: a reload re-draws every tree from (type, density).

## 2. The mix

- Package `tree_mix` (netpack key `flora_sets`): per style, the 29 tree exemplars re-keyed at `id + 100000 x (style + 1)`
  (style order base, NW, Jungle, Desert, Black Forest), the set's record where it has one, else the stock one; frame
  tables into CSAttrib_Korea.IXF, pixels into `Res\Sprites\<group>_netpack_flora.DAT`.
- sc3netmod TREEMIX (needs STYLEPICK): the boxes are the city's tree styles. A new tree (SetFloraDensity on a cell with no
  tree) takes `ticked[hash(x, z) % n]`, the skin's style as the stock id, another style as its copy id (CreateOccupant(key)
  swap). A re-created tree keeps its style. Init decodes a copy id as its base id. No RNG draw: same on every PC.
- City Properties passes the current flora skin to SetCityScheme: no re-skin, standing trees keep their look. The dialog
  shows the picked icon (scheme vt+0x48 answered from the dialog's ctor range). None ticked = the picked icon's style.
- Save record `{0x0525A6B9, 0x4525A6E2, 0x54524545}`: `0x314D5254` "TRM1", version 1, has-pick, picked flora set,
  key count, the ticked flora set ids, tree count, then 4 bits per tree (0 stock id, 1 + style) packed 8 per DWORD, in
  the loader's order. The load hands them to the loader's CreateOccupant calls in order and logs a count mismatch.
  Without the record a city loads stock and ticks only its own style. The stock game never asks for this key.
- sc3mp: the City Properties record gains `'T', u8 count (0xFF none), u32 flora set ids` after the style keys; join
  manifest line `env SC3NETMOD_TREEMIX_ACTIVE=0|1`.
- Off: `SC3NETMOD_TREEMIX=0` (stock trees, City Properties re-skins again), `SC3RESIZE_TREEBOX=0` (no boxes).

## 3. Exports

sc3netmod.dll (cdecl, game UI thread): `sc3netmod_trees_dialog(newcity, ids, cap, *ticked)`, `sc3netmod_trees_pending(ids, n)`,
`sc3netmod_trees_take_pending_keys(keys, cap)`, `sc3netmod_trees_icon_base()`, `sc3netmod_trees_active()`,
`sc3_trees_get(ticked, cap, *picked)`.
