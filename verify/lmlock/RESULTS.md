# lmlock results (round 2026-12-01): landmarks locked until city milestones

**Verdict: built and checked in game.** sc3resize LMLOCK (off by default) greys a locked landmark in the stock
landmark window with its condition, refuses OK and double click on it, unlocks it on the City Planner tick with an
in-frame notice, saves the unlocks in the City Planner record (restored on reload, skipped by the stock loader), and
works with lmselect's class tabs on, off, or absent. Analysis: `re/analysis/LANDMARK_LOCKS.md`.

Setup: `dev\lmlock\tree`, mods of `dev\lmlock\inst`, windowed 800x600, posted input only (sc3io), pictures by
SC3RESIZE_FRAMEDUMP (no BMP left), city `lmlock_test.sc3` = a fresh copy of `Madison, WI.sc3` per run (so a save never
touches the hard-linked base; its mtime 2026-10-27 checked unchanged after the runs). Test rules in `inst\sc3resize.ini`
(listed per case). Pictures: `MAIN\verify\lmlock\owner_shots\` (numbers below). Each run's `sc3resize.log` has only the
known start-up `0xC0000096 at SC3U.exe+0x84122`.

## 1. Cases (LMLOCK on, lmselect not built in, rules: class3 `pop 10000000` + per-landmark overrides)

| case | rule | result | shot |
|---|---|---|---|
| locked row | `year 2033` (city 2032) | grey row, label "Se desbloquea con año 2033 (hoy 2032).", OK disabled | 01 |
| OK, double click on a locked row | | dialog stays, no tool, no placement line in the log | 02 |
| two unmet conditions | `pop 100000, crime 1, landvalue 200` | "Se desbloquea con crimen 1 o menos (hoy 2), valor del terreno 200 (hoy 91)." (population met, not listed) | 03 |
| bad rule | `fundss 5` | stays locked, "Se desbloquea con una regla no entendida (fundss 5).", logged at load | 04 |
| never locked | `none` | normal row | 01 (row 2) |
| met at start | `pop 100000, crime 10, pollution 10, landvalue 50, rating 55` | unlocked silently on the first tick (log "unlocked silently (first tick of this city)") | 01 (row 3) |
| unlock moment | `year 2033` | at 1/7/2033: log "unlocked: Ayuntamiento de San Francisco", box "Nuevo edificio destacado disponible: Ayuntamiento de San Francisco" | 05 |
| save | Save command (np_drive cmd 0x10009002) | log "save: 3 unlocked landmark(s) appended to the City Planner record" | |
| reload | same file, LMLOCK on | "City Planner record read: 3 landmark unlock(s) restored", rows stay open | 06 |
| placed | an unlocked landmark (Alcatraz) placed with the stock tool (log "building placement ... placed, price 38") | row "Ya existente" (stock), landmarks count 4 -> 5 | 07 |
| a locked landmark already placed | Lincoln Center (class rule locks it) | "Ya existente", stays on the map | 07 |
| same save, LMLOCK off | | list as stock: only the 2 placed landmarks grey | 08 |
| rewards after our save | LMLOCK off, Rewards and Opportunities | "No hay Recompensas..." = the original Madison (control) | 09, 10 |

## 2. Measures against the stock graphs (Graficas page, GRAPHAXIS_LOG series values)

| measure | LMLOCK read | graph | shot |
|---|---|---|---|
| crime | 2 | Crimen 2 | 11 |
| approval | byte 48 -> rating 68 | Aprobacion 175 (= 48 + 127) | 11 |
| land value | 92 | Valor del Terreno 91..92 (12 months) | 12 |
| pollution | 2 | Polucion 2 | 13 |
| population / year / funds | 151,600 / 2032 / 102,174 | HUD 151,600 / 2032 / §102,174 | 01 (run 1) |

First approval read was wrong (aura vt+0x44 gave 4, and the City Planner's +0x2c4 pointer is the residential layer:
its Init runs on the base+0x14 iface). Fixed to the aura cell map byte, then it matched.

## 3. lmselect + lmlock in one build (lmselect's committed files from `dev\lmselect\wt` 94d0c9ce)

Rules: owner defaults for classes 1..3, `class4=pop 10000000`, `class5=year 2033`.

| case | result | shot |
|---|---|---|
| both on, list | 103 entries, 50 locked = class 4 (32) + class 5 (19) - Lincoln Center (placed) | |
| both on, tab Gigantes, first row | first build: the condition was overwritten by "Ya existente" (lmselect's direct `0x10069029` call after its SetSelection, a locked row leaves obj+0x29 = 0). Fixed (`g_lms_after_select`). After: "Se desbloquea con año 2033 (hoy 2032)." | 21 (bug), 14 |
| both on, tab Enormes | all grey, condition "10.000.000 habitantes (hoy 153.608)", OK refused | 15 |
| both on, tab Medianos | rows open, OK enabled | 16 |
| both on, unlock moment | 1/6/2033: 19 unlocked, box "19 edificios destacados nuevos (Gigantes), entre ellos Edificio Corea Vida" | 17 |
| LMSEL off, LMLOCK on | stock order, no tabs, grey by class (lms_class answers with LMSEL off) | 18 |
| LMLOCK off, LMSEL on | tabs, no row grey except placed | 19 |
| "Activar mods" page | row "Destacados: por hitos", unchecked by default, notes and city checkbox clear of Volver | 20 |

## 4. Not checked here

- **The stock game on a city saved with locks on.** `sc3dev run -Stock` stays at 58 MB with a black frame while
  unfocused (the stock renderer idles without focus; posted Esc / clicks did not move it), and the rules forbid taking
  focus. Static proof: the stock load `0x100071ed` skips entries that match no reward. Owner steps in STATUS.
- `built <type> <n>`, `eq`, `le` against a graph, other languages in game, 200 % dialog scale with LMLOCK text.

## 5. Tools

`dev\lmlock\work\lml_lab.py` (open / click / tree / shot via FRAMEDUMP, on top of `popslow_ab.Rig` and
`nopause_probe`), `pwgrab.py` (animrot's PrintWindow grabber, for the stock control). Game PIDs 14580, 6232, 276,
19520, 18744, 1452, 5844, 15744 (stock), 20852, 3636, 19892, 1668, 6052, 7884, 16356: all started by `sc3dev run
lmlock`, all stopped by PID.
