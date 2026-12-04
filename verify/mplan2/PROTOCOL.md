# mplan2 protocol: final LAN rerun of the complete sc3mp, LIVING-PC (host) <-> MARIANO-PA (guest), 2026-12-04

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, Phase 6, stream mplan2. Same setup as mplan
(verify/mplan/PROTOCOL.md: sections 2 firewall, 5 logs and 7 rehearsal model still apply). This file lists what changed
and the commands for every test. `<workspace>` = the Proyectos folder on the Desktop, the same path on both PCs;
`MAIN` = `<workspace>\Simcity` on LIVING-PC.

## 1. What both PCs run

| item | value |
|---|---|
| code | main 69392747 (after mpreload), every mod built in `dev\mplan` 2026-12-04 14:03 (`sc3dev new mplan`), `sc3winonly` 14:05 |
| mods (`inst\`, SHA-256 first 16) | sc3autosave `88c3f186595f72e7`, sc3bigcity `205e0ab2b345a01b`, sc3dataview `6824ea9487f9c8d2`, sc3landfill `379e01352651ffa3`, **sc3mp `853137bf0f9ea4b9` (432,640 bytes)**, sc3netmod `40e7f630596639f6`, sc3overscroll `cce956c4d36752b5`, sc3perf `25a3d4ec16f96476`, sc3resize `7eae859aed810fb5`, sc3restore `34b186312244fcbe`, sc3simrun `bbe3169bcf413d50`, sc3undo `32f4ced5ac08dab5`, sc3winonly `21d8e36b525c02ff` (test control), `sc3lang\` (7 tables), **`perf.ini` (the shipped one, release 2026-12-02b)** |
| tree, host | `dev\mplan\tree` (hard-linked from `stage\release`, LAN release 2026-12-02b, Europolis 1024 = the repaired copy `7a89e1d1...`), plus `Cities\Europolis 1024 old.sc3` = `stage\backup_cities\Europolis 1024 broken-clone 2026-10-27.sc3` (`9ce07478...`, for the game-over test), 3,701 files |
| tree, guest | `<PA game>\stage\mplan_pa\tree` built by `mktree.py --strict` from the player install + the bundle. MARIANO-PA's install is unchanged since mplan (read 2026-12-04: loader 126,976 bytes, sc3resize 770,560 bytes), so the bundle carries the same `pa_extras.json` set as mplan plus the files of the new build |
| bundle | `MAIN\stage\mplan_bundle.zip`, 14.0 MB, SHA-256 in `re/sessions/STATUS_mplan2.md` (folder form `MAIN\stage\mplan_bundle\`, 88 files, `bundle_sha256.json`) |
| port | TCP 30300 |
| env, both | `SC3MODS_LOCKSTEP=1`, `SC3MP_TEST=1`, `SC3MODS_MULTI=1`, `SC3RESIZE_WINMEM=0`; `--mode stock` = **`SC3MODS_LIST=sc3winonly.dll;sc3perf.dll;sc3mp.dll`** (sessions require sc3perf since mprejoin); `--mode allmods` = every mod, `SC3RESIZE_CIVDLG=0` |

Firewall (read only, 2026-12-04 15:40): LIVING-PC has the two inbound **Allow** rules (TCP + UDP, Private) for
`dev\mplan\tree\Apps\SC3U.exe` that the owner set during mplan; the Wi-Fi (192.168.68.124) is Private. The workspace path
is the same, so no prompt is expected. If one appears, or a Block rule, stop and tell the orchestrator.

## 2. Driver changes (re/tools/mplan)

| file | change |
|---|---|
| `mplan.py` | stock mode with sc3perf; `--city`, `--shots` (pictures through sc3resize FRAMEDUMP, the Multiplayer window open on both), new tests `rejoin` (replaces `drop`: rejoin is supported now), `third`, `undo`, `modcmd`, `budget`, `gameover`; speed sent after PRESTART in the new tests |
| `mplan_cmp.py` (new) | host side after a run: cmpsec on the save pair (and the third player's), APPLY lines, the undo probe tables after every step, the modcmd cells, the game-over day |
| `run_guest.ps1` | `-Test <name>` (default two60), `-Shots` |
| `mkbundle.py` | ships `mplan_cmp.py` |

How the two sides stay in step without talking outside the session: every step waits on the PC's own game (turn day,
applied command count, the session's hold list, the player list). The undo steps wait for the step before to be
applied on the PC's own game plus 4 s before the next mayor's step, so the other PC has probed its cells. The rejoin
save boundary is computed on each side from the epoch starts that side saw (session day 60 = epoch-1 start + 60 -
epoch-2 start), the guest keeps epoch 1's start across the kill of its first game.

## 3. Tests and commands

Host (LIVING-PC, from MAIN), one run at a time:

```
PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mplan/wt/re/tools/mplan/mplan.py --role host --tree dev/mplan/tree --inst dev/mplan/inst --out verify/mplan2/lan_<mode>_<test>/host --mode <mode> [host extras] <test>'
```

Guest (MARIANO-PA), after the bundle is unpacked to `<workspace>\Simcity\stage\mplan_bundle\`:

```
pwsh -NoProfile -File <workspace>\Simcity\stage\mplan_bundle\run_guest.ps1 -HostIp 192.168.68.124 -Test <test> -Mode <mode> [guest extras]
```

The guest retries the join every 10 s for 30 min, so either side may start first. Results stay in
`<PA game>\stage\mplan_pa\out\<test>_<mode>_<join>_<MMdd_HHmmss>\`; the host pulls that folder to
`verify/mplan2/lan_<mode>_<test>/guest/` and runs
`py -3.12 dev/mplan/wt/re/tools/mplan/mplan_cmp.py verify/mplan2/lan_<mode>_<test>/host verify/mplan2/lan_<mode>_<test>/guest <test>`.

| # | test | mode | host extras | guest extras | what it proves |
|---|---|---|---|---|---|
| 1 | two60 | stock | | | both mayors build 60 days, saves equal |
| 2 | pause | stock | | | pause from the guest, sub-turns while paused |
| 3 | resync | stock | | | forced mismatch (guest pokes its funds) + RESYNC |
| 4 | rejoin | stock | | | guest game killed at day 20, a fresh game rejoins with the same id, saves at session day 60 |
| 5 | third | stock | | | the guest PC runs a second game "Caro" that joins at day 8 (2 games on MARIANO-PA, 1 here) |
| 6 | two60 | allmods | | `-Join window` | posted Join click on the real window, all 12 mods + LOCKSTEP |
| 7 | undo | allmods | `--shots verify/mplan2/lan_allmods_undo/host/shots` | `-Shots` | own undo / redo, refused undo (A) and redo (B), refused while running |
| 8 | modcmd | allmods | | | TAB rotation by both, Mover of A's building by B |
| 9 | budget | allmods | `--shots verify/mplan2/lan_allmods_budget/host/shots` | `-Shots` | Budget held 16 s on each PC in turn, the other waits and is told |
| 10 | gameover | allmods | `--city "Europolis 1024 old.sc3" --shots verify/mplan2/lan_allmods_gameover/host/shots` | `-Shots` | debt game over on both PCs the same day; guest leaves, host ends; 1024 hash cost (`hash_ms_avg`) |

If time allows after 10: rejoin and third in allmods (the same commands with `--mode allmods` / `-Mode allmods`).

The game-over test uses the pre-repair Europolis 1024, not the repaired copy with `city_funds.py`: a file treasury
under -100,000 fires the mayor at load (SIMCITY 0x10007a6d, verify/mpstall), so a host cannot open such a city, and
the run-time write (`fundsat`, budget layer +0x38) did not reach the advisor: rehearsal `dry/allmods_gameover_fundsat_nofire`
set -50,000,000 at boundary 10 of the repaired copy and nobody was fired in 4,742 game days (13 years). The repaired
copy's first year end is +1.5M (verify/bigtax), so no treasury that loads leads to a firing. Only the host needs the
old file (the session city is sent at START).

## 4. Phase 1 rehearsal on LIVING-PC (2026-12-04, loopback, host bind rewritten to 127.0.0.1 by Frida)

Host and guest as two separate `mplan.py` processes, each through its own test slot, two games, port 30321. Guest tree =
the host tree (test logic) except the bundle run, whose guest tree was built by `run_guest.ps1` from the bundle zip
against `stage\release_1127b_old` (the release MARIANO-PA's install matches). Evidence in `verify/mplan2/dry/<run>/`
(host + guest logs and json, `cmp.json`; saves deleted after the compare, PNGs deleted, JPEGs kept).

| run | result | host = guest | detail |
|---|---|---|---|
| stock_two60 | PASS | byte-identical 690,913 | 61 of 61 hashes, 60 days in 11 s |
| stock_pause | PASS | equal except camera record 620edfce | paused at boundary 17 on both, 4 commands applied while paused, day 17 -> 17 |
| stock_resync | PASS | byte-identical 689,802 at epoch 2 boundary 40 | mismatch at 14 (record e11bcc69:a11bcc54:0, the poked funds), RESYNC at 15, epoch 2 running 3.0 s later |
| stock_rejoin | PASS | byte-identical 690,206 | drop seen at once (10054), rejoin as id 1 (returning, late), join resync at boundary 40, pause kept, 21 of 21 epoch-2 hashes, session day 60 = epoch-2 boundary 20 |
| allmods_undo | PASS | byte-identical 711,464 | 13 checks per side, APPLY 15 / 15, probe tables equal after every one of 13 steps, refusal on the refused mayor only, A's undo while running refused |
| allmods_modcmd | PASS | byte-identical 711,724 | rotation 1 (A), rotation 2 (B), Mover by B; APPLY 4 / 4, cells equal |
| allmods_budget | PASS | byte-identical 711,126 | B waited at day 13 while A held, A waited at day 26 while B held, all lines on both, 41 of 41 hashes |
| allmods_gameover | PASS | (no save: the session ends) | fired on both at city day 2488437 (session +367) after 257 s, 367 of 367 hashes equal, hash_ms_avg 46.0 / 46.8 ms on the 1024 city (two games on one PC), guest left, host ended |
| bundle_allmods_window | PASS | byte-identical 711,930 | guest tree from the zip: 3,701 of 3,701 placed, 0 critical; posted Join click registered; 61 of 61 |
| third | not rehearsed | | needs 3 games, this PC is limited to 2 in this stream; runs first on the LAN (2 games on MARIANO-PA) |

Two failed rehearsals kept as evidence: `dry/allmods_gameover_fundsat_nofire` (above) and
`dry/allmods_gameover_outside_cities` (the old city opened from outside the tree's `Cities`: the host's START save opened
a modal window and the session never started; fixed by copying the file into the tree's `Cities`). One driver bug fixed
on the way: a "speed 4" sent during the PRESTART hold is lost (Europolis 1024 is saved at the slow speed, 8.6 s per
day), now sent at day 1 like the other tests.
