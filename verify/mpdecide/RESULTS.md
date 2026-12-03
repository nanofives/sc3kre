# mpdecide: sysmem in sessions, globe default, translations (round 2026-12-03 multiplayer)

Verdict: done. Built sc3resize + sc3perf + sc3mp in dev\mpdecide, real game runs (windowed, posted input only, one game at a time).

## 1. sysmem in sessions
- sc3perf reads `sysmem` at START only: patch_sysmem runs once in the watcher thread (flag gz+0x6cbcd, store at gz+0x140fe).
  The flag itself is read at every surface creation (0x10015d50, 0x10018f2d, 0x10019370).
- New export `sc3perf_sysmem_set(int on)` (sc3perf.c): redirects the store once (the game's own value kept in g_dummy_flag), on = flag 1,
  off = the game's value back. No-op returning 1 when perf.ini already has sysmem=1.
- Flipping the flag alone does NOT cure the window (measured: still 126-200 ms/frame, 2,500-3,700 Locks/s, 950 ms/s in Lock): the render
  target and the frame keep their video-memory surfaces, and rebuilding the Multiplayer window did not change it either. A window resize
  did (it recreates them): 60 fps, Lock 1.5 ms/s.
- So sc3resize got `sc3resize_resurface()` (RESURFACE block, `SC3RESIZE_RESURFACE=0` off): rz_poll skips its "settled" early return once and
  runs the normal size-change pass at the CURRENT size. Same gates as a resize (city ready, backing surface).
- sc3mp_ui.c `sysmem_follow()` (ui timer, 250 ms): any session state except IDLE -> sysmem_set(1) + resurface; back to IDLE -> sysmem_set(0) +
  resurface. `SC3MP_SYSMEM=0` leaves it alone. Needs sc3perf.dll and sc3resize.dll loaded, otherwise only a log line.

Frame time (sc3perf CSV, Berlin 800x600, sim paused, ticker running, window open):
| case | ms/frame | fps | Lock ms/s |
|---|---|---|---|
| no window, before the ticker shows | 16.6 | 60 | 0.1 |
| window open, no session (sysmem off) | 77 to 84 (126 to 200 in earlier runs of the same build) | 12 to 8 | 930 |
| Host clicked: sysmem on + resurface (RESURFACE pass 94 ms after the request) | 16.8 | 60 | 1.5 |
| Leave: back to stock surfaces, window still open | 46 to 50 | 20 | 770 |
Stock cost of any text dialog over a running city, as in mpui. Noise between runs is large (other children's games on the PC).

## 2. Globe default
sc3resize_exchbtn.c: `g_exb_explicit` is set when the ini value or SC3RESIZE_EXCHBTN names a row. With no explicit choice, the default
resolves once (lazily: sc3mp.dll loads after sc3resize.dll) to row 3 "multiplayer" when sc3mp.dll is loaded. `SC3RESIZE_MPDEFAULT=0` keeps
Simtropolis. Game checks (sc3resize.log):
- sc3mp present, no ini value: `no explicit choice and sc3mp.dll is loaded: default = multiplayer`, tooltip "Multijugador: hospedar...", click opens the window.
- SC3MODS_LIST without sc3mp: mode simtropolis.
- sc3mp present + ini `exchange_button=simtropolis`: mode simtropolis (explicit wins).
Note: saving the mods page with the radio on its default writes the choice, which then counts as explicit.

## 3. Translations
49 mp.* keys (all from mpnet) translated into de/fr/it/nl/sv with sc3lang.py merge (machine translation, header marks it for native review),
format conversions checked against the English. `sc3lang.py check`: 7 tables, 558 keys, 0 missing, 0 format mismatches, 0 outside cp1252.
The 34 mpui keys were already translated; the few equal to English are loanwords (Chat, Port, Multiplayer in nl, "(host)").

## Pictures
owner_shots/u1_window (globe default opened the window), u2_hosted (hosting, 60 fps), u3_left (after Leave). PNG + 1400 px JPEG.

## Files
re/harness/src/sc3perf.c, sc3resize.c, sc3resize_exchbtn.c, sc3mp_ui.c; re/harness/lang/{de,fr,it,nl,sv}.txt; verify/mpdecide/.
