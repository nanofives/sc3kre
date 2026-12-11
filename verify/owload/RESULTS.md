# owload: one-way bridge decks convert at city load

Round 2026-12-11, owner call "Convert at load". Branch child/owload from main b05b14f8. Switch `SC3NETMOD_OWLOAD=0`
= the bvdeck rule (a bridge saved in merge mode converts on the next road edit near either end). Pictures in
`owner_shots/` (local, never committed). Dumps and scripts in `work/`.

## Verdict

A bridge that OWDECK would turn one-way on an edit now turns one-way when the city loads. On bvdeck's lab, the load
gives exactly the pieces bvdeck's edits gave on the 313 cells those edits converted, and converts the 4 bridges no edit
reached the same way. Refused bands, bridges whose far end does not qualify and a deck with a crossing under it stay
byte-identical to an OWLOAD=0 load.

## Rule (sc3netmod.dll, 4 files, about 55 lines)

The load pass already accepts a bridge end that was saved in MERGE mode (transition row = AVB merge / split, BVB
transition column = merge / split / middle). Up to now it then kept merge mode (end kind 11), because OWDECK's load rule
only took one-way mode when the ramps already held one-way forms. With OWLOAD on, such an accepted end asks the edit
rule instead:

- **AVB** (`sc3netmod_avl.c avb_ow`, new argument `conv`): `owb_capable` (exactly 2 twin runs, every deck cell has its
  one-way form, so no crossing under the deck) and the band past the far ramps converts too (`avl_band_ok`). Asked
  only for an end the load rule accepted in merge mode (and for AVBSHORT ends, whose load rule already requires
  converted U-turns). An end the load rule refuses ("not converted before this save") stays refused.
- **BVB** (`sc3netmod_bv.c bvb_ow`, `conv`): `owb_capable` with 3 rows and BV takes the far side's transition column
  (`bv_takes`), asked only after the BVB load rule accepted the end.
- **SPB** unchanged: it writes the one-way forms where every row is marked at both ramps and the land past each ramp is
  one-way, as on an edit. Its heal also unchanged.
- **Marks start empty per city load** (`owload_begin`, first thing in `rb_load_pass`): a mark left by the previous city
  of the session is never read, so the result does not depend on what the process loaded before.
- Log: `spb: OWLOAD (...) on`, one line per end converted at load: `spb: OWLOAD: avenue bridge end at ramp (x,z)
  accepted in merge mode at load: one-way (edit rule)` (first 200 per load).
- Off: `SC3NETMOD_OWLOAD=0`. Also off when OWB is off (`SC3NETMOD_OWDECK=0` or no one-way forms in the tables). Off, every
  changed function returns what it returned before (`conv` only read when OWLOAD is on, `owload_begin` returns at once).

## Game checks

Tree `dev\owload\src`: hard-linked copy of stage\src with bridge_onepiece 0.5.0, avenue_bridge 0.5.0 and the four
bridge_deco_* 0.2.0 from the worktree's examples swapped in by one merge (`work/swap_packs.py`, link-safe: old package
folders removed, outputs written by netpack's delete-then-write). stage\src checked after: its ledger and all 38
manifests unchanged. Windowed, posted keys / clicks and Frida game calls only, one test slot, at most 2 games, only PIDs
started by the scripts killed, BMP dumps deleted by np_drive. Lab: `owl_lab.sc3` = `verify/bridgelanes/work/bl_lab_after.sc3`
(bvdeck's lab: 29 parallel bridge runs of every family, saved in merge mode). Town: `verify/roadmenu/work/avb_town_final.sc3`.

| check | result | evidence |
|---|---|---|
| old save, OWLOAD on vs OWLOAD=0 | 1,211 road cells, 381 differ, all in 8 bridges: 7 avenue pairs (transition rows 21743 / 21744 -> 21700, slope rows 21730 / 21731 -> 21720 / 21721, ramps and decks 310xx -> 430xx) and the long suspension boulevard x 98..174 z 133..135 (229 cells, 20702 / 2174x / 310xx -> 20700 / 20701, 27102.. sloped outer, 33613 / 33615, 43142..). 830 cells identical: the arch boulevard at row 16 (far end not a boulevard), every refused band, every two-way bridge | work/diff_on_off.txt, on1_load / off1_load.jsonl |
| OWLOAD=0 = today's rule | the OWLOAD=0 load equals bvdeck's own load of the same file cell for cell (0 of 1,211 differ); SPB load pass 0 cells written | off1_load.jsonl vs verify/bvdeck/work/new_load.jsonl |
| same result as an edit | the 313 cells bvdeck's 3 edits converted: the load gives the same piece and state on all 313 | verify/bvdeck/work/new3_edit.jsonl vs on1_load.jsonl |
| SPB at load | `29 bridge run(s), 29 with a twin, 320 cell(s) written, 0 put back`; 16 ends logged as converted at load | work log (on1) |
| save, reload (one-way save) | 0 of 1,211 differ from the first load | diff_reload.txt |
| load twice | the old save loaded again in the same game, after the converted city: 0 differ | diff_twice.txt |
| OWLOAD=0 game on the one-way save | 0 differ from the OWLOAD=1 reload (bvdeck's load rule keeps a one-way save) | diff_onsave_off.txt |
| stock game on the one-way save (sc3winonly only) | loads; 1,211 road cells, 0 ids >= 20000 | stock2.jsonl |
| crossing under a deck | in an OWLOAD=0 game a road was built under the avenue bridge x 157..165 z 12 / 13 (crossing forms 34009 / 34010 / 35541 / 35542), saved, then loaded with OWLOAD on and off: that bridge identical in both (merge mode kept, no OWLOAD line for its ends). The edit itself converted the neighbouring bridge z 17 / 18 (bvdeck's edit rule), which then loads one-way in both | diff_xing.txt, xing_before / xing_after.jsonl |
| determinism | two processes with different history (one loaded the town first, then the lab through the game's Load; the other loaded the lab directly): 0 of 1,211 differ, and both equal the first ON load | diff_det.txt, diff_det_on1.txt |
| cars in both lanes | town, avenue pair x 48..54 converted at load (no edit), camera on the bridge, 240 s at speed 4: eastbound 28 cars, samples in the row's two lanes 0.31..0.38 **78%** and 0.62..0.69 **22%** (bvdeck BEFORE, merge mode: 100% in one lane). Westbound 0 cars in the window | lanes_town_on.txt, tracks_town_on.json |

## Multiplayer

The conversion is part of the city-load pass, which every PC runs when it loads a city: a guest loads the host's file
through the game's own Load (`sc3mp_session.c sess_do_load` -> `game_cmd(1, ...)`), which reaches the same manager
load hook (`rb_load`) and `rb_load_pass`. The decision reads only the cells, the tables and the env switches, and the
marks are cleared at each load, so the process history does not enter (measured above: two processes with different
history, 0 differences). If the host's file was saved after its own conversion, the guest loads a one-way save, which
loads identically (reload check, 0 differences). Both PCs need the same `SC3NETMOD_OWLOAD` (the env check compares SC3*
switches) and the same packages (PACKCHECK). Not run as a session.

## Pictures (owner_shots, local)

- `01_town_bridge_off_top_on_bottom.jpg`: the town's avenue bridge end at the saved camera. Top OWLOAD=0 (merge: the
  near half's lanes squeeze before the ramp), bottom OWLOAD on (plain one-way halves into the one-way deck).
- `02_town_on_full.jpg`, `03_town_off_full.jpg`: the full frames.
- No lab pictures: `nb_drive center` moved the minimap frame but not the main view in this tree (both before and after
  `bp_drive isofind`), and posted minimap clicks were not calibrated in the time spent. The cell dumps are the evidence
  for the lab.

## Seen on the way (not changed)

- In the lab game left running for about 12 minutes (OWLOAD=0, the crossing case) a fire burned part of the map and
  51 road cells were removed by the game (bridges at z 65..67, cells at z 128 / 130; log `spb: edit pass over
  (68,63)-(99,69): ... 26 put back` at 731 s). So that save holds 1,160 road cells. Not related to OWLOAD (switch off in
  that game, and the loads compared are of the same file).

## Not run (static only)

A real multiplayer session; a 1024 map; sc3undo right after a load conversion (the conversion happens in the load pass,
before any journal entry); a boulevard bridge in traffic.
