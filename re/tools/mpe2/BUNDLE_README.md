# mpe2 bundle: experiment E2 on a second PC

Question: does one save, with every `cRZRandom::Seed` pinned, give byte-identical saves at day +60 and +365 on two
different PCs? The first PC (LIVING-PC, Ryzen 7 5800X) already ran its half. Its saves are in `living\`.
Full protocol: `verify/mpe2/PROTOCOL.md` in the repo. This file is the short form for the second PC.

FRIDA_VERSION=17.22.1
PYTHON=3.12 (64-bit, `py -3.12`)

## What is in here

| path | what |
|---|---|
| `tree_manifest.json` | SHA-256 of every file of the LIVING-PC test tree |
| `files\` | the tree files a player install does not have as-is: loader `Apps\sc3mods.dll`, patched `Apps\SC3U.exe`, the game preferences `Apps\SC3.cfg` / `SC3Net.cfg` / `SC3U.ini`, the save `Cities\Frankfurt, Germany.sc3` |
| `inst\sc3winonly.dll` | windowed stock control: the only DLL the loader maps (`SC3MODS_LIST=sc3winonly.dll`) |
| `tools\mpe1\twin.py`, `twin.js`, `cmpsec.py` | the E1 twin driver, Frida agent and save comparer (extended for E2) |
| `tools\mpe2\mktree.py` | builds the test tree from the player install, hash-checked against the manifest |
| `living\` | LIVING-PC saves `A\d60`, `A\d365`, `B\d60`, `B\d365` + `host.json` (CPU, Windows, module hashes) |
| `run_pa.ps1` | the whole second-PC half in one command |
| `bundle_sha256.json` | SHA-256 of every file above |

## Run it

1. Unpack (or pull) the bundle to `<game folder>\stage\mpe2_bundle\`. `<game folder>` is the player install with
   `Apps\SC3U.exe`.
2. Check `py -3.12 -c "import frida; print(frida.__version__)"` prints the version above. If Frida is missing:
   `py -3.12 -m pip install frida==17.22.1`.
3. Close any SimCity 3000 you are playing. The runs start their own windowed games (`SC3MODS_MULTI=1`, so they do not
   collide with the single-instance mutex) and never touch the mouse or keyboard.
4. `pwsh -NoProfile -File <game folder>\stage\mpe2_bundle\run_pa.ps1`
   - builds `<game folder>\stage\mpe2_pa\tree` (hard links, about 0 MB extra). **It must report every file
     placed.** A `MISSING` / `DIFFERENT` line under `Apps\` means a different binary: stop and report it.
   - runs `e2_pa_default` (OS scheduling) and `e2_pa_ecores` (every game thread on E-cores only), 2 games each, about
     6 minutes per run, through the workspace test slot when it exists.
   - writes `<game folder>\stage\mpe2_pa\out\compare.txt`.
5. Report back: `compare.txt`, and leave `out\` in place (the first PC pulls `out\e2_pa_*\{A,B}\d*\twin.sc3`,
   `host.json`, `report.json`, `agent.log`).

Rules: the game folder itself is never written (only `stage\mpe2_pa\`). Games are killed only by the PIDs twin.py
spawned. `.sc3` saves stay out of any git repository.
