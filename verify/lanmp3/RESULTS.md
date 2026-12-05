# RESULTS - lanmp3: LAN-only build "2026-12-05b (LAN only)", DEPLOYED

Round 2026-12-03 multiplayer, stream lanmp3 (owner 2026-12-05: deploy to the LAN now, NOT GitHub). Source: main
82c42172 (worktree dev/lanmp3/wt, no edits) = lanmp2's build + the avsweep fixes (DAVSQEND, AVMERGE, DAVSTUBKEEP, DBVX
templates 31/32) and their art. Recipe: verify/lanmp2/RESULTS.md. **Nothing pushed, no GitHub release, no zip built.**

**Verdict: deployed and verified through nginx.** Jotti 0/13 on the one changed DLL (sc3netmod). Smoke test 4/4 PASS
with the shipped files. Served manifest equal to the local one, 100 of 100 fetched files SHA-256 OK.

## 1. Art and packages

Pack work dirs `stage/lanmp3_packs/<pack>` = the installed pack from `stage/src` (art) + the worktree's manifest and
lanes files, then the avsweep generators (PYTHONPATH = dev/lanmp3/wt/re/tools), log `art_build.log`:

| step | result |
|---|---|
| `boulevard.py build <boulevard> --only 30200..30208,30233..30238` | 15 twins built; 13 art dirs changed (30200 / 30201 same bytes as before, as avsweep found). `write_manifest` rewrites version 0.5.0, so the worktree's 0.6.0 manifest was copied back (only `version` and `description` differed) |
| `verify/avsweep/dbvx51.py build <diagonal_boulevard>` | 7 pieces 22900..22906, templates 30 + 2 |
| `davsq_paint.py build <diagonal_avenue>` | 22910, 22911, 22913 (22912 shares 22911's art) |
| `avmerge_paint.py build <avenue_ends>` | 22920..22923, 2 avlm lines. Needs `../avenue_lanes`: copied from stage/src beside it |
| `verify/avsweep/bendfill.py 41 / 15 <diagonal_avenue>`, `45 <diagonal_boulevard>` | 22370..22387, 22430..22432 + 22436..22438, 22388..22399 repainted |

Rebuilt manifests equal the worktree's (JSON compare) for all four. Backup `stage/src_netmod_backup_20261205b`, then
`netpack.py uninstall` + `install --allow-tree` into `stage/src` (`install.log`): **boulevard 0.6.0, diagonal_boulevard
0.4.0, diagonal_avenue 0.9.0, avenue_ends 0.2.0**.

## 2. Build and stage

All 13 DLLs built from dev/lanmp3/wt (`stage/build_lanmp3`, logs `stage/build_lanmp3_<mod>.log`, all exit 0). Between
lanmp2 (2941d00c) and 82c42172 only `sc3netmod_{avl,dav,rbt}.c` changed under `re/harness`, and the VC build is not
byte-reproducible, so `stage/bins_lanmp3` = bins_lanmp2 + **only the new sc3netmod.dll** (the other 12 stay the
lanmp2 bytes that passed Jotti; lang tables unchanged).

| DLL | bytes | SHA-256 |
|---|---|---|
| sc3netmod.dll | 564,736 | 75220537d9b352b3256c59d62d9abdd8b8d20d1b1c8ef903b55db5f2472a4cf9 |

`stage_lan_release.py` (worktree copy) with lanmp2's arguments, `--label "2026-12-05b (LAN only)"`: **3,718 files, 791.6
MB (5 seed, 282 own)** (`stage.log`).

Against LAN 2026-12-05 (`manifest_compare.txt`, `changed_files.txt`): **97 changed, 1 added, 0 removed = 98 files,
88.3 MB**: sc3netmod.dll, 70 sprite DATs (+ new `4E3D004F_netpack.DAT`), 7 TRBLKATT, 8 SC3StringsNetpack (+ es
langtwin), 4 TilingRules, OccupantAttribs_Korea, CSAttrib_Korea, tables for avenue_ends / diagonal_avenue /
diagonal_boulevard.

## 3. Smoke test (dev/rellanmp3, `sc3dev new rellanmp3 -Base stage/release_lanmp3 -NoBuild`)

Shipped files only: the stage's sc3mods.dll in the tree's Apps, its 12 mod DLLs + perf.ini + sc3natworld.bin + sc3lang
in inst. Windowed, posted input (P to unpause) and Frida game calls only, one game at a time plus the two loopback
games, every PID ours.

| check | result | evidence |
|---|---|---|
| start + load (avsweep's `xsect_sandbox_clear.sc3`) | **PASS**: 12 mods, lang 599 keys, city HUD visible; DBVX (64 templates), DAVSQEND (4), DAVSTUBKEEP, AVMERGE (2) logged on | `dev/rellanmp3/inst/*.log` |
| the four avsweep items, cases 66 67 70 71 51 59 62 15 41 45 (`work/sw.py build`) | **PASS**: all 10 cell grids equal avsweep's references (item4 / item3b / item2b / item3, crossings vs `before` since item 1 is art only), new ids present (22900..22906, 22910..22913, 22920 / 22921, twins 30200..30205 / 30233..30236), `dav bend stubs kept` | `sweep_gridcmp.txt`, `sweep/cases`, `sweep/raw`, `owner_shots/01_avsweep_cases.jpg` |
| owner junction top + bottom, bvadd, ctl_ax (`repro.py`) | **PASS**: every step's grid equal to lanmp2's, column pieces 21779 / 21782, 0 `stays two-way`, refused=0 | `avjunc_gridcmp.txt`, `avjunc/`, `owner_shots/02_owner_junctions.jpg` |
| two-game loopback session (`work/lb.py mpturn_test two60`, Frankfurt, all mods) | **PASS**: 60 days in 11 s, 61 of 61 boundaries hash-equal, 0 bad, 14 / 14 commands, saves at 60 byte-identical (711,714 bytes) | `two60_run.log`, `two60/` |

Note: case 45's build logs one `avl: edit: post hooks still asking after 4 re-runs - stopped` (BV / DAV re-deciding the
boulevard bend). avsweep's own `before` and `item3b` runs of 45 log the same line once, so it is not new; the final grid
is equal.

## 4. Jotti (`jotti_results.json`, `jotti.log`)

sc3netmod.dll **0 of 13** (job pruacbhtfm). The other 12 DLLs are lanmp2's bytes (0/13 each, verify/lanmp2).

## 5. Swap and deploy

`stage/release` -> `stage/release_1205_old`, `stage/release_lanmp3` -> `stage/release`. `deploy_lan_release.sh`
(`deploy.log`): incremental, **98 of 3,718 files, 88.3 MB**, "OK: http://mariano-server.local:8088/simcity/manifest.json".

Through nginx (`nginx_check.txt`, `work/nginx_check.py`): served manifest == local (label "2026-12-05b (LAN only)", 3,718
files), all 98 changed files + sc3mp.dll + sc3resize.dll fetched over HTTP, **100 of 100 SHA-256 OK**.

Updater dry run on the 12-05 folder (`update_dryrun.txt`, `-DryRun -NoSelfUpdate` on `stage/release_1205_old`): build
"2026-12-05b (LAN only)", **98 to download, 3,620 up to date, 0 kept**.

## 6. Cleanup for the orchestrator

- `pwsh re/scripts/sc3dev.ps1 remove rellanmp3` (test tree; Cities got `lanmp3_sandbox.sc3`, which the game saved over
  only through the test edits). `remove lanmp3`: no tracked changes, nothing ignored written there (art went to
  `stage/lanmp3_packs`, now installed in `stage/src` packs).
- `stage/lanmp3_packs`, `stage/build_lanmp3`, `stage/bins_lanmp3` can go once the build is accepted.
- `verify/lanmp3/sweep/raw`, `avjunc/*.png`, `owner_shots`, `two60/*.sc3` are EA art / city data: local only.
