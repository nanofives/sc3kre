# trainsound: the modern lead unit plays the train sound (round 2026-12-02, option B)

Verdict: done. In a city past the cut-off year the lead unit requests sound id 150 (`VehicleTrain`), as the stock steam
locomotive does. Subway units still request 169, unchanged. By ear was not possible, so the proof is the sound id the
game requests (Frida, below), not what is heard.

## What changed

- `re/tools/netmod/trainsound.py` (new): `install|remove|check <tree>`. Appends VATTRIB record {type 0xc25c2bf7, group
  0x025c2c45, instance 8900} = payload of record 89 with the u32 at byte 5 (sound id) set to record 59's (150) to a copy
  of `Apps\Res\SSimData\VATTRIB.IXF` (`ixf_insert.append`, `check_append`: 67 stock records identical, 68 total, file
  23767 -> 23816 bytes). It writes `mods\netmod\overlay\Apps\Res\SSimData\VATTRIB.IXF` (delete then write, link-safe) and
  rebuilds `overlay_base.txt` (35 shadowed files, VATTRIB `ixf` with record hashes, so OVMERGE merges another mod's edit
  of the stock file). Nothing is written under Apps. Record 89 is not touched (subway producer, TRNPROD instance 2).
- `re/harness/src/sc3simrun_modtrain.c`: the four modern train types get lead id 8900 instead of 89 when sc3netmod is
  loaded, its overlay is not off and the overlay VATTRIB.IXF index holds 8900 (log
  `MODTRAIN> TRAINSOUND: overlay VATTRIB.IXF holds record 8900`, `lead unit vehicle 8900 (...)`). Otherwise 89, as before.
  Switch `simrun.ini [modtrain] sound=1`, env `SC3SIMRUN_MODTRAIN_SOUND=0`. No new mods page row (the sound follows the
  modern-trains row, the env is a test switch).
- `re/analysis/TRAINS.md` option 2 updated. Tool for the proof: `verify/trainsound/probe.py`.

## Evidence (dev tree, Berlin 2067, windowed, Frida Interceptor.attach only, 90..100 s per run)

`probe.py` hooks STRTSIM `sc3_vehicle_place_on_tile` 0x100172fe (descriptor at `[this+0xe0]`, sound id at +0x30, the
value the game sends in event 1 `[CONFIRMED @ 0x100172fe]`), the dispatcher `[DAT_10033134]` vt+0x14 (cmd 1 = placed) and
the vehicle's vt+0x13c attrib load (key instance = vehicle id, `[CONFIRMED @ 0x1001751e]`) to name each vehicle.

| run | setup | placements by vehicle id -> sound id the descriptor holds | dispatcher event 1 |
|---|---|---|---|
| 1 | defaults (sound on) | **8900 -> 150 x10**, 89 -> 169 x172, 92 -> 0, freight cars -> 0 | id 150 x10 for vid 8900 |
| 2 | `SC3SIMRUN_MODTRAIN=0` (stock steam) | **59 -> 150 x12**, 89 -> 169 x187, 60 -> 0 | id 150 for the steam engine |
| 3 | `SC3SIMRUN_MODTRAIN_SOUND=0` (before the change) | no 8900, no 150 at all, lead 89 -> 169 | no 150 |

Reading: the modern lead requests the same id as a stock steam locomotive (150). Subway units (vehicle 89) keep 169 in the
same game as 8900, so the new record did not change the shared one. Run 3 shows the old state: the modern lead sent 169,
an id with no line in AUDIO.INI. Logs: `probe_run{1,2,3}_*.log`, `sc3simrun_run1.log`, `sc3simrun_run3.log`.
The overlay served the file: sc3netmod.log `overlay: CreateFileA ...\VAttrib.IXF -> ...\overlay\Apps\Res\SSimData\VATTRIB.IXF ok
(GZResourceD.dll)`; ovmerge 35 shadowed files checked, 34 stock, 0 conflicts.

Not checked: that sound 150 is audible for a moving unit (train.xa, 3D position events follow the placed id; not listened
to), a city before 1960 (unchanged code path), a player tree with another mod editing VATTRIB.IXF (OVMERGE covers the
record merge, not tested here).

## For the release (orchestrator, after 2026-12-02b)

1. Add the record to the stage source: `py -3.12 re/tools/netmod/trainsound.py install stage\src` (a re-run is safe),
   then the stage script copies `mods\netmod\overlay\Apps\Res\SSimData\VATTRIB.IXF` and the new `overlay_base.txt`
   with the rest of the overlay. A netpack `install` afterwards keeps the file (it is not in the ledger) and rebuilds
   `overlay_base.txt` over it.
2. Ship the built `sc3simrun.dll`. Without the overlay file the lead stays 89 (silent), nothing breaks.
3. `git add -f` the new `.py`, `probe.py` and RESULTS (gitignored paths).
