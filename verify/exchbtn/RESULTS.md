# exchbtn: the SimCity Exchange button (round 2026-12-02)

Verdict: done. The dead "Visitar Bolsa de SimCity" button now opens the Simtropolis SimCity 3000 files page by default,
or is hidden, or stays stock. A mods page row picks one, and the change applies on OK, with no restart.

## Where the button is (static, CodeView names first)

| what | evidence |
|---|---|
| window | the globe tab on the RCI meter, SIMUI class vtable `0x100ab274`, window id `0x7d1`, image `0x52fb06f0` |
| made by | RCI Init vt+0x24 `0x10064b08`: factory `FUN_10085065` vt+0x30(0x7d1, ...), tooltip SEStringsUI `0x41f2625` #400 |
| click today | RCI DoMessage vt+0x0c `0x10065303`, message {3, 1, 0x7d1}: confirm #505, online check `cSC3Internet` vt+0x18 (#506), browser check vt+0x60 (#507), `cSC3Internet::GetCityExchangeURL` SC3U `0x00417570` = file URL of `Res\Text\<lang>\Publish.html` (its CONTINUE link: `http://www.simcity.com/<lang>/exchange/`), `cSC3Internet::ViewExternalBrowser` `0x004174dc` -> `::ViewExternalBrowser` `0x00412f0e` = `ShellExecuteA(0, "open", url, 0, 0, 1)` + minimise |
| main menu | `cSC3MainMenu::Init` SC3U `0x0043a8b9`: 8 buttons `0x712bf5be..c5` (New City, Load City, Starter Town, Preferences, Play Scenario, Real City Terrain, Credits, Exit). No link button. `cWinSC3::ActivateMainMenu` `0x0043e9d8` handles them |
| elsewhere | #400 / #505..509 are used only by the two SIMUI functions above (grep of every module export). The BAT has its own "Visit SimCity.com" (separate program, not touched) |

## Landing page

`https://community.simtropolis.com/files/category/41-simcity-3000-files/` ("SimCity 3000 Files", sub-categories 42 SC3K
Maxis Files and 43 SC3K Cities & Maps). Found by web search. Simtropolis returns 403 to automated fetches. The
orchestrator opened it in the owner's Chrome: title and h1 "SimCity 3000 Files - Simtropolis". The brief's
`/56-simcity-3000/` is "not found".

## What changed (sc3resize, own block, switch `SC3RESIZE_EXCHBTN`)

- `sc3resize_exchbtn.c` (new): wraps the RCI DoMessage (vt+0x0c) and Init (vt+0x24, chained after RCIBARS).
  The actions are a table `k_exb_act` (ini name, env number, kind URL / HIDE / STOCK / FN, page label, tooltip). A later
  multiplayer entry is one row of kind `EXB_K_FN`.
  - simtropolis (default): the click opens the fixed https URL with `ShellExecuteA("open")` on a worker thread
    (COM apartment), no confirm box, no minimise, a second click within 2 s is ignored. Tooltip "Visitar la Bolsa de
    SimCity 3000 en Simtropolis" / "Visit the SimCity 3000 Exchange on Simtropolis".
  - hide: the button window is hidden, and rows 0..29 of the RCI raster (the globe tab plate) get the keyed column 0,
    so the tab is gone and the city shows through. The stock rows are kept and put back when the mode changes again.
    Works on the 59 px RCI (RCIBARS) and the stock 41 px one.
  - stock: the game's own button, tooltip (read from the button before the first change) and click.
- `sc3resize.ini [interface] exchange_button=simtropolis|hide|stock`. `SC3RESIZE_EXCHBTN=<number or name>` overrides it
  (0 = no hooks at all). `SC3RESIZE_EXCHBTN_TEST=1`: the click only logs the URL (every test here ran with it).
- Mods page: "Boton del globo (Bolsa):" with Simtropolis / Ocultar / Original, right of the Interfaz heading
  (x 216..441). Applied on OK.
- `re/harness/lang/es.txt`, `en.txt`: 5 new keys (sc3lang extract). fr/de/it/nl/sv fall back to English.

## Game-side checks (dev\exchbtn tree, Craterville, 1600x900, posted input, FRAMEDUMP; `re/tools/exb_lab.py`)

| run | lang / scale | case | result |
|---|---|---|---|
| m1 | es / Auto 1.5 | hover, click, page pick Ocultar | tooltip Simtropolis; click logged `would open .../41-simcity-3000-files/`; hide applied live, tab art cleared (59x88) |
| m2 | en / Auto | hover, click, page pick Stock | English tooltip; click logged; stock tooltip "Visit SimCity Exchange" back live |
| m3 | en / Normal 1.0 | hover, click | tooltip; click logged |
| m4 | es / Normal, start hidden | page pick Simtropolis | tab art put back, button visible, Simtropolis tooltip |
| m5 | es / Auto, RCIBARS=0, hide | stock 41 px RCI | tab art cleared (41x88), button hidden |
| m6 | es / Auto, EXCHBTN=0 | control | no hooks, stock tooltip "Visitar Bolsa de SimCity" |
| m7, m8 | es Auto, en Normal | page layout | radios fit (last ends at x 441 of 480), no overlap |

No browser was opened (TEST switch). The real ShellExecute path ran in no test: owner check, one click with the switch
unset.

## Pictures (`owner_shots\`)

01-03 tooltip (es Auto, en Auto, en Normal), 04 stock control, 05 hidden after the page pick, 06 hidden on the stock
RCI, 07 back to Simtropolis live, 08-09 mods page es Auto / en Normal, 10-11 the row close up.

## Needs owner check

- One real click with `SC3RESIZE_EXCHBTN_TEST` unset: the browser opens the page and the game stays windowed.
- Hidden mode: the RCI window still covers the empty tab rows, so a click there goes to the RCI, not the city
  (stock behaviour for the transparent part of the RCI art).
