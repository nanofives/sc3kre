# rewlock: locked rewards in the Rewards list (round 2026-12-01 landmarks, round 2)

Owner 2026-12-01: the Rewards list also shows the rewards that are still locked, greyed, with their condition as text,
the way LMLOCK rows read. OK cannot place a locked one. Code: `re/harness/src/sc3resize_rewlock.c` (sc3resize REWLOCK, on
by default, `SC3RESIZE_REWLOCK=0` / `sc3resize.ini [buildings] rewlock=0` off; `rewlock_secrets=1` /
`SC3RESIZE_REWLOCK_SECRETS=1` also lists the Castle). Analysis and the condition of every reward with RVAs:
`re/analysis/CIVIC_REWARD.md` section 10.

## Built

| piece | what |
|---|---|
| fill | SIMADV `0x1000b0a8` (call `0x1000b1dd`, the Rewards answer) -> `rwk_fill`: one catalog item per reward with placed 0 and unlocked 0, after the stock rows, uint `0xc2ebe7d0` = 2 |
| grey row | SIMUI `0x10068abd` (row builder mode test) also takes Rewards mode: our rows draw grey, stock rows unchanged |
| selection | SIMUI `0x10069281` (selection mode test): locked row = condition in the description block, OK off, obj+0x29 = 0; open row = OK on, default colours |
| text | the condition `0x1000a324` / the deal path / the petition path test, each unmet number with today's value. Ordinances, "Industria" and the Castle petition heading are the game's own strings. 39 `rewlock.*` keys in 7 tables, `sc3lang.py check` clean (443 keys). fr / de / it / nl / sv are mine, for review |
| switch | `sc3resize.c`: one block next to LMLOCK's, `rewlock`, `rewlock_secrets`, env `SC3RESIZE_REWLOCK`, `_SECRETS`, `_LOG` (2 = every row) |

`sc3resize_lmlock.c` is not changed: rewlock calls its static helpers (`lml_ok`, `lml_next`, `lml_num`, `lml_setuint`,
`lml_settext`, `lml_notice_name`); lmpet was told the names.

## In game (dev\rewlock\tree, windowed 800x600, posted input, pictures by SC3RESIZE_FRAMEDUMP)

Madison, WI (pop 148,844, April 2032, 13 rewards placed), the test rewards plugin from the suite output
(`bldimport_rewards`: 38001 population 1,000, 38002 population 100,000,000) copied into the tree. Opened by the real civic
flyout button "Premios y oportunidades". Pictures in `MAIN\verify\rewlock\owner_shots\`.

| case | result | shot |
|---|---|---|
| list | 1 open row (38001, unlocked on the first tick) black, then 11 locked rows grey; log `rewards list: 1 open (stock rows), 11 locked rows added` | 01 |
| open row | normal colours, description, OK enabled | 01, 03 |
| locked row, petition reward | "Se desbloquea con 350.000 habitantes (hoy 151.294), año 2050 (hoy 2032) y aceptando la petición que llega entonces.", OK greyed | 02 |
| locked -> open -> locked | OK and colours follow the row each time | 02, 03, 04 |
| imported locked reward (38002) | "Se desbloquea con 100.000.000 habitantes (hoy 151.294)." | 04 |
| OK on a locked row | nothing happens, the window stays (first build run; its picture showed the old 4-line label and was not kept) | - |
| OK on the open row | window closes, the stock building tool armed with its cost label ("§10", ROTPLACE tip) | 06 |
| double click | posted WM_LBUTTONDBLCLK does nothing on the locked row, and also nothing on the open row (control), so posted double clicks do not test this. Static: winproc `0x1006751b` returns on a double click while obj+0x29 == 0 (LANDMARK_LOCKS.md 1). **Needs owner check** | 05, 07 |
| deal | "Oferta de negocio: llega con el tesoro por debajo de §1.500 (hoy §102.174) durante 3 meses, desde 1915, con la ordenanza Juego legalizado. Se desbloquea al aceptarla." (log; the first build cut it in the 4-line label, now in the 8-line description block) | log |
| ordinance | Theme Park: "the Promoción turismo ordinance" (game string, Spanish game text, English mod table) | 09 |
| Castle | hidden by default (11 locked rows); with `SC3RESIZE_REWLOCK_SECRETS=1`: "Secret: reject the deal in the "Evento local para recolectar fondos" petition and type the codeword you are given." | 08 |
| holiday rewards | "fecha entre julio y septiembre (hoy abril)"; after a month of play "(hoy mayo)" with the HUD at 5/3/2032 | log |
| English table | `SC3MODS_LANG=en`: every row in English, numbers with the game's separators | 08, 09 |
| switch off | `SC3RESIZE_REWLOCK=0`: log `REWLOCK> off`, nothing patched, the list shows only the open reward (stock) | 10 |
| with LMLOCK + LMSEL on | landmark window, class tabs, a locked landmark "Se desbloquea con 150.000 habitantes (hoy 148.844)." as before | 11, 12 |
| REWARDLOOK / CIVDLG | on in every run (defaults). Their hooks (GetSelected slot `0x100ab510`, SIMGEOM factory) are not touched and run only after WasOK, which a locked row never reaches. No open reward with looks in this city, so the look window was not reopened here | static |

Log of the Madison run (`SC3RESIZE_REWLOCK_LOG=2`), Spanish:

```
11001 locked: Se desbloquea con Base Militar en la ciudad y aceptando la petición que llega entonces.
11002 locked: Llegó o llega una petición: acéptala para desbloquearlo.
12350 locked: Se desbloquea con 350.000 habitantes (hoy 151.294), año 2050 (hoy 2032) y aceptando la petición que llega entonces.
13874 locked: Se desbloquea con educación por encima de 135 (hoy 102) y aceptando la petición que llega entonces.
14325 locked: Se desbloquea con la ordenanza Promoción turismo y aceptando la petición que llega entonces.
19001 locked: Oferta de negocio: llega con el tesoro por debajo de $1.500 (hoy $102.174) durante 3 meses, desde 1950. Se desbloquea al aceptarla.
19003 locked: Oferta de negocio: ... desde 1915, con la ordenanza Juego legalizado. Se desbloquea al aceptarla.
19004 locked: Oferta de negocio: ... desde 1900. Se desbloquea al aceptarla.
20001 locked: Se desbloquea con fecha entre julio y septiembre (hoy mayo) y aceptando la petición que llega entonces.
20002 locked: Se desbloquea con fecha entre septiembre y noviembre (hoy mayo) y aceptando la petición que llega entonces.
38002 locked: Se desbloquea con 100.000.000 habitantes (hoy 151.294).
```

## Not run here

- The rows whose case did not occur in Madison or Craterville (placed or open there): University, Stock Exchange, Medical Research,
  Lighthouse, National Park, Golf, Stadium and the direct ones. Same code path and text helpers as the rows shown; a small
  city would show them.
- The Haunted House "not available in this version" text (GetCountry 30/31/32/34/49): the dev PC's country is none of them.
- Save / load: REWLOCK writes nothing to the city and changes no reward state, so a save is the stock save.

## Lab

`verify/rewlock/work/lab.py` (copy of rewardlook's, workspace renamed) and `dbl.py` (posted double click). Both are
under the deny-by-default ignore (`/verify/*/*`), kept local.

## Second city: Craterville (pop 208,780, October 1933)

| case | result | shot |
|---|---|---|
| Spaceport, three unmet numbers | "Se desbloquea con 350.000 habitantes (hoy 208.780), año 2050 (hoy 1933), más de 50 edificios de aeropuerto (hoy 0) y aceptando la petición que llega entonces." Five lines, fits the description block | 13 |
| deal before its year | MegaMall: "... durante 3 meses, desde 1970 (hoy 1933). Se desbloquea al aceptarla." | 14 |
| holiday month | Haunted House "(hoy octubre)" with the HUD at 10/6/1933; Skating Rink (September..November, parks > 29, population met): "Llegó o llega una petición: acéptala para desbloquearlo." | log |
