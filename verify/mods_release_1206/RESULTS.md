# RESULTS - sc3mods release 2026-12-06, prepared, not published

Round 2026-12-02 simtropolis feedback, stream relprep1206. Source: main **4df95158** in `dev/relprep1206/wt` (no
uncommitted change). Recipe: verify/mods_release_1205c/RESULTS.md. Not done (by the brief): stage/release swap, LAN
deploy, commit, push, GitHub release. Commands in section 8.

**Verdict: ready to publish once the home path in the round brief is masked (section 5, one line, unpushed commits).**
No crash in any run, VEH lines as the 12-05c control, Jotti 0 of 13 on the 3 changed DLLs, `sc3mods_patch.ps1 -Check`
clean on the stage and on a patched copy, staged exe still the anchor, every changed file explained.

## 0. Changes reaching the zip / the LAN (main 4df95158 against the 12-05c source 09dcdd14 / f2589da1)

- **blitzfix** (3abfb787): sc3resize BLTSHIM (Blt hook chains through `apphelp.dll`, the Windows 16BITCOLOR shim, or
  sc3perf), sc3perf waits until the slot reaches sc3resize, sc3resize + sc3bigcity log the second pass as
  `already ... OK`, `sc3mods_patch.ps1 -Check` names the 3 community add-ons and explains 16BITCOLOR.
- **netnames** (80be2e1b): no DLL change. The overlay name containers regenerated from the packages (section 1).
- Lang tables: unchanged (655 keys, byte-equal to bins_1205c, `sc3lang.py check` 0 missing in all 7).

## 1. Stage source (`stage/src`, changed, backup first)

Backup: **`stage/src_netmod_backup_20261206`** (real copy of `stage/src/mods/netmod` before any change, 288 MB).
Before the run the 3 manifests and `ledger.json` were un-linked (copy, delete, rename): they were hard-linked into a
leftover `%TEMP%\netpack_selftest_*` tree, and `remanifest` rewrites them in place.

```
py -3.12 dev/relprep1206/wt/re/tools/netmod/netpack.py remanifest re/tools/netmod/examples/diagonal_boulevard \
  re/tools/netmod/examples/highway_dd_cloverleaf re/tools/netmod/examples/highway_diagonal_cloverleaf \
  --tree stage/src --allow-tree        # run in the worktree, 4 min 56 s, "166 file(s)"
```

Inputs: of the 27 installed packages, only these 3 manifests differ from main's examples, and only by the netnames
commit (`diagonal_boulevard` installed copy = the example before 80be2e1b). `highway_core` is not installed. One rebuild
regenerates every package's names through `netnames.tr()`.

What changed in `stage/src/mods/netmod` (SHA-256 of all 39,768 files before/after, `netmod_changed.txt`): **10 files**,
`ledger.json`, the 3 `packs/<name>/manifest.json`, and 6 name containers: `overlay/Apps/Res/Text/{DUTCH,FRENCH,GERMAN,
ITALIAN,SWEDISH}/SC3StringsNetpack.IXF` and `overlay/langtwin/es/Apps/Res/Text/ENGLISH/SC3StringsNetpack.IXF`. The
English and English-UK containers, every art, table, IXF and rule file are byte-identical. Read back: the es twin has
"Bulevar diagonal" x134 and 0 "Diagonal boulevard" (was 134), "Nudo de autopista" 538 (was 166), "Avenida (un sentido)"
27 (was 11). FRENCH "Boulevard diagonal" 134, GERMAN "Autobahnkreuz" 540. Nothing else under `stage/src` touched.

## 2. Build and stage

`stage/build_1206` (`build_mod.ps1`, CL cleared, worktree 4df95158), logs `stage/build_1206_<mod>.log`, all exit 0.

| DLL | bytes | SHA-256 |
|---|---|---|
| sc3resize.dll | 869,376 | 6fe3d39a97d5ba85876e002c83a56df72bbbeaf1be122d2df6f215025579a4ec |
| sc3perf.dll | 229,376 | f45987b4531ba422dee9906169ce36ac39b0f5f6b1c7d129222385f9abb722e5 |
| sc3bigcity.dll | 144,896 | 99853c969f197afcccc35874f68119cf8a017326e7881047374492e1723269d5 |
| the other 10 | 12-05c bytes (no source change) | as verify/mods_release_1205c/RESULTS.md 2 |

`stage/bins_1206` = bins_1205c + those 3. Staged with the WORKTREE's script (the sc3lang trap):

```
py -3.12 dev/relprep1206/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_1206 \
  --stock-modules original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini \
  --out stage/release_1206 --label 2026-12-06 --community stage/community_1106
```

**3,718 files, 791.7 MB (5 seed, 282 own)** (`stage.log`). Against the LAN 2026-12-05c manifest
(`manifest_compare_vs_lan1205c.txt`): **10 changed, 0 added, 0 removed**: the 3 DLLs, `sc3mods_patch.ps1`, the 6 name
containers. Staged `Apps\SC3U.exe` = the anchor (49dd55e1...).

## 3. Smoke test (dev/rel1206, `sc3dev new rel1206 -Base stage/release_1206 -NoBuild`)

Shipped files only: the stage's `sc3mods.dll` in the tree's Apps, the 12 mod DLLs + perf.ini + sc3natworld.bin + sc3lang
in inst, byte-compared to the stage. Windowed, posted input only (sc3io), at most 2 games at once, every PID mine.
16BITCOLOR set in HKCU on `dev\rel1206\tree\Apps\SC3U.exe` only (the tree's own patched copy), removed after each run
(checked empty at the end). Scripts: `work/exp16.sh`, `work/exp16_city.sh`, `work/names.sh`, `work/lb.py`.

| check | result | evidence |
|---|---|---|
| 16BITCOLOR, main menu at 1400x900 | **PASS**: sc3perf `Blt slot already outside ddraw.dll before any hook: apphelp.dll+0x74fd0`, then `after waiting for sc3resize ... chaining after it`. sc3resize `BLT> BLTSHIM (menu): slot points to apphelp.dll+0x74FD0 ... chaining through it`, `MENUSCALE> client 1400x900: menu frame scaled to [100 0 1300 900] = 1200x900 (x1.5000, bilinear)` | `logs/m16`, `owner_shots/01_16bit_menu_1400.jpg` |
| 16BITCOLOR, posted click at New City's stretched spot (490,465) | **PASS**: `MENUSCALE> msg 0x0201 client (490,465) -> frame (260,310)`, "Nuevas opciones de ciudad" open, "Enorme 512" in the size column (`UI: add radio 0x2552485B "Enorme" -> OK`) | `owner_shots/02_16bit_newcity_click.jpg` |
| 16BITCOLOR, Berlin at 1584x1000, HUD scale | **PASS**: `HUDSCALE> Auto: client 1584x1000 -> factor 1.667`, `5 window(s) enlarged 1.667x`, FRAMEDUMP frame shows the enlarged HUD | `logs/c16`, `owner_shots/03_16bit_berlin_hud_1600.jpg` |
| second-pass log lines | **PASS**: `WINDOWED ... already nop x4 (early pass) - OK`, `FIX16 ... already jumps to the 16bpp cave ... - OK` in sc3resize and sc3bigcity, 0 `mismatch` lines | `logs/m16` |
| piece names, Spanish game (langtwin es served) | **PASS**: query window: (173,68) "Bulevar diagonal", (44,177) "Nudo de autopista", (180,138) "Avenida (un sentido)" | `owner_shots/04_names_es.jpg` |
| piece names, English (`SC3MODS_LANG=en`) | **PASS**: "Diagonal boulevard", "Highway interchange (diagonal cloverleaf)", "Avenue (one way)" | `owner_shots/05_names_en.jpg` |
| piece names, French (inst `sc3resize.ini [language] folder=FRENCH`, `SC3MODS_LANG=fr`, removed after) | **PASS**: game text French ("Infos", "Altitude"), names "Boulevard diagonal", "Echangeur autoroutier", "Avenue (sens unique)", sc3netmod served `Res\Text\French\SC3StringsNetpack.IXF` from the overlay | `owner_shots/06_names_fr.jpg` |
| two-game loopback session (`lb.py mpturn_test two60`, Frankfurt, all 12 mods) | **PASS**: 60 days, 61 of 61 boundaries hash-equal, 0 bad, 14 / 14 commands, saves at day 60 byte-identical (711,862 bytes each, `cmp` equal) | `two60_run.log` |
| Load City twice, Frankfurt (`mpreload_test load --n 2`) | **PASS**: 2 of 2 loads ok, `SIDEOOB> ... +0x8c ... is not written` | `reload_run.log` |
| Load City twice, Europolis 1024 | **PASS**: 2 of 2 loads ok | `reload_run.log` |
| soak, Craterville, speed 4, all 12 mods, no Frida | **PASS**: alive at 20 of 20 checks over 302 s | `logs/soak` |

Names were checked with the showcase city copy (`verify/showcase/showcase_built.sc3` as `rel_showcase.sc3`) and sc3mp
left out of `SC3MODS_LIST` (no firewall prompt), the netnames recipe. German, Italian, Dutch, Swedish: file level only.

### 3.1 VEH lines (12-05c control: 1 x `0xC0000096 at SC3U.exe+0x84122`, 8 or 9 x `SC3U.exe+0x6334`, 4 x `KERNEL32.DLL+0x1CA9E`)

| run | +0x84122 | +0x6334 | KERNEL32+0x1CA9E | other |
|---|---|---|---|---|
| m16 (16BITCOLOR, menu stretched + New City) | 1 | 104 | 4 | 3 x apphelp.dll (+0x79FD3, +0x7A132, +0x7A3D0) |
| c16 (16BITCOLOR, Berlin) | 1 | 9 | 4 | the same 3 apphelp lines |
| names es / en / fr | 1 | 8 | 4 | |
| soak | 1 | 8 | 4 | |
| two60 A / B | 1 | 10 / 8 | 4 | A: 1 x `ucrtbase.dll+0x973FE` with dbghelp on the stack = the Frida bind hook's backtrace (harness, as 12-05c) |
| reload (Europolis run, last in inst_L1) | 1 | 8 | 4 | 1 x `ucrtbase.dll+0x973FE`, same harness line |

The 104 x `+0x6334` belong to the stretched menu: every blitzfix menu run logs 102 to 113 (`verify/blitzfix/logs`,
f3 = no layer at all: 112). The 3 apphelp lines are the shim's own handled faults at start, in every blitzfix
16BITCOLOR run, old and fixed build. The game ran on after every line.

Seen on screen, not mine: 8 "Seguridad de Windows" firewall prompts (PickerHost) are open on the desktop, all started on
2026-12-05 between 02:24 and 21:00 (none today). The soak's screen grab caught one over the game window. Left alone.

## 4. Jotti (`jotti.log`, `jotti_results.json`)

| file (stage = zip) | job | result |
|---|---|---|
| sc3resize.dll | a8iq8b0arx | 0 of 13 |
| sc3perf.dll | 2as6dfobqx | 0 of 13 |
| sc3bigcity.dll | oyhy9ph64p | 0 of 13 |
| the other 10 | same bytes as 12-05c (0 of 13 each, verify/mods_release_1205c/RESULTS.md 4) | |

## 5. Leak scan, origin/main (f2589da1) .. main (4df95158), 7 commits, 20 files

| finding | where | status |
|---|---|---|
| **home path `C:\Users\<name>\Desktop\Proyectos\Simcity`** | `re/sessions/ROUND_2026-12-02_simtropolis_feedback.md:186` (the mpe2 stream text, "MARIANO-PA's game folder (...)"), added in **3c532e4f**, still at 4df95158 | **open**. Mask at the tip (`<workspace>\Simcity`) and in 3c532e4f..4df95158 before the push. All 7 commits are unpushed, so a rewrite of the range is enough |
| images / binaries | 0 files with jpg / png / bmp / gif / sc3 / exe / dll in the range | clean |
| secrets / work identity | 0 matches for tokens, keys, passwords, private keys, "accenture", "account2", e-mail addresses | clean |
| EA data / decomp | no file from `original/`, `re/ghidra_export*`, `cv_*.tsv`, 0 lines of `undefined4` / `unaff_` / `extraout_` | clean |
| IP addresses | none in the range | clean |
| hostnames LIVING-PC / MARIANO-PA | the same round brief (mpe2 stream) | same class as already public, not new |
| player handle and topic number | `verify/blitzfix/RESULTS.md` (public Simtropolis forum) | public, fine. The forum copy `forum_2026-12-03.txt` stays local (not committed, checked) |

This stream's own files: `stage.log` had the repo path, masked to `<repo>`. The rest of the commit list (section 6) has 0
matches. `work/` (scripts with local paths, the 1.6 MB remanifest log, hash lists) is ignored, `owner_shots/`, `logs/`,
`two60/*.sc3` stay local.

## 6. Files for the orchestrator to commit

`verify/mods_release_1206/{RESULTS.md,NOTES.md,readme_new_in.txt,netmod_changed.txt,manifest_compare_vs_lan1205c.txt,
check_staged_stock.txt,check_patch_scratch.txt,check_patched.txt,jotti_results.json,jotti.log,mkzip.log,stage.log,
two60_run.log,reload_run.log}`, `re/sessions/STATUS_relprep1206.md`. No source change from this stream.

## 7. Zip (built, not published)

`stage/zip_1205c` copied to `stage/zip_1206`, then the 3 DLLs, `sc3mods_patch.ps1` and the 6 name containers from the
stage, README.txt header "Release 2026-12-06 (replaces 2026-12-05c)" and a "NEW IN 2026-12-06" section
(`readme_new_in.txt`) before the 12-05c one. `work/mkzip_1206.py`: 12-05c entry order, **238 entries, `testzip`
clean**. Against the 12-05c zip: **11 changed (the 10 above + README.txt), 0 added, 0 removed**. 230 shipped files
byte-equal to `stage/release_1206` (README and SYS.PAK differ by design, PLAYER_GUIDE, tools\ and the patch .sh are
zip-only).

**`stage/sc3mods_2026-12-06.zip`, 111,780,692 bytes, SHA-256
360C3ACD40804DF6DCE6387B1C4A9533A850B5998613FF0330D18B9A09236DEF.**

GitHub notes: `NOTES.md` (same text as the README section). Checked: no em-dashes, semicolons, ellipsis or
intensifiers (the only "..." is the quoted log text "already ... OK").

`sc3mods_patch.ps1 -Check`: on `stage/release_1206/Apps` as staged: "stock build 2.0.0.3, NOT patched" (by design), 30
game DLLs match, **13 mod DLLs present**, community add-ons line, no warnings. On a hard-linked scratch copy
(`stage/chk_1206`, exe un-linked first, deleted after) patched by the staged script: "patched (imports sc3mods.dll)",
same lines, **no warnings**.

## 8. Commands (not run here)

Mask the home path, then commit (all 7 commits are unpushed, rewrite the range before the push):

```bash
cd <repo>
git checkout -- re/tools/netmod/__pycache__   # filter-branch refuses a dirty tree (main has a modified .pyc)
# mask the path at the tip and in every unpushed commit (helper: work/mask_brief.py, byte-safe, one line changes)
M="$(git rev-parse --show-toplevel)/verify/mods_release_1206/work/mask_brief.py"
git filter-branch -f --tree-filter "py -3.12 '$M' re/sessions/ROUND_2026-12-02_simtropolis_feedback.md" origin/main..main
git log -p origin/main..main | grep -c -E 'C:.Users.[^<]' # expect 0
git add -f re/sessions/STATUS_relprep1206.md verify/mods_release_1206/{RESULTS.md,NOTES.md,readme_new_in.txt,netmod_changed.txt,manifest_compare_vs_lan1205c.txt,check_staged_stock.txt,check_patch_scratch.txt,check_patched.txt,jotti_results.json,jotti.log,mkzip.log,stage.log,two60_run.log,reload_run.log}
git commit -m "release record sc3mods-2026-12-06: prepared"
git push origin main
```

LAN deploy (incremental, 10 of 3,718 files):

```bash
cd <repo>/stage
mv release release_1205c_old && mv release_1206 release
bash ../re/scripts/lan_release/deploy_lan_release.sh
cd .. && py -3.12 verify/mods_release_1206/work/nginx_check.py Apps/sc3resize.dll Apps/sc3perf.dll Apps/sc3bigcity.dll \
  sc3mods_patch.ps1 mods/netmod/overlay/Apps/Res/Text/DUTCH/SC3StringsNetpack.IXF \
  mods/netmod/overlay/Apps/Res/Text/FRENCH/SC3StringsNetpack.IXF mods/netmod/overlay/Apps/Res/Text/GERMAN/SC3StringsNetpack.IXF \
  mods/netmod/overlay/Apps/Res/Text/ITALIAN/SC3StringsNetpack.IXF mods/netmod/overlay/Apps/Res/Text/SWEDISH/SC3StringsNetpack.IXF \
  mods/netmod/overlay/langtwin/es/Apps/Res/Text/ENGLISH/SC3StringsNetpack.IXF
# expect: served label 2026-12-06, served manifest == local manifest: True, 10 of 10 fetched files match
```

(`dev/rel1206/tree` links to the `stage/release_1206` files: the rename keeps the links valid.)

GitHub release (target = the pushed main), then check the asset and mark 12-05c superseded:

```bash
cd <repo>
gh release create sc3mods-2026-12-06 stage/sc3mods_2026-12-06.zip --repo nanofives/sc3kre \
  --target "$(git rev-parse HEAD)" --title "sc3mods 2026-12-06" --notes-file verify/mods_release_1206/NOTES.md
gh release download sc3mods-2026-12-06 --repo nanofives/sc3kre -p sc3mods_2026-12-06.zip -D "$TEMP/rel1206chk" \
  && sha256sum "$TEMP/rel1206chk/sc3mods_2026-12-06.zip"   # expect 360c3acd...09236def
gh release view sc3mods-2026-12-05c --repo nanofives/sc3kre --json body -q .body > "$TEMP/n1205c.md"
( echo "Superseded by sc3mods-2026-12-06."; echo; cat "$TEMP/n1205c.md" ) > "$TEMP/n1205c_new.md"
gh release edit sc3mods-2026-12-05c --repo nanofives/sc3kre --notes-file "$TEMP/n1205c_new.md"
```

Forum post: the draft in verify/blitzfix/RESULTS.md ("Forum answer draft") still says "The next release accepts that
Windows layer". Once published it is this release: replace with "Release 2026-12-06 accepts that Windows layer".

Cleanup after publishing: `pwsh re/scripts/sc3dev.ps1 remove rel1206` (Cities got `rel_showcase.sc3`, a copy of the
showcase city, plus autosaves) and `remove relprep1206` (no commits on child/relprep1206 beyond main).
`stage/build_1206`, `stage/bins_1206` can go after the publish. Keep `stage/src_netmod_backup_20261206` until the LAN
build is confirmed.
