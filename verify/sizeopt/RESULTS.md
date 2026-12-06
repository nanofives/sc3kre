# sizeopt: "the new city sizes still do not appear" (Steam player, English, sc3mods-2026-12-06)

Report: Blitzprog, Simtropolis, after sc3mods-2026-12-06. Every interface issue fixed except New City: City Size shows
Miniature / Small / Medium / Large only, our style row is there, the dialog is not grown. His sc3bigcity.log (start,
New City, Escape, exit) ends at `### UI: first heartbeat tick (New City option polled from here)`, nothing after it.

## Verdict

**Cause reproduced by mechanism. Not confirmed on his PC** (his uptime is unknown). The old poll in sc3bigcity.c:

```c
static DWORD g_next_poll;                 /* 0 at start */
static void ui_tick(void) {
    DWORD now = GetTickCount();
    if ((int)(now - g_next_poll) < 0) return;   /* (int)(now - 0) < 0 for every now >= 2^31 */
    g_next_poll = now + 100;
    ...
```

GetTickCount counts milliseconds since Windows started, and a Windows 10/11 "Shut down" with Fast Startup (the default)
does not reset it, only "Restart" does. Once a PC has been up 24.9 days (2^31 ms) and until 49.7 days, `(int)now` is
negative, the poll returns before it ever sets `g_next_poll`, and it does the same on every later heartbeat. The
heartbeat's own "first tick" line is written before that test, so the log shows exactly his: first tick, then nothing.
No radio, no slider, no grow. sc3resize's style row comes from its own SIMUI hook, so it still shows. This is the same
bug class as sc3simrun LGTICK (verify/mpmods, 2026-12-03). A sweep of every mod source for a signed tick difference
against a zero-initialised deadline finds no other site (sc3simrun's was fixed on 12-03).

Reproduced here by adding 0x80000000 to the ticks the New City code reads (`SC3BIGCITY_TEST_TICKADD`, test only),
f5 below: old code, English, main menu, New City opened twice, `add radio` never logged, the log identical to his.

Everything else tried does NOT reproduce it with the old code: English text (English-UK in the tree's `ENGLISH`
folder), main menu and in-city paths, his compat layers (`DWM8And16BitMitigation 16BITCOLOR 8And16BitAggregateBlts
DISABLEDWM HIGHDPIAWARE`), his stretched window (1831x1145 asked, 1584x1145 fits this screen, menu scaled x1.9083).
Fullscreen was skipped: it changes the display mode of the owner's screen.

Static facts used (SIMUI): the size group 0x2552484E is created in code by `sc3_ui_populate_newgame_window`
0x1005bbd5 (resource provider vt+0x48, radios 0x2552484F.. added with vt+0x38) and read on OK by
`sc3_ui_read_newcity_options` 0x1005eb40 through the dialog's vt+0x78(id) [CONFIRMED @ SIMUI 0x1005bbd5, 0x1005eb40].
So the id does not depend on the language. The dialog's message handler `cIGZWinProc::DoWinMsg` 0x1005bb2e is slot
0xc of the proc vtable 0x100aa878 [CONFIRMED @ SIMUI .rdata 0x100aa884 = 0x1005bb2e].

## Change (worktree dev\sizeopt\wt, branch child/sizeopt, no release)

`re/harness/src/sc3bigcity.c`, block **SIZEOPT**, switch **`SC3BIGCITY_SIZEOPT=0`** = the shipped code (silent poll,
old guards, no hook, no new lines).

1. **Uptime-safe poll** (`sz_due`): a zero deadline counts as due, a deadline is never stored as 0.
2. **Dialog hook**: the proc vtable slot SIMUI+0xAA884 is swapped (one aligned DWORD) to `sz_msg`, which calls the
   original slot value. sc3resize's stylepick detours the prologue of the same function (0x1005bb2e), so the slot
   chains in front of it without touching its bytes, in either install order. After 0xa2bf8ace (controls built) it
   logs the build; on paint (0xa2bf8acf) and child notifications (msg 3, before the game's handler, not OK) it finds
   the group the way the game does (dialog vt+0x78, a walk of the dialog as fallback) and runs the same work as the
   poll, at most every 100 ms. The option no longer needs the root walk nor the heartbeat.
3. **Root walk kept** as the second source. It prefers a visible match (the shipped walk stopped at the first match,
   visible or not), reads only +0x10 (id), +0x34 (child list), +0xa0 (flags) instead of `IsBadReadPtr(win, 0xd8)`.
   No case was found where the 0xd8 guard failed here.
4. **Self-explaining log** (each reason once): `UI: GetTickCount 0x... = PC up N days` (with a note past 2^31),
   `UI: dialog hook on` / `NOT installed`, `UI: N heartbeats in the first 10 s after the first tick ... chain reaches our
   stub after N jump(s)` (or `LOST: stops at ...`, the GZGraphicD+0x18c58 detour that sc3resize also takes), `UI: dialog
   built (hook): ... heartbeats N, last N ms ago, chain ...`, `UI: option shown N ms after the dialog was built (dialog
   hook|root walk)`, root-walk reasons (`root window NULL`, `size group not in the tree (N windows walked, deepest N,
   ...)`, `found N time(s), none visible (flags ...)`, `bad parent pointer`, `N windows with id ...`), and
   `UI: New City dialog open 2000 ms (dialog hook) and the option is NOT added. Last UI note: ...`.
5. Test only: `SC3BIGCITY_TEST_TICKADD=0x80000000` (uptime past 2^31), `SC3BIGCITY_TEST_NOAUG=1` (never add the radio,
   proves the 2 s line).

`re/scripts/sc3mods_patch.ps1 -Check`: the sc3bigcity.log filter now also prints the new UI lines.

## Tests (final DLL, sc3bigcity.dll a9f69fa77665d319)

`final.sh` runs `exp.sh` per case: one windowed start of `dev\sizeopt\tree`, posted input only (`drive.py`), PrintWindow
shots, logs in `logs/<tag>` (local). In-city = Farmsville loaded, menu command New (0x10009004, `np_drive.py cmd`),
"No" on the save prompt. Every case opens New City twice except f2 and f9.

| case | text | path | SIZEOPT | ticks | "dialog built" / radio added / "option shown" | result |
|---|---|---|---|---|---|---|
| f1 | Spanish | main menu, open twice, pick Enorme | on | real (2.0 days) | 2 / 2 / 2 | Enorme 512 + slider when picked, one radio per opening |
| f2 | English | main menu, pick Huge, OK | on | real | 1 / 1 / 1 | `SIZE: New City OK with "Huge" -> 512 x 512`, terrain editor of the new city |
| f3 | English | in city (Farmsville), New, No, twice | on | real | 2 / 2 / 2 | Huge 512 + slider, each opening is a new dialog object, one radio each |
| f4 | Spanish | in city, twice | on | real | 2 / 2 / 2 | Enorme 512, reopen shows it once |
| **f5** | English | main menu, twice | **off** | **+0x80000000 (26.8 days)** | 0 / **0** / 0 | **the player's case: 4 stock sizes, style row there, log ends at `first heartbeat tick`** |
| f6 | English | main menu, twice | on | +0x80000000 | 2 / 2 / 2 | Huge 512, `GetTickCount 0x8A77... = PC up 26.8 days (past 2^31 ms ...)` |
| f7 | Spanish | in city, twice | on | +0x80000000 | 2 / 2 / 2 | Enorme 512 |
| f8 | English | main menu, his layers, stretched 1584x1145 (menu x1.9083), twice | on | real | 2 / 2 / 2 | Huge 512 in the scaled menu, `BLTSHIM (menu)` active |
| f9 | English | main menu, radio blocked (`SC3BIGCITY_TEST_NOAUG=1`) | on | real | 1 / 0 / 0 | `New City dialog open 2000 ms (dialog hook) and the option is NOT added. Last UI note: ...` |

Earlier runs (logs/, builds before the final wording): e0 English, SIZEOPT off, real ticks: the old code adds Huge on
both openings, so the off switch only fails with the long uptime. p0/p1 his layers + stretched, off and on: both add
it. u0/u1: the first uptime A/B, same result as f5/f6. In every final log the GZGraphicD+0x18c58 detour chain reaches
bigcity's stub ("after 3 jump(s)": sc3resize's detour goes in first here), and no root-walk failure line is logged.
All 12 mods built once in the tree (`sc3dev build sizeopt`), bigcity rebuilt after.

## Pictures (owner_shots, local, JPEG ~1400 px)

`owner_shots/` (local, not committed):
`1_before_uptime26d_old_en` (f5, the player's view), `2_after_uptime26d_new_en_huge` (f6), `3_after_en_menu_huge` and
`4_after_en_512_started` (f2), `5_after_en_incity_huge` (f3), `6_after_es_incity_reopen` (f4, second opening, no
duplicate), `7_after_en_player_layers_stretched` (f8, the black band right of the frame is the PrintWindow capture, as
in blitzfix), `8_after_es_menu_huge` (f1).

## Reply draft for the player (plain English, for the owner to post)

> Thanks for the log, it pinned it down. The New City code in the big-city mod checked the clock in a way that breaks
> while Windows has been running between about 25 and 50 days without a restart (a normal "Shut down" does not reset
> that count, Windows 10 keeps it going through Fast Startup). In that window the check never passed, so the "Huge"
> size was never added. That matches your log: it stops right after "first heartbeat tick".
>
> Quick test with the current release: use Start > Power > Restart (not Shut down), then open New City. "Huge 512"
> should be there, with the size slider under it once you pick it.
>
> The next release fixes the check, and also adds the option from the New City window itself, so it no longer depends
> on that timer at all. If the sizes still do not show after the update, open New City once, close the game and post
> Apps\sc3bigcity.log again. The new "UI:" lines say how long the PC has been up and why the option was not added.

## What the release needs

- Rebuild `sc3bigcity.dll` from this branch (SIZEOPT on by default). Nothing else changes for the player.
- `sc3mods_patch.ps1` from this branch, so `-Check` shows the new UI lines.
- Optional, same bug class audited: no other mod has a signed tick test against a zero deadline (sc3simrun LGTICK was
  fixed on 12-03).

## Files

To commit: `re/harness/src/sc3bigcity.c`, `re/scripts/sc3mods_patch.ps1` (worktree dev\sizeopt\wt),
`verify/sizeopt/RESULTS.md`, `exp.sh`, `final.sh`, `drive.py`, `layers.ps1`, `re/sessions/STATUS_sizeopt.md`.
Local only: `verify/sizeopt/logs/`, `verify/sizeopt/owner_shots/`.
