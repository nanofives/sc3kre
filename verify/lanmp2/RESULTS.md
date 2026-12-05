# RESULTS - lanmp2: LAN-only build "2026-12-05 (LAN only)", DEPLOYED

Round 2026-12-03 multiplayer, stream lanmp2 (owner 2026-12-05: deploy to the LAN now, NOT GitHub). Source: main
2941d00c (worktree dev/lanmp2/wt, no edits): zoomkeep, ghostplace, mpwinclose, avjunc2 AVXCOL. Recipe:
verify/lanmp/RESULTS.md. **Nothing pushed, no GitHub release, no zip built.** The avsweep child's art work is not in
this build (built from main as it was).

**Verdict: deployed and verified through nginx.** Jotti 0/13 on all 13 DLLs. Smoke test 7/7 PASS with the shipped
files. Served manifest equal to the local one, 12 of 12 fetched files SHA-256 OK.

## 1. Changes

No source or tooling changes. Stage source `stage/src`:

- backup `stage/src_netmod_backup_20261205` (copy of `mods/netmod` before the change)
- avenue_junctions art rebuilt in the worktree pack: `py -3.12 -m netmod.avjunc_build build netmod/examples/avenue_junctions`
  (29 lines, column cells `outline AIAI -> [21779..21786]`), `check: PASSED`
- `netpack.py uninstall avenue_junctions --tree stage/src --allow-tree`, then `install ... --allow-tree`. Same version
  0.2.0, now 87 variants ending 21779..21786. The pack moves to the end of the ledger, so the 69 sprite DATs are re-packed
  (sizes change, content per id the same build). Overlay against the backup: OccupantAttribs_Korea +3,424 bytes
  (8 cells), TRBLKATT / VPATHATT x 7 languages, SC3StringsNetpack x 8, 3 TilingRules files, CSAttrib_Korea, the pack's
  table. trainsound's VATTRIB.IXF overlay untouched.

## 2. Build and stage

`stage/build_lanmp2` (`build_mod.ps1`, CL cleared, from dev/lanmp2/wt = main 2941d00c), logs `stage/build_lanmp2_<mod>.log`,
all 13 exit 0. `stage/bins_lanmp2` = bins_lanmp + the 13 DLLs + main's 7 lang tables (599 keys each, `sc3lang.py check` 0
missing).

| DLL | bytes | SHA-256 |
|---|---|---|
| sc3resize.dll | 860,672 | 0b7f4ff2d93e47e502ae649cd0f12dee0789dd92ea830c46f537cb324530a48f |
| sc3netmod.dll | 563,712 | 858fef05df288f07193e0c49e18119fc05a42c9f6d9c03c2edb50a430c72aa7c |
| sc3mp.dll | 445,440 | a7d8648150224fd8ef2cb04340f5890fffbb167a1608e6ed9851662715bb4cd3 |
| sc3mods.dll (loader) | 127,488 | bbec4f7fa8093ae8b16a11d5d1b2d492368389c85f7e29b287631e61e70dacc2 |
| sc3bigcity.dll | 144,384 | 62e4c1ef3274dc1eb636353616a9f1ee4c7481757efc329f67a5b2c2d461184b |
| sc3overscroll.dll | 136,192 | 2abfe56b1721131c9abb6624781cd21150b5b4b03e5f63d2f7a2ff59f190a989 |
| sc3simrun.dll | 162,304 | a4928b9a2b2523c2952e4ee63e4d7d6fd2a5645de6368a1b3b5dec8066cb06ec |
| sc3perf.dll | 228,864 | 51dc308e029c2f0763ac849073c0ea42b92b542790d6e298257752aac8fe2daa |
| sc3undo.dll | 156,672 | 8b659c115cf7bbb3f093438f05ab86fb0c9183515d1fd753b814e8b0adce6bbe |
| sc3autosave.dll | 135,680 | 7554f8519c2692286593f9cef83f0ece3fc153f653cc41f942feb5a2bb004e08 |
| sc3landfill.dll | 137,728 | 1b6c43f65dc60f15ab6eead3f6a71de5ee9b09bbc642c168ac5bb2bbeb2b2361 |
| sc3dataview.dll | 162,304 | 94e2e7d781a620624476301ebc752a3327c64d84afe33f1e6c02cb61ae4a45d5 |
| sc3restore.dll | 154,112 | c285f66cf95712baca5b6a1e0c562430343755d5a030b317ca9043d2dc96650e |

`dev/lanmp2/wt/re/scripts/lan_release/stage_lan_release.py --game stage/src --bins stage/bins_lanmp2 --stock-modules
original/modules --menu-bg stage/release/Apps/menu_bg.bmp --perf-ini stage/release/Apps/perf.ini --out
stage/release_lanmp2 --label "2026-12-05 (LAN only)" --community stage/community_1106`: **3,717 files, 791.4 MB (5 seed,
281 own)** (`stage.log`).

Against LAN 2026-12-04-mp (`manifest_compare.txt`): **116 changed, 0 added, 0 removed, 97.1 MB**: the 13 DLLs, the 7 lang
tables, and 96 netmod overlay files (69 sprite DATs, 14 TRBLKATT/VPATHATT, 8 SC3StringsNetpack, 3 TilingRules,
OccupantAttribs_Korea, CSAttrib_Korea, tables/avenue_junctions.txt). Scripts and cities unchanged.

## 3. Smoke test (dev/rellanmp2, `sc3dev new rellanmp2 -Base stage/release_lanmp2 -NoBuild`)

Shipped files only: the stage's sc3mods.dll in the tree's Apps, the 12 mod DLLs, perf.ini, sc3natworld.bin and sc3lang
copied from `stage/release_lanmp2/Apps` into inst. Windowed, posted input and Frida game calls only, every game started
and stopped by its own PID, at most 2 games at once.

| check | result | evidence |
|---|---|---|
| start + load (sandbox city, loader's default list) | **PASS**: `12 mod(s) loaded` incl. sc3mp, lang 599 keys, GHOSTPLACE and ZOOMKEEP on, city HUD visible | `dev/rellanmp2/inst/sc3mods.log`, `work/resize.log` |
| owner junction top (avenue arms one row apart) | **PASS**: column piece 21779, 0 `stays two-way`, cell grid equal to avjunc2's `after/jog.json` | `avjunc/jog*`, `owner_shots/01` |
| owner junction bottom (avenue + boulevard) | **PASS**: column piece 21782, 0 refused, grid equal to avjunc2's | `avjunc/avbv*`, `owner_shots/02` |
| owner order (bvadd) + aligned control (ctl_ax) | **PASS**: grids equal to avjunc2's | `avjunc/bvadd*`, `avjunc/ctl_ax*` |
| ghost + Q on a civic button (Police, hotkey 0x18) | **PASS**: no look window (`CIVDLG ... no window`), ghost at 50% with label "Aspecto 1 de 3: Norteamericano (Q)", Q -> key 0xd2 -> 0x61b52, "Aspecto 2 de 3: Europeo" | `owner_shots/03`, `04` |
| zoom keeps the tool (numpad + then -) | **PASS**: same tool object and key after each zoom, `ZOOMKEEP> zoom in/out: move posted`, ghost + label shown at the new zoom | `owner_shots/05` |
| Multiplayer window at the main menu (`mpwinclose_test.py --menu-only`) | **PASS 3/3**: menu_normal, menu_drag (second click not taken), menu_auto 1584x900, lavender +0.000 | `mpwinclose_run.log`, `mpwinclose/`, `owner_shots/06`, `07` |
| two-game loopback session (`work/lb.py mpturn_test two60`, Frankfurt, all mods) | **PASS**: 60 days in 13 s, 61 of 61 boundaries hash-equal, 0 bad, 14 / 14 commands applied, saves at 60 byte-identical (711,829 bytes) | `two60_run.log`, `two60/` |

Loopback (`lb.py` = mplan.LoopbackGame, listen bind -> 127.0.0.1), so the new tree raised no firewall prompt. The menu test
does not host.

## 4. Jotti (`jotti_results.json`, `jotti.log`)

All 13 DLLs **0 of 13**: sc3resize wlxq937bd8, sc3netmod 6mn3ks7mc1, sc3mp nyoa4e5xnf, sc3mods ao6bi12zm2, sc3bigcity
rpa94ouuc1, sc3overscroll p8zbyeccl9, sc3simrun gy7eyn67w4, sc3perf ylq1pdnlhn, sc3undo 7nlw1vdebt, sc3autosave
ixxlib7oyw, sc3landfill ph938ha4jw, sc3dataview ox3aegkvkz, sc3restore kxj6578ui1.

## 5. Swap and deploy

`stage/release` -> `stage/release_1204mp_old`, `stage/release_lanmp2` -> `stage/release`.
`deploy_lan_release.sh` (`deploy.log`): incremental, **116 of 3,717 files, 97.1 MB**, "OK:
http://mariano-server.local:8088/simcity/manifest.json".

Through nginx (`nginx_check.txt`, `work/nginx_check.py`): served manifest == local manifest (label "2026-12-05 (LAN
only)", 3,717 files), 12 files fetched over HTTP all SHA-256 OK (sc3resize, sc3netmod, sc3mp, sc3mods, sc3perf, es.txt,
en.txt, OccupantAttribs_Korea, ENGLISH TRBLKATT, a sprite DAT, avenue_junctions table, ROAD_GRND_Convert).

Updater dry run against the 12-04-mp folder (`update_dryrun.txt`, `-DryRun -NoSelfUpdate` on `stage/release_1204mp_old`):
build "2026-12-05 (LAN only)", **116 to download, 3,601 up to date, 0 kept**.

OWNER_STEPS.md (verify/lanmp) not changed: the steps are the same. A PC on 12-04-mp downloads 116 files (about 97 MB)
instead of the 24 named there.

## 6. Cleanup for the orchestrator

- `pwsh re/scripts/sc3dev.ps1 remove rellanmp2` (test tree, Cities hold only `lanmp2_sandbox.sc3`, a copy of avsweep's
  xsect sandbox). `remove lanmp2`: no tracked changes, but the worktree holds the rebuilt avenue_junctions art
  (ignored, under `re/tools/netmod/examples/avenue_junctions/art`); the installed copy is in `stage/src` packs, so
  removing it loses nothing.
- `verify/lanmp2/two60/*.sc3`, `owner_shots`, `avjunc/*.png`, `mpwinclose/` pictures are EA city data / art: local only.
