# MP_COMMANDS.md: every player action as a replayable command (stream mpcmds, 2026-12-03)

Round: `re/sessions/ROUND_2026-12-03_multiplayer.md`. Plan: `re/analysis/MULTIPLAYER_PLAN.md` (1.5, 3.5, E1-E3).
Tools: `re/tools/mpcmds/mpcmd.js` (recorder / replayer agent, appended to `re/tools/mpe1/twin.js`),
`re/tools/mpcmds/mpcmds.py` (driver). Results: `verify/mpcmds/RESULTS.md`.

## 1. Record format (`sc3mp-cmds/1`) - for mpstep

A record file is JSON:

```
{"format": "sc3mp-cmds/1", "city": "<save file name>", "records": [ <command>, ... ]}
command = {"seq": n, "day": k, "cls": "<class>", ...class fields..., "ret": r}
```

- `day` = game days after the load (`clock+0x4c - d0`, d0 = clock day at the first `tick_day`, twin.js). A command
  with `day: k` is applied inside the clock hold taken at the END of day d0+k (tick_day SIMCITY 0x1000aa4d onLeave),
  after the sim command queue is empty and the sim thread idle for 2 game-thread ticks (E1/E3 drain rule), on the game
  thread, then the hold is released. Commands of one day are applied in `seq` order.
- `seq` = order the recorder saw them in (one counter per game). `ret` = the low byte the commit call returned in the
  recording game (kept for checking, not used by the replay).
- Coordinates: `rect` = rect6 `{x0<<8, z0<<8, 0x7fffffff, x1<<8, z1<<8, 0x7fffffff}` (8.8 fixed point, inclusive
  corners, the game's own struct, recorded as the 6 signed ints it held), `cells` = `[x, z, y]` cells.
- Unknown fields must be kept as recorded: every class carries the raw arguments the call took, so a replay passes the
  same values even where their meaning is still `[UNCERTAIN]`.

### How a replay applies a record (agent API)

- mpcmds.py events: `cfg.events = [{day, action: true, steps: null, replay: true}]` plus rpc `mcreplay(day, cmds)`.
  twin.js holds at the end of that day, drains, and `e3kick` (mpcmd.js) applies `cmds` from a thread timer.
- mpstep: load `twin.js + mpcmd.js`, take the hold your own way, then for each command call `mcApplyRecord(cmd)` on the
  game thread from a callback that is NOT inside a Frida Interceptor callback (mpe2 finding: calls made inside a hook
  callback do not fire other hooks, so the journal and the recorder would miss them; the commit itself still works).
  The SetTimer pattern in `e3kick` does this. `mcApplyRecord` sets `MC.replaying` so the replayed calls are not
  recorded again.
- Recording runs all the time in every game (hooks on the commit entries, game thread, top level only). rpc `mcrecs()`
  returns every record so far. A player action made at any time is recorded with the day it happened in; the lockstep
  engine sends it to the other games for the next turn boundary and applies it locally at that boundary too (do not let
  the local game commit off-boundary: in the proofs the recording game also applies at the boundary).

## 2. Principle: record at the innermost commit, after the tool's checks

A tool's Apply checks first (CanZone, CheckBudget, CanPlace, the drag highlighter filter) and then makes ONE commit call.
The record is that commit call's arguments. Consequences:

- A refused action makes no commit call, so it is never recorded.
- The replay makes the same commit call with the same arguments, in the same bracket the tool used (zone: city
  vt+0x21c / +0x220), on a game in the same state. No UI tool is installed, the replaying player's own tool, camera and
  cursor are untouched.
- Nested commits (a demolish made inside a zone placement) are part of the outer command: the recorder keeps only
  top-level commit calls on the game thread (per-thread depth counter).
- The camera is not part of the command. A UI tool path can move the view (p0: SIMSPR iso view record `0x620EDFCE`,
  `sc3_cityviewiso_save` 0x1001c041, differed by one float after a direct replay; every sim section was equal). Desync
  hashes must leave that record out.

## 3. Command table

Status: **proven** = replayed from records in a second game, sim-equal saves at the stops and equal write journals
(`verify/mpcmds/RESULTS.md`). **static** = entry and arguments read from the code, not run. **open** = entry not
settled.

### 3.1 Recorder classes (in `mpcmd.js`, `MC_CLASSES`)

Fields are listed in record order. Every class also has `seq`, `day`, `cls` and `ret`.
- **Hook** is the function the recorder attaches to. **Replay** is the call the replayer makes.
- All calls are `__thiscall` on the object named.

| cls | player actions it carries | hook (record point) | replay call | fields | status |
|---|---|---|---|---|---|
| `zone` | R/C/I zoning (types 1-3, 5-7, 9-11), DeZone (0), Airport (14), Seaport (15), Landfill zone (17) | SIMRCI 0x1003591f `sc3_zonelayer_place_zone` (zone iface vt+0x88). The zone tool's Apply 0x1000b7d0 calls it after CanZone vt+0x84 and CheckBudget | city vt+0x21c, then zone iface vt+0x88(zt, rect6, &cost, flag), then city vt+0x220. The iface is city vt+0x14c, plus 0x10 when the primary comes back | zt, rect, flag | **proven:** R low (p0), C low, I low, DeZone (p1). 14/15/17: proven in a session (mpactions, section 7) |
| `demolish` | bulldozer (all 5 Demolish menu ids), water tool clearing | SIMGEOM 0x100134fb, Demolish(om, rect6, filter, priv, free, &cost, box) on the demolition layer (city vt+0x194, vt+0x58) | same slot, om found by its index | om (0 surface, 1/2 underground: city vt+0x11c / +0x120 / +0x124), rect, filter, priv, free | **proven** (p0, and the water clearing in p2) |
| `net` | road (1), rail (2), power line (3), highway (4), pipe (5) and subway (6) drags, plus bridge and tunnel answers | SIMNTWRK 0x10014a23 (network manager vt+0xf0)(layer, a1, net, cost, box, cells{x<<8,z<<8,y}, n, a7) | same call on the manager: city vt+0x140 or +0x144, whichever has vtable SIMNTWRK 0x1002c7bc. Before the call, the drag highlighter cells are set to the recorded nibble and `hcode` (as nb_drive.py does), and manager vt+0x140 is answered from `asks` | net, cost, a1, a7, cells, hl (highlight nibble per cell), hcode, asks [[msg, cost, answer]] | **proven:** 1 (p0); 2, 3, 4, 5 (p1); 6 (p9). `asks`: recorded and replayed in p10 (two questions 0x28b / 0x285 over the Main, same answers in B), but that drag built nothing (ret 0) in both games. A built bridge: proven in a session (mpactions, section 7) |
| `building` | every plop: civic buildings, parks, police / fire / health / education, power / water / garbage buildings, landmarks, rewards, bus stop, train and subway stations, Rail-to-Subway, shoreline (Marina), plumbing | SIMGEOM 0x10006ba6 `sc3_geom_place_footprint_region`(this = building layer city vt+0x138, coord3, key3, bounds, &cost, free, kind, doPlace). Recorded only when doPlace = 1 (Place). Place kinds 0..3 are layer +0x38..+0x44 (plain, shoreline, plumbing, subway) | same function on the same layer | coord [x<<8, z<<8, y], key [type, group, instance], free, kind | **proven:** plain kind 0, police station and small park (p1); plumbing kind 2, water pump (p9). Kind 3: the p9 subway station was refused inside Place (ret 0) because the spot was a zoned cell; on an empty cell it is proven in a session (mpactions, section 7). Kind 1 static. Place records a call even when Place itself refuses: same state, same refusal |
| `demolish_t` | clearing before raise / lower / level | SIMGEOM 0x1001392a (demolition layer vt+0x5c)(idx, rect6, a2, a3, &cost) | same slot | idx (from tool+0x124 / +0x13c, values 1..3, meaning `[UNCERTAIN]`), rect, a2, a3 | **proven** (p2) |
| `raise` / `lower` / `water` | terrain raise, lower and place water. One record per commit call, so a drag gives one per mouse-move event plus one for the release | DirtBag (city vt+0x13c): +0x118 0x1000bc90 RaiseTerrain, +0x11c 0x1000c130 LowerTerrain, +0x130 0x1000d040 PlaceWater, each (bounds, out, &cost, flag) | same slot | bounds, out (the Can* output the tool passed in), flag | **proven**, one click each (p2). **In a session (mpfeedback): raise / lower drags are `stroke` 27 records instead, section 6** |
| `level` | level terrain (one commit, on release) | DirtBag +0x120 0x1000c5d0 LevelTerrain(bounds, h, out, &cost, flag) | same slot | bounds, h, out, flag | **proven** (p2) |
| `zonecell` | the water tool's margin cells (it sets the zone value directly) | SIMRCI 0x10032a96, zone primary +0x3c (x, z, BYTE*), top-level calls only | same function on the zone primary | x, z, v | **proven** (p2: 9 cells per water click) |
| `trees` | tree tool, one record per commit call | flora layer (city vt+0x148) vt+0x58(coord3), resolved at run time | same slot | coord | **proven:** 3 trees (p2) |
| `withdraw` / `deposit` | money moved at top level on the game thread outside any commit call (mods: HWASK, Mover; no stock tool did it in p0-p2) | SIMMISC 0x10008946 / 0x100089a8 (budget city vt+0x15c, +0x14 / +0x18) | same slot | amount | **proven** as calls (p9: 500 / 200). No stock action made one at top level |
| `ordinance` | ordinance on / off | SIMMISC 0x1001aa77 SetOrdinance (ordinance layer city vt+0x158, vt+0x1c)(id, on) | same slot | id (key from Ordinances.ini `[ListOfOrdinances]`), on | **proven** (p2) |
| `funding` | department funding slider | every distinct department vt+0x20 SetFundingPercentage(u8), resolved at run time. There are at least two bodies: SIMADV 0x1000c792 and the one department 0xa2963983 uses (p2: the static hook missed it) | GetDepartmentBudget (budget vt+0x38)(dept), then that department's vt+0x20 | dept id, pct | **proven** (p2: dept 0xa2963983 set to 80) |
| `bond` | issue a bond | SIMMISC 0x10009150 IssueBond (budget vt+0x5c)(amount) | same slot | amount | **proven** (p2: 10,000) |
| `tax` | R / C / I tax rate (3 classes, no split by density) | the budget window handler SIMMISC 0x10023f42(win, -, ctrl 0x96..0x98, rate). Recorded only when the rate changes | the handler's two sim writes, without the window: (1) `budget+0x8c+k*0x88 = rate`; (2) valve `*(budget+0x88+k*0x88)` vt+0x6c((float) budget vt+0x50 GetValveModifier(rate)) | k (0..2 = ctrl-0x96; R/C/I follow row order `[UNCERTAIN]`), rate | replay **proven** (p2: R set to 9). The hook itself was not driven: it needs the budget window open |
| `petition` | every petition answer: ordinance / deal / reward / business-deal petitions, plus neighbour deal offers and cancels | SIMADV 0x1002096a PetitionerButtonPressed (petitioner manager city vt+0x1b4, vt+0x24)(id, answer) | same slot | id, answer (1 yes, 2 no) | call path only (p10: id 1 refused, no visible write, saves equal). Answering a real open petition: proven in a session, with the queue layout (mpactions, section 7) |
| `autobudget` / `disasters_on` | City Properties check boxes | SIMCITY 0x10007cc9 SetAutoBudgetEnabled / 0x10007d10 SetDisastersEnabled (city vt+0x94 / +0x9c)(u8) | same slot | on | both **proven** (p2, p9) |
| `msg` | disasters (10) and the parade, dispatch police / fire / plane, Emergency Warning, speed, pause, resume | GZServiceD 0x10003f2a MessagePost (msg server vt+0x10)(msg[4], sync). Only the ids in `MC_MSG` are recorded | post the same 4 dwords | what, m [4 dwords], sync | fire: see RESULTS (bisect). The rest static |

Load-time calls: while a city loads, the game itself calls `autobudget`, `disasters_on` and `funding` on the game
thread (p2: 4 records at day -1). mpcmds.py drops records with `day < 0` from `record.json` and lists them under
`outside_days`. sc3mp_cmd.c must start recording only after the city is running.

### 3.2 Not a separate command

- Bus stop, train station, subway station and Rail-to-Subway are plops (`building`), not networks.
- Rewards and landmarks: unlocking happens sim-side (City Planner tick) or through a petition answer. Placing one is
  `building`.
- Airport / seaport / landfill buildings are grown by the zone developers from the zone (`zone` 14 / 15 / 17).
- Picker (eyedropper), LMSEL / REWLOCK lists: they only select a tool. What gets recorded is that tool's commit.
- Query window: stock has no control that changes state (SIMUI 0x1006338f: OK, button 4, close).
- Preferences: audio only. The sim flags live in City Properties (`autobudget`, `disasters_on`).
- Camera, zoom, rotation, data views, graphs, map views: view state. The camera is saved (SIMSPR record 0x620EDFCE),
  but it is not sim state.

### 3.3 Static only, not in the recorder yet

The first four rows of this table (4-piece plops, on-ramps, city name / mayor / description, building style) are session
commands since stream mpactions (2026-12-05): section 7.

| action | entry | record | evidence / why not yet |
|---|---|---|---|
| Neighbour city rename | NeighborsLayer (city vt+0x18c) vt+0xb4(side, cIGZString*) SIMMISC 0x100168f6 | side, name | cosmetic, but saved. Not in the mpactions brief |

### 3.4 Our mods

| mod / feature | what reaches the game | extra record needed |
|---|---|---|
| netmod RBT / DAV / DBV / AVX / BV / BVX / AVL / SLE / AVP, highway passes, CROSS / INHERIT / XCROSS / RAMPS / OVERLAY | runs automatically inside the stock retile `FUN_1001547b`, which `net`, `demolish` and on-ramps call | none, as long as every peer has the same tables, overlay files and `SC3NETMOD_*` switches (mod-set check in HELLO) |
| netmod HWASK (interchange or bridge?) | asks manager vt+0x140 from inside the pass, on the game thread only (sc3netmod_hwask.c:110-132) | **done (mpmodcmd):** no record. A session answers every vt+0x140 question at apply with yes on every PC (owner decision for bridges / tunnels; HWASK's questions use the same slot) |
| netmod post-load pass | posted to the game window after a load (sc3netmod_rbt.c:512-527); writes over the full map outside any command | a "post-load pass done" barrier before the first turn |
| netmod AVFLOW class grid | refilled by posted sweep messages (sc3netmod_avflow.c:211-241), not saved | **not recordable.** It must become synchronous, or run at a day boundary, before lockstep works with avenues |
| netmod TMPL templates | replaces the on-ramp vt+0xac body: piece writer FUN_10008919 per cell, Withdraw, retile (sc3netmod_tmpl.c:250-297) | **done (mpmodcmd): class `tmpl` 25**, section 5. Proven in a session |
| ROTPLACE (TAB) | sets the rotation in its detour of commit 0x10007760 (sc3resize_rotplace.c:131-160) | **done (mpmodcmd):** `building` tail (rotation), section 5. Proven |
| RELOCATE "Mover" | tool made through layer +0x70 (key, one-shot, free 1); its Place wrapper calls DemolishOccupant 0x1001408d and Withdraw (sc3resize.c:10607, 10691) | **done (mpmodcmd):** `building` tail (move flag, moved building's cell rect, type, key, price %, clearing switch), section 5. Proven (one mayor moved the other's building) |
| PLOPOVER / ROADOVER / ZONEDEMO | run inside building Place / vt+0xf0 / PlaceZone (DemolishOccupant, Withdraw) | **done (mpmodcmd):** `building` / `net` / `zone` tails carry the recording PC's switch and (zone) that the call came from the zone tool. Without them the apply ran stock and refused the spot. Proven |
| CIVVAR / CIVDLG / CIVSTYLE | rewrite the civic tool's key in the tool ctor (sc3resize_civic.c:282-303) | none: `building` already records the key that reached Place |
| sc3undo Undo / Redo | replays its own journal (sc3undo.c j_apply), with writes outside any stock entry | **done (mpundo): class `undo` 26**, own actions only, while the session is paused; the journal is written at sc3mp's apply on every PC, section 5.4. Proven (verify/mpundo/RESULTS.md) |
| sc3landfill "Vaciar vertedero" | sc3landfill_empty(x, z), queued to the next UpdateCell (sc3landfill.c:810-829) | **done (mpmodcmd): class `landfill` 22**, applied at the boundary with `sc3landfill_empty_now` (the paused path). Proven |
| sc3restore "Restaurar", REBUILD "Reconstruir" | sc3restore_apply / _apply_at / _apply_all (sc3restore.c:512-640); rb_rebuild in sc3resize_restore.c calls the layer's stock slots directly (no sc3mp hook saw it) | **done (mpmodcmd): class `restore` 23** (op 1 one, 2 all, 3 rebuild). Restore one and rebuild proven |
| SALTFIX "Recalcular agua salada" | SetIsSaltWater over the whole map (sc3resize_saltfix.c:355-365) | **done (mpmodcmd): class `salt` 24**. Path proven (Frankfurt has no sea: 0 salt cells on both) |
| FORESTTOOL, CHEATFIX | third-party cheat paths (Civic Deals, ExtraCheats) | one class per cheat, or turn them off during a session |
| STYLEPICK | wraps SetCityScheme (sc3netmod_stylepick.c:165, 293) | (landscape, flora, set, mix), recorded with the City Properties class |
| NEWREWARD, LMLOCK, LMBUFF, LOTGROW, CHURN, LVWRAP, SANDBOX, LANEDENSITY, RAMPFIRST, LOT_RECT / LOT_BIG, landfill INDEPENDENT / HEAL | sim-side, no player command | switches must match on every peer (HELLO) |
| sc3perf `traffic_mt` | threaded routing | must be 0 (E1) until mpmods makes it deterministic |

## 4. Binary layout for sc3mp_cmd.c (CMD / TURN payloads, MP_DESIGN.md)

The JSON form above is what the Frida tools write. `sc3mp_cmd.c` should carry the same records in this fixed little-endian
form. Every field is one of the record's JSON fields, in the order listed, so a C record and a JSON record convert one to
one (a converter is a dozen lines per class). Not implemented or run yet: this is the spec.

```
record  = u16 cls | u16 len (bytes after this header) | u32 seq | i32 day | body
rect6   = 6 x i32   (x0<<8, z0<<8, y0, x1<<8, z1<<8, y1, exactly as the game held them)
coord3  = 3 x i32   (x<<8, z<<8, y)
key3    = 3 x u32   (type, group, instance)
```

| cls | id | body |
|---|---|---|
| zone | 1 | u32 zt, rect6 rect, u8 flag |
| demolish | 2 | i32 om, rect6 rect, u32 filter, u8 priv, u8 free |
| net | 3 | u32 net, u32 cost, u32 a1, u32 a7, u32 hcode, u16 n, n x {i32 x, i32 z, i32 y, i8 hl}, u16 nask, nask x {u32 msg, i32 cost, u8 answer} |
| building | 4 | coord3 coord, key3 key, u8 free, u32 kind |
| demolish_t | 5 | u32 idx, rect6 rect, u32 a2, u8 a3 |
| raise | 6 | rect6 bounds, rect6 out, u8 flag |
| lower | 7 | same as raise |
| water | 8 | same as raise |
| level | 9 | rect6 bounds, u8 h, rect6 out, u8 flag |
| zonecell | 10 | i32 x, i32 z, u8 v |
| trees | 11 | coord3 coord |
| withdraw | 12 | u32 amount |
| deposit | 13 | u32 amount |
| ordinance | 14 | u32 id, u8 on |
| funding | 15 | u32 dept, u8 pct |
| bond | 16 | u32 amount |
| tax | 17 | u8 k, u8 rate |
| petition | 18 | u32 id, u32 answer |
| autobudget | 19 | u8 on |
| disasters_on | 20 | u8 on |
| msg | 21 | 4 x u32 m, u8 sync |
| stroke | 27 | u8 cls (6 raise / 7 lower / 8 water / 9 level), u32 idx, u32 press, u16 n, n steps (mpfeedback + mpactions, section 6). Step: raise / lower {i16 x, i16 z}; water {rect6 bounds, rect6 margin, i32 om} (52 bytes); level {i16 press x, i16 press z, rect6 bounds} (28 bytes) |
| scheme | 28 | u32 landscape, u32 flora, u32 building set, u8 progress, i8 STYLEPICK mix (-1 none) (mpactions, section 7) |
| cityname | 29 | u8 field (0 city name, 1 description, 2 mayor), u16 n, n chars (mpactions) |
| multi | 30 | coord3 coord, key3 x 4 (the tool's piece order), u8 free = 61 bytes (mpactions) |
| ramp | 31 | u32 cost, u8 n (always 3), n x {i32 x, i32 z, i32 y} (mpactions) |
| netrows | 32 | u8 nrows, u32 cell cost (path +0x94), nrows x {u16 len, `net` body} (mpforce, section 8) |

Notes for the C side:
- Record at the same hooks as mpcmd.js (section 3.1), on the game thread, top level only (one depth counter per thread
  shared by all classes), and only once the city runs (load-time calls, section 3.1 note).
- Do NOT commit the local action off-boundary. The recorder sees the commit call as it happens, so the C side has to
  swallow that call (return the tool's success value without running the body), send the record, and apply it at the
  turn boundary like everyone else's. Whether a swallowed commit leaves the tool's UI in a consistent state is
  `[UNCERTAIN]`, not tried. The proofs only show that applying at the boundary from the record gives the same city as
  the UI action (p7).
- Classes resolved at run time (`trees`, `funding`) hook the targets read from the live objects: flora layer vt+0x58,
  each department's vt+0x20.

## 5. Our mods' actions (stream mpmodcmd, 2026-12-03)

Evidence: `verify/mpmodcmd/RESULTS.md`. Shared header for the mods: `re/harness/src/sc3mp_mod.h`.

### 5.1 How a mod action becomes a command

A mod calls the sc3mp export `sc3mp_mod_cmd(cls, body, len)` at its commit point, after its own checks (the stock rule of
section 2). Same gate as the stock hooks (game thread, top level, not applying, session recording):

| return | meaning | the mod then |
|---|---|---|
| 0 `SC3MP_RUN` | no session, or this call is sc3mp's own apply | runs the action now (as without sc3mp) |
| 1 `SC3MP_RECORDED` | sent to the host for the next turn | does nothing now, shows "En cola: proximo turno" |
| 2 `SC3MP_REFUSED` | the session is between turns (prestart, resync), or the class is not allowed | does nothing, shows "Ahora no (entre turnos)" |

At the boundary sc3mp applies the record by calling the mod's apply export on every PC (the recording PC included):

| cls | id | body | recorded in | applied by |
|---|---|---|---|---|
| landfill | 22 | i32 x, i32 z | sc3landfill_empty (the "?" dialog's "Vaciar") | sc3landfill_empty_now(x, z): the paused path (do_empty), legal at a boundary (clock held, sim drained) |
| restore | 23 | u8 op, i32 x0, i32 z0, u32 type, i32 max_cost | op 1: sc3restore_apply / _apply_at (dialog "Restaurar", Vida util row); op 2: sc3restore_apply_all; op 3: rb_rebuild ("Reconstruir", dialog and row) | op 1 sc3restore_apply_at, op 2 sc3restore_apply_all, op 3 sc3resize_mp_rebuild (this PC's pending Mover is set aside for the call: rb_rebuild refuses while one is pending) |
| salt | 24 | none | salt_recalc (mods page, on OK) | sc3resize_mp_salt (salt_recalc_now) |
| tmpl | 25 | u16 index, u8 rot, i32 x, i32 z, u32 name_hash (FNV-1a of the template name) | tm_place from tm_build (the On-ramp tool's build in template mode) | sc3netmod_tmpl_apply(mgr, ...): checks the name hash, then check, funds, pieces, Withdraw, retile |
| undo | 26 | u8 redo | j_undo / j_redo (Ctrl+Z / Ctrl+Y, the undo buttons), sent only while the session is paused | sc3undo_mp_undo(player, redo): that mayor's latest applied entry (redo: earliest undone), or refused (section 5.4) |

### 5.2 Tool context tails on stock records

sc3resize's RELOCATE (Mover), PLOPOVER, ROTPLACE, ZONEDEMO and ROADOVER act only on a call the game's own tool makes, or
read the live "Construir sobre zonas" switch of the PC they run on. A session applies a recorded commit from sc3mp, so the
record carries what that context decided, as a tail after the section 4 body (written only when sc3resize.dll is loaded;
a record without a tail applies as before):

| cls | tail | apply |
|---|---|---|
| zone 1 | u8 xf: 0x80, 1 = the call came from the zone tool's Apply (SIMRCI 0x1000b7d0..0x1000b9d2), 2 = build over zones | when 0x81: sc3resize_mp_begin(kind 2), so zd_from_tool accepts sc3mp's call (ZONEDEMO) with the recorder's switch |
| net 3 | u8 xf after the asks: 0x80, 2 = build over zones | the commit goes through the manager's vt+0xf0 slot (sc3mp passes through while applying), so ROADOVER and sc3netmod's wrappers run; was SIMNTWRK 0x10014a23 directly |
| building 4 | u8 xf: 0x80, 1 = a building tool's call (key pointer - 0x108 is a tool), 2 = build over zones, 4 = Mover; u8 rotation; for a move also i32 cell[4] (moved building), u32 type, u32 key[3], i32 price_pct, u8 clearcost | when 0x81: through the layer's Place slot (vt+0x38 + 4 * kind) with sc3resize_mp_begin(kind 1): rl_layer takes the context, rp_commit sets the recorded rotation, a move finds the building at its cells again (refused on every PC when it is gone) |

The tail exports are `sc3resize_mp_bctx` (record time), `sc3resize_mp_flags` (bit 0 = build over zones),
`sc3resize_mp_begin` / `sc3resize_mp_end` (around one apply call).

### 5.3 Refused in a session

| action | why |
|---|---|
| corner on-ramps (3 points not in one line, the L-shaped case of FUN_1000abde) | stream mpactions records straight strips only (class `ramp` 31, section 7); a corner selection is refused with a chat line (`mp.ramp_corner`) |
| cheat codes | stream mpactions: cGZCheatCodeManager::SendCheatNotifications (SC3U vtable 0x004d7900 slot 0x28) is refused while a session runs, with a chat line (`mp.no_cheat`). Section 7 says why blocking was picked over routing |

4-piece plops are commands since stream mpactions (class `multi` 30, section 7).

### 5.4 Undo / redo in a session (stream mpundo, 2026-12-03; MP_DESIGN "Undo in sessions")

Evidence: `verify/mpundo/RESULTS.md`. Code: sc3undo.c section "multiplayer session", sc3mp_cmd.c `cmd_apply` / `undo_apply`.

- **Mayor of a record.** The host stamps the sender's player id (host 0) into the top byte of every record's `seq` when it
  takes the record (sc3mp_turn.c `host_take_cmd`); the low 24 bits stay the host order. Every PC reads the same id.
- **Journal at the apply.** `cmd_apply` calls `sc3undo_mp_begin(player, cls, press, paused)` before every record and
  `sc3undo_mp_end()` after it. City edits (classes 1..11 and `tmpl` 25) open a journal scope that records what a tool scope
  records in single player (occupant Insert / Remove, zone cells, altitude and water vertices, blocked cells, retiles,
  traffic bytes, funds); the other classes only close the previous entry. Same records in the same order = the same
  journal on every PC (each PC holds its own occupant pointers).
- **Paused only.** `paused` is the session's own pause (sc3mp_turn.c `turn_paused`, set when the pause command applies, the
  same boundary on every PC), not city+0x140 (a modal window raises that on one PC only). The first record applied while
  the session runs clears the journal, and an undo applied while it runs is refused. Why: the journal replays raw writes
  that are only right against the city the action left; the sim grows buildings on new zones, rewrites the traffic grids
  and removes occupants between turns.
- **Own actions, cells rule.** Undo takes the mayor's latest applied entry, redo the earliest undone one; a new entry by a
  mayor drops that mayor's undone entries. Refused when another entry made after it and still applied (undo), or for redo
  also an earlier one it was built on that is now undone, shares a cell: zone / blocked cells, the 4 cells around each
  altitude or water vertex, each inserted or removed occupant's cell rect (vt+0xd0). A road joining or crossing another
  mayor's road retiles its pieces, so it touches them.
- **Terrain presses.** Records of classes 5..11 end with `u32 press` (sc3undo_mp_press: the mouse press under way on the
  recording PC, 0 none); consecutive records of one press by one mayor are merged into one entry, as one press is one
  entry in single player. Static only: the test driver cannot press a terrain tool.
- **Not changed by an undo in a session:** the SIMSERV / SIMECO lookup caches (per process, not per city). Ring: 40
  entries across all mayors (a constant: undo.ini `steps` may differ between PCs).
- **Messages** (on the refused mayor's screen only, sc3mp_cmd.c `undo_apply`): mp.undo_conflict / mp.redo_conflict (name
  of the other mayor), mp.undo_none / mp.redo_none, mp.undo_pause (also when Ctrl+Z is pressed while the session runs:
  nothing is sent), mp.redo_funds.

## 6. Tool feedback and terrain strokes in a session (stream mpfeedback, 2026-12-04)

Evidence: `verify/mpfeedback/RESULTS.md`. Code: `sc3mp_fb.c` (new), `sc3mp_cmd.c` (stroke class, funds hook).

### 6.1 Stroke (class 27): raise / lower drags

A raise / lower drag is one tool step per mouse move while pressed (SIMDIRT 0x1001c514 -> tool vt+0x4c) plus one at the
release (0x1001c40e -> vt+0x48); a step is CanRaise / CanLower (DirtBag vt+0xf4 / +0xf8) -> demolition check vt+0x4c(idx, out)
-> CheckBudget -> demolish_t vt+0x5c(idx, out, 1, 0) -> Raise / Lower vt+0x118 / +0x11c(bounds, out, &cost, 0) on the 1-cell
bounds under the cursor [CONFIRMED @ SIMDIRT 0x10001cec, 0x10001a5d, 0x1000248f, 0x10002200]. Recorded per commit (classes
5 + 6 / 7), every step's checks ran on the ground before the drag: +37 % raised in the test. In a session the raise / lower
tools' step and press slots are wrapped: the tool's own step runs (label, sound), its demolish_t / Raise calls are taken by
the stroke, and each step the tool accepted adds its cell. At the boundary every PC runs the four checks and the two writes
per cell on the live ground (`stroke_apply`). A press is cut into stroke records every `SC3MP_STROKE_MS` (250, 0 = at the
release); the press id (sc3undo_mp_press) makes them one undo entry. `SC3MP_STROKE=0`: one record per commit, as before.
Stream mpactions (section 7) made the water drag (one step per move) and the level tool (one step at the release) strokes
too: tool classes 8 and 9.

### 6.2 Pending feedback (the acting PC only, view state only)

- Every record this PC sends is a pending entry until this PC applies it (FIFO, the player id in seq's top byte), the session
  ends, or 30 s pass. Its cells (zone / demolish rect, network cells, building footprint from the tool +0x116 / +0x117, stroke
  cells, trees, landfill / template anchor) are drawn in the cell highlighter (city view vt+0x8c, grid +0x6c, nibble 1 = tool
  colour) where the nibble is 0, redrawn when wiped, taken back before the record's own commit at the boundary.
- Its cost (stock tool classes: the tool's +0x34; networks: the drag's cost argument; strokes: the steps' costs; other
  classes: 0) is taken off GetTotalFunds (budget vt+0x10) for two callers only, by return address: the control bar's funds
  field (SIMUI 0x10026d43) and the four CheckBudget copies. A change posts message 0x229a8a90 (only the SIMUI control bar
  listens). `SC3MP_FB=0` (or `_MARK=0` / `_FUNDS=0`) turns it off.

## 7. The remaining player actions (stream mpactions, 2026-12-05)

Evidence: `verify/mpactions/RESULTS.md` (two games, 60 days, every boundary hash equal, saves equal at day 60, the APPLY
lines of both games equal entry for entry). Code: `sc3mp_cmd.c`. Classes and layouts: section 4.

| action | record | apply | note |
|---|---|---|---|
| Airport / Seaport / Landfill zones | `zone` 1 with zone type 14 / 15 / 17 (unchanged class) | as section 3.1 | proven: the zone tool (SIMRCI 0x1000b7d0) with menu ids 0x10003006 / 0x10003005 / 0x10003004 |
| Subway station | `building` 4, kind 3 (unchanged class) | as section 3.1 | proven. The p9 refusal was the spot: (71,28) is a zoned industrial cell. On an empty cell the subway plop tool (SIMGEOM 0x9d3f, menu 0x10004202) places it on both PCs |
| Bridge (a road drag over water) | `net` 3 with its asks (unchanged class) | at apply every vt+0x140 question is answered yes (owner decision, mpmodcmd) | proven: 2 of 10 river drags built a bridge on both PCs (one question, 0x28b). The other 8 got 0x28b then 0x285 and built nothing, on both PCs: the bridge builder SIMNTWRK FUN_1000122a checks the approach cells (-3 / -4 / -1 and the far side) through sc3_ntwrk_validate_tile_placement 0x1000986f, and any refusal asks 0x285 and returns 0 (line 928 of the export). The ground decides, the same on every PC |
| 4-piece plops (Theme Park, Military Base, University) | `multi` 30 at building layer +0x48 PlaceMulti (SIMGEOM 0x10006b7e -> sc3_geom_place_multitile 0x10006df6): coord, the 4 keys as the tool passed them, free | +0x48 on the same layer with the 4 recorded keys | proven with the Theme Park. The piece order is a cRZRandom pick made when the tool is created (SIMGEOM 0x1000a896), so the record carries all 4 keys. The lot is anchored at its min corner (bounds 244..253 x 135..144 from (245,136)) |
| On-ramps (straight strip) | `ramp` 31 at network manager vt+0xac FUN_1000abde(sel, &cost, ...): the 3 points of the selection (vtable SIMNTWRK 0x1002c184) and the cost word | vt+0xac with a point list built from the record | proven at Frankfurt's interchange (x 118..120, z 96): `cost in 0 out 225`. The cost word is 0 from the tool (SIMNTWRK 0x1000f9b7), compared with the funds at entry, and FUN_1000abde adds the strip's cost to it. Corner selections (3 points not in one line): refused with a chat line, section 5.3 |
| City name / description / mayor | `cityname` 29 at city vt+0x7c / +0x84 / +0x8c, only when the caller is SIMUI (the City Properties dialog) | the same slot with a string holding the recorded text | proven (city name and mayor) |
| Building style (City Properties) | `scheme` 28 at scheme vt+0x18 SetCityScheme, SIMUI callers only; carries STYLEPICK's pending mix | sc3netmod's STYLEPICK takes the mix, then SetCityScheme | proven (mix 0, "as the dialog") |
| Petitions | `petition` 18 (unchanged class) | applied only while the petition is still open: the petitioner manager's queue (city vt+0x1b4, *(mgr+0x28), sentinel **(queue+4), node {next, prev, rec}) holds the record with id at +0, closed flag at +0x13 | proven: both mayors answered petition 193 in the same pause. The first answer applied (ret 1), the second was refused on both PCs ("not open any more"). Record fields read: +0x11 lifetime, +0x13 closed, +0x14 persistent, +0x15 timed, +0x16 raised. Do NOT call vt+0x1c with a DWORD out: it fills a 0x44+ byte struct (FUN_10023539) |
| Level and water drags | `stroke` 27 with tool class 9 / 8 (section 6.1) | level: the height is read at the press vertex on the live ground at apply (DirtBag vt+0x4c), then CanLevel vt+0xfc, the clearing check vt+0x4c, funds, demolish_t vt+0x5c, Level vt+0x120. Water: per step SIMDIRT 0x10003220's checks and writes on the live ground | proven: `stroke level 1 step(s) ... 1 done ... height 65 read at (251,115)`, water strokes with done and refused steps equal on both. On a slope the stock level tool itself refuses at the press, so nothing is recorded |
| Disasters from a guest | `msg` 21 (unchanged class) | the host stamps it into the turn, every PC posts it (lockstep disasters) or the host runs it (host-only ones, mpdet) | proven with fire from the guest: the disaster menu's own command body cSC3CmdFireDisaster::Execute (SC3U 0x00411ed8, made by cSC3CmdFactory::CreateCommand 0x00411523 for menu id 0xc26ce54d) posts {0x6373D4E2, 0x621CDA33, 0, 0} through MessagePost; the guest's msg hook sends it to the host and both apply it at the same boundary |
| Cheat codes | refused while a session runs, chat line `mp.no_cheat` | none | hook: cGZCheatCodeManager vtable 0x004d7900 (.rdata) slot 0x28 SendCheatNotifications 0x0046ac27, the call DoDefaultCheatCodeProcessing 0x0046adbe makes after a match (the cheat dialog's Enter, cSC3CheatCodeEntryDialog::GZOnCommand 0x00428576 -> vt+0x30). Blocking was picked over routing because SendCheatNotifications notifies every registered cIGZMessageTarget (stock and third-party DLLs), so a routed cheat would have to be one class per cheat with a replay for each handler; blocking is one hook with no state |

## 8. Forced spans and one record per drag (stream mpforce, 2026-12-09, protocol v2)

Evidence: `verify/mpforce/RESULTS.md`. Code: `sc3mp_cmd.c` (h_net, sc3mp_net_group, net_apply_row, netrows_apply),
`sc3netmod_forcespan.c` ("MPFORCE"), `sc3netmod_bridgepick.c` (sc3_bridgepick_mp_ask, session apply in bp_question),
`sc3resize_roadmenu.c` (rdm_mp_group, untick).

- **`net` tail (v2, always written).** After the asks: u8 xf (0x80 | 2 build over zones), then the force tail
  `u8 0x46, u8 mode (0 none, 1 tunnel, 2 bridge), u32 bridge look key (0 = the game's own pick), u16 price factor in
  hundredths`. The mode is the recording PC's `sc3_force_span_get()`, 0 when its block refuses (road / rail only).
- **Apply.** `sc3_force_span_mp_begin(mode, mine, key, f100)` before the vt+0xf0 call, `_end` after: every PC runs the
  forced blocks with the recorded mode (the plan is computed from the cells and the terrain, identical in a session),
  answers their questions yes (ask_answer, as every session question), shows refusals only on the recording PC
  (`force_span_dialog_later` is quiet for another mayor's record). The local mode comes back after the call.
- **Bridge type window.** Never at apply. On the recording PC, before the record is sent, h_net calls
  `sc3_bridgepick_mp_ask`: it predicts the span (forced: the drag minus 4 cells each end; stock: the first run of water
  cells followed by a dry one), lists the candidates as bp_question does, opens the window when 2+ fit (No = nothing
  recorded), and returns the look key and this PC's bridgeprice factor. At apply bp_question lays that look when it is
  among the real span's candidates, at stock price x the recorded factor, else the game's own pick at the stock price.
  The turn engine does not pump while the window is open (`cmd_busy`).
- **One drag = one record.** roadmenu's Avenue / Boulevard row loop is bracketed by `sc3mp_net_group(nrows, cell_cost)`
  / `(0, 0)`. The rows' bodies are kept and sent as one `netrows` record (one row: a plain `net`). Apply = what
  rdm_build94 does: `sc3_force_span_batch(1)`, `sc3_force_bridge_batch(1)`, `sc3_force_span_rows` (forced rows planned
  before row 1; 0 = nothing built), each row through the `net` apply, batches closed. One record is one sc3undo journal
  entry, so a session Ctrl+Z undoes the whole drag (same rules: paused, own action, cells). `SC3MP_NETGROUP=0`: one
  record per row as before.
- **Mod-set check.** HELLO's manifest carries `env SC3NETMOD_FORCESPAN_ARMED=<mask>` (`sc3_force_span_caps`: tunnel,
  bridge, UNDER, FBWATER, chooser, price, question site, MPFORCE): a PC whose block failed to install is refused.
  `SC3NETMOD_FORCESPAN` (start mode) and `SC3NETMOD_BRIDGEPICK_AUTO` (test answer) are left out of the env compare.
- **Protocol 2.** A v1 peer would apply the v2 records stock or not at all: HELLO refuses the mix ("protocol version").
- Off: `SC3NETMOD_MPFORCE=0` (sc3netmod: the old rule, boxes greyed in a session).

### 8.1 Avenue / Boulevard rows under a bridge (stream mpunder, 2026-12-11; no record change, protocol stays 2)

AVUNDER (single player since 2026-12-10) had three session guards that kept the stock refusal in a session: the Road
panel's red-row question `sc3_under_row_ok` (asked on the recording PC, at record time) answered 0, the all-rows plan
`avu_plan_rows` ran only inside the apply, and the twin drop preference `avu_rows_want` was off. Now (`avu_mp_ok`,
sc3netmod_forcebridge.c, switch `SC3NETMOD_MPUNDER=0`):
- record time, recording PC only: the panel question and the dry plan run as in single player (a refusal shows there and
  nothing is sent);
- apply, every PC: `netrows_apply` already calls `sc3_force_span_rows(nrows)` before row 1, which sets the row count, so
  the plan, the crossing writes, the twins (drop preference, only inside the apply) and the road pass after the crossings
  run from the record's cells and row count on every PC. One record = one session undo entry, as for any netrows drag.
- An older sc3netmod.dll is refused by the manifest's file check (`SC3NETMOD.DLL differs from the host's`).
Checked: verify/mpunder/RESULTS.md (two games, cells and vertex heights equal to each other and to single player after
each drag, the undo and the redo; saves byte-identical; each game reloads its own save).
