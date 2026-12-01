# lmlock results (round 2026-12-01): landmarks locked until city milestones

**Verdict: built and checked in game.** sc3resize LMLOCK (off by default) greys a locked landmark in the stock
landmark window with its condition, refuses OK and double click on it, unlocks it on the City Planner tick with an
in-frame notice, saves the unlocks in the City Planner record (restored on reload, skipped by the stock loader), and
works with lmselect's class tabs on, off, or absent. Analysis: `re/analysis/LANDMARK_LOCKS.md`.

**Round 2 (lmpet): the notice is a real petition, checked in game** (section 6): shown in the Meet list and its window
with the landmark named, answered, not repeated after a reload, an unanswered one kept out of the saved petitioner queue
and raised again on reload, the stock game reading that save without our ids, the box when the text package is missing.
Round 1's open cases (section 7): `built <type> <n>` works; `eq` / `le` are the workforce values and differ from the
Educacion / Salud graphs by design, so the condition text now names the workforce.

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
- `built <type> <n>`, `eq`, `le` against a graph (done in round 2, section 7), other languages in game, 200 % dialog
  scale with LMLOCK text.

## 5. Tools

`dev\lmlock\work\lml_lab.py` (open / click / tree / shot via FRAMEDUMP, on top of `popslow_ab.Rig` and
`nopause_probe`), `pwgrab.py` (animrot's PrintWindow grabber, for the stock control). Game PIDs 14580, 6232, 276,
19520, 18744, 1452, 5844, 15744 (stock), 20852, 3636, 19892, 1668, 6052, 7884, 16356: all started by `sc3dev run
lmlock`, all stopped by PID.

## 6. PETITION (round 2, lmpet, 2026-12-01)

Build: dev\lmlock\wt (sc3resize with the PETITION block), package `landmark_petitions` built by netpack against the tree
and placed in the tree's netmod overlay by hand on top of the release overlay (28 IXF new, SYS.PAK = release overlay +
10 ini edits; the release overlay had no file of those names). Rules: `class4=year 2033`, `class5=year 2033` (Madison
starts 2032), everything else as stock defaults; a fresh copy of Madison per run (its mtime 2026-10-27 unchanged).
Queue reads: Frida, read only (`dev\lmlock\work\qdump.py`, `qwait.py`; EQ / LE / counts: `eqle.py`, `resvt.py`. city+0x120 -> manager +0x28 -> list).

| case | result | shot |
|---|---|---|
| unlock moment (run A) | 1/6/2033: 51 unlocked, log "petition 0x4C4D5004 queued (32 landmark(s))", "0x4C4D5005 queued (19)", "notice as a petition", no box | |
| first build: one month later (run A) | both records gone from the queue (20 stock records, none ours): the monthly aging erased them (LANDMARK_LOCKS 8, "keep"). Fixed: raised again each tick while unanswered | |
| after the fix (run C) | 4 months later both still queued; Meet list ends with "New Landmarks Approved: Huge" / "...: Giant" | 22 |
| petition window | face, "City Heritage Commission", heading, message "Mayor Maxis, Madison has come a long way ... You may now build 19 landmarks, among them Bank of America. ...", one "Descartar" | 23 |
| answer | Descartar: record +0x13 = 1; next month the record is gone (erased by the aging), the Huge one stays | |
| save with Huge unanswered | log "save: 103 unlocked landmark(s) and petition(s) still to show appended", "petitioner save: 1 landmark petition(s) left out of the record"; the Huge record still in the live queue after the save | |
| the saved file, offline (`re/tools/lmpet_savecheck.py`) | petitioner record 25 records, ids 221, 215, ... 113, no 0x4C4D50xx in its bytes; City Planner record 117 entries = 13 stock + 103 unlocks + 1 petition entry (0x4C4D5004, 32, first 0x57E,0x251C); original Madison: 20 records, 13 entries | |
| reload, LMLOCK + PETITION on (run D) | "load: petition 0x4C4D5004 unanswered at save (32 landmark(s))", first tick "queued"; the answered Giant one not raised again; 0 new unlocks; window shows "32 landmarks, among them Ayuntamiento de San Francisco" | 24 |
| same save, LMLOCK off (run E) | city runs, live queue 25 records, none ours | 25 |
| same save, stock game (`sc3dev run -Stock`, no mods) | its SIMADV read the save: live queue 25 records, no landmark petition id; process alive 30 s later; black frame (stock renderer idles unfocused, as round 1) | |
| package missing (run F: the 28 IXF and our SYS.PAK taken out of the tree overlay) | "no petition text for 0x4C4D5004 ... in-frame box", box "51 edificios destacados nuevos, entre ellos Radio Membrillo" | 26 |

Language: netpack writes the English text into `Res\Text\ENGLISH` (owner rule 2026-11-17), which this Spanish install
reads, so the petition shows in English (as highway_ask's question). First build put the mod's Spanish phrase into that
English message ("You may now build 32 edificios destacados, entre ellos ..."), seen in the run B log; fixed, the phrase
follows the records (English for es). Other languages were not run in game (their records are in the package).

## 7. Round 1's open cases (round 2)

Run G, Madison 4/6/2032, LMLOCK on, `[lmlock_landmarks]`: Bank of America `built 12310 88`, Empire State
`built 12310 87`, Naciones Unidas `eq 103, le 66`.

| case | result | shot |
|---|---|---|
| `built 12310 88` | locked, "Se desbloquea con 88 edificios del tipo 12310 (hoy 87)." | 27 |
| `built 12310 87` | open (log "class 5 open") | |
| count vs the game's own | live (Frida, Madison 2034): building layer vt+0x60(12310) = 87 = snapshot base+0x21c; 3000 / 5000 / 8000 = 4493 / 445 / 853 vs snapshot 4491 / 443 / 852 (the snapshot is the month's start) | |
| `eq` / `le` vs graphs | live: snapshot EQ 102 = GetWorkforceEQ vt+0x84 (ages 20..65); graph value vt+0x88(0, 0x59) = 93. LE 64 = GetWorkforceLE vt+0x8c; graph vt+0x90(0, 0x59) = 65. Different numbers by design | |
| new text | "Se desbloquea con educación de la fuerza laboral 103 (hoy 102), esperanza de vida laboral 66 (hoy 63)." | 28 |

Game PIDs of round 2: 17764, 1764, 19920, 2824, 7884, 6776 (stock), 19740, 6356: all started by `sc3dev run lmlock`,
all stopped by PID. `inst\sc3resize.ini` is back to its comment-only content.
