# STATUS mpforce (round 2026-12-09 part 2)

## goal
1. Force tunnel / Force bridge (land and across water) replay in a multiplayer session: record carries mode, rows,
   bridge family pick and price factor; same game day on every PC; lockstep VERIFY matches.
2. Ctrl+Z on an avenue / boulevard drag in a session undoes the whole drag (all rows), same on every PC.

## verdict
DONE, merge-ready. Results: `verify/mpforce/RESULTS.md`. Final run on the build merged with main b7e685d1 (tunhl):
83 of 83 checks pass (6 forced cases from both mayors, the real bridge window, a price factor that differs between PCs,
2 session undos, 30 more days, saves equal at day 96, host hash_bad 0, protocol and armed-mask refusals).

- `net` record: always the build-over byte, then the force tail `u8 0x46, u8 mode, u32 bridge look key, u16 price factor`.
  sc3mp sets the mode around the apply on every PC (`sc3_force_span_mp_begin` / `_end`). The forced plans come from cells
  and terrain, identical in a session.
- Avenue / Boulevard = ONE record, class netrows 32 (roadmenu brackets its row loop with `sc3mp_net_group`), applied as
  rdm_build94 builds the rows. One record = one session undo entry.
- Bridge type window: recording PC, before the record is sent (`sc3_bridgepick_mp_ask`). The record carries the look key
  and the recording PC's bridgeprice factor.
- Protocol 1 -> 2. Manifest line `env SC3NETMOD_FORCESPAN_ARMED=<mask>`.

Deciding code (no new RVA work): SIMNTWRK FUN_1000122a question 0x100014fc (bridgepick, unchanged site), highlight grid low
nibble 1 = lit tool cell (sc3mp_fb.c, SIMSPR 0x1004adcd): the span prediction counts those cells.

## built
sc3mp, sc3netmod, sc3resize, sc3undo (+ loader) in `dev/mpforce/inst`, clean compile, no warnings shown by the build.

## proven game-side vs static only
Game-side: every row of RESULTS.md's table (two games, Roadless Paradise). Static only: rail, 3-row boulevards and 1024
maps in a session (same code path), a mis-predicted span (falls back to the game's pick on every PC).

## blocked on
Nothing. Harness claim: held by bpfps the whole time. My runs use only my dev tree, loopback games and my inst folders
(no `re/harness/bin`), so I did not take it.

## files owned (worktree `dev/mpforce/wt`, nothing added or committed)
- re/harness/src/sc3mp_cmd.c (h_net force tail + group, sc3mp_net_group, net_apply_row / netrows_apply, sc3mp_applying, cmd_busy)
- re/harness/src/sc3mp_int.h (MP_PROTO_VERSION 2)
- re/harness/src/sc3mp_turn.c (turn_pump waits while the bridge window is open)
- re/harness/src/sc3mp_session.c (env skip list + FORCESPAN_ARMED manifest line)
- re/harness/src/sc3mp_fb.c (pending feedback cells for class 32)
- re/harness/src/sc3netmod_forcespan.c (MPFORCE apply context, quiet refusals, SC3NETMOD_MPFORCE)
- re/harness/src/sc3netmod_forcetunnel.c, sc3netmod_forcebridge.c, sc3netmod_forcerows.c (session gates only)
- re/harness/src/sc3netmod_bridgepick.c (sc3_bridgepick_mp_ask, session apply in bp_question, sc3_force_span_caps)
- re/harness/src/sc3netmod_bridgeprice.c (bpr_f100_local)
- re/harness/src/sc3resize_roadmenu.c (rdm_mp_group around the row loop, untick only for own records; merged with tunhl's rdm_row_push)
- re/harness/src/sc3undo.c (name for class 32)
- re/tools/sc3mp/fakepeer.py (default protocol 2)
- **NEW** re/tools/sc3mp/mpforce_test.py (ignored folder: needs `git add -f`, like the other sc3mp tests)
- re/analysis/MP_COMMANDS.md (section 8, class 32 row), FORCE_TUNNEL.md, FORCE_BRIDGE.md (section 5)
- MAIN: verify/mpforce/RESULTS.md (new), re/sessions/STATUS_mpforce.md; pictures verify/mpforce/owner_shots/ (not committed)

## game-harness need
None left. Runs in `dev/mpforce/runs/r1..r7` (gitignored, BMPs deleted). `dev/mpforce/tree_price` = hard-linked second
tree for the price test (my folder, safe to delete).

## asks of other sessions / owner calls
- eu1024 and tunhl were told what I change. tunhl merged first: one textual conflict in sc3resize_roadmenu.c (both
  helpers next to each other), resolved by keeping both.
- Owner calls: (1) the bridge type window holds the session for everyone while it is open (as other modal windows do).
  OK? (2) In a session the tunnel / bridge price question is still answered yes without a prompt (decision of 12-03). Only
  the type window is new.
