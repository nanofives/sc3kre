# mphash: desync hash of the sim state (round 2026-12-03 multiplayer)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mphash. Tools: `re/tools/mphash/` (mphash.c, mphash.js,
build.ps1, hashcmp.py, cmpdump.py), driver `re/tools/mpe1/twin.py --agent re/tools/mphash/mphash.js --xcfg '{...}'`.
Every run: Frankfurt, Germany.sc3, stock game + sc3winonly (windowed), speed 3, every `cRZRandom::Seed` pinned and
`--fix-b8` unless noted, games spawned by Frida, under the test slot, only spawned PIDs killed. Saves and record
dumps stay out of git.

## Verdict

The hash runs **the game's own serialiser** instead of reading layers by hand: every city layer's
`cISC3CityLayer::Save(cISC3City *, cIGZDBSegment *)` (vtable slot 0x28) and the city globals writers SIMCITY
0x100077c7 / 0x10007963 write into a fake `cIGZDBSegment` + `cIGZDBSerialRecord` (IID 0x00199627) that hashes the
fields in memory (CRC-32C + a word FNV per record, 64-bit combined). No file, no QFS, no SimHiddenPause, the city
is not written. Coverage is the save's own: **62 records, all byte-identical to the save's sections** taken in the
same game-thread call. Cost per game day, CPU time of the hashing thread: **23 ms on a 256 map (1.95 MB),
500 ms on a 1024 map (37.9 MB)**.

| check | result |
|---|---|
| coverage (smoke1, +5, cmpdump.py) | 62 of 62 records = save sections byte for byte; 10 save sections (15,605 B) outside, none a city layer |
| identical twins, +60 / +365 (v1) | +60 saves = E2's file (no perturbation); 364 of 366 daily hashes equal, the 2 others = month-start race (below) |
| identical twins with the barrier, +60 / +365 (v7) | **366 of 366 daily hashes equal**; +60 saves = E2's file again, +365 saves differ only in the masked ticker id |
| earthquake at +10 (v2) | equal +1..+9, **first different day +10** (12 records) |
| stock seeds (v3) | **first different day +1**, the first day hashed (6 records) |
| cost, 1 game, 20 days (v8 Frankfurt 256, v6 Europolis 1024 + mods) | thread CPU median 23.1 ms (256) / 499.6 ms (1024) per hash |

## What the hash covers

City layer vector `city+0x94..+0x98` (37 layers in Frankfurt; the same loop `sc3_sim_serialize_city` 0x1000429d
runs at 0x10004771..0x100047b3) plus the two globals chunks that function writes first (0x100077c7 record
`c359837e:43598384`, 4 B; 0x10007963 record `035ad1cb:835ad1d1`, 24 B). The 62 records include the occupant list
(`e0faadc7:a0ab89f0:1`, 265 KB), network layer (`2147c2dd` x3), zone layer (`409ff3ba` + 12 small), pollution
(`c0a81498`), traffic (`029ca804`), land value (`c0ab8a88`), RCI demand (`c106c4f5`), world (`e11bddf6`), the
disaster records (`e1f6abe2:*`, `21f6abca`), petitions (`02619041`) and the rest of the 59 sections every save has.

Not covered (save sections no city layer writes, 15,605 B): `e2f42628:62f42635` city descriptor 15,381 B
(`sc3_descriptor_write_and_destroy` SIMCITY 0x1001097d), `0fa1:617e198d` the Save frame (92 B, version and user
name), `0525a6b9:4525a6e2` options chunk (0x10004ccd), `79fdb6c8:59fdb6fd:79fdb71e` (FUN_10004c17), `620edfce:a20fb3b9`
SIMSPR camera, and `035f62a4`, `430e2ee6`, `630e2ee6`, `99f47014`, `a1634f05` (12-20 B each, writer not identified).

Fake-segment protocol seen in every hash: OpenRecordForWrite (+0x30), QueryInterface 0x00199627 (63 calls),
SetField* (+0x64..+0xb4), CloseRecord (+0x24), and one AbortRecord (+0x28) per hash. No Get* slot and no other
segment slot was called (`mph_report`: `unexpected: 53=1`, slot 53 = AbortRecord).

## Noise left out

- SIMDSTR disaster layer obj+0xb8 (E1 finding 2): masked by return address SIMDSTR 0x10008ecc (call at 0x10008ec6
  after `push [edi+0xb4]` at 0x10008ebe, edi = obj+4) [disasm].
- Petition ticker id (E1 finding 1): masked by return address SIMADV 0x10024471 (call at 0x1002446b after
  `push [esi+8]` at 0x10024466, per-petition writer FUN_10024430) [disasm]. A masked field is hashed as zeros of the
  same size, so offsets stay aligned with the save. v1 +365: the saves differ in that byte (`+0x3fb` of
  `02619041`, 0x10 vs 0x0f), the hashes do not.
- SIMSPR camera `0x620edfce` (mpcmds, 12-03): on the exclude list, but no city layer writes it, so it never reaches
  the hash.

## Finding: month-start race, and the barrier

v1: days +19 and +49 (2054-11-01, 2054-12-01) differed in one record, `206c6e7c:c0ab8a88` (land value), in one
game only, equal again the next day.
- Command 7 (`sc3_simthread_run_command` 0x10001675) calls city vt+0x1fc(4) = `sc3_city_sim_calendar_notification`
  0x100054e7, which sends 0xc2a3fd82 through the message server vt+0x10 [CONFIRMED @ 0x100054e7]. The land-value
  layer (vtable SIMRCI 0x1004c5dc) handles it in DoMessage 0x1001d680 -> FUN_1001d69b [CONFIRMED @ 0x1001d680].
- Runtime (v5, 100 days): FUN_1001d69b runs on the **game thread**, dispatched from GZServiceD+0x39d7, at
  sim command-5 count 20 / 49 / 80 in game A and 19 / 49 / 80 in game B. So whether the sim-thread hash of day +19
  sees it depends on wall time.
- [UNCERTAIN] which bytes it changes (v4's day dumps were equal in both games) and whether the change ever feeds
  back into the sim (the +60 / +365 saves stay identical, so not within 365 days).
- Fix (mphash.js `mphBarrier`, cfg `barrier: 'day'`): before each sim-thread hash, post a marker message
  (0x4d504853) through the same message server from the sim thread and wait natively (`mph_wait`, 1 ms polls, cap
  2 s) until GZServiceD send_message +0x3922 dispatches it. The queue is FIFO, so every message the sim posted
  before it has been handled. Marker dispatched on the game thread in every case (`markOff` 0). Same idea as
  mpstep's `msgSync` (marker 0x4d50534d from the game thread): a lockstep boundary hash needs it too.
  Smoke (smoke2_barrier, 22 days): wait 15-16 ms on most days, 0-1,078 ms in the first days (PC at 100% CPU);
  the land-value handler ran before the day-19 hash.
- v7 (365 days, 2 games, barrier on): 366 of 366 hashes equal. Barrier wait median 31 ms (A) / 16 ms (B), max
  79 ms in B. Game A ran with the PC at 97-100% CPU (the test slot started it anyway after 10 min): 7 waits hit the
  2 s cap (days +61, 63, 64, 102, 104, 108, 264, none a month start, three right after the +60 save) and its hash
  median was 35.8 ms, max 9.5 s.

## Cost

Measured as **CPU time of the thread doing the hash** (QueryThreadCycleTime before / after inside `mph_hash`, divided
by the TSC rate calibrated once against QPC: 3,799,99x ticks per ms on the 5800X). Unlike wall time, this is not
inflated by the other games on the PC (no quiet window was possible: about 10 games of other children and
projects ran). Wall time next to it. 1 game each, 19 sim-thread hashes (days +1..+19), speed 3, pinned:

| map | run | records | bytes per hash | thread CPU ms median (min-max) | wall ms median (max) |
|---|---|---|---|---|---|
| Frankfurt 256, stock + sc3winonly | v8_cost256 | 62 | 1,951,705 | **23.1** (15.4-27.8) | 23.3 (98.5) |
| Europolis 1024, all mods, `SC3PERF_TRAFFIC_MT=0` | v6_cost1024 | 63 | 37,917,154 | **499.6** (431.3-589.1) | 511.6 (1,222.1) |

Where it goes (wall ms per hash, first record of each layer):
- 256: network `2147c2dd` 13.7 (120 KB), grid `406b1196:80ab8ab0` 6.9 (66 KB), occupants `e0faadc7` 6.3 (266 KB),
  pollution 0.8 (396 KB), zone layer 0.8 (198 KB).
- 1024: occupants 193.3 (10.9 MB), network 190.5 (1.2 MB), grid `406b1196:80ab8ab0` 176.1 (1.0 MB), zone layer
  11.0 (3.1 MB), pollution 7.8 (6.3 MB).
So three layers' own Save routines are about 90% of the time at both sizes, and their cost is not set by bytes (the
1 MB grid costs 176 ms, the 6.3 MB pollution record 7.8 ms). The fake segment itself (memcpy + CRC-32C + FNV) is the
small part.

What it means: at 256 the hash is about 3.5% of a speed-3 day (666 ms) and 14% of a speed-4 day (164 ms). At 1024
it is 75% of a speed-3 day on the sim thread. For 1024, hash once per turn of 7 days, or replace those three
layers' Save calls with direct reads of their memory (the Save bytes per record are known now: cmpdump.py gives the
reference to validate a faster reader against).

The barrier wait (one game-loop pass for the marker) is extra wall time on the sim thread, not CPU: median 16 ms
in both cost runs (max 172 / 125 ms, 2 capped waits at 1024 during the load period). Older wall-only measurements
(v1-v5, PC under load): median 21-29 ms per hash on Frankfurt. Stop hash with a record dump to disk: 139 ms.

## Found on the way: load the DLL before the game runs

The first 1024 + mods runs hung at load (game thread "Not Responding", no dialog, 5 s CPU): mphash.js loaded
mphash.dll lazily with `Module.load` inside the sim-thread hook. While the game thread loads mod DLLs during the
city load, LoadLibrary (needs the loader lock) inside a Frida callback (holds the JS lock) against a module-observer
callback on the game thread (holds the loader lock, waits for the JS lock) can deadlock. mphash.js now loads the DLL
in the agent's `init` RPC (Frida's own thread, outside every hook), and masks for DLLs that map later are applied
as they map. v6 then ran clean. `odsOff: true` additionally makes OutputDebugStringA a no-op (mpmods' finding:
sc3resize logging inside a hooked call raises 0x40010006 into the Frida callback). v6 ran with it on.

## How it lives in a mod DLL (sc3mp_hash.c)

mphash.c is already the mod code: the fake segment, the masks and the record table are plain C with no Frida.
In sc3mp: link mphash.c, call `mph_mask` with SIMDSTR base + 0x8ecc and SIMADV base + 0x24471 once the DLLs map,
and call `mph_hash(city, SIMCITY+0x77c7, SIMCITY+0x7963, &out)` at the turn boundary (clock held, sim queue drained,
message marker dispatched: that is mpstep's boundary with msgSync), on the game thread. A free-running build
(option D) hooks command 5 entry on the sim thread like mphash.js and does the marker wait with a Win32 event set
by a message handler instead of polling. Per-record CRCs travel with a mismatch report, so the host knows which
sections to resend.

## Runs (verify/mphash/)

smoke1 (coverage), v1_identical, v2_quake, v3_stockseed, v4_monthdump (per-day record dumps around month starts),
v5_lvdiag (land-value handler thread), smoke2_barrier, v7_identical_barrier, v8_cost256, v6_cost1024. Each: `<X>/agent.log`,
`<X>/report.json` (`mphash.keys`, `.days[]` with per-record CRC / size / layer time), `hashcmp.json`.

## Reproduce

```
pwsh re/tools/mphash/build.ps1 [-Out <dir>]            # mphash.dll, x86, cl /O2 /MT
# xcfg.json: {"mphash":{"dll":"<abs path, forward slashes>/mphash.dll","dumpStop":true}}
test-slot bash -c "py -3.12 re/tools/mpe1/twin.py --tree dev/<n>/tree --inst dev/<n>/inst --city 'Frankfurt, Germany.sc3' \
   --out verify/<n>/run --days 60,365 --disasters 0 --pin --fix-b8 --games 2 \
   --agent re/tools/mphash/mphash.js --xcfg \"\$(cat xcfg.json)\""
#   earthquake: --days 60 --disasters 1 --fire-day 10 --disaster-id 0x42963812 --drain     stock seeds: no --pin
py -3.12 re/tools/mphash/hashcmp.py verify/<n>/run          # per-day compare, first different day + records
py -3.12 re/tools/mphash/cmpdump.py <save.sc3> <dir>/mphash_dump   # coverage: record bytes vs save sections
```
