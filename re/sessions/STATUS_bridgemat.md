# STATUS bridgemat (round 2026-12-06 part 4)

Workspace `dev\bridgemat\{wt,tree,inst}` (+ `src_base`: linked copy of stage\src with bridge_onepiece; `src_a2`,
`src_b2`: src_base + three material packages each; `use_src.sh` points the tree's mods\netmod at one of them), branch
child/bridgemat from main 4823484c. Results: `verify/bridgemat/RESULTS.md`. Pictures: `verify/bridgemat/owner_shots/`.

## goal

Material / colour variants of the stock ROAD bridges made from the game's own art, each with its one-piece forms, how a
player gets one with what exists, ids 31200..31999.

## verdict + deciding RVA

DONE. Six variants: long suspension grey / green, suspension concrete / red brick towers, arch grey steel / green iron.
One netpack package each: the family's two stock Bridges records deleted and rebuilt on the variant's ids at the same
index, so `FUN_1000122a` (first record with the axis and minLen <= span) picks the same family by span, only the look
changes. One-piece forms through SPB with a small table change (looks). Game-checked: forced and water builds, both
axes, save / reload, uninstalled, stock game, SPB off, demolish, 1024 map load + one bridge.

## built

- New `re/tools/netmod/bridgemat.py`.
- New `re/tools/netmod/examples/bridge_mat_{long_grey,long_green,susp_concrete,susp_redbrick,arch_steel,arch_green}/manifest.json`
  (art/ gitignored).
- `re/harness/src/sc3netmod_spbridge.c` (LOOKS: spb lines keyed by look; spb_root). Hidden by .gitignore: `git add -f`.
- `re/tools/netmod/netpack.py` (CRLF kept): onepiece_lines check accepts a look variant of the same package.
- New `verify/bridgemat/RESULTS.md`, this file.

## proven game-side vs static only

Game: all rows of the RESULTS table. Static: multiplayer (both PCs need the same packages), traffic (copy_base lanes).
Not done: an avenue PAIR on the 1024 map (one bridge built; row-by-row forced calls refuse the second row).

## blocked on

nothing

## files owned

as "built". Art to keep before any merge / release: `dev/bridgemat/wt/re/tools/netmod/examples/bridge_mat_*/art/`
(51 MB) or rebuild with `bridgemat.py build all --spb-art <spbridge_art.py dir>` (2 min). The ramp and curb one-piece
forms in the final art come from spbridge2's uncommitted `spbridge_art.py`: merge spbridge2 first, then rebuild here
without `--spb-art`. The manifests already list those ids (slots fixed).

## game-harness need

none left (claim released, no game running).

## owner calls

1. How a player picks a look (built: one package per variant, whole install, new bridges only). Alternatives:
   (b) per city or per drag: a wrapper at manager vt+0x144 passing a one-record vector (BRIDGE_TYPES.md 3.1) plus a
   "Puente:" row in the road menu; then the material packages would INSERT records instead of replacing, several
   looks per family could coexist, and the choice must travel in the MP `net` record. (c) re-skin the stock pieces in
   place (netpack `reskins`): changes existing bridges too, but the plain and suspension families share 88 / 11271 /
   18051 / 18050, so a suspension look would also recolour plain bridges.
2. Which of the six to ship (overview sheet 00).
3. Plain girder bridge: no variant (only railings would change). Say if a tinted railing is wanted anyway.

## asks of other sessions

- spbridge2 (told): demolishing one deck cell of a STOCK long suspension pair left 6 cells of the twin row in my tree;
  verify/spbridge says both rows go.
- orchestrator: record the grant use in NETPACK.md 11 (31200..31787 used in 100-id blocks per variant, 31800..31999 free).
