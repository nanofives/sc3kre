# MULTIPLAYER_PLAN.md: what multiplayer SC3U could have, and what to prove first

Stream mpplan, round 2026-12-02 (`re/sessions/ROUND_2026-12-02_simtropolis_feedback.md`). Owner ask: plan possible
multiplayer, no code. Players: thronekidd and NicoMT (Simtropolis 2026-11-29), maybe from the dead Exchange button.

Evidence comes from static reads only: `re/ghidra_export*/`, the CodeView tables in `original/retail_2.0.949/`,
the iOS export, `re/analysis/`, `verify/*/RESULTS.md` and the project memory. Nothing here was run in the game for
this stream. Exe addresses are CodeView-named (`[CV]`). DLL names are tracker names or `[CV-COPY]` hints, cited with
the module. Disassembly read for this plan is marked `[DISASM]`. Counts made with grep over the exports on
2026-12-02 are marked `[GREP 12-02]` and count call-site lines, not runtime events. Cost figures are estimates in
child rounds, not measurements.

## 0. Verdict

The game has **no sim-state networking at all**. What it ships is an internet layer built around chat: an IRC
client, DCC file transfer of files, city views and screenshots between chat users, HTTP/FTP clients and an HTML
browser for the old Exchange. Its servers are gone. The one "sim message" it can send is a line of text for the news
ticker. So every multiplayer mode is ours to build, and the options split cleanly on one question: **does it need
two copies of the simulation to stay identical?**

Ranked by value for cost (1 = do first):

| rank | option | needs identical sims? | first proof | cost (estimate) | risk |
|---|---|---|---|---|---|
| 1 | **A. Region of neighbour cities** (async, real players as your 4 neighbours) | no | edited neighbour records load and drive the Neighbours dialog and deal offers | 1-2 rounds for v1 (shared folder) | low |
| 2 | **B. Turn-based co-op mayor** (one city, hand the save back and forth) | no | a city saved on PC 1 loads on PC 2 with the same mod set, and a mod-set mismatch is caught before load | 1-2 rounds | low |
| 3 | **C. Spectator** (watch a friend's city, refreshed from autosaves) | no | a viewer can reload a refreshed save without losing its camera, at a freeze players accept | 1-2 rounds | low-medium |
| 4 | **D. Loose co-op with periodic resync** (both build live, host save corrects drift every few minutes) | no, drift is corrected | a remote player's tool action can be replayed from (tool, cells, ids) on the other PC | 3-5 rounds | medium |
| 5 | **E. Lockstep co-op** (both build live, sims stay identical) | **yes** | two games from one save, same input, stay byte-identical for N days once the clock seeds are pinned | 6-12 rounds after the proof, open-ended if the proof fails | high |
| 6 | F. Server-authoritative (host simulates, clients only view and send commands) | no | a cheap state stream exists (it does not: the only full state is a 0.4-4.4 MB save) | not recommended | very high |

Plus a zero-code baseline players can use today: remote play of one game (section 3.0).

**Smallest first experiment recommended:** experiment **A1** (section 5), offline and without game code: rewrite
the 4 neighbour records of a saved city (name, mayor, population) with an extended `re/tools/neighbor_layer.py`,
load it in a dev tree, and read the Neighbours dialog and the next deal offers. It proves the visible half of option A
in an afternoon. The gate for anything live (D, E) is experiment **E1**, a Frida-only twin run that tells whether
pinning the clock seeds makes two games identical. Run E1 before promising live co-op to anyone.

## 1. What the game offers to build on

### 1.1 Built-in networking (SC3U.exe and GZWWWD.DLL)

`SC3U.exe` imports `WSOCK32.dll` by ordinal, including `listen` (13), `accept` (1), `bind` (2), `recvfrom` (17),
`sendto` (20) and `WSAAsyncSelect` (101) (import table read 2026-12-02). The CodeView objects behind it
`[CV, original/retail_2.0.949/cv_functions.tsv]`:

| object | what it is | anchors |
|---|---|---|
| `sc3app\SC3Internet.obj` | `cSC3Internet`: connection state, prefs, main server URL, City Exchange URL / user / password / serial, ad and ticker downloads, internal and external browser | `cSC3Internet::Init` 0x0041367a, `ReadPreferenceOverrides` 0x00417c23, `GetCityExchangeURL` 0x00417570 |
| same | `cSC3ChatSystem`: IRC chat, rooms, friends, nicknames, DCC | `StartChat` 0x004193ef, `DoDCCMessage` 0x0041a088, `SendSimMessageToCurrentRoom` 0x00419542, `SendSimMessageToUser` 0x00419620, `DispatchReceivedChatSimMessage` 0x00419737 |
| same | `cSC3TransferSystem`: send / receive between chat users | `SendFileSendRecvRequest` 0x0041eb0b, `ProcessSendRecvRequest` 0x0041e100, `InitiateTransfer` 0x0041e79d, `TakeSnapshot` 0x0041d29a |
| `Network\RZIRCClient.obj` | the IRC protocol client (281 functions) | `cRZIRCClient::SendCTCPMessage` |
| `NetworkWin32\RZNetSocket.obj` | Winsock wrapper: stream sockets with `Accept` and `Connect`, datagram sockets with `Read` / `Write` | `cRZNetStreamSocket::Accept` 0x0049de13, `Connect` 0x0049dd63, `cRZNetDatagramSocket::Write` 0x0049d74a |
| `Network\RZSimpleFileTransfer.obj` | a one-file client / server over a socket | `cRZSimpleFileTransfer::ServeFile` 0x00498ee3, `GetFile` 0x00498ff1 |
| `Network\RZHTTPClient.obj`, `RZFTPClient.obj` | HTTP and FTP job clients with worker threads | `cRZHTTPClient::AddNewGetJob` 0x004b7d28, `cRZFTPClientLowLevel::FTPSendFile` 0x004bbd7a |
| `NetworkWin32\RZNetManager.obj` | dial-up (RAS) and "is the network up" | `cRZNetManager::DoManualDialup` 0x0049ba42 |

`GZWWWD.DLL` is a second, separate HTTP/FTP/cookie/cache client (`re/analysis/GZWWWD_CLUSTER1.md`: HTTP worker
0x1001301c, FTP worker 0x10019ca4, cookie jar 0x10002f49). The analysed slice (25 of its 1,768 exported functions) holds networking only, no sim tick.

What the chat could carry, read from the bodies:

- **Sim messages are news-ticker text, not sim state.** `SendSimMessageToCurrentRoom` 0x00419542 formats
  `CHATSIM 3KSim: %u %u %u %u "%s"` (`szFormatForChatSimMessage` 0x004f53e4 -> 0x004f5420) with a checksum from
  `GetChecksumForChatSimMessage` 0x004196f9 (three dwords and the text, each XOR 0x1431, summed) and sends it as an IRC
  CTCP to the current channel. On receipt `DoMiscCTCPMessage` 0x0041a7d4 matches `CHATSIM` and calls
  `DispatchReceivedChatSimMessage` 0x00419737, which builds message `0xa460ed02` with the text and hands it to the
  message server `RZ::MS()` vt+0xc. `0xa460ed02` is the message `cSC3Newscast::DoMessage` 0x004213db handles and SCENARIO
  `sc3_scenario_cmd_shownewsticker` 0x1000a514 sends `[GREP 12-02]`. No direct caller of either Send function exists in
  the exe export: they are reached through the vtable only `[UNCERTAIN: a caller in a DLL through the chat interface
  was not searched]`.
- **DCC transfers have three kinds**: `file`, `view`, `screen` (strings `DCC SEND %s %u %u %u` 0x004f7094,
  `DCC SENDVIEW ...` 0x004f7078, `DCC SENDSCREEN ...` 0x004f705c and the RECV twins, in the bodies of the transfer
  functions above). Each asks the other user first (`"%s would like to send you a %s"` 0x004f6ec4). Whether `file`
  accepts a `.sc3` is `[UNCERTAIN: the file filter in SendFileSendRecvRequest was not read]`. DCC needs a direct TCP
  connection between the two PCs, which home NAT usually blocks.
- **Server addresses are configurable.** `ReadPreferenceOverrides` 0x00417c23 reads `[Internet]` keys
  `MainServerURL`, `ChatServerURL`, `UserNickname`, `UserPassword`, `CityExchangeUser`, `CityExchangePassword`,
  `CityExchangeSerialNumber`, `DownloadDirectory`, `RequireScreenshotSend/RecvAuthorization`,
  `SystemRequiresManualDialup`, `GraphicQuality0to100` with `cRZIniFile::ReadEntry` from an INI in the Apps folder
  (`SL::ADir` + a name from `SL::SC3()`; `[UNCERTAIN: exact file name, Apps\SC3U.ini is the candidate]`). The live
  install's `Apps\SC3Net.cfg` (binary prefs) contains `irc://www.simcity.com:6667/Welcome`, a server that no longer
  exists.

**Use for us:** a chat lobby could come back by pointing `ChatServerURL` at an IRC server we or the players run
(experiment X1, optional). Nothing in the networking layer helps keep two cities in sync. For transport, our own
code in a mod DLL (WinHTTP or Winsock) is simpler to secure and debug than driving the 1999 IRC/DCC stack.

**The iOS build is no help here.** `ghidra_export_ios` has `GameContext::Network_StartHost` 0x00051dc4,
`Network_ConnectToHost` 0x00051d78, `Session_IsMultiplayer` 0x00052f0c, `enContext::TestPrivMultiplayer` 0x0003d42c.
Their bodies call only `objNode::_find`, `Session::setTransportAddress` and `StateMachine::processCommand`: a generic
session state machine of the mobile framework with no city or sim call `[iOS-HINT, bodies read]`.

### 1.2 The sim clock and tick (SIMCITY.DLL)

Full notes: `re/analysis/SIMCITY.md` section 3. Facts that matter for multiplayer:

- **Ticks come from a catch-up loop on the clock's own thread** `[DISASM @ SIMCITY 0x1000a854]` (this body is not in
  the export, `SIMCITY.md` listed it as OPEN). Under the clock lock `+0x6c`, if the pause count `+0x54` is 0: add
  `timeGetTime() - [+0x58]` to the accumulator `+0x5c`, then
  - if the bucket-1 list `+0x04` or the bucket-2 list `+0x08` is non-empty: `while acc >= [+0x68]` call tier 1
    `0x1000a915` and subtract `+0x68`;
  - otherwise: `while acc >= [+0x60]` call the day tier `0x1000aa4d` directly and subtract `+0x60`.
  (A tier-2-only loop at 0x1000a8b0 is unreachable: it sits behind a repeat of the same empty-list compare.)
- `+0x60` = ms per day = `86400000 / speed`, `+0x68` = `+0x60 / 24 / 60`, floored to `DAT_10017278` = **50 ms**
  `[CONFIRMED @ 0x1000a066, data read]`. Tier divisors `DAT_10017280` = **60** and `DAT_1001727c` = **24**
  `[data read]`: tier 1 = a game minute, tier 2 = a game hour.
- Speeds 1..4 set `+0x50` to 10080 / 43200 / 129600 / 525600 = 8571 / 2000 / 666 / 164 ms per day (memory
  `project-sim-hotkeys`, message `0xc2684065`).
- If tier-1 mode ran at speed 4 the 50 ms floor would make a day last 60 x 24 x 50 ms = 72 s, so normal play runs in
  day mode with buckets 1 and 2 empty `[UNCERTAIN: inference from the measured day rates, verify by reading the two
  list heads at runtime]`.
- **Sim work runs inside those callbacks**, on one busy sim thread, and the clock waits on it: Europolis 1024 at
  speed 4 had "one sim thread at 93-99%, the clock waits on it" (`re/analysis/PERFORMANCE.md` Finding 15, lines
  361/368). The day tier fires, in order: daily list `+0x0c`, weekly `+0x10`, monthly `+0x14`, yearly `+0x18`, due
  alarms `+0x1c` `[CONFIRMED @ 0x1000aa4d]`.
- Holds: the user pause is `city+0x140` (message `0xc2a35d7e` / `0xc2a35d80`, SIMCITY 0x10002fa6). The hidden hold
  is `cISC3City::SimHiddenPause` SIMCITY 0x100058ac on `city+0x144`, which pauses the clock (memories
  `project-sim-hotkeys`, `project-popslow-modal-pause`). Clock pause / resume: 0x1000a0ec / 0x1000a145.

**Consequence:** with day mode on, the sim changes state only at day ticks (and when the game thread applies a
command). The sim after day N is a function of (start state, the sequence of day ticks, the commands applied
between ticks, the RNG seeds). Wall time decides only *when* a day runs. That is the property lockstep needs, and it
gives a natural turn: one game day.

### 1.3 Where the sims would differ (determinism inventory)

| source | evidence | fix for a lockstep build |
|---|---|---|
| **`cRZRandom` seeded from the clock** | `cRZRandom::Seed(-1)` uses `timeGetTime()` (one copy per module: SIMCITY 0x1000addd, SIMRCI 0x10039a7f, SimTransit 0x1001145a, SIMNTWRK 0x1001f217, SIMMISC 0x1002fcb5, SIMBABLD 0x1205691e, exe 0x00473dc4, others by the same 27-byte body). **About 170 construction sites pass -1** across 19 modules `[GREP 12-02]`, many of them function locals built per call (SIMADV: 18 functions). Memory `project-lotgrow-nonsquare-growables` already met this: "two runs never compare". | hook each module's `Seed`: replace -1 with a value from a shared, deterministic sequence |
| `cRZRandom` seeded from elapsed real time | `cRZTimer::GetElapsedTime` (QPC delta, body SIMMISC 0x1002f9e4) as the seed at SIMADV 0x10019f09, 0x1001a4ae, 0x1001a581, 0x1001a85f (timer `DAT_10038748`) and SIMMISC 0x10016678, 0x1001701e, 0x100170e6, 0x1001761c, 0x10018f14 (timer `DAT_10049ec0`, started by `sc3_neighbordeal_init` 0x100149e3), 0x100285bb (`DAT_10049f38`) | patch these 10 seed sites (or the per-module `GetElapsedTime` while the caller is a seed site) |
| explicit `timeGetTime() >> 1` | SIMMISC 0x1001b1a4 seeds `param_1+10` with it | patch the one site |
| CRT `rand()` | imported by SIMDSTR, SIMECO, SIMRCI, SIMSERV, SIMSPR, SIMUI, SimTransit (import tables). State is **per thread**: `rand` reads and writes `_getptd()+0x14` in both `SysWOW64\msvcrt.dll` and the shipped `Apps\MSVCRT.DLL` `[DISASM]`. No sim DLL imports `srand`. | deterministic if the same calls run on the same thread in the same order; seed it explicitly at session start anyway `[UNCERTAIN: initial per-thread value, CRT source says 1]` |
| sim work off the sim thread | sc3perf `traffic_mt` routes trips on 8 worker threads and hands results back through rings (`PERFORMANCE.md` Findings 20-21) | force `traffic_mt=0` in a lockstep session, or make the merge order deterministic |
| game-thread actors | the visible vehicles run on a real-time heartbeat, the same paused or running (`STRTSIM.md`, "visible vehicles are a real-time animation", SC3U 0x00426140). Whether any game-thread actor (fire trucks, police, disaster actors) writes sim state is `[UNCERTAIN]` | E1 measures it: disasters off, then on |
| order of player commands | tools apply on the game thread whenever the player clicks (section 1.5); two peers would interleave them differently | apply every command at a day boundary in one global order |
| pointer-keyed containers | heap addresses differ between processes. If any sim pass iterates a container ordered by pointer, order differs `[UNCERTAIN: not searched]` | E1/E2 will show it as a divergence that survives the seed hooks |
| x87 floating point | same binary and default control word on both PCs `[UNCERTAIN: transcendental results across CPU vendors]` | E2 runs across two different PCs |
| caches that saves include | after undo, "crime/pollution module-global caches" differ while the city is the same (memory `project-undo-mod`, `verify/undo_spike`) | compare saves per section, exclude cache-only differences once named |

### 1.4 Saves: the only full-state snapshot

- Format: an `.IXF` container with a QFS-compressed city blob (`re/analysis/formats/CITY_SAVE.md`), read and written
  offline by `re/tools/city_parse.py`, `city_sections.py`, `city_write.py`, `city_roundtrip.py`. Section-level
  compare: `re/tools/undo/cmp_saves.py`, `secbytes.py`, `snapdiff.py`.
- Sizes on disk (`Cities\`, 2026-12-02): 256 cities 0.45-0.85 MB (Liverpool 445,812 to Moscow 845,407 bytes),
  "Big One" (1024) 4,401,780 bytes.
- Time: a save froze Frankfurt 1.5-2.7 s with the game's progress box and about 0.3 s with it hidden
  (`verify/autosave/RESULTS.md` lines 24, 61, 73). A 256 city: 1.0-1.2 s to snapshot, about 2.4 s to undo by load
  (`verify/undo_spike/RESULTS.md` line 199); a load is an end-session (731 ms) plus a new city (1873 ms) (lines
  100-101). "Big One" loads in 11 s (sc3resize + sc3bigcity) to 14 s (full set) (lines 192-193).
- Commands: save = COM command CLSID `0x410438DD` with a path, load = `0x610438A4` (SC3U 0x004108f3, File menu; recipe
  in `re/harness/src/sc3undo.c` lines 239-250, memory `project-autosave-mod`). `DoSaveCity` (city vt slot 49,
  0x1000ebe6) is `return 0`.
- **Two saves of the same paused state are byte-identical** (memory `project-undo-mod`: "paused saves are
  byte-identical, so before==after-undo is an exact test"). **A save right after a load is not byte-identical to the
  file it loaded** (`verify/undo_mod/RESULTS.md` "Found and fixed" item 4). So any compare must start from a state both
  sides reached the same way: both load the same file, then both save at the same day.
- Loading a city the stock game cannot read crashes or exits: stock exits within 2 s on any 1024 file
  (`verify/autosave3/RESULTS.md` line 44), an unpruned overlay `CSATTRIB.IXF` crashes the load (memory
  `project-stale-csattrib-crash`). A shared city is only safe between players with the same mods and packages.

### 1.5 The command path: how a placement reaches the sim

The undo mod already intercepts every map-changing tool and records the game's own writes
(`re/harness/src/sc3undo.c` lines 655-700, memory `project-undo-mod`):

- Tool Apply is vtable slot `+0x48`, `__thiscall(tool, arg)`, `ret 4`, on: SIMRCI zone tool 0x1004c06c (Apply
  0x1000b7d0, every zone type and de-zone), SIMNTWRK road 0x1002bef8, highway 0x1002bfa0, rail 0x1002c048, subway
  0x1002c0f0, pipe 0x1002c328, power 0x1002c280, on-ramp 0x1002c1d8, SIMGEOM plop tools plain 0x10029504, shoreline
  0x10029734, plumbing 0x100295e4, subway 0x1002968c, multi 0x100297a4. For the query tool, Apply takes a cell
  coordinate in 8.8 fixed point (`re/analysis/PICKER.md`, SIMGEOM 0x1000b6b4). Terrain tools commit on every mouse
  move while held.
- The writes under a tool: occupant Insert / Remove (SIMGEOM occupant manager vtable 0x10029e24 +0x3c 0x1000df50 /
  +0x48 0x1000e2c0), zone cell and rect (SIMRCI 0x1004d274 +0x3c / +0x38), DirtBag altitude / water table / block
  (0x1002046c +0x84 / +0x80 / +0x88 / +0x15c), budget Withdraw / Deposit (SIMMISC vtable 0x1003c550 +0x14 / +0x18).
- Many writes land after Apply returns (deferred retile of about 200 occupants per bulldoze, SimTransit grids).
  Re-running the retile instead of logging it was not exact (memory `project-undo-mod`).
- Other state-changing commands outside the tools: disasters (`cSC3CmdFireDisaster::Execute` and nine siblings, plus
  dispatch commands, all `[CV]` in `sc3app\SC3DisasterCmd.obj`, e.g. `cSC3CmdFireDisaster::Execute` 0x00411ed8), budget, taxes and ordinances (SIMMISC budget object),
  neighbour deal answers, speed and pause, petitions and rewards. Each is one more command type to carry.
- Driving tools from code works: posted Win32 clicks reach the WndProc but tools do not act, GZ events through the
  window manager (vt+0x64) do; scripted drags place at the drag's end point (memory `project-undo-mod`); the picker and
  relocate mods call Apply / CanPlace / Place on tool instances directly (`PICKER.md`, `RELOCATE.md` line 27).

**Use for us:** a command can be described at tool level as (tool class, tool settings such as building id or
zone type, start and end cells), replayed on the other PC through the same tool. The undo journal is the check: both
PCs should log the same list of (cell, id) writes for one command.

### 1.6 Neighbour cities: what the game already models

- Section `{type 0xc2910e7d, group 0x82937b60}` holds 4 neighbours (one per map side) with name, mayor, population,
  6 connection counts, then the active and pending deals and the edge cells (`re/tools/neighbor_layer.py` header;
  load SIMMISC 0x10014ae3, save 0x10015378). The parser reads all 849 bytes of Europolis. `build()` today rewrites
  only edge cells and counts, not names or population.
- New city: `sc3_neighbordeal_init_neighbors` 0x10016678 gives each neighbour population `RandomUint32Uniform(13000)
  + 2000` and a random name pair from a string table `[CONFIRMED @ lines 37-44]`, seeded from elapsed real time.
- **Neighbour population drives deal size**: `*(mgr + side*0x54 + 0x78) * DAT_10049740` in
  `sc3_neighbordeal_compute_offer` 0x1001761c (lines 186, 212, 233) and `sc3_neighbordeal_make_offer` 0x100170e6
  (lines 185, 224). Whether the game ever grows that population after creation is `[UNCERTAIN: no writer other than
  init and load found in this pass]`.
- Deal types 0/1 power, 2/3 water, 4/5 garbage; a deal needs a matching connection on that side, else the validator
  0x10018cd5 cancels it with a penalty (`PORTS_AIRPORTS.md` 4.3, `neighbor_layer.py`). Connections also raise demand
  through `[ConnectionValveEffects]` (road +12000, rail +25000, highway +10000/+7000, subway +25000,
  `PORTS_AIRPORTS.md` lines 100-121).
- Deal cash is monthly quantity x rate, quantities from `UnitsPer1K x population / 1000` and the `NeighborDeals.ini`
  tunables (`SIMMISC.md` S10).

**Use for us:** the game already shows four neighbour cities with names, mayors, populations and trade. Replacing
the invented ones with real players' cities needs no change to how the sim runs.

### 1.7 Two games on one PC (for the experiments)

`SC3MODS_MULTI=1` renames the single-instance mutex per process (`re/harness/src/sc3mods.c` line 354,
`sc3modldr.c` line 241), and `sc3dev.ps1 run` sets it. Two games in one tree collide on exclusive resource opens, so
use two trees (memory `project-exclusive-resource-open`). `-Stock` loads only `sc3winonly.dll`
(`CHILD_PROTOCOL.md` section 2); whether the mutex rename also applies on that path is `[UNCERTAIN: check before E1]`.

## 2. Pieces every option shares

1. **Mod-set manifest.** Before a city crosses PCs, both sides compare a manifest: mod DLL names and versions,
   `sc3mods.ini [mods]`, netmod ledger / package list, bigcity size. A mismatch blocks the load with a message
   naming the difference. This is what stops the crash classes in 1.4.
2. **Untrusted files.** A city from another player is input to a 1999 parser. Validate the container with
   `city_parse.py`-equivalent checks in the mod (IXF index bounds, QFS sizes, known section sizes) before handing it
   to the game, and say plainly in the README to share only with people you trust.
3. **Transport, smallest first.** (a) A shared folder: any sync tool the players already use (OneDrive, Dropbox,
   a LAN share). Zero server. (b) An HTTPS relay: a small service that stores files and short JSON records. Hosting,
   cost and moderation are an owner decision. (c) Direct TCP between PCs for live modes, with the host's port
   forwarded or a relay in between. The game's IRC / DCC stack is not needed for any of these.
4. **UI.** A mods-page row and one in-game window per mode, built like the other mod windows (memory
   `project-simui-window-model`). Spanish and English text from the start. The Exchange button (stream exchbtn) could
   later open a "Multiplayer" window instead of a web page.

## 3. Options, small to large

### 3.0 Baseline: remote play of one game (no code)

What a player sees: one person runs the game, a friend sees the screen and shares the mouse through a remote-play
tool (Parsec, Steam Remote Play Together). Works today with one cursor between two people. We do not test or support
third-party tools, so this is a line for the forum reply only. Our "never take over the real mouse" rule is for our
own test sessions, not for players.

### 3.1 Option A: a region of neighbour cities (asynchronous)

**What a player sees.** In "Multiplayer > Region", a player joins a region (a shared folder or a region code). Each
of their four map sides can be linked to another player's city. The Neighbours dialog then shows the real city name,
mayor and population (updated whenever that player saves), and deal offers scale with the real population. Later
versions: a power or water deal with a real neighbour shows up on both sides; a road / rail / highway link to a real
neighbour raises demand more when that neighbour is big.

**How it works.** No live connection and no shared sim. On save, the mod writes a small record (city name, mayor,
population, date, edge connection counts per side, active deals) next to the save and to the region store. On load
and once a game month, it reads the linked players' records and writes them into the 4 neighbour records in memory
(SIMMISC deals manager, population at `+side*0x54+0x78`), or offline into the save through `neighbor_layer.py`.

**Prove first.**
1. Rewritten names, mayor and population load cleanly, show in the Neighbours dialog, and move deal offers (1.6).
2. The game does not overwrite them on its own between loads (no population writer found yet).
3. Where the in-memory record lives at runtime (mgr pointer `citySim+0xf4`, `neighbor_layer.py` header) so the
   monthly refresh does not need a reload.

**Smallest experiment:** A1 (section 5).

**Cost / risk.** v1 (names + population, shared folder): 1-2 rounds. Paired deals (both sides see the same deal):
1-2 more, with one design question, which side's money moves first when one player is offline for weeks. Low risk: a
bad record changes four labels and a multiplier, and the city still loads without the mod.

### 3.2 Option B: turn-based co-op mayor (one city, save hand-off)

**What a player sees.** Two to four friends share one city. Whoever holds the city plays. "End turn" saves, uploads
and passes it on (after N game years or when the player chooses). The next player gets a notice, the mod downloads
the city and loads it. A turn log shows who did what (from the undo journal summary: cells zoned, pieces built,
money spent).

**How it works.** Save and load through the game's own commands (1.4). A lock file in the shared store says who
holds the city, with a version counter so two people cannot both play the same turn.

**Prove first.**
1. A save from PC 1 loads on PC 2 with identical mods, and the manifest check refuses a mismatch before the game's
   loader sees the file.
2. Ownership is safe when a player quits mid-turn (lock timeout, last good save kept).

**Smallest experiment:** B1 (section 5).

**Cost / risk.** 1-2 rounds. Low risk: everything is the game's own save and load.

### 3.3 Option C: spectator (watch a friend's city)

**What a player sees.** "Watch" lists friends who share their city. The viewer's game loads the friend's latest
autosave and reloads it every few minutes, read-only (tools disabled). Each reload is a short freeze.

**How it works.** The host side is sc3autosave plus an upload (about 0.3 s freeze on Frankfurt with the box hidden,
1.4). The viewer polls and loads (about 2.6 s per load on a 256 city, 11-14 s on "Big One"). The viewer's camera,
zoom and rotation are read before the load and put back after.

**Prove first.**
1. The camera can be restored after a load (camera fields known to the cityzoom and overscroll mods, memories
   `project-cityzoom-steps`, `project-overscroll-mod`) `[UNCERTAIN: never tried across a load]`.
2. Repeated loads in one session stay stable (memory `project-reload1024-refcount`: a second-load crash on 1024 was
   a cross-thread refcount race in STRTSIM, fixed by sc3perf `STRTSIM_REFCOUNT`, so 1024 viewers need a soak).

**Smallest experiment:** C1 (section 5).

**Cost / risk.** 1-2 rounds. Low-medium: repeated loads are the risk, and 1024 cities freeze for many seconds.

### 3.4 Option D: loose co-op with periodic resync

**What a player sees.** Two or more players build in one city at the same time. Each sees their own actions at
once and the other player's actions within a second. Growth may differ a little between screens, and every few game
months (or minutes, a setting) everyone's city is replaced by the host's, with a short freeze.

**How it works.** Every peer runs its own sim. Commands (1.5) go to the host, which numbers them and sends them to
everyone; each peer applies them in that order through the tool path. No determinism needed: drift is erased by the
resync, which is option C's reload applied to all clients. Money is the host's value after each resync.

**Prove first.**
1. **Tool-level replay**: a command recorded on PC 1 as (tool class, settings, cells) and replayed on PC 2 through
   the same tool produces the same journal writes when both cities start equal. This is the core new piece, shared
   with option E.
2. The resync is fast enough on the cities people play (256: about 2.6 s, 1024: 11-14 s, 1.4), and the camera
   restore from C.
3. Commands that are not tools (budget, ordinances, deals, disasters) either replay or are host-only.

**Smallest experiment:** D1 (section 5), in one PC with two trees.

**Cost / risk.** 3-5 rounds. Medium risk: the command surface is large (1.5) and each tool class has its own
settings to carry. A v1 can limit clients to zoning, networks and plopping, with budget and disasters host-only.

### 3.5 Option E: lockstep co-op (identical sims)

**What a player sees.** Like D, but the city is the same on every screen, there is no resync freeze, and the game
pauses briefly when the slowest player falls behind.

**How it works.**
- Start: the host saves, sends the file, and **every peer including the host loads that file** (1.4: a save after a
  load differs from the file, so the host must reload too).
- Seeds: the mod hooks every module's `cRZRandom::Seed`, the 10 elapsed-time seed sites and SIMMISC 0x1001b1a4
  (1.3), and gives each a value from a session seed.
- Turns are game days. Every command is sent to the host, which stamps it with a sequence number and the day it
  applies in. A peer applies stamped commands for day D only while it is in day D, in sequence order, on its game
  thread under the hidden hold (`SimHiddenPause`, the undo mod does the same with city vt+0x21c / +0x220). A peer does
  not run day D+1 until the host's "day D closed at sequence S" arrives: a wrapper on the day tier `0x1000aa4d` (or on
  the clock body 0x1000a854) skips the tick and clears the accumulator `+0x5c` until then. With the host deciding the
  order, a player's action shows after one round trip at any speed. At speed 4 (164 ms per day) a 100 ms round trip
  would slow the game, at speeds 1-3 (8571 / 2000 / 666 ms per day) it should not.
- Desync check: every N days each peer pauses at the same day, saves, and sends a hash per section
  (`secbytes.py`-style). A mismatch names the layer, then the host's save resyncs everyone (option D's path as the
  fallback).
- Session rules: sc3perf `traffic_mt=0` (1.3), same mod set (2.1).

**Prove first, in this order.**
1. **E1: seeds are the whole story on one PC.** Two games, same save, no input, same speed, both stopped at the same
   day, saves compared per section. Stock first (expected to differ), then with the seed hooks. If they still differ,
   the differing sections name the next source (game-thread actors, pointer order, caches).
2. **E2: across two PCs** (x87, CPU vendor, Windows version). Same as E1 on MARIANO-PA and LIVING-PC.
3. **E3: the same commands keep them identical.** D1's tool replay inside E1's harness: one command list applied at
   the same days on both, saves identical after.
4. Only then build the network layer.

**Smallest experiment:** E1 (section 5).

**Cost / risk.** 6-12 rounds after E1-E3 pass. High risk: if E1 shows divergence that the seed hooks cannot remove
(for example a sim pass that iterates heap pointers), every such source must be found and patched one by one with
no upper bound. E1 is cheap and decides whether this option exists.

### 3.6 Option F: server-authoritative (not recommended)

The host simulates, clients only render and send commands. The game has no state stream: the only full state is the
save (0.4-0.85 MB on 256, 4.4 MB on 1024, 1-2.6 s on 256 to save or load, 1.4). Per-day deltas would need a diff and
apply path for every sim layer's private memory, which the save sections only partly decode (`city_sections.py`
reports most sections raw). Option D gets most of the player-visible result (host decides, clients follow) for a
fraction of the work. Revisit only if E fails and D's resync freeze turns out to be the main complaint.

## 4. Recommended order

1. **A1** (hours, offline) and **B1** (hours, two trees on one PC). If both pass, build A v1 and B v1 together in one
   round: they share the manifest check, the shared-folder store and the multiplayer window.
2. **E1** (one round, Frida only, no mod build). It decides the fate of option E and tells D how far peers drift
   between resyncs.
3. **C1** and **D1** next, since they share the reload-with-camera and tool replay pieces with D and E.
4. Decide D vs E on E1-E3's results.

Owner decisions needed before building: (1) shared folder only, or also a hosted relay (who hosts, cost,
moderation, privacy of uploaded cities and nicknames); (2) whether multiplayer lives behind the Exchange button
(stream exchbtn makes that button configurable); (3) which modes get announced on Simtropolis, given that E is not
yet known to be possible.

## 5. First experiments (protocols)

Each runs in its own dev tree(s) (`sc3dev.ps1 new`), windowed, posted input or Frida only, under the test slot,
pictures into `verify/<name>/owner_shots/`. Predictions are written before the run.

**A1: neighbour records from outside** (offline + one load).
1. Extend `neighbor_layer.py` with `set_neighbor(side, name, mayor, population)` that rewrites the head bytes
   (strings are u32 length + bytes, so later offsets shift: rebuild the head, keep deals and edges verbatim).
   Round-trip check: parse(build(parse(x))) == parse(x) on all 15 shipped `.sc3`.
2. Write Frankfurt with sides 0-3 renamed (`Ciudad Test 0..3`), mayors set, populations 1,000 / 50,000 / 500,000 /
   5,000,000 via `city_write.py`.
3. Load in a dev tree (`sc3dev run -City`), open the Neighbours dialog, picture. Run 3 game months at speed 3 and
   record the deal offers per side. Save, reload, read the section back.
Prediction: names, mayors and populations show as written; offers on the 5,000,000 side are larger than on the
1,000 side (multiplier at 0x1001761c); the values survive save and reload unchanged. A failure on the last point means
a population writer exists that this pass did not find.

**B1: hand-off between trees.** Tree P1 plays Frankfurt 2 game years, saves through the save command, the file is
copied to tree P2, P2 loads it. Then P2 with one mod removed loads it.
Prediction: the identical-mods load is clean and shows the same date, funds and population. The mismatched load shows
what a missing mod does today (this defines what the manifest check must refuse).

**E1: twin run determinism** (Frida only).
1. Two trees `twinA`, `twinB`, `-Stock`, both load Frankfurt, both paused at start.
2. A Frida script per game: on the day tier `0x1000aa4d` read the day counter `clock+0x4c` and, when it reaches
   start + 60, set the pause count `+0x54` from inside the callback (the clock lock is held there), so both stop at
   the same day. Then save through the save command (`sc3undo.c` lines 239-250 recipe).
3. Run 1 (stock seeds): unpause both at speed 3, compare the two saves with `cmp_saves.py` / `secbytes.py`.
4. Run 2: the same script also replaces the seed argument in every module's `cRZRandom::Seed` (value = session seed
   + per-module counter), at the 10 `GetElapsedTime` seed sites and at SIMMISC 0x1001b1a4. Disasters off.
5. Run 3: as run 2 with disasters on (if run 2 is identical).
Predictions: run 1 differs in many sections (memory `project-lotgrow-nonsquare-growables`). Run 2 either matches
byte for byte (lockstep is feasible on one PC) or differs in a few sections, which name the next source to chase.
Run 3 tells whether game-thread actors write sim state.

**C1: reload keeps the viewer's view.** In one tree, every 120 s: read camera, load the newest copy of a city
written by a second tree, restore the camera, picture before and after. 20 reloads on a 256 city, 5 on "Big One".
Prediction: camera restored within one cell; no crash over the 25 reloads; freeze about 2-3 s on 256.

**D1: tool replay.** In tree P1, record 10 actions (2 zones, 3 roads, 1 rail, 2 plops, 2 bulldozes) as (tool class,
settings, cells) with the undo journal on. Load the same start save in tree P2 and replay the list through the
same tools. Compare the two journals and the two paused saves.
Prediction: journals match entry for entry; saves match except for the sections E1 run 1 showed as clock-dependent.

**X1 (optional): the old chat, revived.** Run a local IRC server, set `[Internet] ChatServerURL` in the Apps INI,
open the chat (`cSC3CmdViewChat::Execute` 0x004130f6). Tells whether the original lobby and DCC can be reused as is.
Only worth it if the owner wants a chat lobby.

## 6. Open points ([UNCERTAIN] list)

- Exact name of the INI `ReadPreferenceOverrides` reads (`SL::SC3()` + extension).
- Callers of `SendSimMessageToCurrentRoom` / `SendSimMessageToUser` outside the exe.
- Whether DCC `file` can carry a `.sc3`.
- Whether buckets 1 and 2 of the clock are empty in normal play (day mode).
- Whether any game-thread actor writes sim state (fire, police, disasters).
- Pointer-ordered iteration in any sim pass.
- Whether neighbour population is ever written after city creation besides load.
- Initial per-thread CRT `rand` state (CRT source says 1).
- x87 results across CPU vendors for any sim code that uses transcendental instructions.
- `SC3MODS_MULTI` under `-Stock`.

## Correction after experiment A1 (2026-12-02, verify/mpa1/RESULTS.md)

Section 1.6 / 6 said the neighbour records have no writer other than init and load. Wrong: SIMMISC `0x10018f14`
(store at `0x10018f58`), called from the monthly callback `0x100190a1` when the month is 1, rewrites all four
populations every January (12 random draws each, a 15-in-1000 halving, a floor of 1,000, and a cap at record +0x7c
= 4,000,000). A region feature must re-apply the players' populations after it, or skip it, and raise the cap.
No deal offer happened in any A1 run (test or control): offers need the city's supply / use gap to pass the advisor
threshold in SIMADV `0x1001a85f`, so a region feature has to raise the meeting itself.

## Results of experiment E1 (2026-12-02, verify/mpe1/RESULTS.md), for sections 1.3 and 3.5

- Stock seeds: two games from one save differ after 60 days in 18 of 60 sections (zones, buildings grown, crime,
  pollution, land value grids).
- Every call to all 21 copies of `cRZRandom::Seed` (SC3U 0x00473dc4 + 20 DLLs) pinned: byte-identical at day +60.
  At day +365 only 1-2 bytes differ: the petition's news-ticker id (shared counter `GetNewMessageID` SC3U 0x00444b7c,
  also fed by UI-thread filler messages `CreateRandomMessage` 0x00422c4e) and SIMDSTR obj+0xb8 (never initialised by
  the constructor 0x10007978, saved at 0x10008ebe, not restored by the load 0x100089c3: a stock save/load bug).
- A fire keeps the games identical apart from obj+0xb8. An earthquake makes them diverge (25-26 sections). The cause
  is NOT found: seeds and command timing ruled out, the earthquake state machine 0x100029fe runs the same, the costs
  part after a different number of child fires.
- With mods: sc3perf's threaded traffic (`traffic_mt`) is the whole difference over 60 days. With
  `SC3PERF_TRAFFIC_MT=0` only obj+0xb8 differs.
- Consequence. E (lockstep) is possible on one PC for the normal sim with the Seed hook, `traffic_mt=0`, the two
  fields out of the desync hash, and player commands applied with the clock held AND the sim work queue empty
  (SIMCITY 0x10001675 command thread, clock pauses at 4 waiting commands 0x1000155b). Disasters host-only + resync
  until the earthquake is explained. Two different PCs (E2) and replayed tool commands (E3) are unproven.
  D (loose co-op) should use the same Seed hook, then resync only after a disaster or a hash mismatch.

## Results of experiments E2 and E3 (2026-12-03, verify/mpe2/RESULTS.md), for section 3.5

- E2, two PCs: LIVING-PC (AMD Ryzen 7 5800X) and MARIANO-PA (Intel Core Ultra 9 285K, run once with OS scheduling
  and once with every game thread on the 16 E-cores), same game binaries and the same system msvcrt.dll, stock, all
  Seed copies pinned, disasters off: all 6 games wrote byte-identical saves at day +60 (`a58b5fc0...`) and +365
  (`b0bd3bfc...`). x87 control word 0x27f on the sim and game threads on both. 33 other system DLLs differed in build.
  Not covered: another Windows release (another msvcrt.dll), disasters, mods.
- E3, tool commands: zone (zone tool Apply 0x1000b7d0), road (network manager vt+0xf0) and bulldoze (bulldozer Apply
  SIMGEOM 0x10008ee8) applied at day +10 with the clock held and the sim queue drained gave byte-identical saves at
  +11 and +60 in two games and equal write journals (135 occupant / zone / budget writes). The same action recorded in
  game A at those entry points as (tool class, zone type, rect6) / (net, cost, cells) and replayed in game B through
  the same tools gave the same saves and journal. So the lockstep command record is the Apply / vt+0xf0 arguments.
- Tooling trap: calls made from inside a Frida Interceptor callback do not fire other hooks on that thread; drive game
  actions from a thread timer callback on the game thread (re/tools/mpe2/e3.js) when hooks must see them.

## Disasters and mods in lockstep (2026-12-03, verify/mpquake/RESULTS.md, verify/mpmods/RESULTS.md)

Disasters. Two causes, both needed for the fix (re/tools/mpquake/fix.js is the reference):
- A: sim-thread occupant removals post message 0x637C0DAB (SIMGEOM 0x100134fb / 0x1001364f); SIMNTWRK 0x10013afe
  retiles those cells on the game thread whenever the frame loop drains the queue, while the sim keeps reading them.
  Fix: deliver that message synchronously (MessageSend) when it comes from a non-game thread.
- B: SIMDSTR keeps disaster instances in a std::set keyed by pointer (insert 0x10006d6e); the clock loops 0x1000990e /
  0x100099a9 walk it in heap order, which differs per process. Fix: give each instance a creation number and walk in
  that order.
- About 47 global cRZRandom objects are seeded by DLL static initializers before any hook; re-seeding them is a cheap
  guard (it did not change a saved byte in the quake runs).
With A + B: earthquake, fire, toxic cloud stay identical (+12, +60). Tornado (SIMSPR sprite, msg 0x62A343A0), riot
(STRTSIM street actors start fires, STRTSIM+0xe56c -> SIMDSTR+0xe334) and UFO still diverge: host-only + resync.
Whirlpool, locusts, space debris and smite untested: host-only until tested.

mpdis2 (2026-12-05, verify/mpdis2/RESULTS.md): tornado now runs in lockstep (sc3mp_dis.c TORNSIM: its sprite's
position messages 0x62A343A0 / 0x42A343A0 are dropped and the handler FUN_10013ca8 gets the path from the sim clock, 500 ms
of sprite time per game minute after the tier-1 tick SIMCITY 0x1000a8ec). Whirlpool (sprite damage every 256 frames, end
on an animation timer, handler FUN_1001d4b6), locusts (phases polled from a frame-driven swarm, FUN_1000bde7) and space
debris (projectile landings on the game thread, FUN_10011b3f; equal in a same-PC run) stay host-only. Smite is a no-op: its
id is not in the SIMDSTR type map (DAT_1003a7b8), FUN_10007668 drops the command. Riot and UFO stay host-only.
Random disasters: START carries the host's SimPrefs bEnableDisasters to every peer; the city's own flag (city+0x1f2) travels
in the city file. A random start of a host-only type is caught at the instance insert (type from vt+0x20) and puts every
peer in host-only mode (turn_hostonly_auto); lockstep types just run.

Mods: SC3MODS_LOCKSTEP=1 makes all 11 mods deterministic (sc3perf TRAFFIC_DET keeps threaded routing with ordered
merge; netmod AVDET / AVF_SYNC; bigcity without GetTickCount). Frankfurt identical to +365, Europolis 1024 to +90.
WEATHER (rain=1) must stay off in a session; LMBUFF retypes landmarks at load (compare the count when peers join).
