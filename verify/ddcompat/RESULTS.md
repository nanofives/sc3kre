# ddcompat: DDrawCompat release builds against the Steam report (2026-12-02)

Report and earlier work: `verify/steamfix/RESULTS.md` (Blitzprog, Steam copy, Windows 10.0.19045: mods page shows, the
window stretches, but menu scaling, HUD scale and the big city sizes do nothing).

## Verdict

**No DDrawCompat version reproduces the report on this PC.** Every build that starts gives the full working picture:
`BLT> ddraw Blt hooked`, `GAMEWIN> subclassed window class "Gonzo"`, `POLL> ... window subclassed, Blt hook on`, the
stretched main menu scaled bilinear, a click at the stretched position mapped and landing (New City opens), and
`add radio 0x2552485B "Enorme" -> OK` with "Enorme 512" visible. The plain (non-24H2) builds of 0.4.0, 0.5.1 and 0.5.2
never get as far as mapping GZGraphicD on this Windows build (11 Pro 10.0.26300). That is the Windows 11 24H2
incompatibility those releases ship separate `-win11-24h2` builds for, and a game that never opens a window is not
the player's picture (their mods page shows). It says nothing about Windows 10.

No cause found, so no code change. The steamfix log lines (`POLL>`, `BLT> NOT hooked (menu)`, `GAMEWIN>`) and
`sc3mods_patch.ps1 -Check` stay the way to decide it from the player's files.

## Per version

Setup: `dev\ddcompat\tree` (main 3ed2f20b = 12-02b code, 11 mods), the release `ddraw.dll` copied into `tree\Apps`, no
`DDrawCompat.ini` unless stated (= DDrawCompat defaults), windowed. Script `exp.sh`: main menu stretched to 1400x900
client, posted click on New City at the stretched position (490,465), PrintWindow shots. Logs in `logs/<tag>/`
(sc3resize / sc3bigcity / sc3mods / DDrawCompat-SC3U.log). The copied DLL's SHA-256 is checked against the source
before each launch (`ddraw_sha.txt`).

| tag | build (PE date) | SHA-256 (16) | starts | Blt hook | window subclass | menu stretched | click mapped | Enorme 512 |
|---|---|---|---|---|---|---|---|---|
| n0_none | no wrapper | - | yes | yes | Gonzo | 1200x900 x1.5 bilinear | (490,465) -> (260,310) | OK |
| v040_24h2 | 0.4.0 win11-24h2 (2024-10-06) | 41f8e0f257f321f7 | yes | yes | Gonzo | same | same | OK |
| v040 | 0.4.0 plain (2022-09-27) | b64c015b8b750b0f | **no**: GZGraphicD never mapped in 90 s, no window, DDrawCompat log empty | - | - | - | - | - |
| v051_24h2 | 0.5.1 win11-24h2 (2024-10-06) | ff497233d1f57396 | yes | yes | Gonzo | same | same | OK |
| v051 | 0.5.1 plain (2023-11-17) | 7611747c6383023d | **no**: as v040 | - | - | - | - | - |
| v052_24h2 | 0.5.2 win11-24h2 (2024-10-06) | a9f57090fdb6f3eb | yes | yes | Gonzo | same | same | OK |
| v052 | 0.5.2 plain (2024-04-21) | 0eab2d76c8a39793 | **no**: DDrawCompat log stops inside its config dump, no window | - | - | - | - | - |
| v053 | 0.5.3 (2024-07-02) = GOG's `Apps\ddraw.dll` byte for byte | 3657600ed4dc51fe | yes | yes | Gonzo | same | same | OK |
| v053_gogini | 0.5.3 + GOG's DDrawCompat.ini | 3657600ed4dc51fe | yes | yes | Gonzo | same | same | OK |
| v054 | 0.5.4 (2024-08-25) | 2f1399ef5e6cdba0 | yes | yes | Gonzo | same | same | OK |
| v060 | 0.6.0 (2025-03-23) | 32d86c4317c25d68 | yes | yes | Gonzo | same | same | OK |
| v072 | 0.7.2 newest (2026-10-14) | 94895cf6ede8fd0f | yes | yes | Gonzo | same | same | OK |

The Steam build is dated 2024-03-02, which falls between 0.5.1 (2023-11-17) and 0.5.2 (2024-04-21). Both run clean
here in their 24H2 builds. On Windows 10 the plain build is the one that applies, and the plain and 24H2 builds come
from the same source per release. That is the remaining gap: a plain 0.5.1 / 0.5.2 on Windows 10 was not run, because
this PC cannot run plain builds.

HUD scale ("interface options") was not exercised in a loaded city. It runs through the same Blt hook (steamfix), which
is on in every run that starts. `HUDOPT> on` in every sc3resize.log.

Pictures: `owner_shots/` (New City opened by a click on the stretched 1400x900 menu under 0.5.1-24h2, 0.5.2-24h2 and
0.7.2, the 0.7.2 stretched menu, and the no-wrapper control). The DDrawCompat shots are PrintWindow of its
presentation window, so the title bar is drawn in the classic style. That comes from the capture, not the game.

## Downloads

`stage\ddcompat_dl\<tag>\` (gitignored, own folder, extracted in place). Every asset's size matches the GitHub release
listing (`gh api repos/narzoul/DDrawCompat/releases`). Only 0.7.2 publishes a digest, and it matches
(`a932a4dc...7b39`). 0.5.3 is byte-identical to GOG's `original/gog_2.0.949/Apps/ddraw.dll`.

## Process note

The first batch was stopped with TaskStop and restarted, but its test-slot child kept running, so for a few minutes
two batches shared one tree and swapped each other's `ddraw.dll`. Both chains and their games (all `dev\ddcompat`
command lines) were killed by PID, those logs deleted, and the whole table above comes from one clean rerun with the
hash check added.
