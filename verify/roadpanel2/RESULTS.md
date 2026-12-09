# roadpanel2: Roads panel scale, dock, untick (round 2026-12-09, owner items 2, 3, 4)

Branch child/roadpanel2 (from main 92e108a3). Code: `re/harness/src/sc3resize_roadmenu.c` (panel section rewritten, header
"Round 2026-12-09") plus one line in `sc3resize.c` rz_wndproc. No sc3netmod file touched: the force code is called through
its exports only (`sc3_force_span_get/set`, `sc3_force_tunnel_blocked`, `sc3_force_bridge_blocked`).

## Item 2: the Rail panel did not scale

Cause: DLGSCALE only enlarges a dialog of at least 120 x 80 native px (sc3resize.c rz_hs_pre, the "DLGCLASS" test
`w >= 120 && h >= 80`; the HUD capture uses the same test). The round 2 Rail layout without its reason line was 300 x 70,
so it stayed native, while the Road layout (96 / 112 tall) was enlarged. Fix: every layout is at least 82 px tall
(Road 101 docked / 111 floating, Rail 83 / 93). Both tools now get the same factor: HUD Auto, 125 / 150 / 200, DLGSCALE.
Measured: Rail and Road at 1.5 drawn 354 px wide (a02 / a01, d04 / d03), at x1 236 px (c01 / c02).

## Item 3: docked or floating

One layout, 236 native px wide: width radio column left (one column, the group flows its options down then into a new
column, GZWIND 0x1000337d, so a 54 px rect = 3 rows), force boxes stacked right; Rail: the two boxes on the left.

**Width rule.** f = the dialog factor (HUD factor when DLGSCALE is on, else 1). A = native left of the bottom bar's
console art (the bar object's art rect +0x120: ticker, city name, population, funds, date). HUDSCALE enlarges the bar about
the client's bottom-right corner, so the art is drawn from L = cw - (cw - A) x f. **Docked when 236 x f + 6 x f <= L**,
else floating. Re-checked when the client size or factor changes and every 15th frame (the bar re-docks a few frames
after a resize; measured: one frame decision on stale art, corrected within 0.3 s).

- **Docked**: drawn at the client's bottom-left corner, bottom on the client edge, title 22 px, no X, not draggable.
  It covers only the bar's empty filler left of the console, never the console, the RCI, the minimap or the side panel.
  For a 16:9 window at HUD Auto it fits (1066 - 818 = 248 native px free, 242 needed); 4:3 sizes and 1200 x 900 float.
- **Floating**: title bar 32 px with an "X" at its right end. Dragged by the title bar only (own drag in rz_wndproc on the
  drawn rect; a press on the body does not move it). First spot: left of the side panel at the Transporte button height
  (round 2). A dragged spot is the drawn top-left in client px, **kept for the session and across restarts** in
  sc3resize.ini `[roads] panelx / panely` (measured: restart read (0,0) back, c03 / c04), clamped into the client.
  Docking wins whenever the rule fits.
- **Close rule**: the X hides the panel. The tool keeps its width and force mode. **TAB** (Road or Rail tool, no text
  field) reopens it without stepping the width; **picking a tool again** (any tool, the same one included: each pick
  makes a new tool object) shows it again.

| case | result | picture |
|---|---|---|
| es, Auto 1800x900 (f 1.5), Road / Rail | docked, drawn [0 748 354 900] / [0 775 354 900] | a01, a02 |
| es, Auto 1200x900 (f 1.5), Rail / Road | floating at the default spot | a03, a04 |
| title drag by posted messages (-300, +250) | moved exactly, `dragged by the title bar to drawn top-left (336,340)` | a05 |
| press on the body + move 200 px | no move | a05b |
| X | `closed with the X`, hidden | a06 |
| TAB | `TAB: panel reopened (width unchanged)` | a07 |
| tool picked again after X (Rail) | `tool changed: the closed panel will show again` | d06 |
| en, x1 1584x900, Road / Rail | docked [0 799 236 900] / [0 817 236 900] | c01, c02 |
| en, x1 800x600, Rail / Road | floating, saved spot (0,0) from sc3resize.ini | c03, c04 |
| es, 150% 1584x900, Rail / Road | docked, the panel ends just left of the console art (A >= 770 there) | d01, d02 |
| es, 150% 1920x1080, Road / Rail | docked [0 928 354 1080] / [0 955 354 1080] | d03, d04 |
| es, 150% 1200x900, Rail | floating, default spot | d05 |

## Item 4: untick after a successful build

Network manager vtable 0x1002c7bc slot +0xf0 (the drag build FUN_10014a23, road / rail net 1 / 2, the slot forcetunnel and
forcebridge wrap) is wrapped, chained whatever the install order. A build that returns 1 while the force mode was 1 or 2
arms an untick; rdm_tick calls `sc3_force_span_set(0)` once no multi-row build runs (an avenue's rows are all built with
the mode on). A build that returns 0 (refused, declined, stock refusal) keeps the mode. F9 sets the same mode, so it
follows the same rule. Off: `SC3RESIZE_ROADPANEL_UNTICK=0`.

Builds went through manager vt+0xf0 (`re/tools/netmod/ft_drive.py build`, question answered Yes in-process), the same
slot the Road tool's Apply reaches.

| case | log | panel after | picture |
|---|---|---|---|
| road, Forzar puente box, (8,58)-(26,58) Roadless Paradise | forcebridge deck 80, question 0x28B $1,100; `road build ok with force bridge on (19 cells)`, `force bridge unticked` | both clear | b03, b04 |
| road, F9, 3-cell drag (8,64)-(10,64) | `refused: el arrastre debe tener al menos 5 celdas`; `road build returned 0 ... boxes stay ticked` | tunnel ticked | b05, b06 |
| road, tunnel still on, (8,66)-(20,66) | portals (9,66) / (19,66), charged $10,412 (funds 23,545 -> 13,113); `force tunnel unticked` | both clear | b07 |
| real Road tool aim miss (1-cell forced tunnel, Mount Herrang) | `road build returned 0 with force tunnel on: boxes stay ticked` | ticked | (log only) |
| rail, Forzar puente, (24,17)-(36,17) Mount Herrang | `the stock builder refused after terraforming`; `rail build returned 0 ... stay ticked` | bridge ticked | d07, d08 |
| rail, Forzar tunel, (22,23)-(34,23) | portals (23,23) / (33,23), charged $10,500; `force tunnel unticked` | both clear | d09, d10 |

## Static only (not run)

- **Avenue / Boulevard with a force box**: rdm_build94 holds `g_rdm_inb` for the whole multi-row build, the untick waits
  for it, so every row is built forced and the boxes clear once after the last row.
- **Multiplayer**: the panel is local UI. In a session forcetunnel / forcebridge ignore forced spans and their
  `*_blocked` reason greys the boxes. The untick wrapper reads that reason and does not arm, so a replayed build of the
  other player never unticks local boxes. Nothing is sent or saved in the city.
- **Mod off**: `SC3RESIZE_ROADMENU=0` or `[roads] widthmenu=0` installs nothing (no panel, no +0xf0 wrap).
  `SC3RESIZE_ROADPANEL_DOCK=0`: always floating. Old saves and 1024 maps: nothing here reads or writes the city.
- **Other languages**: no new text keys (the X is a literal), `sc3lang.py check` 0 missing. Labels in de / fr were not
  looked at in this layout: the right column is 98 px ("Brücke erzwingen" is the longest box label).
- A forced Road tunnel on flat ground with trees is refused by forcetunnel (ftberlin's item 1), which kept me off the
  real-tool aim in Roadless Paradise.

## Pictures (local, never committed)

`verify/roadpanel2/owner_shots/` a01..a07 (es, Auto: dock, float, drag, X, TAB), b03..b07 (untick, refusal),
c01..c04 (en, x1), d01..d10 (es, 150%: dock, float, tool re-pick, rail untick and refusal).

## Files

- `re/harness/src/sc3resize_roadmenu.c`: panel section rewritten (layout, dock rule, floating drag + X, ini position,
  +0xf0 untick wrap, TAB reopen).
- `re/harness/src/sc3resize.c`: one line in rz_wndproc after rdm_key (rdm_mouse).
- new: `re/tools/roadpanel2_drive.py` (posted-input driver: size, tool, shot, click / drag on the panel).
