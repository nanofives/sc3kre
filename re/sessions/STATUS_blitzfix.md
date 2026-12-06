# STATUS blitzfix (2026-12-05)

## goal
Blitzprog's Steam copy (check.txt 2026-12-03): menu not scaled when stretched, no new map sizes in New City, interface
rows without effect. sc3resize log: `BLT> NOT hooked (menu): Blt slot points to sc3perf.dll+0xB0B0`, two pattern mismatches.

## verdict + deciding evidence
DONE, reproduced and fixed. Cause: compat layer **16BITCOLOR** (Reduced color mode). Windows' shim wraps the shared
IDirectDrawSurface vtable before any mod runs (Blt/BltFast/Lock -> apphelp.dll+0x74FD0/+0x75150/+0x75590, measured).
sc3perf's wait ("until the slot leaves ddraw.dll", sc3perf.c `install_dd_hooks`) ended at once, sc3perf hooked first,
sc3resize's EXPECT-OR-REFUSE (`rz_patch_ddblt_surf`) refused a non-ddraw slot: no menu scaling, click mapping, HUD scale.
Layer isolation: 16BITCOLOR alone breaks it, 8And16BitAggregateBlts / DWM8And16BitMitigation alone do not. GOG installs
(installer writes 16BITCOLOR) are safe only while DDrawCompat `ddraw.dll` is in Apps.
Pattern mismatches 0x117D6 / 0x19349: our own second patch pass finding the first pass's bytes, in every run.
New City sizes: NOT reproduced (Huge 512 row in every run, broken and fixed). His log has no `add radio` line.

## built (dev\blitzfix\inst)
sc3resize (BLTSHIM block, `SC3RESIZE_BLTSHIM=0` off switch; early-pass recognition), sc3perf (wait for sc3resize's hook),
sc3bigcity (early-pass recognition), sc3mods_patch.ps1 `-Check` (community DLLs, 16BITCOLOR note).

## proven game-side vs static only
Game-side: 15 fixed-build runs (Steam 2.0.0.3 tree and GOG 2.0.949 + DDrawCompat tree, layer sets, old-sc3perf fallback,
3 SC3K DLLs, Berlin HUD scale at 1584x1000). Table in verify/blitzfix/RESULTS.md. Not run: Windows 10.

## blocked on
nothing

## files owned
worktree: re/harness/src/sc3resize.c, re/harness/src/sc3perf.c, re/harness/src/sc3bigcity.c, re/scripts/sc3mods_patch.ps1
main: verify/blitzfix/RESULTS.md, exp.sh, exp_city.sh, layers.ps1, modof.ps1, re/sessions/STATUS_blitzfix.md
local only (never commit): verify/blitzfix/forum_2026-12-03.txt, logs/, owner_shots/, batch_*.log

## game-harness need
none left. Harness claim released. No HKCU layer entries left for the tree exe. Tree exe back to the patched 2.0.0.3.
Extra local files in dev\blitzfix: tree\Apps\SC3U_0003.exe, SC3U_gog.exe, gogpatch\, base_dlls\, fix_dlls\ (removed with the workspace).

## asks of other sessions
Release: ship the three rebuilt DLLs + sc3mods_patch.ps1, then post the forum answer in RESULTS.md.
