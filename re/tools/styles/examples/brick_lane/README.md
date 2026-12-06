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

No industrial building on purpose: a city that ticks only Brick Lane keeps growing the game's industrial buildings (a
family is never emptied), measured in `verify/stylesets/RESULTS.md`.
