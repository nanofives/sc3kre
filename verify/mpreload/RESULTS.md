# mpreload: host reload crash at the session start (round 2026-12-03, phase 5)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mpreload. Base main 30375527. Every run: real games on
LIVING-PC, tree dev\mpreload\tree, Frankfurt, all 12 mod DLLs (SC3RESIZE_CIVDLG=0) unless a run says otherwise,
windowed, posted input only, at most 2 games at a time, only our PIDs stopped. Logs have local paths scrubbed.
Harness: re/tools/sc3mp/mpreload_test.py (inproc / pair / load loops). Diagnostics: re/harness/src/sc3mp_reload.c.

## Verdict

**Cause: sc3resize's SIDEFIT writes 4 bytes past the end of a 0x6c-byte object, once per game start.** The write
lands on +0x14 of whatever object the heap placed next. When that object is the zone developer of zone layer slot 15,
its rule vector end (+0x14) becomes 0 while the begin stays, and the next city load faults in that developer's
Shutdown at SIMRCI.DLL+0x2C9F9 reading 0xFFFFFFFC. That is the host reload crash of mpjoinfix allmods1. The guest's
load never failed because the host is the first to load after the corruption, but any city load in any game (no
session needed) can fault the same way.

| step | evidence |
|---|---|
| 1. SIDEFIT (`rz_side_fit_child`, sc3resize.c) zeroes `obj+0x8c` once, "force SYSTEM memory" | sc3resize.c, the `IsBadWritePtr(obj + 0x8c)` / `obj[0x8c / 4] = 0` lines, comment dated 2026-09-05 |
| 2. obj (side panel child +0xc0) is a GZGraphicD raster of 0x6c bytes, so +0x8c is outside it | [CONFIRMED @ GZGraphicD 0x10010995 / 0x10011c88 / 0x10001283: operator new(0x6c)], ctor 0x10009db4 writes nothing past +0x68. The pool field the comment means lives in the 0x100-byte surface the raster holds at +0x44 (operator new(0x100) in 0x1001420d) |
| 3. the write lands on the next heap block's +0x14 | freed-block canary (UAFWATCH, below): a dword 0 written at +0x14 of a freed 105..110-byte block in **3 of 30** game starts. Hardware watchpoints on those blocks (UAFDR) named the writer in all 3: sc3resize.dll+0x6C363 (`IsBadWritePtr`, which rewrites the bytes it probes) and +0x6C386 (the zeroing write), `edi` = obj = **block - 0x78** each time (0x6c raster + 8-byte header = the 0x78 stride of the 112-byte heap class). sc3resize's own log in the same run: `SIDEFIT> +0xc0 obj+0x8c 3722304989 -> 0` (0xDDDDDDDD = the canary fill) |
| 4. zone developers live in that heap class | SIMRCI factory 0x10036878 = operator new(0x70) + ctor 0x1002c73f (slot 15, class 0x82d2d72b). 0x6c, 0x69..0x6e and 0x70 all round to the same 112-byte class |
| 5. a slot 15 developer with +0x14 = 0 faults exactly as the report | injection (SC3MP_RULEVEC_TEST=1, guard off): end set to 0 before the reload -> `LOAD threw 0xC0000005 at SIMRCI.DLL+0x2C9F9 (read 0xFFFFFFFC)` 656 ms into the load (the report: 584 ms), stack Shutdown 0x1002c99d <- dtor 0x1002c7e5 <- unregister 0x100326d6 <- zone layer teardown 0x10032719 <- SIMCITY city shutdown <- cSC3App::PreCityLoad (SC3U 0x00407f25) |
| 6. the fix removes the write | with SIDEOOB on: **0 writes after free in 20 starts** with the canary and watchpoints on (fix_canary) |
| 7. the old write still fires without the canary | SC3RESIZE_SIDEOOB=0, 20 starts: the write fired in 1 (it only writes when the neighbour's +0x14 is not 0): `obj+0x8c 2147614723 -> 0`, a neighbour's 0x80020003 zeroed (a block whose first dword is 0x70, not a vtable) |

Why it was rare: the victim is whatever 112-byte object follows the raster, and the write only happens when that
object's +0x14 is not 0. Measured with the fix on (neighbours_x/y), the neighbour is usually another raster whose
+0x14 is 0 (22 of 24 starts): no write. Only a slot 14 or 15 developer turns into this fault (the two classes with a
rule vector, whose end is never 0); other victims take a silent dword 0. Plain reload loops did not hit it: **0
natural failures in about 430 host reloads** (all loops above, quiet and CPU-contended, host-only and host + guest).

[UNCERTAIN] Not observed directly: SIDEFIT's neighbour being a zone developer. In the 74 starts where the neighbour or
the write was logged (uaf3 30, oob_victims 20, neighbours 24) it was a raster, data, or a freed INI string. The link
rests on steps 3 to 5: the write is a dword 0 at the neighbour's +0x14 (observed), developers share the heap class
(static), and a developer with exactly that damage faults exactly as reported (injection). Every other explanation
tested negative (next section). A natural hit would need many more starts; the RULEVEC guard logs one if it happens.

## Ruled out on the way (game-side, recorded so nobody repeats them)

- Refcount race on the developers: census of SIMRCI's cRZUnknown AddRef / Release (RCIREF): every developer has count
  1 (the zone layer's), only the game thread touches it (create 0x2885B, register 0x326CE, unregister 0x326F7, release
  0x30D3D), and no other thread touches any SIMRCI refcount during a reload.
- Another thread in the teardown: sampling every thread's eip every ~2 ms during the reload (LOADSAMPLE): no other
  thread runs game code; the sim is idle (a fresh game's city sits user-paused before START, as the failing host did:
  its last status shows the start day 2471554).
- File sharing violations between games (GZResourceD share mode 0, hard-linked trees): no open fails during a reload
  (FILEWATCH), and the teardown window opens no files.
- STATICS writing into a wrong object: its heap pattern matches only 3 real `mov [G], eax` sites (SIMGEOM 0x100022df,
  0x1000ba5c, SimTransit 0x10003b39).

## Fix and switches

| change | where | default | switch |
|---|---|---|---|
| **SIDEOOB**: SIDEFIT no longer writes `obj+0x8c`. The write never reached the raster, so the panel does exactly what it did; one log line per start names the neighbour it would have hit | sc3resize.c, `rz_side_fit_child` + `g_sideoob` | on | `SC3RESIZE_SIDEOOB=0` = the old write (tests; logs what it lands on) |
| **RULEVEC** guard: the developer Shutdown pop loop (SIMRCI 0x1002c9f6) checks the rule vector before each pop. A damaged vector is logged (`RULEVEC> ### zone developer ... rule vector damaged`), cleared (its rules are leaked) and the load goes on. Covers older sc3resize builds, e.g. packages that bundle them (memory project-sc3ku-fork) | sc3mp_reload.c | on | `SC3MP_RULEVEC=0` = stock |
| A host reload that **threw** is not retried (the retry ran on a half torn down city and faulted again, SIMUTIL+0x33F5); a reload that failed without a fault is still retried once | sc3mp_session.c `host_reload` | on | none |
| FAULTDIAG: a fault inside the game's Load / Save logs registers, the object in esi, the faulting stack and every other thread's stack | sc3mp_reload.c, called from `fault_note` | on (fault only) | `SC3MP_FAULTDIAG=0` |
| RELOADPROBE: one line before each host reload, `RELOAD> before the reload: 12 zone developer(s), 0 look wrong`; a developer whose rule vector would fault is listed | sc3mp_reload.c | on | `SC3MP_RELOADPROBE=0` off, `=2` every developer |

Not changed: sc3resize `SC3RESIZE_SYSMEM` (`rz_recreate_raster`) has the same `o[0x8c / 4] = 0` on a raster. It is off
by default (an A/B switch from 2026-09-03); leave it off or move its write to the surface at +0x44.

Test-only diagnostics left in sc3mp_reload.c (env switches, off unless set): `SC3MP_RCIREF=1|2` (atomic SIMRCI
refcount + census), `SC3MP_FILEWATCH=1|2`, `SC3MP_WATCHDEV=1|2` (hardware watchpoints on slot 15's +0x0c..+0x18),
`SC3MP_LOADSAMPLE=1`, `SC3MP_UAFWATCH=<MB>` (freed-block quarantine with a 0xDD fill: names writes after free),
`SC3MP_UAFDR=1` (watchpoints on the freed blocks of one free site), `SC3MP_RULEVEC_TEST=1` (forces the fault state).
UAFWATCH + UAFDR is the general tool for "random" heap corruption: the canary finds the free site, the watchpoints the
writer.

## Runs

| run | what | result |
|---|---|---|
| inproc1, inproc2x/y, burn1x/y, vol1x/y | host-only reload loops, 12 + 80 + 80 + 120 reloads; burn1 under 8 CPU burners; vol1 with WATCHDEV | 0 failures; WATCHDEV: no write to slot 15 between loads (180 armed windows), only the initial load's AddRule writes |
| pair1, filewatch1/2 | fresh host + guest per start (the report's shape), 16 starts | 0 failures; 0 failed file opens |
| census1/2, sample1..3, opens1, watch1/2 | RCIREF census, LOADSAMPLE, every open of a reload, load-time writes to slot 15 | see "Ruled out" |
| uaf1, uaf2x/y | UAFWATCH 128 MB, 24 reloads | 1 write after free: a 105-byte INI string block freed by SIMUI ReadString (0x100909d3), dword 0 at +0x14 |
| uaf3x/y | UAFWATCH + UAFDR, 30 fresh starts | 3 writes after free, all at +0x14, writer sc3resize+0x6C363 / +0x6C386, obj = block - 0x78 in all 3 |
| inject_guardoff | SC3MP_RULEVEC=0, SC3MP_RULEVEC_TEST=1 | the fault reproduced: SIMRCI+0x2C9F9 read 0xFFFFFFFC, not retried, session ERROR |
| inject_guardon | SC3MP_RULEVEC_TEST=1 | `RULEVEC> ### ... rule vector damaged`, reload ok in 1531 ms, session RUNNING |
| fix_canary | SIDEOOB on + UAFWATCH + UAFDR, 20 fresh starts | 0 writes after free |
| oob_victims | SC3RESIZE_SIDEOOB=0, 20 fresh starts | the old write fired in 1 start (neighbour +0x14 0x80020003 -> 0), the other 19 neighbours held 0 there |
| neighbours_x/y | SIDEOOB on, 24 fresh starts, the block after the raster logged | another GZGraphicD raster (vtable +0x1E894) in 22, data in 2; the raster's +0x14 is 0 in all 22, so the old write would not have fired there |
| reg_rejoin60 | mprejoin rejoin60, all 12 mods (the report's failing test) | **PASS**: one resync (the join), hashes equal, saves at day 60 byte-identical |
| reg_default | mprejoin rejoin60 + tornado, default set (sc3winonly + sc3perf + sc3mp) | **PASS** both |

## Reproduce

```
cd dev/<name>/wt
# the fault on demand (guard off) and the guard (on)
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpreload_test.py --tree ../tree --inst ../inst --out <out> --n 1 --per 1 --env SC3MP_RULEVEC=0 --env SC3MP_RULEVEC_TEST=1 inproc'
# the stray write: canary + writer watchpoints, old SIDEFIT write back on
test-slot bash -c 'py -3.12 re/tools/sc3mp/mpreload_test.py --tree ../tree --inst ../inst --out <out> --n 15 --per 1 --idle 10 --speed 4 --env SC3RESIZE_SIDEOOB=0 --env SC3MP_UAFWATCH=128 --env SC3MP_UAFDR=1 inproc'
```
inst needs perf.ini (stage/release/Apps/perf.ini); sc3winonly.dll for the default-set tests.
