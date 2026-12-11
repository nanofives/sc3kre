# STATUS matunder (round 2026-12-11, item 8: known issues)

## goal
(a) The six optional material looks (`extras\bridge_looks`, packages `bridge_mat_*`) refuse a road / avenue under them
(`r_ulook`). (b) A one-piece avenue bridge in the stock arch or long suspension look shows the plain deck on a cell where
a road passes under it. Build the crossings (road and rail under), their one-piece forms, the stock arch / long
one-piece crossing forms and the avenue / boulevard twins of all of them, in the grant 40000..42999.

## verdict
DONE (2026-12-10 evening), merge-ready. Both issues fixed. Details, ids, sizes and pictures are in
`verify/matunder/RESULTS.md`.
- (a) and (b) are data only. UNDER already treats a material deck as a deck; only the `ubx` / `spb` lines and the art
  were missing.
- 7 new packages from `mu_art.py`, ids 40000..42973.
- Two bugs found on the way, both affecting the release looks too, both fixed in switched blocks:
  - MUBVX (`sc3netmod_bvx.c`): a boulevard under any one-piece avenue bridge stayed two-way.
  - SPBXB (`sc3netmod_spbridge.c`): a one-piece road bridge with rail under it went back to plain pieces on every reload.

Deciding code:
- `fbx_cross_id` / `fbx_check` r_ulook (sc3netmod_forcebridge.c, look = the material deck itself)
- `bvx_spans` arm detection before `bv_xbridge`
- `rb_load_pass` -> `spb_run_net` before `fbx_build` (g_spb_xdeck empty, `spb_axis_n(1, 69) = 0`)

## built
- `re/tools/netmod/mu_art.py` (new art kit) -> packages in `examples/`, each with manifest, lane specs and art (art
  gitignored):
  - `bridge_mat_long_grey_under`
  - `_long_green_under`
  - `_susp_concrete_under`
  - `_susp_redbrick_under`
  - `_arch_steel_under`
  - `_arch_green_under`
  - `bridge_underpass_forms`
- `sc3netmod_bvx.c` MUBVX, `sc3netmod_spbridge.c` SPBXB (own blocks, off switches `SC3NETMOD_MUBVX=0` /
  `SC3NETMOD_SPBXB=0`)
- `netpack.py`: an spb line may name another package's look; merge() checks its base
- `ub_art.py`: masks 1..3 only. bvdeck's masks 4..8 would make colliding ids on a rerun
- `ub_lab.py`: crossing ids include 40000..42999
- Docs: `re/analysis/FORCE_BRIDGE.md` 4j, `re/analysis/NETPACK.md` 11 (grant usage)

Branch: fast-forwarded to main 8db4cb1f (bvdeck), my changes on top. Art rebuilt from main's art (13 packages copied in
as real files): byte-identical to the tested art.

## proven game-side vs static only
In game (dev\matunder, windowed, posted messages / Frida calls, test slot):
- 60 lab cases (4 material looks + stock arch / long, road / rail, level / ends 1 apart / valley, both axes), 4 of them
  re-run on free blocks after a base-map occupant: all pass.
- Columns refused; columns beside a crossing trimmed.
- Avenue and boulevard rows take the twins.
- 6 one-piece avenue bridges built by the real Road panel, each with road / rail / avenue / boulevard under it, keep
  their forms.
- Save / reload: 0 differences with SPBXB.
- Both saves load in the stock game.

Static only:
- arch steel and long green (validated, same code)
- multiplayer (cells / tables only)
- 1024 maps
- undo / redo of a crossing on a material look

## blocked on
Nothing.

## files owned
Worktree `dev\matunder\wt` (no git add / commit done):
- M re/analysis/FORCE_BRIDGE.md
- M re/analysis/NETPACK.md
- M re/harness/src/sc3netmod_bvx.c
- M re/harness/src/sc3netmod_spbridge.c
- M re/tools/netmod/netpack.py
- M re/tools/netmod/ub_art.py
- M re/tools/netmod/ub_lab.py
- ?? re/tools/netmod/mu_art.py
- ?? re/tools/netmod/examples/bridge_mat_{long_grey,long_green,susp_concrete,susp_redbrick,arch_steel,arch_green}_under/
  (manifest.json + *.lanes.json; art/ gitignored, keep it for staging)
- ?? re/tools/netmod/examples/bridge_underpass_forms/ (same)

MAIN:
- re/sessions/STATUS_matunder.md
- verify/matunder/RESULTS.md
- verify/matunder/work/batch_install.py, sizes.py (scripts, no home paths)
- local only, never commit: verify/matunder/owner_shots/, verify/matunder/work/{*.sh (home paths), *.json, *.log, *.sc3, fd/}

## game-harness need
None left. The harness claim was held by mpunder (own tree, no sc3probe build) the whole time. I neither built nor
injected sc3probe; my games ran only in my own tree with -multi. Every game I started is stopped. No BMP dumps left.

## asks of other sessions
- Orchestrator calls:
  - Ship `bridge_underpass_forms` (+52 MB uncompressed sprites) in the main zip or as an add-on?
  - The budget cuts: twins at drop 2 only, trimmed columns without forms, material suspension crossings at 2 drops.
  - One-way (bvdeck masks 4..8) crossing forms would need a new grant.
- For the extras build: `alt_build.sh IN="bridge_mat_<look> bridge_mat_<look>_under"` per look.
- bvdeck (done): stage\src's shared manifests were rewritten through hard links at 19:31 and restored by bvdeck at
  ~20:15.
