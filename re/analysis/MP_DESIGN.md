# Multiplayer design (owner decisions 2026-12-03)

Evidence base: MULTIPLAYER_PLAN.md (E1 / E2 / E3 sections), verify/mpe1, verify/mpe2. Investigation streams running:
mpquake, mpmods, mpcmds, mphash, mpstep (re/sessions/ROUND_2026-12-03_multiplayer.md).

## Owner decisions

| Question | Decision |
|---|---|
| First mode | **Live co-op, lockstep**: 2+ mayors build the same city at the same time, every PC simulates, the same actions are applied on the same game day everywhere |
| Connection | **Host's IP + port**: one player hosts, the others type the address (the host may need port forwarding) |
| Where | **In game**: a Multiplayer window (host / join, player list, status, chat) |
| Roles | **Equal mayors**: everyone can build, budget, set ordinances, make deals. Order of actions = the order the host relays them |

## Shape

One new mod, `sc3mp.dll`, loaded by sc3mods like the others, off unless a session is running (`SC3MP=0` disables it
entirely). Source `re/harness/src/sc3mp*.c`. Parts, each owned by one stream:

| Part | File | Job | Stream |
|---|---|---|---|
| net | sc3mp_net.c | Winsock TCP, one network thread, length-prefixed frames, in / out queues drained on the game thread | mpnet |
| session | sc3mp_session.c | handshake, version and mod-set check, city transfer, player list, chat, leave / drop | mpnet |
| ui | sc3mp_ui.c | the in-game window, globe button action, mods page row, chat lines in the news ticker | mpui |
| det | sc3mp_det.c | determinism: Seed hook with the session seed, sc3perf traffic single-threaded, noise fields, disasters host-only | after mpmods / mpquake |
| cmd | sc3mp_cmd.c | record the local mayor's actions at their commit calls, hold them for the turn, apply everyone's in order | after mpcmds |
| turn | sc3mp_turn.c | day-locked turns: advance N days with the queue empty, apply the turn's commands, exchange hashes | after mpstep |
| hash | sc3mp_hash.c | per-day state hash, mismatch -> host resync | after mphash |

## Topology and protocol (v1)

- Star: the host relays. Guests send their commands to the host. The host stamps each with (turn, seq) and broadcasts
  the full ordered list for that turn to everyone, itself included. Everyone applies the same list in the same order.
- Input delay: commands made during turn T execute at the start of turn T+2 (tunable after mpstep measures).
- Every peer sends its state hash at the end of each game day. Mismatch -> the host pauses everyone, saves, sends
  the city, everyone reloads, play resumes (also the path after a disaster until mpquake fixes earthquakes).
- Speed and pause are commands like any other (equal mayors: anyone can pause or change speed).
- Default port 30300 (TCP), configurable in the window and `sc3mp.ini`.

Frame: `u32 length | u16 type | u16 flags | payload`. Types v1: HELLO, WELCOME / REJECT (reason), CITY_BEGIN /
CITY_CHUNK / CITY_END (save file bytes, SHA-256 at the end), READY, START (session seed, start game day, turn
length), CMD (guest -> host), TURN (host -> all: turn number, ordered commands), HASH (peer -> host: day, hash),
RESYNC, CHAT (player id, text), PING / PONG, BYE. All little-endian. Command payloads are the sc3mp-cmds/1 records
(re/analysis/MP_COMMANDS.md).

HELLO carries: protocol version, player name, SHA-256 of SC3U.exe and every DLL the game maps (the patch script's
-Check list), the sim-relevant mod switches (sc3mods.ini / per-mod ini keys that change the sim), the mods' versions.
The host rejects any mismatch with a readable reason (which file, which switch).

## API between ui and session (so both streams can build at once)

C, called on the game thread only (sc3mp.h):

```
int  mp_host(int port, const char *player_name);             /* 0 ok, else error code; starts listening */
int  mp_join(const char *host, int port, const char *player_name);
void mp_leave(void);
int  mp_state(void);          /* MP_IDLE, MP_HOSTING_LOBBY, MP_JOINING, MP_TRANSFER, MP_RUNNING, MP_RESYNC, MP_ERROR */
int  mp_players(mp_player_t *out, int max);   /* id, name, ping ms, ready, is_host */
int  mp_start(void);          /* host: send the city and start */
void mp_chat(const char *text);
const char *mp_last_error(void);              /* readable, for the window */
/* ui registers callbacks: */
void mp_on_event(void (*cb)(int event, const void *data));   /* PLAYER_JOINED/LEFT, CHAT, STATE, ERROR */
```

## Owner decisions 2026-12-03 (after mpui)

| Question | Decision |
|---|---|
| Frame cost of the window (130-170 ms per frame open, 6 ms closed; every text dialog pays it) | **sysmem on in sessions**: while a session runs, sc3mp makes sc3perf's SYSMEM path active so the window costs nothing (59 fps measured with `SC3PERF_SYSMEM=1`). Check whether sc3perf reads it only at start; if so, a session needs a run-time switch export from sc3perf |
| Globe button default when sc3mp.dll is installed | **Multiplayer**: the globe opens the Multiplayer window by default when sc3mp.dll is present (Simtropolis stays the default without it; an explicit choice on the mods page wins) |

## Owner decisions 2026-12-03 (after mpturn)

| Question | Decision |
|---|---|
| Bridge / tunnel question on a road placed in a session | **Always build**: in a session the bridge and tunnel questions are answered "yes" on every peer, no prompt |
| Order of the next work | 1. LAN test LIVING-PC <-> MARIANO-PA, 2. mod actions as commands (TAB rotation, build-over, Mover, landfill, restore, undo; fix the all-mods test driver), 3. smooth tool feedback (placeholder at once, terrain drags against stale ground), 4. 1024 hash cost |

## Owner decisions 2026-12-03 (after the LAN test, verify/mplan/RESULTS.md)

| Question | Decision |
|---|---|
| Sessions without sc3perf (no system-memory switch: loads under the open window take 26-86 s) | **Require sc3perf**: hosting or joining needs sc3perf.dll; the window says so in the game's language; HELLO already compares the mod set |
| Rejoin after a drop (refused in v1) | **Add rejoin**: a returning or new player gets the host's current city (save + transfer, the RESYNC path) and enters at the next turn |
| Disaster slow motion (stock drops to speed 0 during a disaster) | **Keep it**: sessions behave like the stock game, on every peer at the same boundary |
| Undo in sessions (blocked in v1; verify/mpmodcmd/RESULTS.md) | **Own actions only**: each mayor undoes their own actions, as a session command journaled at sc3mp's apply (same journal on every peer). Default rule (orchestrator, owner may change): the undo is refused with a message when a later action by another mayor touched the same cells |
| A dialog that holds the sim on one PC (budget, any SimHiddenPause window) | **Everyone waits**: lockstep is kept, all mayors wait while one has a holding dialog open, and the Multiplayer window / ticker says who is holding and which dialog. The game-over window keeps this hold but follows the row "Game over in sessions" below |
| Chat hotkey (2026-12-04) | **Enter** opens the chat line in a session, Enter sends, Esc cancels |
| Where chat lives (2026-12-04) | **The cheat-code panel with a chat line underneath** (owner idea); messages also scroll in the news ticker |
| Chat panel details (mpchat, verify/mpchat/RESULTS.md) | Top-left like the stock cheat box, cheat field on top, last 6 chat lines, chat line at the bottom; not modal; `SC3MP_CHATKEY=0` turns the Enter key off; outside sessions Enter is unchanged (the game binds nothing to it in the city) |
| Game over in sessions (2026-12-05, replaces mpmodal's "each mayor leaves") | **Host decides for all**: every mayor is fired on the same day; guests cannot pick and wait for the host; the host's pick (load / new / quit) applies to the whole session (mpgameover) |

## Game over in sessions (mpgameover, verify/mpgameover/RESULTS.md)

- Every mayor is fired on the same game day (the advisor's firing message is part of the lockstep sim). The fired
  window (SIMUI FUN_10004077, message 0x724a82e3) keeps the "everyone waits" hold.
- **Guests cannot pick.** A WH_GETMESSAGE hook on the game thread sees the modal loop's end message 0x700
  (GZWIND 0x10020971) for the fired window. On a guest in a running session it turns results 1-3 into WM_NULL: the
  window stays open, a notice says "Solo el anfitrion elige: esperando a <host>". Result 0 (the game's own close when
  a load replaces the city) passes.
- **Host picks Cargar or Nueva:** the stock Load / New City flow runs on the host while everyone waits. A cancel there
  brings the host's fired window back through the stock re-post (DoLoadCity 0x10007b28 / DoNewCity 0x10007a6d post
  the firing message again while funds are under -100,000), and the guests are told the host is choosing again.
  When the host's next city runs (new city object, `city+0x12c` set, no window open), the host sends RESYNC
  `"gameover <tab> <pick> <tab> <city>"`, the guests close their fired window (session close, result 0, nothing posted),
  and the host's city goes to everyone through the resync transfer (save, send, load, START = next epoch).
- **Host picks Salir:** the session ends for everyone ("El anfitrion eligio Salir de SimCity 3000") and each guest's
  fired window works again on its own.
- **Drops:** a guest that drops while fired leaves the host's session running; a host that drops ends the session and
  each guest's fired window works again.
- `SC3MP_HOLD=0` keeps meaning no hold hooks and no game-over handling (stock window on every PC).
