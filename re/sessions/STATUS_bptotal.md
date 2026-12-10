# STATUS bptotal (round 2026-12-09 part 3)

## goal
"Puente" window and the bridge question show what the player pays: bridge price + the drag's own cost = the amount
withdrawn. Resolve U-090 (does the drag cost label include the bridge price).

## verdict + deciding RVA
Done, checked in game. The money a drag over water takes is ONE WithdrawFunds at SIMNTWRK 0x100151bc of bridge price
(`[ebp+0x20]`, from FUN_1000122a) + the commit's drag cost (`[ebp+0x14]` of FUN_10014a23), added at 0x10014dce..0x10014dda.
The drag cost comes from manager vt+0xec FUN_10014807, which first calls the network's cost function (road vt+0x78 =
FUN_10013e24: points without a road occupant x GetCost(0x3e80)), the same function the drag tool's cost label uses.
U-090 resolved: the label holds no bridge price (no double count). Frida: label $180, window $1,300, one WithdrawFunds $1,480.
Fix (BPTOTAL): the window shows "Puente $A + calle $B = $C" and asks "Construir por $C?"; the stock Engineer's Report
(rail, one type, chooser off) shows the same parts with the total as its money. Avenue / boulevard: every row's drag cost
from the same vt+0x78 (roadmenu, before row 1) and every later row's bridge price predicted, then checked as each row builds.

## built
dev\bptotal\inst sc3netmod.dll 697,856 bytes, sc3resize.dll 1,072,128 bytes, 0 errors / 0 warnings.
sc3lang check: 881 keys in all 7 tables, 0 missing, 0 format mismatches, 0 not in cp1252.

## proven game-side vs static only
Game-side (shown = WithdrawFunds = funds before - after), verify/bptotal/RESULTS.md:
- es: single road $2,380 (Arco picked), rail $1,180 (stock question), avenue 2 rows $2,500, forced boulevard 3 rows across
  water $4,170 (Vigas picked), forced span over land $1,760. Later rows: predicted = real in every row.
- en: single road $2,930 (Suspension picked), rail $1,180, avenue $4,300 (Arch picked). No: nothing built, nothing taken.
- Off (SC3NETMOD_BPTOTAL=0): the old window, unchanged.
Static only: multiplayer (BPTOTAL skips itself in a session: stock question and numbers on every PC); the fallback for a
multi-row drag without roadmenu's rows (old text).
Not in the total: SIMDIRT ground levelling inside a build, forcebridge FBPIPEMOVE pipe charges (neither occurred in a bridge
drag here).

## blocked on
none

## files owned (dev\bptotal\wt, no git add / commit)
- re/harness/src/sc3netmod_bridgepick.c (BPTOTAL block + hooks in bp_question, bp_batch end)
- re/harness/src/sc3resize_bridgepick.c (total line, question, export sc3resize_bridgepick_total)
- re/harness/src/sc3resize_roadmenu.c (rdm_bptotal_rows, row index calls, rdm_ask no-multiply flag, export sc3resize_rdm_ask_whole)
- re/harness/lang/{es,en,de,fr,it,nl,sv}.txt (13 keys: bptotal.*, bridgepick.part_*, bridgepick.total_line, bridgepick.ask_total*)
- UNCERTAINTIES.md (U-090 -> resolved)
MAIN: re/sessions/STATUS_bptotal.md, verify/bptotal/RESULTS.md (NEW). Not for the repo: verify/bptotal/work/* (drivers, logs),
verify/bptotal/owner_shots/* (14 JPEGs).

## game-harness need
dev\bptotal\tree only. Test tree extras (not repo): tree\mods\netmod\bridgeprice.ini, tree\mods\netmod\bridgepick\*.bmp,
tree\Cities\bt_lab.sc3 (Roadless Paradise copy).

## asks of other sessions
none. zcross told (touches none of these files).
