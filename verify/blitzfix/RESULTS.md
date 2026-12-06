# blitzfix: Steam player, menu not scaled, no new map sizes, interface rows without effect (2026-12-05)

Report: Blitzprog, Simtropolis topic 764540, check.txt from the 2026-12-02b `-Check` (posted 2026-12-03). Steam copy,
`SC3U.exe.orig` = 2.0.0.3 signed copy, all 30 game DLLs match, 12 mod DLLs current, `SC3KCivicDeals.dll`,
`SC3KExtraCheats.dll`, `SC3KUApacheFlyover.dll` in Apps, HKCU layers
`DWM8And16BitMitigation 16BITCOLOR 8And16BitAggregateBlts DISABLEDWM HIGHDPIAWARE`, HKLM `$ DWM8And16BitMitigation`.
Deciding lines in his sc3resize.log: `BLT> NOT hooked (menu): Blt slot points to sc3perf.dll+0xB0B0 ... another DirectDraw
wrapper or overlay owns it`, `POLL> ... Blt hook OFF`, `WINDOWED: 0x117D6 pattern mismatch (90 90 90 90)`,
`FIX16: 0x19349 pattern mismatch (E9 B2 6C B3)`. The forum copy itself stays local (`forum_2026-12-03.txt`, not committed).

## Verdict

**Reproduced and fixed.** The cause is the Windows compatibility layer **16BITCOLOR** ("Reduced color mode" on the
Compatibility tab). With it, Windows' shim engine wraps DirectDraw's shared surface vtable before any mod runs, so
the Blt slot points into `apphelp.dll` instead of `ddraw.dll`. Two of our own rules then collided:

1. sc3perf waited for sc3resize "until the slot leaves ddraw.dll". The shim had already moved it, so the wait ended at
   once and sc3perf hooked Blt first.
2. sc3resize only hooks a slot that points into ddraw.dll (EXPECT-OR-REFUSE). It found sc3perf there (or apphelp, when
   it looked first) and turned its Blt hook off. That hook carries the menu scaling, the click mapping and HUD scale.

Measured in `dev\blitzfix\tree` with the layers set on that tree's own exe path (HKCU, removed after each run):

| layers on the tree exe (2.0.0.3, no wrapper) | Blt slot before any mod hook | sc3resize Blt hook (old build) |
|---|---|---|
| none (f3 control) | ddraw.dll | on |
| `8And16BitAggregateBlts` (b1) | ddraw.dll | on |
| `DWM8And16BitMitigation` (b2) | ddraw.dll | on |
| **`16BITCOLOR`** (b4) | **apphelp.dll+0x74FD0** | **OFF** (`Blt slot points to sc3perf.dll+0xBDD0`) |
| GOG installer set `16BITCOLOR 8And16BitAggregateBlts DISABLEDWM HIGHDPIAWARE` (b5) | apphelp.dll+0x74FD0 | OFF |
| `DWM8And16BitMitigation 16BITCOLOR` (b6) | apphelp.dll+0x74FD0 | OFF (`slot points to apphelp.dll+0x74FD0`) |
| the player's full set (r0) | apphelp.dll+0x74FD0 | OFF, same line as the player's log |
| GOG installer set + GOG `ddraw.dll` (DDrawCompat 0.5.3) on the GOG 2.0.949 exe (b3) | DDrawCompat | on |

BltFast and Lock point into apphelp too (+0x75150, +0x75590, sc3perf `DD> hooked ... next` line). So a GOG install
keeps working while its DDrawCompat `ddraw.dll` is in Apps, and breaks the same way if a player deletes it.

## The three symptoms (plus the two log lines)

| symptom | cause | reproduced |
|---|---|---|
| Menu not scaled when stretched, clicks at the 800x600 spots | Blt hook off (above): no MENUSCALE, the stock Blt stretches the frame, clicks are not mapped | yes, r0: `menu1400` shows the stock stretch, a click on New City's stretched spot (490,465) opened "Terreno de ciudad real" |
| Interface rows (Auto / 125-200% / Smooth / Extra zoom) do nothing | same hook: HUD scale runs in it | yes, c0 (city at 1584x1000, old build): no `HUDSCALE>` table line at all. c1/c2 (fixed): `HUDSCALE> Auto: client 1584x1000 -> factor 1.667`, `5 window(s) enlarged 1.667x` |
| No new map sizes in New City | **not reproduced.** "Huge 512" (Enorme 512 here) is in the Size column in every run, broken and fixed: r0 with the player's layers and the old build, at 800x600 and stretched, `UI: add radio 0x2552485B "Enorme" -> OK`. The 768-1024 slider shows only once Huge is picked (sc3bigcity.c, "the slider and its frame only show while Enorme is the chosen size"). His check.txt has `UI: heartbeat installed, New City option armed` and `UI: first heartbeat tick` but no `add radio` line: the `-Check` grep includes `add radio`, so New City was not opened in that start, or it was opened and the dialog was not detected. His log after opening New City decides it. | no |
| `WINDOWED: 0x117D6 pattern mismatch (90 90 90 90)` | harmless, ours: sc3resize patches twice (EARLY loader notification, then the resize thread), and sc3bigcity carries a third copy. The later passes find the 4 nops the first wrote | yes, in every run including the no-layer control and older child logs (dev\compat3, dev\rotprobe, verify/ddcompat n0_none) |
| `FIX16: 0x19349 pattern mismatch (E9 B2 6C B3)` | same: the later pass finds the first pass's `jmp` (E9 rel32) into its 16bpp cave | yes, every run |
| 3 SC3K DLLs in Apps | not the SC3KU fork: they are the optional community add-ons our own `community_patch.ps1` installs (Civic Deals, Extra Cheats, Apache). Not involved: f8 with all three in Apps = same result as f1 | n/a |

Not explained, not needed for the fix: his `POLL> 4597 heartbeats in the first 10 s` at the menu. Every menu run here
logs 3 (14 with DDrawCompat), and a city load logs about 5,700 (c0, c1).

## Fixes (worktree `dev\blitzfix\wt`, branch child/blitzfix, no release)

1. **sc3resize.c, BLTSHIM block** (`rz_blt_slot_ok`, used by the menu path `rz_patch_ddblt_surf` and the city path
   `rz_patch_ddblt`): a slot that points into `apphelp.dll` (the Windows shim) or `sc3perf.dll` (ours) is accepted and
   chained through, with `BLT> BLTSHIM (menu|city): slot points to <module+rva> = <what> - chaining through it`. Anything
   else is still refused. Both are plain `__stdcall` Blt functions that end in ddraw's Blt. Off switch
   `SC3RESIZE_BLTSHIM=0` (old behaviour).
2. **sc3perf.c `install_dd_hooks`**: waits until the slot points into sc3resize.dll, or until something changes it from
   the value it had when sc3perf started (max 120 s, as before). Logs `DD> Blt slot already outside ddraw.dll before any
   hook: <addr> (<module+rva>)` when the shim is there. Result: the normal order (sc3resize under sc3perf) holds with the
   layer, and fix 1's sc3perf case is only the fallback for an older sc3perf.dll (tested, f7).
3. **sc3resize.c `patch_windowed` / `patch_surfacefmt`, sc3bigcity.c (same two functions)**: the later passes
   recognise the bytes the first pass wrote (4 nops, `E9` + 5 nops into a cave that starts `50 83 BE 10 00 00 00`) and
   log `already nop x4 (...) - OK` / `already jumps to the 16bpp cave 0x... (...) - OK`. A real mismatch still logs
   `pattern mismatch`. sc3overscroll has the same copy but does not log it in these runs, left as is.
4. **sc3mods_patch.ps1 `-Check`**: the three community DLLs print as `community add-ons (community_patch.ps1, optional)`
   instead of "not part of the current release". When `16BITCOLOR` is set and no `ddraw.dll` is in Apps, a note says
   the mods do not need it and what it turns off with an older sc3resize. Run with pwsh 7 and Windows PowerShell 5.1.

## Tests (fixed build unless stated)

Script `exp.sh <tag> <exe> <wrapper> "<layers>"`: one windowed start, main menu stretched to 1400x900 client, posted
click at New City's stretched spot (490,465), PrintWindow shots, sc3perf/sc3resize/sc3bigcity lines, the module behind
the slot (`modof.ps1`). `exp_city.sh`: Berlin loaded, window stretched to 1584x1000, HUD scale lines, FRAMEDUMP picture.
"Steam" = the 2.0.0.3 exe (the player's build with the signature cut, which is what the patcher works from), no wrapper.
"GOG" = the GOG 2.0.949 exe + GOG `ddraw.dll` (DDrawCompat 0.5.3) + GOG `DDrawCompat.ini`. Both patched by
`sc3mods_patch.ps1`, same 12 mods. Windows 11 Pro 10.0.26300.

| tag | tree | layers | Blt slot before mods | sc3resize Blt | menu scaled | click (490,465) -> | Huge 512 row |
|---|---|---|---|---|---|---|---|
| r0 (old build) | Steam | player's set | apphelp | OFF (sc3perf in slot) | no, stock stretch | 800x600 spot, wrong dialog | yes |
| f1 | Steam | player's set | apphelp | on, BLTSHIM apphelp | 1200x900 x1.5 bilinear | frame (260,310), New City | yes |
| f2 | Steam | `16BITCOLOR` | apphelp | on, BLTSHIM apphelp | yes | New City | yes |
| f3 | Steam | none | ddraw | on | yes | New City | yes |
| f6 | Steam | `DWM8And16BitMitigation 16BITCOLOR` | apphelp | on, BLTSHIM apphelp | yes | New City | yes |
| f7 (old sc3perf.dll) | Steam | player's set | apphelp | on, BLTSHIM **sc3perf** (fallback) | yes | New City | yes |
| f8 | Steam + 3 SC3K DLLs | player's set | apphelp | on, BLTSHIM apphelp | yes | New City | yes |
| f4 | GOG | GOG installer set | DDrawCompat | on | yes | New City | yes |
| f5 | GOG | player's set | DDrawCompat | on | yes | New City | yes |
| z1 (final, all 3 DLLs) | Steam | player's set | apphelp | on, BLTSHIM apphelp | yes | New City | yes, 0 `mismatch` lines in any log |
| z2 (final) | GOG | GOG installer set | DDrawCompat | on | yes | New City | yes, 0 `mismatch` lines |
| c0 (old build) | Steam, Berlin | player's set | apphelp | OFF | n/a | n/a | HUD scale: nothing logged |
| c1, c2 | Steam, Berlin | player's set | apphelp | on | n/a | n/a | HUD Auto 1.667x, 5 windows enlarged |

Every run with 16BITCOLOR also logs 3 handled access violations inside apphelp.dll at about 380 ms, before any mod
hook, the same in the old and the fixed build. The game carries on, they come from the shim.

Pictures (`owner_shots/`, local, not committed): `0_` / `1_` before (player's layers: stock stretch, the stretched
click opens the wrong dialog), `2_` after (Steam tree, player's layers, New City opened by the stretched click, Huge 512),
`3_` after (GOG tree, player's layers, DDrawCompat window), `4_` after (Berlin at 1584x1000, HUD at 1.667x, FRAMEDUMP).
The PrintWindow shots show a black band right of 1208 px in every run, the no-layer control too. That comes from the
capture, the FRAMEDUMP frame (`4_`) is complete.

Not tested: Windows 10 (the player's 19045). The shim wrapping comes from Windows, so its addresses and possibly its
behaviour differ there. The fix does not depend on the address, only on the module name `apphelp.dll`. If his Windows 10
shim lives in another module, the new sc3resize.log line `BLT> NOT hooked (menu): Blt slot points to <module>` names it.

## Forum answer draft (plain English, for the owner to post)

> Thanks for the check file and the video, that pinned it down. The cause is the "Reduced color mode" (16-bit) setting on
> SC3U.exe. With it, Windows puts its own layer between the game and DirectDraw, and our resize mod saw that layer
> where it expected DirectDraw and switched off its drawing hook to be safe. That hook does the menu scaling, the
> click mapping and the interface scale options, so all three stopped together.
>
> Quick fix for the current release: right-click Apps\SC3U.exe, Properties, Compatibility, untick "Reduced color mode",
> OK. The mods already run the game in 16-bit themselves, so nothing is lost. The next release accepts that Windows layer,
> so it works with the setting on too.
>
> The two "pattern mismatch" lines in the log are harmless. The mod applies the same patch twice and the second pass
> found the first one's work. The next release says so instead.
>
> About the map sizes: on my side "Huge 512" shows in New City under Size with your exact compatibility settings, and the
> 768 to 1024 slider appears once you pick Huge. If you still do not see it after unticking the setting, open New City
> once, close the game, and post Apps\sc3bigcity.log. The lines with "UI:" will show what happened.
>
> The three SC3K DLLs are the optional community add-ons from our package, they are fine.

## Files

Owned (to commit): `re/harness/src/sc3resize.c`, `re/harness/src/sc3perf.c`, `re/harness/src/sc3bigcity.c`,
`re/scripts/sc3mods_patch.ps1` (all in the worktree), `verify/blitzfix/RESULTS.md`, `verify/blitzfix/exp.sh`,
`verify/blitzfix/exp_city.sh`, `verify/blitzfix/layers.ps1`, `verify/blitzfix/modof.ps1`.
Local only: `verify/blitzfix/forum_2026-12-03.txt`, `verify/blitzfix/logs/` (logs with local paths, PNGs),
`verify/blitzfix/owner_shots/`, `verify/blitzfix/batch_*.log`.
