# ghostfix results (owner hand test 2026-12-05): red bus stop hover, style key off Q

**Verdict.** Both fixed. The hover is red only when the stock tool refuses the spot. The style key is the key left of 1,
matched by scan code 0x29, and Q is the residential zone hotkey again. In a two-game session the key switched the look,
the placed building matched on both games and the hashes stayed equal.

## 1. Why a valid bus stop showed red

The ghost itself was right: it tints only when the stock tool sets a refusal flag (tool `+0x38..+0x3a`, the same test
the stock footprint fill `0x1000968b` uses). The red came from PLACEHINTS' station preview (`ph_station`,
`sc3resize_placehints.c`, placehints4 / tripmonth 2026-11-03). For bus stop, train station, subway station and
rail-to-subway it painted the footprint cells with the stock refusal colour 0x24, Shift or not, whenever its own rule
said the station would carry no trips: no road / track touching it (`ph_station_links` = 0), or track that reaches no
other station or map edge (`ph_station_dest` = 0). The stock tool accepts those spots, and the 50% ghost drawn over a
red footprint reads as red.

Measured in Berlin (dev\ghostfix tree, posted input, `SC3RESIZE_PLACEHINTS_LOG=1`):

| case | tool flags | placehints | footprint before | after |
|---|---|---|---|---|
| bus stop on open ground (9,73), no road next to it | 0 0 0 (accepted) | links 0 dest 0 | red | tool colour (`01`) |
| bus stop beside a road (177,131) | 0 0 0 | links 3 dest 1 | tool colour | tool colour |
| bus stop over a road (12,78) | 1 0 0 (refused) | | red | red, stock (`02`) |
| train station (10,73), 2x2, no rail | 0 0 0 | kind 1, links 0 dest 0 | red (same rule) | tool colour (`03`) |

**Affected plops:** only the four station types (`g_ph_stype`: 12210 bus stop, 12230 train station, 12360 subway
station, 12361 rail-to-subway). Every other plop and the zones go through other paths: the land value halo (Shift only,
outside the footprint) and the airport / seaport "no transport within 6" cells (zone drags, not plops) were left as they
are. Bus depot, toll booth and port pieces are not station types and were never repainted.

**Fix (`sc3resize_placehints.c`, GHOSTFIX):** the dead-station red is off by default (`g_ph_stred`), so the footprint
colour and the ghost tint are the stock verdict alone. The reason stays in the Shift label ("no toca ninguna calle:
0 viajes", "the rail leads to no other station ...": the "(rojo)" / "(red)" suffix removed from the 7 strings in all 7
tables). `SC3RESIZE_PLACEHINTS_STATIONRED=1` brings the old red back for an A/B.

## 2. Style key: scan code 0x29

`gp_key` (`sc3resize_ghostplace.c`) now takes the key by `(lParam >> 16) & 0x1ff == 0x29` (scan code, not extended),
not by VK, so it is the physical key left of 1 on every layout: es "º" (VK_OEM_5), en-US "`" (VK_OEM_3), de "^" (a dead
key: WM_DEADCHAR is swallowed with its WM_CHAR, `rz_wndproc` now passes WM_DEADCHAR to it). Shift with it still goes
back. Q is not read any more. The look label prints the key as the current layout writes it (`gp_keylabel`,
`MapVirtualKeyW(0x29)`, fallback "º"), so it says "Aspecto 3 de 3: Asiático (º)" on the dev PC.

| check (Berlin, posted WM_KEYDOWN/UP with scan 0x29 in lParam) | result | picture |
|---|---|---|
| police button (hotkey 0x18), key once | look 2 of 3 (Norteamericano), key 0x27AD12 | `04` |
| key again | look 3 of 3 (Asiático), key 0x16E432 | `04` |
| label | "Aspecto 3 de 3: Asiático (º) \| §500" | `05` |
| Q with the police tool armed | the game's zoning tool (SIMRCI vtable +0x4c06c), zone type 1 (tool +0x124) | `06` |

Not checked: a real non-Spanish layout (only es on this PC; the posted lParam carries the scan code a US or German
keyboard sends for that key, so the match is the same), Shift + key (Shift cannot be posted, as in ghostplace).

## 3. Session (`work/mp_ghost.py`, two games on one PC, Farmsville, port 30340)

On A: police button, hover (123,158), the style key (scan 0x29), TAB, click, 6 more days.

| check | result |
|---|---|
| A previews (123,158), ghost not refused | ok |
| style key | "style key: base 0xD2 look 2 of 3 (Europeo), key 0x00061B52" |
| occupant at (123,158) | A and B `0x207edc0e 0x57e 0x61b52`, rotation 1 |
| commands | 1 recorded on A, 1 applied on both |
| hashes | last boundary 50BFE5101EE897C4 on both, host hash_bad 0, hash_ok 155 |
| result | **PASS** (`work/session_ghost.log`) |

Pictures `session_ghost_A1_ghost`, `A2_q_tab` (name kept from ghostplace: the style key + TAB), `A3_placed_pending`,
`A4_applied`, `B2_nothing`, `B4_applied`.

## 4. Switches

| feature | env | default |
|---|---|---|
| dead-station red footprint (old behaviour) | `SC3RESIZE_PLACEHINTS_STATIONRED` | 0 |
| style key | `SC3RESIZE_STYLEKEY`, sc3resize.ini `[buildings] stylekey` | 1 (now scan 0x29) |

## Files

Code: `re/harness/src/sc3resize_ghostplace.c` (gp_key scan code, comments, log text), `sc3resize_civic.c` (`gp_keylabel`,
label, comments), `sc3resize.c` (one wndproc line: WM_DEADCHAR), `sc3resize_placehints.c` (`g_ph_stred`, the env switch,
7 strings, header comment). Lang: `re/harness/lang/{de,en,es,fr,it,nl,sv}.txt` (7 keys each; `sc3lang.py check`: 641
keys, 0 missing in all 7). Docs: `re/analysis/GHOSTPLACE.md`, `re/analysis/PLACEHINTS.md`. Tools (`verify/ghostfix/work`):
`lab.py`, `up.sh`, `crop.py` (from ghostplace, dev name ghostfix), `keys.py` (posted key with a scan code), `acc.js`
(stock site check over a cell box via tool vt+0x50, for finding accepted spots), `scan.js`, `mp_ghost.py`, `shots.py`,
`session_ghost.log`. Pictures: MAIN `verify/ghostfix/owner_shots/` (JPEG ~1400 px; game art, local only).
