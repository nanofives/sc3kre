# steamfix: Steam player, mods page shows but resize, HUD scale and big city sizes do nothing (2026-12-02)

Report: Blitzprog, Simtropolis topic 764540 p3, Windows 10.0.19045, Steam copy, unzipped sc3mods-2026-11-27b, then the
standalone sc3bigcity-2026-10-06, then sc3mods-2026-12-01.
1. Menu works only while the window is not stretched. Stretched = low-quality scale, clicks at the original coordinates.
2. New City shows only the stock sizes (a 512x512 city still loads).
3. The mods page's interface options (Auto, Normal, 125/150/200%, Smooth, Extra zoom) do nothing, menu and in game.

## Verdict

**No cause reproduced on this PC.** Every candidate I could run gives a working game: resize, menu scaling with mapped
clicks, and the "Enorme 512" radio. The player's logs and file list have to decide. They are listed below in "Ask the
player", with the lines that tell the candidates apart.

The three symptoms share one mechanism in our code (static, from the source): the per-frame poll that subclasses the
window and resizes, the ddraw Blt hook that does menu scaling and HUD scale, and bigcity's New City option all run from
one hook, GZGraphicD's blit wrapper `FUN_10018c58` [CONFIRMED @ GZGraphicD 0x10018c58: calls `IDirectDrawSurface::Blt`
vt+0x14] (sc3resize `install_one(0x10018c58, ...)`, `rz_patch_ddblt_surf` called from `fnlog_enter` idx 1, sc3bigcity
`install_heartbeat(gz + 0x18c58)` -> `ui_tick`). The mods page comes from a SIMUI hook (`ho_install`), and the
resizable frame from the EARLY loader notification. So "page shows, frame stretches, nothing else works" is what any of
these gives: that hook never firing, the window subclass missing, or the Blt hook refused. The 12-02 logs already say
which, except the Blt refusal on the menu path, which was silent. That is now logged.

## Candidates tested (logs in `logs/<tag>/`)

| tag | setup (dev\steamfix tree, GOG-normalised 2.0.0.3 exe, 11 mods) | result |
|---|---|---|
| e0_baseline | as built | Blt hooked, bigcity UI armed |
| e1_ddrawcompat | + GOG `Apps\ddraw.dll` DDrawCompat **v0.5.3** + its DDrawCompat.ini | resize 1600x1000, `MENUSCALE> msg 0x0201 client (800,500) -> frame (400,300)`: clicks mapped. Shot `owner_shots/e1_ddrawcompat_menu_1600x1000_*.png` |
| e2_oldbigcity | old 10-06 `sc3bigcity.dll` (no loader guard) in place of the current one | loads through sc3mods, `UI: heartbeat installed`, radio 0x2552485B added to the size group. Not the cause on its own |
| e3_ddc051 | DDrawCompat v0.5.1 plain build | game never mapped GZGraphicD in 60 s on this Win11 build (the 24H2 builds exist for that). Says nothing about Win10 |
| e4_dwm16 | HKCU layer `DWM8And16BitMitigation` on the tree exe | resize + MENUSCALE work (Win11 26300) |
| e5_ddc053_late_old | DDrawCompat 0.5.3, old any-class window pick (`SC3RESIZE_GAMEWIN=0`), subclass forced 10 s late (`SC3RESIZE_SUBCLASS_DELAY_MS=4000`) | still subclassed `Gonzo`: DDrawCompat keeps its presentation window out of the game's own EnumWindows. The race I suspected does not happen with 0.5.3 |
| e6_fix_ddc053 | this branch, DDrawCompat 0.5.3, defaults | `GAMEWIN> ... "Gonzo"`, `POLL> 116 heartbeats in the first 10 s, window subclassed, Blt hook on`, MENUSCALE at 1400x900, `add radio ... "Enorme" -> OK`. Shots `owner_shots/e6_fix_ddrawcompat_*.png` |
| e7_fix_plain | this branch, no wrapper | same, `POLL> 10 heartbeats` (menu idle) |

Side finding: Windows itself writes `$ DWM8And16BitMitigation` under HKLM AppCompatFlags\Layers for SC3U.exe paths it
has seen run (3 dev-tree paths here had it). Any player can carry it without setting anything. e4 shows no effect on
this PC; Win10 not checked.

## Not tested

- **Other DDrawCompat versions** (what Steam ships is unknown: no Steam file on disk, the Steam build is dated
  2024-03-02, before GOG's 0.5.3 of 2024-07). Running the release DLLs downloaded from GitHub (0.5.1 / 0.4.0 / 0.3.2,
  24H2 builds) was refused by the session's permission classifier, so not run. If the player has a different version,
  the new `BLT> NOT hooked (menu)` line or a missing `GAMEWIN>` line will show it.
- Steam overlay, RivaTuner, Discord or other injected overlays. Not available here.
- The old `bigcity_launch.exe` as the start path (it injects with CreateRemoteThread, which Defender flagged as
  DefenseEvasion on this PC before: not run).

## Changes (no release)

1. `re/scripts/sc3mods_patch.ps1` **install check**, after every patch, on an already patched exe (it used to exit with
   "Nothing to do"), and alone with **`-Check`** (report only, works with the game running, also prints the deciding
   log lines). Warns on: game DLLs that differ from the known 2.0.0.3 / 2.0.949 set (30 SHA-256 from
   `original/modules/ANCHORS.txt`, a signed copy is normalised like the exe), mod DLLs missing or from before
   2026-10-27 (no `sc3mods_guard` string, which catches the 10-06 standalone DLLs), old launchers
   (`bigcity_launch.exe`, `resize_launch.exe`, `mods_launch.exe`). Notes: non-release `sc3*.dll`, a `ddraw.dll` /
   other wrapper in Apps with its version, compat layers on that SC3U.exe (HKCU + HKLM), `=0` lines in sc3mods.ini.
   Checked with Windows PowerShell 5.1 and pwsh 7 on a scratch install (12-02 zip + 10-06 bigcity zip over it + GOG
   DDrawCompat): fresh patch, already-patched run, `-Check`, one flipped byte in SIMUI.DLL (flagged), a GZGraphicD.dll
   with an appended fake certificate (accepted), a `~ WINXPSP3 16BITCOLOR` layer and sc3mods.ini off lines (listed).
   `sc3mods_patch.sh` (Wine) not changed.
2. `sc3resize.c`: `BLT> NOT hooked (menu): Blt slot points to <module+rva>` once, where the menu-path refusal was
   silent. `POLL> first per-frame heartbeat` and `POLL> <n> heartbeats in the first 10 s, window subclassed|NOT found,
   Blt hook on|OFF`. GAMEWIN block: the window subclass takes only class `Gonzo` (was: first visible window of any
   class), logs the class it took, `SC3RESIZE_GAMEWIN=0` = old pick, `SC3RESIZE_SUBCLASS_DELAY_MS` test only.
   **The class filter is hardening, not a proven fix** (e5 did not reproduce the wrong pick). Drop it if unwanted, the
   log lines stand on their own.
3. `sc3bigcity.c`: `### UI: first heartbeat tick` once.

## Ask the player

Short version for the reply (works with the 12-02 files they have):

1. Start the game once the way you normally do, open the main menu, stretch the window, open New City, then quit.
   Post `Apps\sc3mods.log`, `Apps\sc3resize.log`, `Apps\sc3bigcity.log`, and `Apps\sc3mods.ini` / `Apps\sc3resize.ini`
   if they exist.
2. In PowerShell in the game folder:
   `Get-FileHash Apps\*.dll, Apps\*.exe | Format-Table Hash, Path -AutoSize | Out-File -Width 300 files.txt`
   and post `files.txt` (shows every game DLL against the known set, any old mod DLL, launchers, a ddraw.dll).
3. How do you start the game (Steam Play button, SC3U.exe, a shortcut, `bigcity_launch.exe`)? Any settings on the
   Compatibility tab of `Apps\SC3U.exe`? Any overlay running (Steam overlay, Discord, RivaTuner / MSI Afterburner)?
   Windows display scale (100 / 125 / 150%)?

After the next release: `powershell -ExecutionPolicy Bypass -File sc3mods_patch.ps1 -Check > check.txt` replaces 1 and 2.

What the answers decide:

| line in their logs (12-02 build) | means |
|---|---|
| sc3mods.log `[+] 11 mod(s) loaded` missing, `[!] LoadLibrary ... failed`, `turned off in sc3mods.ini` | a mod not loading at all |
| sc3resize.log no `### RESIZE: window 0x... subclassed` | per-frame hook never ran, or no window found: symptoms 1 + 3 |
| sc3resize.log no `BLT> ddraw Blt hooked`, or `BLT> REFUSE` | another wrapper / overlay owns the Blt slot: no menu scaling, no HUD scale |
| sc3resize.log `FN ... UNDECODABLE` / `FAILED to install`, `--- EARLY: GZGraphicD already loaded` | GZGraphicD differs or the mods loaded late |
| sc3resize.log `MENUSCALE> client WxH` after they stretch | menu scaling did run (then the problem is on screen: wrapper / compat layer) |
| sc3bigcity.log `### UI: NOT armed (simdirt . simui . simspr .)`, `SIZE: SIMUI+0x5ecf8 unexpected bytes`, `ANCHOR ... differs` | a game DLL differs: symptom 2 |
| sc3bigcity.log `add radio ... -> OK` | the option was added (then it is a drawing / layout problem) |
| files.txt: a game DLL hash not in `original/modules/ANCHORS.txt` (signed copies normalise to it) | Steam or another patch changed a game DLL |
| files.txt: `bigcity_launch.exe`, an old sc3bigcity.dll hash (10-06: no guard string) | leftovers from the 10-06 zip |
