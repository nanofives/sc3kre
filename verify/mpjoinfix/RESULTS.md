# mpjoinfix: extra resyncs after a late join (round 2026-12-03, phase 4)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpjoinfix. Base main 55145ab1. Code: re/harness/src/sc3mp_det.c
(THREADSEED, LOADDROP call, PROBE), one block in re/harness/src/sc3perf.c (LOADDROP export), two env lengths in
re/tools/sc3mp/mprejoin_test.py. Every run: real games on LIVING-PC through the real session on 127.0.0.1, Frankfurt (the
late joiner had Farmsville loaded), windowed, one test slot, only our PIDs stopped. Default set sc3winonly + sc3perf
(shipped perf.ini) + sc3mp; "all mods" = the 12 mod DLLs with SC3RESIZE_CIVDLG=0. Saves deleted after the compare; logs
have local paths scrubbed.

## Verdict

**A late join now needs only its own load.** Two kinds of process state outside the save caused the extra resyncs. Both
are fixed, and each fix switched off brings its mismatch back (controls below).

| # | state | evidence | fix |
|---|---|---|---|
| 1 | **CRT `rand()` on the new sim thread.** msvcrt keeps rand state per thread, and a session load replaces the sim thread (new scheduler, new thread, msvcrt start state). det seeded the sim thread once, at the first sched_hook call after begin. On a PC whose city was still running after begin (the host and the guests already in the session) that call came from the OLD sim thread, so the new thread ran unseeded. On the late joiner (old city idle) the call came from the new thread, so its thread was seeded. SIMSERV's crime layer walks its tiles in a shuffled order: iterator at layer +0x58 (ctor FUN_100060c2, reset FUN_10006efd, next FUN_1000708d), shuffled with `rand()` per swap (0x1000830e) at the end of every pass (FUN_10007b4e: 409 tiles per step, 16,384 entries, ~40 days). The order itself is saved and loaded (serializer 0x10017933), only the reshuffle draws from the thread | base2 probe: in the join epoch the sim thread drew 27 values by boundary 5 on all three PCs, digest 5FB8560B on A and B, 162423F9 on D. base1: crime walk order equal on all three up to boundary 14, at the pass end (boundary 15) D's new order fnv B9CCC9FD vs D2631E35 on A and B, and the crime record 206c6e7c:20a7ae7f differed at that boundary. fix1 log: `THREADSEED sim thread 31b8 seeded for begin #2` (old thread) then `sim thread 0720 seeded for begin #2` (new thread) on A and B | **THREADSEED** (sc3mp_det.c): every clock / sim thread is seeded at its own first hook call per begin. A TLS slot holds the begin number the thread was seeded for, so a reused thread id cannot skip the seed. `SC3MP_DET_THREADSEED=0` = the old one-shot (tests only) |
| 2 | **sc3perf's trip queue across a load.** TRAFFIC_DET runs synchronous batches that keep up to 4,095 queued trips between flush points. A city load does not empty that queue (only the TRAFFIC_SMOOTH queue drains when the traffic layer goes), and `mt_flush_locked` routes into `mt_layer()`, which is then the NEW city's traffic layer. A PC that had a queue at the resync routed the old city's trips into the loaded city | fix1 (THREADSEED only): traffic record 206c6e7c:029ca804 differed on guest B at boundary 1 of the join epoch. Record bytes changed in that day: 4,409 on B, 51 on A and D. With the fix: 616 trips dropped on B at the join (fix2), 1,687 to 1,700 on the PC that had a queue at a post-tornado resync (tornado1, tornado3, tornado_tr), no mismatch | **LOADDROP**: sc3perf export `sc3perf_drop_queued` finishes a batch in flight on the old layer, gives back the queued trips' references and restarts the batch number. `mp_det_begin` calls it before every session load (host reload, guest load, resync). `SC3PERF_LOADDROP=0` or perf.ini `loaddrop=0` keeps the queue (tests only) |

Cause 2 also explains mprejoin's open item "the first epoch after a host-only tornado resync differed in the traffic
record": with LOADDROP off the same test gives the same hash pair as mprejoin run4 / run5 (below).

## Runs

| run | set | test | result |
|---|---|---|---|
| base1 | default | third (probe, before the fixes) | join resync at 126, crime mismatch for D at boundary 15 (the walk's pass end), traffic for D at boundary 1 of epoch 3: 4 epochs |
| base2 | default | third (probe + rand probe) | crime mismatch for D at 14, then epoch 3 boundary 0 records 409ff3ba + a11bcc54 differ for B and D |
| fix1 | default | third, THREADSEED only | crime equal through the pass end; traffic for B at boundary 1 of the join epoch (cause 2) |
| **fix2** | default | third, both fixes | **only the join resync**, crime walk order equal on all three across its pass end (boundary 14), 62 guest boundaries equal, A and D saves byte-identical |
| **stock1** | default | third, rejoin60, noperf | **PASS all three**. third: join at 130, epoch 2 only, A/D byte-identical. rejoin60: one resync (the join), saves at day 60 byte-identical |
| **long1** | default | third with MPJOIN_PRE=300, MPJOIN_POST=60 | **PASS**: join at boundary 424, epoch 2 only, 122 guest boundaries equal, A/D byte-identical |
| **allmods1** | all mods | third, rejoin60 | third **PASS** (join at 138, epoch 2 only, A/B and A/D byte-identical). rejoin60 FAIL at the session start, before any join: the host's reload of its own save threw 0xC0000005 at SIMRCI.DLL+0x2C9F9 (read 0xFFFFFFFC), the retry at SIMUTIL.DLL+0x33F5 (read 0x10); LOADDROP dropped 0 trips there (below) |
| **allmods2** | all mods | rejoin60 | **PASS**: one resync (the join at 40), saves at day 60 byte-identical |
| tornado1..3 | default | tornado | PASS, exactly the planned host-only resync each, saves 30 days on byte-identical; the tornado demolished nothing on the host |
| **tornado_tr** | default, SC3MP_DET_TRACE=1 | tornado | **PASS with demolitions**: 8 `demolish` calls logged during the host-only tornado (the log stops at 8), every one from SIMDSTR.DLL+0x7D42 (`cISC3DisasterLayer::DestroyOccupant` 0x10007bb3 [CV]) and passed through at once, 0 relayed as host commands, exactly one resync (at boundary 4, 1 command kept: the test's speed), saves 30 days into epoch 2 byte-identical |
| reg_turn | all mods | mpturn two60, resync | PASS both |
| reg_det2 | all mods | mpdet quake to 60 | PASS (reg_det: did not start, port 30320 held by another session's game) |
| **ctl_threadseed0** | default, SC3MP_DET_THREADSEED=0 | third | the bug back: begin #2 seeded only the old sim thread 0830, crime mismatch for D at boundary 13, 3 epochs |
| **ctl_loaddrop0_2 / _3** | default, SC3PERF_LOADDROP=0 | tornado | the bug back: 1,687 to 1,710 trips kept on the PCs with a queue, 2 and 3 epochs after the planned one; _3 gives `C81F5AEA6F767F69 vs BA680FEDF1D0C894` at boundary 1, the same pair as mprejoin run4 / run5. ctl_loaddrop0 (first try): one resync, its queue counts were overwritten (not kept) |

The tornado demolishes only on some tracks: it crosses the map from x 0 to the far edge on rows drawn from the tornado
type's RNG (SIMDSTR FUN_1000203e, member +0x50), which DSTRTYPES seeds from the session city's hash, so each run gets
another track. 1 of 5 runs here hit buildings. The caller is DestroyOccupant 0x10007bb3, not the
sc3_dstr_track_destroy_tile 0x1001dfed mprejoin read statically. from_disaster() checks the module only, so the
pass-through holds.

## Probe (tests only, sc3mp_det.c)

- `SC3MP_DET_PROBE=1`: per boundary, the crime tile walk (state, cursor, order digest, x/y, accumulators), and every
  `rand()` draw of the sim modules (IAT wrap of msvcrt `rand` in SC3U.exe and the sim DLLs) counted and digested per thread
  role (game / clock / sim / other) since begin. "other" = sc3perf workers (per-trip srand), audio and others: its count
  differs between PCs with equal hashes, so only game / clock / sim are compared.
- `SC3MP_DET_DUMP=<dir>` + `SC3MP_DET_DUMP_K=<lo>-<hi>`: every record's bytes at boundaries lo..hi of every epoch,
  `<dir>\<pid>_b<begin #>_k<k>\` (mphash dump format).
- mprejoin_test.py `third`: `MPJOIN_PRE` (days before the joiner starts, default 8) and `MPJOIN_POST` (save boundary,
  default 30).

## Open

- **Host reload crash at the session start (all mods, 1 of 4 all-mods runs).** SIMRCI FUN_1002c99d pops a vector whose
  end pointer (+0x14) was 0 while its size was not (read 0xFFFFFFFC): an object of the city being replaced was already
  partly torn down. The retry then faulted in SIMUTIL FUN_100033e9 (bit-grid read through a NULL row table). This is
  mpdet's open item "host reload failing" (mplan #3) with a fault address now. Not mpjoinfix's state: LOADDROP dropped 0
  trips before it and THREADSEED only seeds. [UNCERTAIN: cause not traced; which object FUN_1002c99d clears is not read.]
- Harness: mpdet_test.py's default port 30320 collides with other children's runs; pass `--port`.

## Reproduce

```
cd dev/<name>/wt
test-slot bash -c 'py -3.12 re/tools/sc3mp/mprejoin_test.py --tree ../tree --inst ../inst --out <out> third rejoin60 noperf tornado'
test-slot bash -c 'MPJOIN_PRE=300 MPJOIN_POST=60 py -3.12 re/tools/sc3mp/mprejoin_test.py --tree ../tree --inst ../inst --out <out> third'
# controls: --env SC3MP_DET_THREADSEED=0 (third) / --env SC3PERF_LOADDROP=0 (tornado); probes: --env SC3MP_DET_PROBE=1
```
inst needs sc3winonly.dll and the shipped perf.ini (stage/release/Apps/perf.ini).
