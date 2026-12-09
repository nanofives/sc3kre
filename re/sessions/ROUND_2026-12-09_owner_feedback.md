# Round 2026-12-09: owner feedback on sc3mods-2026-12-08b

Orchestrator: "SC3 round 12-06 ..." conversation. Rules: re/sessions/CHILD_PROTOCOL.md. Workspaces from main
(`dev\<name>\{wt,tree,inst}`). Latest release: sc3mods-2026-12-08b (GitHub + LAN). No release in this round until the
owner asks: each stream ends merge-ready with results and pictures.

Rules for every stream: NO-GUESSING (RVAs, CodeView names first), windowed game, posted input or Frida only, never the
real mouse / keyboard / foreground, test slot, harness claim, kill only PIDs you started, max 2 games per stream, delete
BMP dumps, no git add / commit, never run `sc3dev.ps1 prune`. A change in a shared source goes in its own block with an
off switch. Text in all 7 language tables (`sc3lang.py check` = 0 missing). Works with the mod off, on old saves, on a
1024 map; say what a multiplayer session does with it. STATUS `re/sessions/STATUS_<name>.md` (skeleton first), results
`verify/<name>/RESULTS.md`, pictures JPEG ~1400 px in `verify/<name>/owner_shots/` (never committed).

Owner, 2026-12-09, verbatim (Spanish):
1. "intenté forzar tunel en berlin en una zona plana donde hay arboles y siempre tira error"
2. "la UI de forzar tunel o puente en las vias se ve más chica (no escaló)"
3. "si existe espacio en la UI el panel flotante habría que ubicarlo a la izquierda de la barra inferior, si no hay
   espacio porque la ventana es angosta entonces que sea un panel flotante con una cruz y una parte superior más grande
   para poder arrastrarlo"
4. "luego de hacer un camino forzar puente y forzar túnel deberían destildarse"
5. "corregir la lógica para pasar caminos debajo de un puente"
6. "si al construir un puente la longitud permite varios tipos que al elegir si o no el panel muestre que tipo de
   puentes hay disponibles"
7. "en berlin está esta intersección T pequeña incompleta [picture: verify/round1209/owner_berlin_T.png] podemos
   arreglarla?"

| stream | items | what |
|---|---|---|
| roadpanel2 | 2, 3, 4 | Roads panel: same scale as the rest of the HUD for the Rail tool too; docked left of the bottom bar when it fits, else a floating window with a close X and a taller title bar to drag; Force tunnel / Force bridge untick after each successful build |
| ftberlin | 1 | Force tunnel refused on flat ground with trees in Berlin: cause and fix |
| underbridge2 | 5 | road / rail under a bridge deck: every case that stops at the deck today (stone decorated decks, ends 2+ levels apart, others found) |
| bridgepick | 6 | bridge type choice when the span fits several families |
| berlint | 7 | the incomplete small T junction in Berlin |

## Part 2 (owner, 2026-12-09 evening): fix all open items, no release yet

Merged before part 2: roadpanel2, ftberlin, berlint, bridgepick, underbridge2, bridgeprice, roadpanel3 (panel embedded in
the bar), toolpanel (building context: Girar, looks, Aspectos, Detalles). Owner: "Todavía no" for the release.

| stream | what |
|---|---|
| tunhl | Road highlight colour left on the tunnel cells after a forced avenue / boulevard (multi-row only) until reload |
| bpfps | The "Puente" chooser window: city redraws at 2-6 fps while it is open (stock question about 10) |
| mpforce | Multiplayer: Force tunnel / Force bridge (incl. across water, FBWATER) replay in a session; Ctrl+Z on an avenue / boulevard undoes the whole drag, not one row |
| eu1024 | Europolis 1024: most forced bridges refused because of the water pipes under the approaches |
| garbgraph | Garbage graph: the "Recycled" line shows garbage burnt for power, not recycled garbage |
| pendtests | Tests never run: boulevard with the chooser and the price, undo of a picked bridge, optional looks from extras installed, crossings under bridges on a 1024 map, the Mover and non-square plops with the tool panel |
