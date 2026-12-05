# mpui3: Multiplayer window layout (owner hand test 2026-12-05)

Verdict: done for the three reports. Built (sc3mp.dll), window opened in a real game (Frankfurt, hosted session, three
chat lines), Spanish and English, 800x600 and 1600x900 Auto, pictures looked at: nothing overlaps. Posted input only
(control lines uiopen / uiclose, sc3io resize), no real mouse or keyboard.

## Changes (re/harness/src/sc3mp_ui.c)
1. Title: the label "Multijugador" / "Multiplayer" uses game font slot 0xd = TITLE12, the Comic-style 15-level face that
   SIMUI's title bars (Reunirse, Preferencias) draw with (`re/analysis/UI_STYLE.md`, font table: TITLE12 640x92, slot
   0xd, ctrlmgr_setup 0x0040efd8). `add_label_f` takes the font slot (factory vt+0x14(slot) -> label vt+0x40); the
   other labels keep slot 0xf. Colour #dedfff as before, label 24 px tall at y = FRAME+4 in the 30 px plate.
2. Close: moved from the Host/Join row to the bottom right, under Send (same x and width as Send, 94 px).
3. Chat higher: 8 player rows reserved 120 px; now 4 rows of 13 px. With 5 to 8 players rows 5..8 go in a second column
   (short text: number, name, (host) or ping, "+" ready / "-" waiting) so up to 8 players still fit. The chat lines are
   shown top-aligned right under "Chat" (the ring still keeps the newest line last; the Enter chat panel is unchanged).
   Window height is computed from the layout (about 62 px shorter than before).

## Pictures (JPEG 1400 px, `verify/mpui3/owner_shots/`)
es_n800, es_a1600, en_n800, en_a1600.

## Not shown
The two-column player list (5 to 8 players) is static only: no 5-player session was run. Needs owner or a later check.

## Files
re/harness/src/sc3mp_ui.c, re/tools/mplan/mpui3_pics.py (new picture script), verify/mpui3/ (this file and shots).
