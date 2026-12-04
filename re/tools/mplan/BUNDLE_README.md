# mplan bundle: guest side of the first LAN multiplayer session

The host PC runs the game with `sc3mp.dll` and hosts on TCP port 30300. This bundle turns the guest PC's player install
into a test tree byte-identical to the host's, with the same mods folder, and runs the guest's half of the test.
Full protocol: `verify/mplan/PROTOCOL.md` in the repo. This file is the short form.

PYTHON=3.12 (`py -3.12`, with Pillow). Frida is not needed on the guest.

## What is in here

| path | what |
|---|---|
| `tree_manifest.json` | SHA-256 of every file of the host's test tree |
| `files\` | tree files a player install does not have as-is (loader, patched SC3U.exe, configs, the test save, files newer than the player's LAN update) |
| `inst\` | the host's mods folder: 12 mods incl. `sc3mp.dll`, `sc3winonly.dll` (windowed stock control), `sc3lang\` |
| `tools\mplan\mplan.py` | one side of a two-PC session (`--role guest`) |
| `tools\sc3mp\` | mptest.py / mpturn_test.py (game control, the 60-day script), fakepeer.py |
| `tools\mpe2\mktree.py` | builds the test tree from the player install, hash-checked (`--strict`) |
| `tools\mpe1\cmpsec.py`, `city_parse.py`, `ixf_parse.py`, `qfs.py` | save comparer |
| `tools\sc3io.py`, `tools\mpui_drive.py` | posted input (PostMessage only: no cursor, no focus) |
| `run_guest.ps1` | the whole guest side in one command |
| `bundle_sha256.json` | SHA-256 of every file above |

## Run it

1. Unpack (or pull) the bundle to `<game folder>\stage\mplan_bundle\` (`<game folder>` has `Apps\SC3U.exe`).
2. Close any SimCity 3000 you are playing.
3. When the host says it is hosting:
   `pwsh -NoProfile -File <game folder>\stage\mplan_bundle\run_guest.ps1 -HostIp <host IPv4> -Mode stock -Join ctl`
   - builds `<game folder>\stage\mplan_pa\tree` (hard links, about 0 MB extra). It must report `critical mismatches: 0`.
   - starts one windowed game, joins, plays the guest's script lines to day 60, saves to `out\<run>\two60_guest.sc3`.
   - the guest retries the join every 10 s for 30 min, so it may also start first.
   - other tests (mplan2, 2026-12-04): `-Test two60|pause|resync|rejoin|third|undo|modcmd|budget|gameover`, the same
     name the host runs; `-Shots` adds pictures of the guest's screen (allmods). `rejoin` and `third` start a second
     game on this PC (rejoin: after killing the first one). Results in `out\<test>_<mode>_<join>_<time>\`.
4. Leave `<game folder>\stage\mplan_pa\out\` in place: the host pulls `two60_guest.json`, `two60_guest.sc3`,
   `two60_guest.log`, `two60_guest_sc3mp.log`.

The guest only connects out, so the guest PC shows no Windows Firewall prompt. Nothing in the firewall or network
settings is changed by anything in this bundle. `.sc3` saves stay out of any git repository.
