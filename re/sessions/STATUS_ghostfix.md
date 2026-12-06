# STATUS ghostfix (owner hand test 2026-12-05)

## goal
1. Bus stop hover red although the placement is valid: the ghost / footprint must follow the stock tool's verdict.
2. Style key from Q (residential zone hotkey) to the key left of 1, by scan code 0x29.

## verdict + deciding code
1. Cause: PLACEHINTS `ph_station` (sc3resize_placehints.c) painted the footprint with the stock refusal colour 0x24 for a
   station its rule calls dead (no road / track touching it, or track to nowhere) while the stock tool accepted the spot
   (tool +0x38..+0x3a = 0). The ghost's own tint was correct. Affected: bus stop, train station, subway station,
   rail-to-subway only. Fix: that red off by default (`SC3RESIZE_PLACEHINTS_STATIONRED=1` restores), reason stays in the
   Shift label, "(rojo)/(red)" dropped from 7 strings x 7 tables.
2. `gp_key` matches scan code 0x29 (not extended), swallows its WM_CHAR / WM_DEADCHAR; label shows the layout's character
   (`gp_keylabel`). Q goes to the game again (measured: zoning tool, zone type 1).

## built / proven game-side
- dev\ghostfix tree, all mods built. Berlin: bus stop no-road red -> tool colour; over a road still red (stock); train
  station without rail -> tool colour; key 0x29 cycles police looks 1->2->3; label "(º)"; Q -> zone tool type 1.
- Two-game session (mp_ghost.py, Farmsville): PASS, same key + rotation on A and B, hashes equal, hash_bad 0.
- Results: verify/ghostfix/RESULTS.md (in the worktree), pictures MAIN verify/ghostfix/owner_shots/ 01..06 + session_*.

## blocked on
Nothing.

## files owned (worktree dev\ghostfix\wt, uncommitted)
- re/harness/src/sc3resize_ghostplace.c, sc3resize_civic.c, sc3resize.c (one wndproc line), sc3resize_placehints.c
  (ph_station red gate, env switch, 7 strings, header comment; capacityhint also edits this file: my hunks are in the
  STATION block and the install env lines)
- re/harness/lang/{de,en,es,fr,it,nl,sv}.txt (7 placehints.st_* keys each)
- re/analysis/GHOSTPLACE.md, re/analysis/PLACEHINTS.md
- verify/ghostfix/RESULTS.md, verify/ghostfix/work/* (lab.py, up.sh, crop.py, keys.py, acc.js, scan.js, mp_ghost.py,
  shots.py, session_ghost.log)
- MAIN re/sessions/STATUS_ghostfix.md (this file)

## game-harness need
None left running. No real mouse / keyboard used.

## asks of other sessions
Merge note for capacityhint: both touch sc3resize_placehints.c (my hunks: header lines ~612-620, `g_ph_stred`, the
`ph_station` red gate line and the 7 `placehints.st_*` strings, one env line in the installer).
