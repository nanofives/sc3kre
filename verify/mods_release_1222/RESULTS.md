# RESULTS - sc3mods release 2026-12-22 (pipe fix)

Published by the orchestrator. Owner decision 2026-12-22: the pipe fix ships first, alone (slow start fix and water colours later).

- One changed file against 12-18b: `Apps/sc3netmod.dll`, 738,816 bytes, SHA-256 8eb9f4f7a0d8e8984c61b84fd106caa79fc133e571e09ffc91e5159f5f618705,
  the exact bytes of the green test run (230 of 230, `verify/mptrees/RESULTS.md`). Source: main + block FBPIPEHOLD2.
- Zip `sc3mods_2026-12-22.zip`: 335,186,803 bytes, 514 entries, SHA-256 d2c784b3d1701a51c2142e640c8d19cc10bf7bc720e0717b9cc0caa335a1d5a1.
  Against the 12-18b zip: 0 added, 2 changed (the DLL, README.txt), 0 removed (`zip_check.txt`). The 12-18 extras still apply.
- Stage against 12-18b: 0 added, 1 changed, 0 removed (`manifest_compare_vs_lan1218b.txt`). Jotti 0 of 13.
- Smoke on the staged files: 12-18 save with 329 mixed trees loads, FBPIPEHOLD2 on, 120 s alive, 5 handled start-up faults of the known kinds.
- Two games with the shipped bytes (`work/rel_mp.py`, `relmp.log`): 3 of 3. A guest with the 12-18b sc3netmod.dll is refused and the
  file is named, an equal guest joins, 38 days with equal hashes (39 checked, 0 bad).
- main also gets the test-only sc3mp line `treedump` (not in the shipped sc3mp.dll, which is the 12-18 file).
- README.txt: the 12-18 tree line now says the tree art is included in the zip (it said "made at install time").
