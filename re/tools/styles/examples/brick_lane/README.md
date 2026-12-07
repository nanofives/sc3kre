# Brick Lane: a worked example of an added building style

Nine zoned buildings (6 residential, 3 commercial, no industry) grouped into one building style, "Brick Lane"
("Calle de ladrillo"). The models are written from code by `make_models.py` (boxes, gable roofs, windows, trees), so
the art is ours to ship: nothing is traced or copied from any game.

| file | class | lot |
|---|---|---|
| brick_cottage_a, brick_cottage_b | 3100 residential light, low wealth | 1x1 |
| brick_terrace | 3300 residential light, mid wealth | 1x1 |
| brick_villa | 3500 residential light, high wealth | 1x1 |
| brick_rows | 3700 residential medium, low wealth | 2x2 |
| brick_flats | 3900 residential medium, mid wealth | 2x2 |
| corner_shop | 5100 commercial light, low wealth | 1x1 |
| brick_bakery | 5500 commercial light, high wealth | 1x1 |
| market_hall | 5700 commercial medium, low wealth | 2x2 |

## Build it into a game folder

```
py -3.12 re/tools/styles/examples/brick_lane/make_models.py <work folder>
py -3.12 re/tools/bldimport/bldimport.py build <work folder> --game <game>
py -3.12 re/tools/styles/stylepack.py from-bldimport <work folder> --game <game> --meta re/tools/styles/examples/brick_lane/style.json
```

The first writes the OBJ models and `models.json` (every entry has `"style": "Brick Lane"`), the second renders and
installs them as growables (ids 38000..38008, kept in `<work folder>\sc3build\ids.json`), the third writes
`<game>\mods\styles\brick_lane.ini` and its 32x32 icon. The game reads the style at the next start: it shows as a box
in New City / City Properties and in the Styles window.

## Names (task bricklane 2026-12-07)

| what | where it is written | read by |
|---|---|---|
| style name + description, 7 languages | `style.json` -> stylepack -> `brick_lane.ini` `Name.<lang>=` / `Description.<lang>=` | sc3netmod STYLESETS: New City / City Properties box label, Styles window |
| 9 building names, 7 languages | `make_models.py` `NAMES` -> `models.json` `"names"` -> bldimport: one record `{0x2026960B, 0xA1096A4F, id}` per `overlay\Apps\Res\Text\<folder>\SC3StringsNetpack.IXF` (DUTCH nl, ENGLISH / English-UK en, FRENCH fr, GERMAN de, ITALIAN it, SWEDISH sv) and the Spanish one in the ENGLISH twin `overlay\langtwin\es\...` | the game (query dialog), the Styles editor list and picture caption |
| the exemplar's own name (prop 0x64) and the BUILDFAM comment | `"name"` (English) | not shown to the player |

## Shipping

`stage_lan_release.py` ships `<game>\mods\styles\<name>.ini` + its icon (not `_defaults.ini`, not styles made in the
Styles window) and the overlay files above; `zip_sync.py` carries both into the release zip. Install into the stage
source with the three commands above, AFTER every netpack install (netpack rewrites the name files).

No industrial building on purpose: a city that ticks only Brick Lane keeps growing the game's industrial buildings (a
family is never emptied), measured in `verify/stylesets/RESULTS.md`.
