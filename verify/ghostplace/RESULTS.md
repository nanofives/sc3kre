# ghostplace results (round 2026-12-03 multiplayer, 2026-12-05): ghost while placing, the Q style key, no look window

**Verdict.** Done. While a building tool is armed, the building itself is drawn at 50% under the cursor, in the current
view rotation, TAB rotation and look, and tinted red where the game refuses the site. Q / Shift+Q switch the look
(civic style copies, reward looks, importer looks); the ghost and the cost label follow at once. Pressing a civic or
reward button, or picking in the Rewards list, no longer opens the look window: it arms the last look used for that
button. Shift held on the press opens the list as before. In a two-game session a ghost + Q + TAB placement gave the
same building (key and rotation) on both games and equal hashes. Static detail: `re/analysis/GHOSTPLACE.md`.

## 1. What changed

| part | change |
|---|---|
| `re/harness/src/sc3resize_ghostplace.c` (new, in sc3resize) | GHOST: replaces cell map slot 0x148 UpdateAllDirtyRects (SIMSPR `0x1000dc17`): takes back the last ghost, runs the stock update with its copy step held back, draws the ghost (SprAttDraw flags `0x10000 | alpha`), red tint when tool `+0x38..+0x3a` is set, lists both rects for the copy, then slot 0x154. STYLE KEY: Q / Shift+Q in the wndproc, re-arm through building layer vt+0x54 with the old one-shot / free, ROTPLACE rotation kept, old cell previewed at once, look remembered per button |
| `sc3resize_civic.c` | `cd_getcmd` (CIVDLG) and `rwl_pick` (REWARDLOOK): with `lookmenu=0` and Shift up, no window, arm the remembered look (else the first). `cv_label` adds " (Q)" to "Aspecto i de n" |
| `sc3resize.c` | include, one wndproc line, ini keys and env switches (section 4), the install thread |

## 2. Checks (dev\ghostplace\tree, windowed, posted input and Frida game calls, no real mouse)

| check | result | picture |
|---|---|---|
| ghost visible | the building at 50% under the tool cell (a first build drew into the buffer only: 14,786 px changed, none on screen, fixed by listing the rect) | `01` |
| TAB rotations 0-3 | the ghost turns with each TAB; placed with rotation 3 it stands as the ghost showed | `01` |
| Q / Shift+Q | Police: European, North American, Asian, the import look and back; label "Aspecto i de n: X (Q)" | `02`, `05` |
| red refusal | over a road and over a building the ghost is red, on open ground it is not | `03` |
| alignment | ghost over a placed copy of the same building: no doubled edge in all 4 view rotations, 3x3 police and 2x3 import | `04`, `08` |
| HUD scale | Auto (1.6 at 1280 x 960) and Normal at 1280 x 960 | `05`, `06` |
| reward | reward 208 cycles 3 looks; Lighthouse picked in the Rewards list armed with no second window and came back with the Q look the next time | `07` |
| non-square import | 2x3 landmark and 1x4 reward show whole ghosts | `08` |
| zoom | zooms 0, 1, 3, 4 | `09` |
| scroll, Esc | the ghost moves with the map, no trail; Esc leaves the view clean | `10` |
| no menu | civic press: no window, the remembered look armed (`CIVDLG> ... no window (lookmenu=0, Shift up): look i of n`); Shift+press: the list opens with that look selected | `11` |
| one look | Q with a one-look building armed goes to the game (the stock zoning hotkey) | |
| faults | none in the lab runs or the session | |

## 3. Session (`work/mp_ghost.py`, two games on one PC, city Ghost.sc3, port 30310)

On A: Police button (hotkey 0x18, no window), hover at (30, 131), Q, TAB, click. Then 6 days.

| check | result |
|---|---|
| A's tool previews (30, 131) | ok |
| occupant at (30, 131) | A `0x207edc0e 0x57e 0x27ad12` rotation 1, B the same |
| A built the look the ghost showed, rotation 1 | ok |
| commands | 1 recorded on A, 1 applied on both, 0 refused |
| mpfeedback pending placeholder | still drawn ("9 of 9 marked") with the ghost on |
| hashes | last boundary 18: 6E58E43650510C55 on both, host hash_bad 0, hash_ok 19 |
| result | **PASS**, twice (`work/session_ghost.log`, paths scrubbed) |

Pictures: `session_ghost_A1_ghost`, `A2_q_tab`, `A3_placed_pending`, `A4_applied`, `B2_nothing` (B sees no ghost of
A's tool), `B4_applied`.

## 4. Switches (one per feature)

| feature | sc3resize.ini `[buildings]` | env | default |
|---|---|---|---|
| ghost | `ghost` | `SC3RESIZE_GHOST` | 1 |
| ghost opacity (0-255) | | `SC3RESIZE_GHOST_ALPHA` | 128 |
| ghost log lines | | `SC3RESIZE_GHOST_LOG` | 1 (capped at 300 lines) |
| Q style key | `stylekey` | `SC3RESIZE_STYLEKEY` | 1 |
| look window on every press | `lookmenu` | `SC3RESIZE_LOOKMENU` | 0 (Shift held opens it anyway) |

There is no mods page row: the page has no free row. An owner call if one is wanted.

## 5. Not run / open

- Cityzoom x2 / x3: the posted + click did not engage it in the lab, so not measured.
- The Mover's ghost of the moved building: same code path, not tested.
- Real mouse: not used (rule). After Q the game moves the new tool to the real cursor; with the cursor on the map
  that is the same cell.
- Q stays the stock zoning hotkey whenever no multi-look building tool is armed.

## Files

Code: section 1. Tools (`verify/ghostplace/work`): `lab.py` (from rotplace, plus hover, cellpt, eval, arrow,
hotkeymodal, hotkeypick, resize), `crop.py`, `up.sh`, `mp_ghost.py`, `session_ghost.log`. Pictures: MAIN
`verify/ghostplace/owner_shots/` (PNG + `_1400.jpg`, game art, local only). Test imports in the tree are synthetic
models (bldimport 38000-38009), not EA art.
