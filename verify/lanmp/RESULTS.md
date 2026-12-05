# RESULTS - lanmp: LAN-only build "2026-12-04-mp (LAN only)" with multiplayer, DEPLOYED

Round 2026-12-03 multiplayer, stream lanmp (owner 2026-12-04: test on LAN, NOT GitHub). Source: main 05c16c49
(worktree dev/lanmp/wt, plus 2 one-line tooling edits listed in section 1). Recipe: verify/mods_release_1202b/RESULTS.md
minus the zip / GitHub parts. **Nothing pushed, no GitHub release, no zip built.**

**Verdict: deployed and verified through nginx.** Jotti 0/13 on all 13 DLLs, two-game session 60 days with every
boundary hash equal and byte-equal saves, chat panel 10/10, mods page shows Multijugador, 10-minute all-mods soak alive
with only the known 12-02 VEH sites. Owner steps: `verify/lanmp/OWNER_STEPS.md`.

## 1. Changes

Tooling (worktree dev/lanmp/wt, not committed):

| file | change |
|---|---|
| re/scripts/lan_release/stage_lan_release.py | `sc3mp.dll` in MOD_BINS (shipped in Apps, manifest "own") |
| re/scripts/sc3mods_patch.ps1 | `sc3mp.dll` in $MODDLLS (the -Check list; the loader's k_default_list already has it) |

`sc3mods_patch.sh` has no mod list (nothing to change). `sc3_update.ps1` (agrilan's, self-update + "own" marks) and the
598-key lang tables come from main unchanged; the stage script was run from the worktree (= main for lang, checked
with `diff -rq` against MAIN's re/harness/lang).

Stage source `stage/src`: trainsound installed (`trainsound.py install stage/src`: VATTRIB.IXF overlay with record
8900 = copy of 89 with sound 150, overlay_base.txt rebuilt for 35 shadowed files; `check` reads it back). Link-safe:
stage/release's old overlay_base.txt (20 links) was not touched. Backup before: `stage/src_netmod_backup_20261204`.
Europolis 1024 (repaired, 7a89e1d1...) was already in stage/src.

## 2. Build and stage

`stage/build_lanmp` (`build_mod.ps1`, CL cleared, all 13 PASS), `stage/bins_lanmp` = bins_1202b + the 13 DLLs.

| DLL | bytes | SHA-256 |
|---|---|---|
| sc3resize.dll | 849,920 | dd5266b6b6483b3b4000cab6a11f686a91ea347a7c8e4c9c1677389d540b2e3b |
| sc3bigcity.dll | 144,384 | a469a15b3cbd7447bc937bf23a5659cf104dde78ea8bcce85022eb52a3c259d4 |
| sc3overscroll.dll | 136,192 | 5a8f43bb65375b792d83c5ef3dae40768d10a100f948ab786ba033064a407ba4 |
| sc3simrun.dll | 162,304 | 85fc50a2897f2c1c063ca48ab5494338232480d6874cb05340b09fbffa56a9ff |
| sc3perf.dll | 228,864 | 12c22f7ebdab1c8e644bab7ef886b1239adc40bc2804bc8fcdbb6ed444624e9c |
| sc3netmod.dll | 557,056 | ac7f31b76ff5a4b2a38e2a323ef5b5f827699fcd31c08ee994f6e1e8fbb91326 |
| sc3undo.dll | 156,672 | bac9ec927cbf7d13fc17e99189120eb16bdc3b7b0e79e24ea56ab198368ef044 |
| sc3autosave.dll | 135,680 | 134787e48966bae29ea5769638dcf8f482e31fe8437b3c3ff6506e2cbec7f250 |
| sc3landfill.dll | 137,728 | 58c57660dfa6ea1868db9c3d4d4f33d4c35960e11be8dbba8222b966ae837ad3 |
| sc3dataview.dll | 162,304 | 06c4f8f610889cf873b7771406b82d83f1b3548a57cbda4e08df2eae6f6a629b |
| sc3restore.dll | 154,112 | e29a340932389b5a53c7204ec48ae36e4dc69084db44d57fb9d70a3517fd76d9 |
| sc3mp.dll (new) | 442,368 | 5bfa9d255f7f8bb9ae7b5573d4130243db9729dd73b50f9f55125fa4b4de1976 |
| sc3mods.dll (loader) | 127,488 | 83e02cf9e349802a46f5355327894a430768d5f5db09493ba0bdfebef6437411 |

`stage_lan_release.py --game stage/src --bins stage/bins_lanmp --stock-modules original/modules --menu-bg ... --perf-ini
... --out stage/release_lanmp --label "2026-12-04-mp (LAN only)" --community stage/community_1106`: **3,717 files,
790.9 MB (5 seed, 281 own)** (`stage.log`).

Against LAN 2026-12-02b (`manifest_compare.txt`): **23 changed, 2 added, 0 removed**:

- added: `Apps/sc3mp.dll`, `mods/netmod/overlay/Apps/Res/SSimData/VATTRIB.IXF`
- changed: the 12 other DLLs, the 7 lang tables, `mods/netmod/overlay_base.txt`, `sc3_update.ps1` (11,120 -> 23,746),
  `sc3mods_patch.ps1`, `Cities/Europolis 1024.sc3` (seed: only new installs get it, see OWNER_STEPS 1.2)
- every other line of the compare is the new "own" flag (the 12-02b manifest had none).

`sc3mods_patch.ps1 -Check` on the staged Apps (`check_staged_stock.txt`): game DLLs all 30 known, **mod DLLs: all 13
present**, no warnings (3 notes for the community DLLs, as in 12-02b).

## 3. Smoke test (dev/rellanmp, `sc3dev new rellanmp -Base stage/release_lanmp -NoBuild`)

Shipped files only: the stage's sc3mods.dll in the tree's Apps, the 12 mod DLLs, perf.ini, sc3natworld.bin and
sc3lang in inst. Windowed, posted input only, every game started and stopped by its own PID. Session tests on loopback
with the listen bind rewritten to 127.0.0.1 by Frida (`work/lb.py` = mplan.LoopbackGame for mpturn_test / mpchat_test),
so the new tree raised **no Windows Firewall prompt** on this PC.

| run | check | result | evidence |
|---|---|---|---|
| two60 (mpturn_test, all mods, Frankfurt) | host + guest session, both mayors build through the game's tools, 60 game days | **PASS**: 61 of 61 boundaries hash-equal, 0 bad, 14 commands applied, both saves at boundary 60 equal, 60 days in 12 s, hash 2.1 ms avg | `two60/run.log`, `two60/two60.log` |
| chat_es (mpchat_test, all mods) | Enter opens the panel in a session, send both ways, no pause, Esc, cheat ok / bad, Budget keeps Enter, window chat line, lockstep | **10 / 10 PASS**, 0 resync lines | `chat_es/run.log`, pictures `chat_es/01..06_es_*` |
| r1 es, Frankfurt, loader's default list | start + load, 12 mods loaded incl. sc3mp | `[+] loaded sc3mp.dll`, `12 mod(s) loaded`, `EXCHBTN> RCI Init: mode multiplayer`, tooltip "Multijugador: hospedar una partida o unirse a una" | `logs/soak/` |
| r1 | Preferencias > Opciones de mods | "Multijugador..." button next to "Activar mods...", globe row with Multijugador selected | `owner_shots/01_es_pagina_mods` |
| soak, same game, speed 4, 600 s (test slot) | alive every 30 s | **alive at 603 s**, months 24657 -> 24778, autosave #1 written | `logs/soak.out`, `owner_shots/02_es_soak_10min` |

VEH lines in the solo run: `0xC0000005 at SC3U.exe+0x6334` x8, `at KERNEL32.DLL+0x1CA9E` x4, `0xC0000096 at
SC3U.exe+0x84122` x1: the same three sites as 12-02 / 12-02b, no new site, the game ran on.

### 3.1 Harness notes

- **`sc3wait.launch_game` leaves sc3mp out** when no SC3MODS_LIST is given (its `present` list predates sc3mp). The
  first r1 run therefore loaded 11 mods: no Multijugador button, globe on Simtropolis (`logs/r1_nomp/`). Not a release
  issue: the shipped loader's default list ends with `sc3mp.dll` (read from the DLL bytes), and r1 rerun with that list
  loaded 12. Any later lab that relies on launch_game's default list does not test sc3mp.
- A first soak ran paused (my own P key toggled the pause back on, `logs/soak_paused_try.out`); rerun without it.
- Running trainsound.py rewrote a TRACKED `re/tools/netmod/__pycache__/ixf_insert.cpython-312.pyc` in the worktree;
  restored with `git checkout`. That .pyc should not be tracked.

Not run here: the real LAN (two PCs), the firewall prompt itself (OWNER_STEPS section 3), English UI, resync / rejoin /
undo (covered by mplan2 on the same code).

## 4. Jotti (`jotti_results.json`)

All 13 DLLs **0 of 13**: sc3autosave jbpjt59mgg, sc3bigcity bb7jqwsjai, sc3dataview 26gptoq96x, sc3landfill 6m4o6om8ki,
sc3mods 6g2tm9flyy, sc3mp 63aiaftlbn, sc3netmod khwflixk8q, sc3overscroll rzpy4x6jbq, sc3perf rze1bhpyal, sc3resize
99vljturga, sc3restore 1qw8m2j43j, sc3simrun 3mxyajtvuh, sc3undo 36c82nhmnt.

## 5. Swap and deploy

`stage/release` -> `stage/release_1202b_old`, `stage/release_lanmp` -> `stage/release`.
`deploy_lan_release.sh` (`deploy.log`): incremental, **25 of 3,717 files, 11.7 MB**, "OK:
http://mariano-server.local:8088/simcity/manifest.json".

Through nginx from LIVING-PC (`nginx_check.txt`): served manifest == local manifest (label "2026-12-04-mp (LAN only)",
3,717), and 9 files fetched over HTTP all SHA-256 OK (sc3mp, sc3mods, sc3resize, sc3perf, es.txt, VATTRIB.IXF,
Europolis 1024, sc3_update.ps1, sc3mods_patch.ps1).

Updater dry run against the old 12-02b folder (`update_dryrun.txt`, `-DryRun -NoSelfUpdate`): build "2026-12-04-mp
(LAN only)", **24 to download (4.5 MB), 3,693 up to date, 0 kept**; Europolis 1024 not downloaded (seed), as
OWNER_STEPS says.

## 6. Cleanup for the orchestrator

- `pwsh re/scripts/sc3dev.ps1 remove rellanmp` (test tree; its Cities hold only Frankfurt autosaves; branch has no
  commits) and `remove lanmp` after committing its 2 files.
- `verify/lanmp/two60/*.sc3` are test saves (EA city data), not for git; `owner_shots` and `chat_es` pictures are EA art,
  local only.
