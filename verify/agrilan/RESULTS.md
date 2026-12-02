# agrilan: Agricultural Zone follow-ups (round 2026-12-02, Simtropolis feedback)

Third-party mod: Agricultural Zone v1.0 (Neil_Fairbanks, Simtropolis), installed only in `dev\compat3\tree` (not
reinstalled, not removed, its files not copied anywhere). Static evidence on the mod's patches: `verify/compat3/RESULTS.md`.

## Part 1: "zoning Agricultural costs $0" with every mod off

**Verdict: their bug, not ours.** With no mod of ours loaded, PlaceZone charges $360 for a 6x6 Light Industry zone and
$0 for a 6x6 Agricultural zone, three times out of three each. CanZone quotes $360 for both.

### Run

`sc3dev run compat3 -Stock -City AgriLan.sc3` (an unlinked copy of Farmsville, deleted after the run), pid 20476,
windowed, unpaused by a posted click on the speed button. Modules loaded from our side (`Get-Process ... .Modules`):
`sc3mods.dll` (the loader, `[+] 1 mod(s) loaded`) and `sc3winonly.dll` (the windowed test DLL). No other mod DLL. The
loader still declares the landmark buff agent types in stock mode (`sc3mods.log`, SC3U 0x0040bc80 / 0x0040bccb). That
path does not touch SIMRCI or zoning.

Calls through `re/tools/zonedemo_probe.py` (game thread, the zone layer's own CanZone vt+0x84 / PlaceZone vt+0x88
slots). Treasury read before and after each call from the budget object (+0x38). Six tree-free 6x6 plots on flat
grass. Log: `part1_placezone.log`.

| # | zone | cells | CanZone quote | PlaceZone charged | funds before -> after | slot |
|---|---|---|---|---|---|---|
| 1 | 9 Light Industry | x 101..106 z 104..109 | $360 | $360 | 45724 -> 45364 | SIMRCI.DLL+0x3591f |
| 2 | 12 Agricultural | x 107..112 z 104..109 | $360 | **$0** | 47248 -> 47248 | SIMRCI.DLL+0x3591f |
| 3 | 9 | x 101..106 z 110..115 | $360 | $360 | 47248 -> 46888 | SIMRCI.DLL+0x3591f |
| 4 | 12 | x 107..112 z 110..115 | $360 | **$0** | 46888 -> 46888 | SIMRCI.DLL+0x3591f |
| 5 | 9 | x 113..118 z 110..115 | $360 | $360 | 46888 -> 46528 | SIMRCI.DLL+0x3591f |
| 6 | 12 | x 113..118 z 116..121 | $360 | **$0** | 46528 -> 46528 | SIMRCI.DLL+0x3591f |

Between 1 and 2 the monthly income arrived (45364 -> 47248), outside any call. The zone map afterwards shows all six
plots zoned (`9` and `c`); plot 4 took 33 of 36 cells (x 107..109 on z 115 stayed 0), still at $0.
Pictures: `owner_shots/p1_00_start.png` (funds $45,724), `owner_shots/p1_01_after_placezone.png` (funds $46,528, the
probe's last reading). The six plots are outside that camera view; the zone map in the log is the evidence for them.

### Price path (static, SIMRCI.DLL, base 0x10000000)

- PlaceZone = `sc3_zonelayer_place_zone` 0x1003591f. Its price switch is at 0x10035f6c..0x10035fde: zone in
  `[ebp+8]`, `cmp eax,7` / `sub eax,9` chain. 9 -> category 0, 10 -> 1, 11 -> 2, 14 -> 4, 15 -> 5, 17 -> 3, 0..3 / 5..7
  as stock. Any other zone, 12 included, reaches `jne 0x10035f8a` at 0x10035fc8, then `xor eax,eax` at 0x10035f8d:
  rate 0, so `cost = 0 * cells + [ebp-0x28]` (0x10035f8f..0x10035f96), and that cost goes to the budget call
  `[edx+0x14]` at 0x10035fa2 [CONFIRMED @ 0x10035fc8].
- These bytes are **identical** in the stock SIMRCI.DLL (`original/modules`, sha 41378d72...) and in the agri-patched
  copy (`dev/compat3/tree/Apps`, sha 625b450b...): disassembly 0x10035f32..0x10035fe6 diffed, no difference. The mod
  never touches PlaceZone's switch.
- CanZone = `sc3_zonelayer_can_zone` 0x1003559f. Its switch at 0x1003589e was patched by them to `jmp 0x1004a3e0` (their
  cave), which maps 12 to the 1/5/9 case at 0x10035907. That is why the quote shows $360.

So the mod adds zone 12 to the quote and not to the charge. The fix belongs in their installer (one more cave on the
PlaceZone switch at 0x10035fc8, like the one at 0x1003589e). Nothing of ours is involved: with mods on, ZONEDEMO passes
outside calls to this same stock body (compat3), and our ZONE12 block prices zone 12 for its own drags only.

## Part 2: the LAN updater leaves a known third-party mod's files alone

### Problem

`manifest.json` lists every game file. A player with the Agricultural Zone installed has 19 changed files under `Apps\`
(3 DLLs, `Sys\SYS.PAK`, `PALBASIC.BMP`, 14 string IXFs), so `sc3_update.ps1` downloaded all 19 again and undid their
install (their `.agrizone_backup` files stayed). Measured on `dev\compat3\tree` against the 12-02b manifest: the 19
manifest entries equal their 19 backups byte for byte, so the mod was installed on exactly our LAN files.

One file is shared: the LAN `Apps\Sys\SYS.PAK` is ours (stock + the community petitions, `community_patch.ps1`), and the
Agricultural installer patches it on top. So "never skip our files" and "keep their files" collide on SYS.PAK whenever
we ship a newer SYS.PAK.

### Rule (in `re/scripts/lan_release/sc3_update.ps1`)

- Table `$KnownMods`: name, backup suffix, and per file `@(hash their installer writes, hash of the file it was written
  on)`. One entry today, the 19 files of Agricultural Zone v1.0 (hashes measured in `dev\compat3\tree`).
- A local file that differs from the server's is **kept** only when it is theirs and sits on exactly the server's current
  copy, so nothing of ours is lost: `<file>.agrizone_backup` exists and equals the server's hash, or there is no
  backup, the file equals their result and the server's hash equals the base.
- If their change sits on an **older** copy (we shipped a newer one), ours is downloaded, their backup is refreshed with
  it, and the player is told to re-run their installer. The refresh is needed because their installer writes a backup
  only when none exists (`AgriculturalZone.ps1` line 104). Without it, their uninstall would restore an old file and the
  next update would replace the file again, every time.
- Files outside the table are never kept: our mods, the loader, the scripts and the packages update as before.
- Every kept or replaced file is printed and written to `sc3_update.log` in the install folder.
- **Self-update:** when the server's `sc3_update.ps1` differs from the running one, it is downloaded, checked against
  the manifest hash, and run (`-NoSelfUpdate` stops a loop). A table change then applies in the same run.
- `-DryRun`: prints what would be downloaded and kept, and writes nothing.
- The "game is running" check now counts only SC3U processes started from this install. Before, any SC3U on the PC
  blocked it (and it blocked every test here, since other sessions' games were up).

`stage_lan_release.py` writes `"own": true` on our files in the manifest (mod DLLs, sc3natworld.bin, sc3lang, menu_bg,
perf.ini, the netmod overlay and tables, overlay_base.txt, the updater, both patch scripts, tools, and whatever
`community_patch.ps1` adds or rewrites, plus `community/`): 279 of 3,715 files. The updater uses it in the log
("ours" / "game file"). The guarantee itself comes from the table: only listed files can be kept.

### Tests (local HTTP server 127.0.0.1:18088 serving a re-stage of 12-02b made with the new script; no game files of the mod copied)

Test stage: same inputs as 12-02b (`verify/mods_release_1202b/RESULTS.md`), out `dev\agrilan\stage_test`: 3,715 files,
790.4 MB, the same paths as `stage/release`, content differs only in `sc3_update.ps1` and the 5 sc3lang tables this
branch's `re/harness/lang` has. Deleted after the tests.

| test | tree | result | log |
|---|---|---|---|
| A: mod installed, dry run | `dev\compat3\tree` (read only) | **19 kept** (by backup), 26 of our files to download (16 mod DLLs incl. community, 7 sc3lang, sc3mods.dll, sc3_update.ps1, sc3mods_patch.ps1), 3,670 up to date. Tree hash snapshot before/after: **0 files changed** | `testA_dryrun_compat3.txt` |
| B: mod installed, server has a newer SYS.PAK (manifest-only variant), dry run | `dev\compat3\tree` (read only) | 18 kept, SYS.PAK to download with the "re-run their installer" line, 27 to download | `testB_dryrun_newer_syspak.txt` |
| C: no third-party mod, new updater with a local edit | hard-link clone of `dev\agrilan\tree` | self-update: downloaded the server's `sc3_update.ps1`, re-ran it, 18 updated, 0 kept, exit 0. Afterwards every non-seed manifest file equals the server's copy (0 missing, 0 differ), the 5 seed files unchanged: the old behaviour | `test_tC_new.txt` |
| D: old updater, same clone | clone of `dev\agrilan\tree` | refused: "SimCity 3000 is running" (other sessions' games: the old any-SC3U check). Baseline taken from the manifest instead (C) | `test_tD_old.txt` |
| S1: synthetic table entry on 4 of our stock files, one per case | clone of `dev\agrilan\tree` | keep by backup (README.TXT) kept, keep by hash (EULA.txt) kept, conflict with backup (icon.ico) downloaded and backup refreshed to the server's copy, conflict by hash (a Scripts file) downloaded. 21 updated, exit 0. Hashes checked after | `testS1_synthetic.txt` |
| S2: "player re-runs their installer" on icon.ico, update again | same clone | 3 kept, 0 to download: no loop | `testS2_synthetic_rerun.txt` |
| E: game running from the install | `dev\agrilan\tree` with its own stock game, pid 10340 | refused; 4 other sessions' games running at the same time did not block the earlier runs | `testE_running_check.txt` |

Parse check: 0 errors under Windows PowerShell 5.1 (what `update.bat` runs) and pwsh 7.

### Limits

- **First update after this ships still reverts them once.** The player's installed updater is the old one and does
  not self-update: it downloads the 19 files before it gets the new `sc3_update.ps1`. From the next run on, the new rule
  applies. A player who already lost it re-runs `Install_AgriculturalZone.bat` once (their backups are still there).
- Pre-existing, not changed: `$InstallRoot = $PSScriptRoot` in the param block comes back empty under Windows
  PowerShell 5.1 when the script is started with a relative `-File` path, and the root falls back to the current
  folder. `update.bat` passes the absolute `%~dp0` path and starts in that folder, so players are not affected. Tests
  pass `-InstallRoot`.
- A new release of their mod (new hashes) is recognised by its backups alone until the table gets its hashes.
- The "game running" check change was not reported by the owner. The test needed it: with the old check no update can
  run on a PC that has any other SC3U running.

## Files

- `re/scripts/lan_release/sc3_update.ps1`, `re/scripts/lan_release/stage_lan_release.py` (worktree `dev\agrilan\wt`)
- `verify/agrilan/` this file, logs, `owner_shots/p1_00_start.png`, `owner_shots/p1_01_after_placezone.png`
