# RESULTS - netnames (2026-12-06): road-mod piece names in the game's language

## Where the names come from

Each package manifest names a piece `{"*": "<English>", "ENGLISH": "<Spanish>"}`. `netpack.py` (`_names`, `merge`) writes
one `SC3StringsNetpack.IXF` per text folder of the install (`Res\Text\ENGLISH`, `English-UK`, `FRENCH`, `GERMAN`, `ITALIAN`,
`DUTCH`, `SWEDISH`) into the overlay, keyed {0x2026960B, 0xA1096A4F, <piece id>}. The folder `ENGLISH` holds Spanish on a
Spanish install and English on a US one (2026-11-17), so it gets the English text and, for packages with `"lang_twin": true`,
a Spanish twin at `overlay\langtwin\es\...` that sc3netmod serves when the folder's Preferences title says Spanish.

## What was missing (measured on the staged overlay, 1,841 names)

- Spanish: 539 of 1,841 names were English in the Spanish twin. Their manifests have no `"ENGLISH"` key (the one-way avenue
  rail, power line, highway crossings, under-a-highway and slope pieces, the one-way corner), or carry the English text under
  `"ENGLISH"` (`diagonal_boulevard`: "Diagonal boulevard", 134 names), or the package lacked `lang_twin` (`highway_core`,
  `highway_dd_cloverleaf`, `highway_diagonal_cloverleaf`: "Highway interchange (ramp)" ..., about 260 names).
- fr / de / it / nl / sv: 1,815 of 1,841 names equal to the English text. No manifest gives those languages a name, and
  `_names` fell back to `"*"`.

## The fix

- New `re/tools/netmod/netnames.py`: 55 rows English -> es fr de it nl sv, road words from the game's own text
  (`SC3StringsBuildings.IXF` 0x2bc4 Avenue, 0x1d Road, 0x3afb Highway, 0x3b0f Highway Interchange). Qualifiers are machine
  translation, marked as such in the module, like the other de/fr/it/nl/sv tables. `py re/tools/netmod/netnames.py check`.
- `netpack._names`: a language the manifest does not give takes `netnames.tr()` of the `"*"` text (the Spanish twin of
  `ENGLISH` too). A key the manifest gives wins. A text with no row stays as written (BAT slot ids, example packs).
- `diagbv.py` and `examples/diagonal_boulevard/manifest.json`: dropped `"ENGLISH": "Diagonal boulevard"`.
- `lang_twin: true` added to `highway_core`, `highway_dd_cloverleaf`, `highway_diagonal_cloverleaf`.
- Needs a rebuild of the release overlay (`netpack.py install` / `remanifest` over the packages): the art of the packages is
  not in a worktree, so this round regenerated only the name containers of its test tree from the manifests.

## Checks

- `sc3lang.py check`: 0 missing in all 7 tables (no mod text changed). `netnames.py check`: 55 rows, 0 problems, cp1252.
  `netpack.py selftest --stock <tree>`: ok.
- Every manifest variant name through `_names` for the 7 folders, example and test packs aside: no name left English in
  fr/de/it/nl/sv except Avenue/Boulevard in French (same word) and ids outside the table.
- In game (dev\netnames tree, `verify\showcase\showcase_built.sc3` copy, query window, sc3mp left out of `SC3MODS_LIST`
  so no firewall prompt, game PIDs 16164 (killed), 12180 (es), 12252 (en), all stopped by PID):

| cell | Spanish game (twin served, log `langtwin: ... served in es`) | English game (`SC3MODS_LANG=en`) | pictures |
|---|---|---|---|
| (173,68) diagonal boulevard | "Bulevar diagonal" (was "Diagonal boulevard") | "Diagonal boulevard" | 01, 04 |
| (44,177) dd cloverleaf | "Nudo de autopista" (was "Highway interchange (diagonal cloverleaf)") | "Highway interchange (diagonal cloverleaf)" | 02, 05 |
| (180,138) one-way avenue | "Avenida (un sentido)" | "Avenue (one way)" | 03, 06 |
| (103,87) boulevard | "Bulevar" | | 00 |

  Pictures: `MAIN\verify\netnames\owner_shots\00..06*.jpg` (1400 px JPEG, local, not committed).
- Not run in game: French, German, Italian, Dutch, Swedish (file-level only: the regenerated FRENCH/GERMAN containers read
  back with the table's text), and the one-way avenue rail / power / highway crossing cells (not located in the showcase).

## Piece names (es / fr; de it nl sv are in netnames.py)

| English | es | fr |
|---|---|---|
| Avenue | Avenida | Avenue |
| Avenue (one way) | Avenida (un sentido) | Avenue (sens unique) |
| Avenue (two way) | Avenida (doble sentido) | Avenue (double sens) |
| Avenue (one way), slope | Avenida (un sentido), pendiente | Avenue (sens unique), pente |
| Avenue (one way), rail crossing | Avenida (un sentido), paso a nivel | Avenue (sens unique), passage à niveau |
| Avenue (one way), power line crossing | Avenida (un sentido), cruce de línea eléctrica | Avenue (sens unique), croisement de ligne électrique |
| Avenue (one way), highway crossing | Avenida (un sentido), cruce de autopista | Avenue (sens unique), croisement d'autoroute |
| Avenue (one way), under a highway | Avenida (un sentido) bajo autopista | Avenue (sens unique) sous une autoroute |
| Avenue (one way), under a highway T | Avenida (un sentido) bajo autopista | Avenue (sens unique) sous une autoroute |
| Avenue corner (one way) | Esquina de avenida (un sentido) | Angle d'avenue (sens unique) |
| Avenue corner junction | Esquina de avenida | Angle d'avenue |
| Avenue crossing | Cruce de avenidas | Croisement d'avenues |
| Avenue junction | Cruce de avenida | Carrefour d'avenue |
| Avenue merge | Avenida a calle | Avenue vers rue |
| Avenue ramp junction | Cruce de avenida con rampa | Carrefour d'avenue avec bretelle |
| Avenue end | Fin de avenida | Fin d'avenue |
| Avenue, crossing | Avenida, cruce | Avenue, croisement |
| Boulevard | Bulevar | Boulevard |
| Boulevard (one way), slope | Bulevar (un sentido), pendiente | Boulevard (sens unique), pente |
| Boulevard, slope | Bulevar, pendiente | Boulevard, pente |
| Boulevard crossing | Cruce de bulevar | Croisement de boulevard |
| Boulevard junction | Cruce de bulevar | Carrefour de boulevard |
| Boulevard to avenue junction | Cruce de bulevar a avenida | Carrefour de boulevard vers avenue |
| Boulevard, crossing | Bulevar, cruce | Boulevard, croisement |
| Diagonal avenue | Avenida diagonal | Avenue diagonale |
| Diagonal avenue (two way) | Avenida diagonal (doble sentido) | Avenue diagonale (double sens) |
| Diagonal avenue bend | Curva de avenida diagonal | Virage d'avenue diagonale |
| Diagonal avenue boulevard bend | Curva de avenida a bulevar | Virage d'avenue vers boulevard |
| Diagonal avenue boulevard junction | Cruce de avenida y bulevar | Carrefour d'avenue et boulevard |
| Diagonal avenue corner | Esquina de avenidas | Angle d'avenues |
| Diagonal avenue crossing | Cruce de avenidas | Croisement d'avenues |
| Diagonal avenue junction | Cruce de avenida diagonal | Carrefour d'avenue diagonale |
| Diagonal avenue level crossing | Paso a nivel de avenida diagonal | Passage à niveau d'avenue diagonale |
| Diagonal avenue merge | Fin de avenida diagonal | Fin d'avenue diagonale |
| Diagonal avenue ramp joint | Unión de rampa en avenida diagonal | Raccord de bretelle d'avenue diagonale |
| Diagonal avenue underpass | Paso inferior de avenida diagonal | Passage inférieur d'avenue diagonale |
| Diagonal boulevard | Bulevar diagonal | Boulevard diagonal |
| Diagonal boulevard avenue bend | Curva de bulevar diagonal | Virage de boulevard diagonal |
| Diagonal boulevard bend | Curva de bulevar diagonal | Virage de boulevard diagonal |
| Diagonal boulevard boulevard bend | Curva de bulevar diagonal a bulevar | Virage de boulevard diagonal vers boulevard |
| Diagonal boulevard boulevard junction | Cruce de bulevar diagonal y bulevar | Carrefour de boulevard diagonal et boulevard |
| Diagonal boulevard junction | Cruce de bulevar diagonal | Carrefour de boulevard diagonal |
| Diagonal boulevard level crossing | Paso a nivel de bulevar diagonal | Passage à niveau de boulevard diagonal |
| Diagonal boulevard underpass | Paso inferior de bulevar diagonal | Passage inférieur de boulevard diagonal |
| Roundabout | Rotonda | Rond-point |
| Roundabout (NxN) | Rotonda grande | Grand rond-point |
| Roundabout (closed side) | Rotonda (lado cerrado) | Rond-point (côté fermé) |
| Road End (downhill) | Fin de Carretera (cuesta abajo) | Fin de route (descente) |
| Road End (uphill) | Fin de Carretera (cuesta arriba) | Fin de route (montée) |
| Road Ends (slope) | Fin de Carretera (pendiente) | Fin de route (pente) |
| Highway S-curve | Autopista | Autoroute |
| Highway T over a road | Cruce de autopista sobre calle | Autoroute au-dessus d'une route |
| Highway to avenue | Incorporación autopista | Raccordement autoroute |
| Highway ramp down | Autopista, rampa de descenso | Autoroute, bretelle de descente |
| Highway interchange | Nudo de autopista | Echangeur autoroutier |
