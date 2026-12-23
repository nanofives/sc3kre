# STATUS waterpal (2026-12-22)

## goal
3 or 4 water colour options to choose from by picture. Data only, stock default unchanged, no release.
## verdict + deciding RVA
Done: clear_blue, deep_ocean, river_teal, lagoon. Recommended first: clear_blue. Colour by depth = palWater[depth]
(SIMDIRT 0x10013fab), map-edge wall = PALEDGEL/D rows 0..255 (0x10015acf). Details: verify/waterpal/RESULTS.md.
## built
Generator, picture driver, sheet maker, 4 PALWATER.BMP. No mod code.
## proven game-side vs static only
Game-side: all options on grass / sand / snow, minimap unaffected, overlay refuses the file (ovstale).
Static: multiplayer is visual only. Not tested: second city load in one session, x2 zoom (did not engage).
## blocked on
Nothing. Owner picks an option, then the NATWORLD extension in RESULTS.md can be built.
## files owned (worktree dev/waterpal/wt, all under a gitignored folder: needs `git add -f`)
- re/tools/waterpal/waterpal.py, waterpal_shots.py, waterpal_sheets.py
- re/tools/waterpal/options/{clear_blue,deep_ocean,river_teal,lagoon}/PALWATER.BMP
- MAIN: verify/waterpal/RESULTS.md, re/sessions/STATUS_waterpal.md (never owner_shots)
## game-harness need
None left. No game of mine is running. The tree's palette files are back to the stock bytes.
## asks of other sessions
None.
