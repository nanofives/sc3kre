# mplan protocol: first real LAN session, LIVING-PC (host) <-> MARIANO-PA (guest) (2026-12-03)

Brief: re/sessions/ROUND_2026-12-03_multiplayer.md, stream mplan. Design: re/analysis/MP_DESIGN.md. One-PC baseline:
verify/mpturn/RESULTS.md (60 days in 12-14 s at speed 4 with 1-day turns, hash 17-28 ms per boundary). Bundle model:
verify/mpe2/PROTOCOL.md. Driver: re/tools/mplan/mplan.py (one game per PC, the two sides meet only through the
session). Phase 1 (this file + the bundle) is done; phase 2 runs the session. `<workspace>` = the Proyectos folder
on the Desktop, the same path on both PCs; `MAIN` = `<workspace>\Simcity` on LIVING-PC.

Bundle (phase 1 result): `MAIN\stage\mplan_bundle.zip`, 8,708,837 bytes, SHA-256 in `re/sessions/STATUS_mplan.md`
(the folder form `MAIN\stage\mplan_bundle\` has the same 85 files, `bundle_sha256.json` lists each).

## 1. What both PCs run

| item | value |
|---|---|
| code | main 81d741cd, every mod built in `dev\mplan` 2026-12-03 18:34 (`sc3dev build mplan` + `build_mod.ps1 -Mod sc3winonly`) |
| game | `SC3U.exe` 1,159,168 bytes, SHA-256 `e5b6330c46e3a3c8...` (import-patched anchor), loader `Apps\sc3mods.dll` 127,488 `fc523955520b3b2f...` |
| mods (`inst\`) | sc3autosave `a073ce2c...`, sc3bigcity `311ac11b...`, sc3dataview `a02ca9d1...`, sc3landfill `188b1228...`, **sc3mp `d922cace823906af...` (249,344)**, sc3netmod `8a8421b9...`, sc3overscroll `3d5277bb...`, sc3perf `3eaaf593...`, sc3resize `9fa7f497...`, sc3restore `f2124ce7...`, sc3simrun `d133d7a8...`, sc3undo `6878f752...`, sc3winonly `a5018653...` (test control, never shipped), `sc3lang\` (7 tables). No mod ini files: every mod on its defaults on both PCs |
| tree, host | `dev\mplan\tree` (hard-linked from `stage\release`, LAN release 2026-12-02b, plus the dev loader + lang tables), 3,700 files |
| tree, guest | `<PA game>\stage\mplan_pa\tree`, built by `mktree.py --strict` from the player install + the bundle: every one of the 3,700 files hash-checked against the host's manifest |
| city | `Cities\Frankfurt, Germany.sc3` 689,989 bytes `259b4d341cad1a39...` (mpturn's test city; the SCRIPT60 cells are Frankfurt cells). Both PCs load it; the host's copy is the one sent at START |
| port | TCP 30300 (sc3mp default) |
| env, both | `SC3MODS_LOCKSTEP=1`, `SC3MP_TEST=1`, `SC3MODS_MULTI=1`, `SC3RESIZE_WINMEM=0` (windowed); `--mode stock`: `SC3MODS_LIST=sc3winonly.dll;sc3mp.dll`; `--mode allmods`: every mod, `SC3RESIZE_CIVDLG=0`. sc3mp's HELLO compares every SC3* switch except machine / log ones, so a mode mismatch is refused by name |

### 1.1 What the guest PC has (read remotely 2026-12-03, `remote_list`)

MARIANO-PA's game folder `<workspace>\Simcity` is a player install of an older LAN update: no
`manifest.json`, loader `Apps\sc3mods.dll` 126,976 bytes (= `6917d9e6`, releases 2026-11-19b..12-01) and
`Apps\sc3resize.dll` 770,560 bytes (releases 2026-11-26..11-27b only). Its `stage\` holds only `compat3_dl\` (the
mpe2 bundle and tree were removed since). Its `Apps\` also holds the player's mod DLLs and three community DLLs
(SC3KCivicDeals, SC3KExtraCheats, SC3KUApacheFlyover): `mktree.py` leaves every file that is not in the manifest out
of the test tree (the game maps every DLL in its Apps folder).

`verify/mplan/pa_extras.json` = the files of release 2026-12-02b that are missing or different in 2026-11-26 / 11-27 /
11-27b (34 missing: netmod `SC3StringsNetpack_*.IXF` overlays and `langtwin/es`; 15 different: 7 `Apps/sc3lang/*.txt`,
the netmod overlay `SYS.PAK`, `sc3mods_patch.ps1`, and mod DLLs that the test tree does not hold), plus
`Cities/Europolis 1024.sc3` (different on PA in mpe2). The bundle carries every one of them that is in the tree,
plus every tree file not in release 2026-12-02b as-is (dev loader, patched exe, 7 lang tables, `manifest.json`) and
the configs and the test save: **51 files**, the same count as the mpe2 v2 bundle that gave 0 mismatches on PA.

## 2. Windows Firewall prompt: when and where

- **Only on LIVING-PC (the host), for `<workspace>\Simcity\dev\mplan\tree\Apps\SC3U.exe`,
  the first time that game hosts** (phase 2 host step 3, the `host 30300 Ana` line / the Host button): sc3mp calls
  `bind(0.0.0.0:30300)` + `listen` (sc3mp_net.c `net_listen`, `INADDR_ANY`), and Windows asks whether to allow
  "SimCity 3000" (SC3U.exe) on networks. The rule is per exe path, so it does not appear again for this tree.
  **Answer: Allow, with "Private networks" ticked.** LIVING-PC's Wi-Fi ("Phicomm Nano 4", 192.168.68.124) is in the
  Private profile (read 2026-12-03 with `Get-NetConnectionProfile`).
- **Why it matters:** every earlier dev tree that hosted got its prompt dismissed, and Windows then created two
  inbound **Block** rules (TCP + UDP, Private) for that exe path: `dev\mpnet`, `dev\mpui`, `dev\mpdecide`, `dev\mpturn`,
  `dev\mpdet` (read 2026-12-03 with `Get-NetFirewallApplicationFilter`). Loopback tests are not affected by those
  rules, a LAN guest is. If the prompt for `dev\mplan` is dismissed the same way, the guest's connection will time out
  and the owner has to remove the two "sc3u.exe" Block rules for the `dev\mplan` path (Windows Security > Firewall >
  Advanced settings > Inbound Rules). No session changes firewall settings itself.
- **No prompt on MARIANO-PA:** the guest only connects out (outbound is allowed by default); nothing in the bundle
  listens.
- **No prompt from the phase-1 rehearsal:** the dry run on LIVING-PC spawned the host under Frida and rewrote the
  bind to 127.0.0.1 (`mplan.py --bind-loopback`, log line "bind 0.0.0.0:30321 rewritten to 127.0.0.1"), so no
  listen on a LAN address happened and no rule for `dev\mplan` exists yet.

## 3. Host steps (LIVING-PC, the phase 2 child)

1. `test-slot --status`; no other game of this stream running. Check port 30300 is free:
   `Get-NetTCPConnection -LocalPort 30300 -State Listen` (expect nothing).
2. Tell the orchestrator "hosting in 1 minute" so the owner is at LIVING-PC for the firewall prompt (section 2).
3. From MAIN:
   `PROYECTOS_TEST_HUB=off test-slot bash -c 'py -3.12 dev/mplan/wt/re/tools/mplan/mplan.py --role host --tree dev/mplan/tree --inst dev/mplan/inst --out verify/mplan/<run> --mode stock two60'`
   (no `--bind-loopback`: that is for one-PC rehearsals only. Simcity is in LIVING-PC's `hub.exclude` anyway; the
   switch makes "the game runs on this PC" explicit.)
   It prints `[1/6] game up`, then hosts and waits up to 30 min for the guest (`--wait-peer`). The firewall prompt
   appears at this moment.
4. Tell the PA child to start (section 4). The host starts the session 3 s after the guest is in the lobby, plays its
   half of SCRIPT60 (A lines), saves at boundary 60 to `verify/mplan/<run>/two60_host.sc3`, keeps the game 30 s
   (`--linger`) and stops it by PID.
5. Pull the guest's `out\<run>\` (`remote_pull` MARIANO-PA `proyectos/Simcity/stage/mplan_pa/out/<run>`), then
   `py -3.12 dev/mplan/wt/re/tools/mpe1/cmpsec.py <host save> <guest save>`. Expected: byte-identical (mpturn: only the
   camera record 620edfce may differ after a UI tool path).

## 4. Guest steps (MARIANO-PA, the phase 2 child there)

1. Pull the bundle: `remote_pull` machine LIVING-PC, path `proyectos/Simcity/stage/mplan_bundle.zip`, to
   `<workspace>\Simcity\stage\mplan_bundle.zip`; check its SHA-256 (STATUS_mplan.md / the
   report); unzip to `...\Simcity\stage\mplan_bundle\` (zip root = bundle contents). Or pull the folder
   `proyectos/Simcity/stage/mplan_bundle`.
2. `py -3.12 -c "import PIL"` must work (else `py -3.12 -m pip install pillow`). Frida is not needed on the guest.
3. No SimCity running there (the owner's own game would share the PC; the test game uses `SC3MODS_MULTI=1` anyway).
4. When the host says it is hosting (or before: the guest retries every 10 s for 30 min):
   `pwsh -NoProfile -File <workspace>\Simcity\stage\mplan_bundle\run_guest.ps1 -HostIp 192.168.68.124 -Mode stock -Join ctl`
   Steps: python, host ping (read only), tree (`critical mismatches: 0` required, else stop and report the list),
   inst (hash-checked copy), session (mplan.py's own [N/M] lines), result.
5. Leave `<game>\stage\mplan_pa\out\<run>\` for the host to pull. Nothing else in the install is written
   (`mktree.py` writes only under `stage\mplan_pa\`; the game writes its cfg / ini, which are copies, and the session
   city `Cities\Multiplayer\...` inside the test tree).

`-Join window` (second run): the guest's game opens the Multiplayer window at start (`SC3MP_UI_OPEN=1`), the address,
port and name are prefilled through `inst_B\sc3mp.ini [ui]`, and mplan.py posts one click on Join (centre computed
from the window rect sc3mp_ui logs: local (178, 115) in a 420-wide window centred in the root, scaled by client width /
root width). It waits for the `UI> Join clicked` log line, and if that does not come in 10 s it says so and joins
through the control file. Then (`-CloseWindow lobby`, default) one posted click on Close, in the lobby, before the city
transfer: in stock mode a load under the open window took 81-86 s instead of 4 s (section 7). `-CloseWindow running`
keeps it open through the load, `never` leaves it open. Rehearsed at 800x600 with the window unscaled (rect
[190 76 610 531], scale 1.000); on a PC where sc3resize's DLGSCALE enlarges dialogs the computed point can miss, the
transcript then shows the fallback and the window line to fix the formula.

## 5. What each side logs

| file | host (`verify/mplan/<run>/`) | guest (`<game>\stage\mplan_pa\out\<run>\`) |
|---|---|---|
| `two60_<role>.log` | transcript: every ctl line, status every 15 s (state, turn_state, boundary, turn_day, cmds, hash_ok / hash_bad / hash_ms_avg, hold_ms_max, resyncs), steps | same |
| `two60_<role>.json` | steps, lobby players with ping, time to RUNNING, script time, **days/s**, final status, save size + SHA-256 | same, plus join attempts and the window click line |
| `two60_<role>_sc3mp.log` | sc3mp's own log: NET / SESSION / TURN / HASH lines (per-boundary hash compare is on the host: `HASH> MISMATCH` lines would be there) | sc3mp log of the guest |
| `two60_<role>.sc3` | save at boundary 60 (not for git) | same |
| `run.out`, `mktree.out` | | runner output, tree build |

Measures for RESULTS.md: ping = the `ping=` field of the player rows (host side, measured by sc3mp's PING / PONG),
turn wait = `hold_ms_max` (longest held boundary), days/s = 60 / script time, against the one-PC run (5 days/s,
mpturn). Phase 2 adds pause, forced mismatch + RESYNC and guest drop + rejoin to mplan.py (they exist only as
one-PC tests in mpturn_test.py today).

## 6. Order of runs (phase 2)

1. stock, `-Join ctl` (sc3mp + windowed stock): the protocol and the network alone.
2. stock, `-Join window`: the real window, posted click.
3. allmods (`--mode allmods` on the host, `-Mode allmods` on the guest), `-Join window` (rehearsed, section 8). With
   all mods only 7 of the 14 script commands apply on both PCs (mpturn known limit: the posted menu command does not
   install the tool with the mods on); the saves still match.
4. pause, resync, drop + rejoin (to add to mplan.py).

## 7. Phase 1 rehearsal on LIVING-PC (2026-12-03)

Setup: the "guest PC" = an unpacked copy of the bundle zip in a scratch folder, its game folder =
`stage\release_1127b_old` (the archived release 2026-11-27b, the same release MARIANO-PA's install matches, section
1.1), `run_guest.ps1 -HostIp 127.0.0.1 -Port 30321`. Host = `mplan.py --role host --bind-loopback --port 30321` from
`dev\mplan\tree`. Both through the test slot, 2 games, only their own PIDs stopped. Other sessions had the CPU at
93-100% during runs 2 and 3 (`test-slot --status`).

| run | guest tree | join | result | start to RUNNING | 60 days | hash per boundary | longest held boundary | saves at 60 |
|---|---|---|---|---|---|---|---|---|
| `dry_stock` | built: 3,700 of 3,700 placed (3,649 linked, 51 from the bundle), 0 critical | ctl, 1st attempt | PASS both | 7.0 s | 12.5 s (4.8 days/s) | 19.5 ms | 158 ms | host = guest, 690,105 bytes `35f3b0fb3c07c3f2...`, 61 of 61 hashes equal, 14 commands from both mayors applied on both, cmpsec IDENTICAL |
| `dry_stock_window` | reused | posted click on Join: `UI> Join clicked` 0.5 s later; Close click registered | PASS both | 88.6 s (guest load under the open window, below) | 60.5 s (CPU 100% from other runs) | 228 ms | 13.6 s | host = guest, 690,600 bytes `6b243f9f2d65cf78...`, 61 of 61 |
| `dry_allmods_window` | rebuilt from the final bundle zip: 3,700 of 3,700, 0 critical (`--strict`) | posted click, Close in the lobby | PASS both | 6.0 s (guest load 4 s) | 11.1 s (5.4 days/s) | 17.0 ms | 87 ms | host = guest, 710,955 bytes `197f10c8e9787e35...`, 61 of 61, 7 commands applied on both (section 6) |

Run 1 of the window path (before `--close-window` existed) also joined on the first click; its harness stopped on a
missing helper after RUNNING (fixed), and the host, left alone, ran on to 60 with `hash_ok 1`: mplan.py now fails the
host when `hash_ok` < 55 or `hash_bad` > 0.

**Finding: in stock mode a city load under the open Multiplayer window takes 81-86 s instead of 4 s.** Guest log:
`LOAD> ok in 85859 ms` (window open) against `LOAD> ok in 3843 ms` (no window), the same file. During it the game is
"not responding" and uses 0.02 CPU-seconds in 3 s; a stack read (thread suspend + context, read only) shows the
game's busy thread inside `nvd3dum.dll` (NVIDIA user-mode driver) and sc3mp's watcher thread idle. That is mpui's
measured cost of any text window over the game without sysmem (130-170 ms per frame, per-glyph GPU waits) applied to
every frame the load draws. Stock mode has no sc3perf, so sc3mp cannot switch sysmem on (`UI> sysmem: sc3perf.dll
is not loaded, left as is`); with all mods it does (`UI> sysmem on for the session: sc3perf_sysmem_set(1) = 1`). So
`--close-window lobby` (default) closes the window after the join, before the city transfer.

**Sockets of the host process** (Frida hooks on `ws2_32!bind` / `listen` with callers): one `listen`, from sc3mp
(`sc3mp.dll+0x6e7a`, `net_listen`) on the socket bound to 0.0.0.0:30300 (`sc3mp.dll+0x6e27`); plus three binds to
0.0.0.0:0 about 30 s after the game starts, from the stock game's HTTP client worker (`cRZHTTPClient::WorkerThreadFunction`
0x004b8c7a -> `cRZNetSocket::BindSocket` 0x0049c57a), outgoing sockets, never `listen`. So the firewall prompt has one
trigger: sc3mp hosting.

The simulated install was hashed again after a full guest run: 3,681 files, 0 changed (the hard-linked guest tree
does not write into the player's files).

## 8. All-mods rehearsal and evidence files

All mods (`--mode allmods`): HELLO manifest 46 files (exe, game DLLs, loader + 12 mods), 2 env switches
(`SC3MODS_LOCKSTEP`, `SC3RESIZE_CIVDLG`), 5 ini keys; the guest built from the bundle was accepted at once, so the
tree, mods folder and switches the bundle gives are equal to the host's as sc3mp checks them. sc3mp turned sysmem on
for the session on the guest (`UI> sysmem on for the session: sc3perf_sysmem_set(1) = 1`), 1.5 s after the window
opened. The simulated install was hashed again after this mods-on run: 3,681 files, 0 changed.

Evidence (local paths scrubbed to `<tree>` / `<dev>` / `<main>` / `<home>`, saves deleted after the compare):
`verify/mplan/dry_stock/`, `dry_stock_window/`, `dry_allmods_window/`: host `two60_host.{log,json}`,
`two60_host_sc3mp.log`, `host.out`; guest side in `guest/` (`two60_guest.{log,json}`, `two60_guest_sc3mp.log`,
`run.out`, and `mktree.out` for the fresh tree). `verify/mplan/mkbundle.out`, `verify/mplan/pa_extras.json`.

Not rehearsed: anything across the LAN (latency, the firewall prompt itself, Wi-Fi on the host), and pause / resync /
drop + rejoin between two PCs (phase 2 adds them to mplan.py).
