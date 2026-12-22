# issue5: menu flickers, New City crashes (sc3kre#5), 2026-12-21/22

## Verdict

**Not reproduced. No cause found, so no fix was built.**
- **New City crash:** 46 runs in 44 different setups went menu > New City > terrain editor > Accept > running city, and
  none crashed. Three other setups started but were not shown to reach a city (table "Not covered").
- **Menu flicker, frames the game sends out:** none in any measured run. **Flicker as seen on the monitor is UNTESTED:**
  the displays of the test PC were asleep and the owner chose not to wake them.

The report has no log, release, resolution or game edition. **Assumption:** the issue is from 2026-12-14, when
sc3mods-2026-12-11 was the newest release, so 12-11 was the main test build. An older one is possible.

## Setup

The main PC, Windows 11 26300, 285K, RTX 5070 Ti, 2560x1440 at 125%, 164 Hz. A copy of the GOG install (exe 2.0.949, its
DDrawCompat 0.5.3 `ddraw.dll` and ini) plus the release zip, patched with `sc3mods_patch.ps1` as in the README. Each run
had no saved settings, was windowed, and got posted input only. Compat layers were set on the test exe's own path (HKCU) and removed.

- "City" = the city's side panel is in the last frame (pixel compare with run 01, maximised runs checked by eye).
- "Flicker" = up to 40 menu and 20 New City frames in a row, about 1 to 2 s each (`SC3RESIZE_FRAMEDUMP`), looking for A-B-A
  changes and black frames. Maximised: 14 and 10 composed frames (`MENUSCALE_DUMP`), taken one by one, so a
  one-frame flash could be missed. This measures what the game sends, not what Windows or DDrawCompat shows.

## Hypotheses

| hypothesis | cases | result |
|---|---|---|
| Clean GOG install, 12-11 | 01, 36 (x2, one with layers) | city, no flicker |
| Clean GOG install, 12-18b, without and with the GOG layers | 30 (x2) | city, no flicker |
| GOG installer's layers (`16BITCOLOR 8And16BitAggregateBlts DISABLEDWM HIGHDPIAWARE`) | 02, 36 | city, no flicker |
| No wrapper (GOG's `ddraw.dll` removed) | 03 | city, no flicker |
| One layer at a time, no wrapper: 16BITCOLOR, DWM8And16BitMitigation, 256COLOR, 640X480, HIGHDPIAWARE, DISABLEDXMAXIMIZEDWINDOWEDMODE (fullscreen optimizations off), WIN98RTM, DISABLEDWM | 04a-e, h, j, k | city, no flicker |
| DPI layers: DPIUNAWARE, GDIDPISCALING | 41 (x2) | city, no flicker (first tries 04f, 04g missed the OK button) |
| WINXPSP3 layer | 04i | **not run**: needs elevation |
| dgVoodoo2 2.87.8 as `ddraw.dll` | 22 | city, no flicker |
| Maximised window (scaled menu, sharp labels): GOG 12-11, GOG layers on 12-11 and on 12-18b, no wrapper + 16BITCOLOR | 40 (x3), 20_max_nowrap_16bit | city, no flicker |
| Map size: miniature, small, medium, large, Huge 512 | 06 (x4), 01 | city |
| Preferences first, then New City (the old GZGraphicD+0x18C7A crash) | 23 | city, crash not seen (1 try) |
| No `mods` folder | 07a | city, no flicker |
| No `mods\netmod\overlay` (12-11, 12-18b, and with sc3netmod.dll gone too) | 34 (x3) | city. In 07f the window stayed open after one posted OK. 3 of 3 repeats went through, so most likely a lost click |
| Missing menu bitmaps, `perf.ini`, `sc3lang`, `sc3natworld.bin` | 07b, c, d, g | city, no flicker |
| One mod DLL missing: netmod, perf, bigcity, mp, overscroll, simrun | 07e (x6) | city, no flicker |
| Newer zip over an older one (12-11 over 12-05c) | 31_new_over_old | city, no flicker |
| Same, "skip existing files" (12-05c DLLs, mixed data) | 31_..._skipped | city, no flicker |
| Older zip over a newer one | 31_old_over_new | city, no flicker |
| 12-05c alone | 35 | city, no flicker |
| Game folder without write access | 32 | city, no flicker |

## Not covered

| what | why |
|---|---|
| **Flicker on the monitor**, with or without DDrawCompat | displays asleep: DirectDraw output stalls then, stock and modded |
| **`sc3resize.dll` missing or blocked, as a player would have it** | the game then starts in exclusive fullscreen, against the windowed rule. With the test DLL that forces a window (07e_missing_resize_winonly) it created the map and stayed alive, no picture |
| **Exe patched, no mods at all** | same reason. With the window-forcing DLL (33) it stayed alive, but there is no proof it reached the city |
| cnc-ddraw 7.1 | started, menu frames stable, but the posted clicks opened Exit, not New City (21). **"Alive" here says nothing about the crash** |
| Layers DWM8And16BitMitigation + GOG set on a maximised window; 256COLOR, WINXPSP3, 640X480, DPIUNAWARE with DDrawCompat | cut or dropped |
| Steam exe, 2.0.0.3 exe, CD version | only GOG 2.0.949 run |
| Fullscreen (Alt+Enter), other display scales, other GPUs, Windows 10, HDR | need another display or PC |
| Community mods installed, map sizes 768 and 1024, style and tree boxes changed from their defaults | not run |
| Random crashes: most configurations ran once | a crash in 1 of 10 starts could be missed |

## Seen on the way (none is a cause)

1. **The install check does not see a mixed install.** `sc3mods_patch.ps1` says "no warnings" for 12-05c DLLs with 12-11
   data and the reverse: it only flags DLLs from before 2026-10-27. A release number per DLL would show it.
2. Handled faults, the game runs on: `SC3U.exe+0x6334`, 84 to 253 per run, whenever 12-05c's sc3resize.dll runs (also
   in 12-05c alone), 0 with 12-11 and 12-18b. `KERNEL32+0x2D680`, 189 to 303 in 4 of the 12-11 runs, called from
   sc3resize.dll. BOARD.md already lists that one as not investigated.
3. `sc3mods_patch.ps1` stops at `Get-FileHash` not found when Windows PowerShell inherits PowerShell 7's `PSModulePath`
   (here: PowerShell 7 > Git Bash > powershell). It stops before patching, so it cannot give this report.

## What to ask the reporter (the first two decide most)

1. `Apps\sc3mods.log` and `Apps\sc3resize.log` from a run that crashed. They show the release, whether sc3resize.dll
   loaded, and the crash address. If the logs do not exist, the mods never ran.
2. Does it start in a window or fill the screen? A first start with the mods is an 800x600 window. Full screen from the
   start means sc3resize.dll did not run, the main case left open here.
3. Which copy of the game (GOG, Steam, CD), and does New City also crash after `sc3mods_patch.ps1 -Restore`? If it does,
   the mods are not the cause.

**The reply already posted on #5 needs a correction.** It asks the reporter to rename `Apps\sc3mods.dll` and start the
game. The patched exe imports that DLL, so it does not start: tested here, exit code 0xC0000135 (DLL not found). The
reporter would see a new error and could think the game is broken. `-Restore` is the right way to test without the mods.

## Files

`i5.py` (runner), `batch.sh`, `mk.py` to `mk5.py` + `matrix*.json` (cases), `sheet.py`. Local only (they hold local paths): `logs/`,
`matrix.log`, `owner_shots/` (3 JPEGs).
