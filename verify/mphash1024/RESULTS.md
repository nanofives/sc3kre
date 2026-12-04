# mphash1024: sync-check hash cost on 1024 maps (round 2026-12-03 multiplayer, phase 4)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mphash1024. Code: re/tools/mphash/mphash.c (linked into
sc3mp.dll by re/harness/src/sc3mp_hash.c), re/tools/mphash/mphash.js (twin agent). Runs: LIVING-PC (5800X), games
spawned by the twin harness or mpturn_test.py, windowed, posted input only, test slot, only our PIDs stopped. The PC
was busy throughout (1-2 games of other children plus our own), so the stock path was measured in the same calls as
the fast path (`fast: 2`) rather than compared with older runs. Run folders (local, not in git): MAIN
verify/mphash1024/<run>/.

## Verdict

Target met. On Europolis 1024 the boundary hash is now **~29 ms on the hashing thread, ~44 ms wall** (stock path in
the same calls: 324-351 ms). On Frankfurt 256: **1.7 ms** (stock 13-23 ms). The records are **byte-identical** to the
stock path in every hash checked (mode 2 compares them in the same call), so coverage is unchanged and every
difference the old hash saw, the new one sees.

| map | path | hashing thread CPU (median) | wall (median) | list workers CPU | run |
|---|---|---|---|---|---|
| Europolis 1024, all mods | stock (mphash, PC loaded) | 499.6 ms | 511.6 ms | - | verify/mphash v6_cost1024 |
| Europolis 1024, all mods | stock, same calls as fast | 324 ms | - | - | cost1024i (`fast: 2`) |
| Europolis 1024, all mods | **fast** | **28.8 ms** | **43.9 ms** (max 50.6) | 26.8 ms | cost1024i |
| Europolis 1024, all mods | fast, lists on the hashing thread (`mph_par(0)`) | 50-60 ms | same | - | cost1024g |
| Europolis 1024, sc3mp session, 2 games | stock | 341-351 ms | - | - | mp1024 (`hash_fast=2`) |
| Europolis 1024, sc3mp session, 2 games | **fast (shipped default)** | **28.9 ms** (max 41.7) | **44 ms** median, `hash_ms_avg` 48-50 | | mp1024, mp1024f |
| Frankfurt 256, stock + sc3winonly | stock (mphash) | 23.1 ms | 23.3 ms | - | verify/mphash v8_cost256 |
| Frankfurt 256 | **fast** | **1.65 ms** | **1.9 ms** | 1.3 ms | cost256 |
| Frankfurt 256, sc3mp session | stock / fast | 13.4 / 1.5 ms | `hash_ms_avg` 1.9-2.4 | | mp256, mp256final |

Total CPU per 1024 hash is ~55 ms (hashing thread + two list workers): the wall figure is what a boundary waits for.

## Validation

| check | result |
|---|---|
| fast = stock, Europolis 1024, twin harness, 19 + 7 + 7 + 5 + 5 days (`fast: 2`) | every hash: records byte-identical (`fast_diff 0`), combined hash equal |
| identical twins, Frankfurt 256, +60, `fast: 2` | **60 of 60 daily hashes equal**, saves at +60 identical, fast = stock in all 120 hashes (twin256) |
| identical twins, Europolis 1024 all mods, +30, `SC3MODS_LOCKSTEP=1`, `fast: 2` | **29 of 29 daily hashes equal**, fast = stock in all 58; the +30 saves differ only in 21f6abca +0x14 (4 bytes, SIMDSTR obj+0xb8, E1 finding 2, masked in the hash; this run had no `--fix-b8`) (twin1024) |
| earthquake at +10, Frankfurt 256, `fast: 2` | equal +1..+9, **first different day +10** (6 records: occupants, zone, pollution, 20a7ae7f, flammability, advisor), fast = stock in all 120 hashes (quake256) |
| poked byte, occupant layer (direct path, occupant +0x14 bit 0) | fast and stock both flag **e0faadc7:a0ab89f0:1** only, same value; restored = before. Frankfurt and Europolis 1024 |
| poked byte, network layer (direct path, tile +0x14 bit 0) | fast and stock both flag **206c6e7c:2147c2dd:1** only, same value; restored = before. Frankfurt and Europolis 1024 |
| poked byte, grid layer 406b1196 (type-5 occupant +0x10 bit 0) | fast and stock both flag **406b1196:80ab8ab0:0** only; restored = before. Frankfurt (12,894 type-5 occupants; Europolis 1024 has none, so its grid record is constant there). The two values differ from each other: moving an occupant off its own cell makes the stock iterator skip it and the fast list keep it (an inconsistent state no game produces; both flag it) |
| sc3mp session two60, Frankfurt, stock + sc3mp, `hash_fast=2` | PASS: 61 of 61 boundaries equal, 14 commands, saves identical, **122 of 122 checks fast = stock** (mp256, mp256last) |
| sc3mp session two60, Europolis 1024, all mods, `hash_fast=2` | PASS: 61 of 61 equal, 14 commands, 11.9 MB saves identical, **122 of 122 fast = stock** (mp1024) |
| sc3mp session two60, Europolis 1024, default `hash_fast=1` | PASS (mp1024f) |
| sc3mp two60 + resync + pause, Frankfurt, default | all PASS; resync: the poked funds caught at boundary 19 as 1 record (e11bcc69:a11bcc54:0), reload, equal after (mp256final) |

All 1024 runs stayed at or under +60 days (mpstall's +367 stall not reached).

## Where the 500 ms went, and what replaced it

1. **The cell walk (the big one).** The three slow layers (occupants e0faadc7, network 2147c2dd x3, grid 406b1196)
   all walk an occupant manager with `GetOccupants(&it, NULL, test)` (vt+0x74, SIMGEOM 0x1000eb50). The stock iterator
   (vtable SIMGEOM 0x10029f90, Reset 0x1000fde0, Next 0x1000fe70) visits every cell and per cell (0x1000fed0) locks
   the manager (mgr+0x90 vt+4/+8), reads the flags, resolves the occupant and calls its GetBoundingRectInCellCoords
   (vt+0xd0) to emit it only at its emit cell. 1M cells x 5 walks per 1024 hash. Manager layout [CONFIRMED @
   0x1000fed0]: +0x98 occupant grid (row table at obj+0xc, DWORD per cell), +0x9c flag grid (BYTE per cell), flag bit 0
   occupied, bit 1 = the DWORD is a packed cell (x low 16, z high 16); emit cell = (min(x1, X-1), min(z1, Z-1)).
   City managers city+0x84/+0x88/+0x8c [SIMCITY 0x10002b1e/0x10002b25/0x10002b2c].
   **Fix:** during a hash the managers' vtable pointer is swapped to a copy whose GetOccupants (bounds NULL, hashing
   thread only) returns a list iterator. The list comes from one SSE scan of the flag grid: one-cell occupants in scan
   order, multi-cell ones (a bitmap of cells some other cell points to) placed at their emit cell from vt+0xd0, merged
   by a counting sort. Known tests are answered from cached values (SIMGEOM 0x1000358e TypeInfo == 1, 0x1000c0fe == 5,
   0x100035a1 always; SIMNTWRK 0x1001a9f3 = vt+0x3c(0x800), constant per class when vt+0x48 is `mov eax, imm32`).
   Result after this step alone: 320 -> 135 ms, records identical.
2. **Hashing the bytes.** The fake record copied every byte into a buffer, then ran CRC-32C and a dependent word FNV:
   ~1 ns per byte, ~24 ms of 38 MB. **Fix:** hash as the fields arrive, 4 interleaved CRC-32C lanes over 16-byte
   blocks (~4 bytes per cycle), small fields straight into the carry block, bytes kept only while dumping. The
   combined hash values are therefore different from mphash's (both PCs run the same sc3mp.dll, so a session is
   unaffected; old and new builds cannot share a session).
3. **Per-occupant Save calls.** Occupant layer (Save SIMGEOM 0x100032ca): per type-1 occupant a persist reset +
   cISC3Occupant::Save (vt+0x24) + writer 0x1001e226 (~10 virtual SetField calls). **Fix:** the layer's Save is
   replaced while fast (same frames through the game's own cSLAutoSaveRecordVersionInfo code: open 0x1001f57c, stream
   0x1001f6f6, close 0x1001f6b7, abort 0x1001f705; then 20631788 = count + 1 [disasm 0x100033e8..0x10003506]). For the
   classes whose Save is SIMGEOM 0x10012e32 -> 0x100242ff with primary vt+0x38/+0x3c returning 0 (0x100226f8 /
   0x10024e4b), the 28 bytes are read straight from memory: occ+0x10, a packed word (0x08100000 | a | a<<6 | occ+0xc
   bits 24/25 -> 29/30, a = prototype vt+0x40), prototype vt+0x50, the prototype key (vt+0x14, 12 bytes), occ+0x14
   [persist setters SIMGEOM 0x1001dd27..0x1001df45, fill 0x1001cd38]. 322,416 of 362,720 type-1 occupants on Europolis
   1024; the other 40,304 (SIMUTIL, SIMSERV, SIMRCI, SimTransit, SIMMISC classes with their own copies of the base
   code) still go through the game's Save + writer.
   Network layer (Save SIMNTWRK 0x10012dff): replaced the same way (frames SIMNTWRK 0x10026129 / 0x100262a3 /
   0x100262b2 / 0x10026264, version 4; three tile records with layer+0x2c as city, empty ones aborted, then the three
   counts + 1 [disasm 0x10012e3e..0x10012fc0, 0x10012fc3..0x100130c1]). Tiles whose Save is 0x1000ca2c (all 353,536 on
   Europolis 1024) are two words: occ+0x10, and occ+0x14 low 16 | bit 16 -> 27 | (bit 17 -> 16, bits 18-19 -> 17-18,
   bits 20-27 -> 19-26) | occ+0xc bit 25 -> 28, bit 24 -> 29 [persist setters 0x1000d5f5, 0x1000d4d2, 0x1000d50b,
   0x1000d536]. Each occupant object is read once per hash, prefetched (they are spread over more than the L3).
4. **List workers.** The three lists (surface 516,560 occupants, underground 108,960 and 106,800) are built on two
   worker threads (surface on one) while the hashing thread runs the 34 layers that do not walk occupants; the
   occupant, network and grid layers run last and the records are put back in layer order before they are combined.
   A worker only reads (grids, occupant fields, TypeInfo / bounds / network test / prototype getters) with the sim
   drained and the clock held; a fault there marks that manager failed and the hash takes the stock path for it.

Everything is gated on exact function pointers (manager vtable SIMGEOM+0x29e24, layer Save slots, each class's
Save / vt+0x88 / vt+0xd4 / primary vt+0x38 / vt+0x3c, the tile Save), so anything unexpected falls back to the stock
code. Validity of the one-cell shortcut and the emit-cell placement rests on the mode-2 checks above (no
difference in any hash).

## Switches

- sc3mp.ini `[mp] hash_fast=1` (default) / `0` stock iterator and Saves / `2` both at every boundary, log line
  `HASH> validate: fast = slow ...` or `FAST/SLOW RECORDS DIFFER` (about 8x the cost on 1024). Env `SC3MP_HASH_FAST`
  overrides the ini.
- mphash.dll: `mph_fast(0|1|2)`, `mph_par(0|1)`, `mph_poketest`, `mph_probe` (diagnostic). mphash.js cfg: `fast`,
  `par`, `pokeTest` (stop, non-mods runs), `pokeDay` (after that day's sim-thread hash), `probe`, `reportEvery`.
- mpturn_test.py: env `MPTURN_CITY` picks the city (default Frankfurt).

## Open

- The 40,304 occupants of other DLLs' classes still cost ~6 ms through the game's Save on 1024. Each DLL has its own
  copy of the base occupant code; a direct path for them needs those copies read (and their primary vt+0x38 string /
  vt+0x3c point blocks, which buildings may use).
- The surface list build (~15 ms) is the critical path of the wall time; splitting its per-occupant pass across both
  workers would take a few ms more off.
- Twin runs from one tree cannot overlap (the second game fails to start: exclusive resource opens, memory
  project-exclusive-resource-open); runs here were one after the other.

## Reproduce

```
pwsh re/tools/mphash/build.ps1 -Out ../inst/mphash_bin
# 1024 fast vs stock in the same call (twin harness, all mods):
test-slot bash -c "py -3.12 re/tools/mpe1/twin.py --tree ../tree --inst ../inst --city 'Europolis 1024.sc3' --out <dir> \
   --mods --pin --days 20 --speed 3 --games 1 --env SC3PERF_TRAFFIC_MT=0 --env SC3MODS_LOCKSTEP=1 \
   --agent re/tools/mphash/mphash.js --xcfg '{\"mphash\":{\"dll\":\"<abs>/mphash.dll\",\"fast\":2,\"pokeDay\":5}}'"
# twins / earthquake: as verify/mphash (--games 2, --fire-day 10 --disaster-id 0x42963812 --drain), then hashcmp.py
# sessions:
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst --out <dir> \
   --mods "sc3winonly.dll;sc3mp.dll" --env SC3MP_HASH_FAST=2 two60 resync pause'
MPTURN_CITY="Europolis 1024.sc3" test-slot bash -c 'py -3.12 re/tools/sc3mp/mpturn_test.py --tree ../tree --inst ../inst \
   --out <dir> --env SC3MP_HASH_FAST=2 --env SC3MODS_LOCKSTEP=1 --env SC3RESIZE_CIVDLG=0 two60'
```
