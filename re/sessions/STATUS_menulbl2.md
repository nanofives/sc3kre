# STATUS menulbl2 (2026-12-09) - DONE (merge-ready, not committed)

Stream: player report (Blitzprog, sc3mods-2026-12-08, `verify/forumread/FEEDBACK_2026-12-09.md`): the sharp main menu
labels (MENULBL, sc3resize) are drawn over the New City Options dialog. Branch `child/menulbl2`, worktree
`dev\menulbl2\wt` (from main f61f47b9). Detail: `verify/menubtn/RESULTS.md` "Round 5".

## goal
Labels never drawn over any window above the menu, by a rule that cannot miss a new window; switches kept.

## verdict + deciding RVA
Fixed. Two faults in round 4's window test (`mlb_foreign`):
1. While New City Options (and Load City, Starter Town, Play Scenario, Real City Terrain, the Exit box) is open the game
   UNLINKS the menu from the root: `cGZWin::ChildRemove` 0x00440848 -> `child_remove_absolute` 0x0044096a erases it from
   the list and calls its vt+0x30 with 0 (parent +0x3c = 0). The menu still reports visible. Round 4 read the menu's
   parent (now 0), found no window, and kept drawing the captured glyphs over the dialog (game draws no menu at all).
   Measured: `not in the tree from the root (menu unlinked): ... parent 0x00000000 visible 1`; the dialog is root child 0,
   vtable SIMUI+0xAA8E8, [80 104 719 493].
2. Stacking order was reversed: child lists are FRONT FIRST. `child_add_absolute` 0x00440892 push_front, ChildToFront
   0x00440a86 to the head, ChildToBack 0x00440b24 to the tail, hit test from the head (0x00440d55), and `cGZWin::Plot`
   0x004413ef (GZWIND copy 0x1001ed43) paints children tail -> head. Round 4 looked for windows AFTER the menu.
New rule (`mlb_state`, per label): sharp only if root -> ... -> menu -> label exists in the live tree (walked top-down
from the root), every window on it is visible, and no visible window earlier in any list on that path (or any visible
window inside one) overlaps the label's box. The menu's own buttons and labels do not count. Otherwise the game paints
the label (covered) or nobody does (not shown). No list of known windows.

## built
`re/harness/src/sc3resize_menulbl.c` only: `mlb_foreign` / `g_mlb_clear` / `MLB_ID_CITYVIEW` removed; `mlb_path`,
`mlb_find`, `mlb_over`, `mlb_hit`, `mlb_state`, `mlb_box`, `mlb_logwin`, `mlb_diag_root` added; `mlb_paint`, `mlb_post`,
`mlb_present` use the per-label state (a label whose wanted paint differs from its last one is invalidated alone).
Switches unchanged: `SC3RESIZE_MENULBL=0`, `[interface] menu_sharp_labels=0`, mods page row. No new text keys.
`sc3dev build menulbl2`: sc3mods + sc3resize, no warning.

## proven game-side vs static only
Game-side (dev\menulbl2 tree, posted input, MENUSCALE_DUMP): before = 12-08 sc3resize.dll reproduces the player's picture
at 1829x1141 (English); after = every window clean at x1.5 (es + en) and at 1829x1141 Auto x1.90: New City Options, Load
City, Starter Town, Play Scenario, Real City Terrain, Preferences, Styles, Multiplayer (labels outside it stay sharp),
Exit box, Credits. Back at the menu after each: 9 labels sharp, hover highlight sharp. x1 (800x600): labels painted by
the game (no capture), New City / Preferences clean.
Static only / not re-run: the off switches (code path untouched), de/fr/it/nl/sv, a real stock (-Stock) control run.

## blocked on
nothing

## files owned (dev\menulbl2\wt, uncommitted)
- re/harness/src/sc3resize_menulbl.c (ignored by .gitignore: `git add -f`)
- MAIN re/sessions/STATUS_menulbl2.md (NEW), MAIN verify/menubtn/RESULTS.md ("Round 5")
- MAIN verify/menulbl2/owner_shots/ (NEW, never committed)

## game-harness need
none now (no game running, claim released).

## asks of other sessions
none
