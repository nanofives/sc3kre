# STATUS waterlook (round 2026-12-17, Simtropolis feedback)

## goal
Investigate only: how SC3U draws water, what a water-look upgrade could replace, cost estimate (thronekidd 12-17:
iPad/DS water looks nicer).

## verdict + deciding RVA
Stock water has no art: SIMDIRT draws each water cell as a 16-bit Gouraud quad (water clod vtable `0x10020a08`,
Draw `0x100140d8`, getColor `0x10013fab`) coloured by depth from the loose file `Res\Dirt\PALETTE\PALWATER.BMP`
(1 x 256), plus a static 1024-byte +8/-9 noise table (`0x10025740`, made by `0x100128e1`). No animation, no clock in
the path. Shore corners under water are fixed grey 160 (`0x10020900`). Salt does not change the look; water
pollution blends 50/50 with palBasic 0x33. Full write-up: `dev/waterlook/wt/re/analysis/WATER_LOOK.md`.

## built
Nothing (investigation).

## proven game-side vs static only
- Game-side (Liverpool, dev tree, frame dumps): stock water colour + dash pattern match the decomp; a test PALWATER.BMP
  recoloured all water in game, so the palette is live data. Stock file restored byte-identical.
- Static only: shore/pollution/haze paths, bump-table content, sparkle sprite (Linux hint).
- Open: water at cityzoom x2 sampled grey (48,56,56) instead of blue. Cause not found `[UNCERTAIN]`.

## options (detail in WATER_LOOK.md section 3)
A palette pack, pure data, hours, no risk. B water-shader mod (texture + foam, then animation), 3 to 6 days, medium
risk (repaint cost). C sprite-art water, 2 to 4 weeks, high risk, our own rendered art (no EA iPad/DS assets).

## blocked on
Nothing.

## files owned
- `dev/waterlook/wt/re/analysis/WATER_LOOK.md` (new)
- `re/sessions/STATUS_waterlook.md` (this file, MAIN)
- gitignored, local: `re/ghidra_export_linux_libsimdirt/` (new export), `ghidra/SC3linux_libSimDirt.{gpr,rep}`,
  `verify/waterlook/owner_shots/*.jpg` (5 pictures, never commit), `verify/waterlook/work/` (scratch, deletable)
- `dev/waterlook/inst/PALWATER.stock.BMP` (backup copy, deletable)

## game-harness need
None left. My two game runs (PIDs 12744, 4128) are stopped.

## asks of other sessions
- Orchestrator: tracker renames listed in WATER_LOOK.md section 4 (SIMDIRT 0x1000e520 is RecalcSaltWater; the two
  `sc3_dirt_draw_tile` rows are shore and land Draw; water Draw 0x100140d8 unnamed).
- cityzoom owner (if any): x2 water colour shift.
