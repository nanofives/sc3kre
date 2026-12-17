# Water look in SC3U: how it is drawn, what can change, upgrade options

Child `waterlook`, round 2026-12-17 (Simtropolis feedback, thronekidd: "the iPad/DS spin-offs have nicer water").
Investigation only, no build. Module `SIMDIRT.DLL` (SHA-256 `f1708fc1…b070`, same in `Apps`, `original/modules` and
GOG 2.0.949). Windows addresses are SIMDIRT VAs (image base 0x10000000) unless a module is named.
Names come from the Loki Linux demo `libSimDirt.so` (imported and exported this session to
`re/ghidra_export_linux_libsimdirt/`, 2,359 functions) and are `[LINUX-HINT]` until a Windows body confirms them. Every
Windows claim below was read in `re/ghidra_export_simdirt/` and is `[CONFIRMED @ addr]`.

## Verdict

Stock water has **no water art at all**. There are no water sprites, tiles, frames or resource-instance ids. Water is
drawn by the terrain renderer in software, one "dirt clod" per cell, as a 16-bit Gouraud-shaded quad whose four corner
colours come from a **256-entry depth palette in a loose file, `Res\Dirt\PALETTE\PALWATER.BMP`**, plus a static
1024-byte brightness-noise table (the short horizontal dashes). Nothing on the water surface is animated.

So: recolouring water is pure data and proven in game (one file). Anything beyond a recolour (texture, motion, foam,
reflections) is code in SIMDIRT's rasterizer, because the game has no art slot to put it in.

## 1. How SC3U draws water

### 1.1 Who draws it

| What | Windows | Linux name |
|---|---|---|
| Per-cell clod chooser: `CellWaterVertCount(x,z)` (DirtBag vt+0x58) = 0 -> land clod, 4 -> water clod, 1..3 -> shore clod | `0x10005b10` (DirtBag vt slot 27) | `cSC3DirtBag::GetDirtClod` |
| Water clod factory, vtable **`0x10020a08`** | `0x10016a63` | `cSC3DirtClodFactory::GetDirtClodWater` |
| Shore clod factory, vtable `0x10020a7c` | `0x100169b5` | `GetDirtClodShore` |
| Land clod factory, vtable `0x1002098c` | `0x100168c1` | `GetDirtClodLand` |
| Water `Draw` (vt+0x3c) | `0x100140d8` | `cSC3DirtClodWater::Draw` |
| Water `pregetPoints` (vt+0x68): screen corners from the **water-table** grid (DirtBag+0x20) | `0x10013e5b` | `cSC3DirtClodWater::pregetPoints` |
| Water `getColor` (vt+0x6c): one corner colour | `0x10013fab` | `cSC3DirtClodWater::getColor` |
| Shore `Draw` / `getColor` / `pregetPoints` | `0x1001461d` / `0x100144ff` / `0x100142eb` | `cSC3DirtClodShore::*` |
| Gouraud quad rasterizer with noise term | `0x10013556` | (tracker: `sc3_dirt_render_gouraudpoly_flat`) |
| Noise ("bump map") generator | `0x100128e1` | `cSC3DirtClodX::GenerateBumpMaps` |
| Palette loader, id 6 = `palWater.bmp` | `0x10016cce` | `cSC3DirtClodFactory::RegenPalette` |
| Palette file -> 16-bit table | `0x100121f6` (path `SL::SDir() + "Dirt\palette\" + name`), `0x10012342` | `cSC3DirtClodColorLightTable::Init_FromPaletteFile` |
| Distance haze for far zooms | `0x1001318a` | |

The clod object is 12 bytes: x `+4`, z `+6` (ushort), palette id `+8`, overlay tint index `+9`, `+10` = 0
`[CONFIRMED @ 0x10016a63]`.

### 1.2 Water colour, per corner (`0x10013fab`)

1. `depth = waterTable[x][z] - terrainAlt[x][z]` (DirtBag `+0x20` and `+0x18` byte grids), clamped to >= 0.
2. Colour = `palWater[depth]` (palette slot 6, table at `factoryState+0xc` -> `+0x34`), a 16-bit native colour.
3. At zooms 0..2 only, `0x1001318a` fades it toward a per-zoom haze colour: table `0x10024670` =
   (49,51,53) zoom 0, (33,34,35) zoom 1, (16,17,18) zoom 2, (0,0,0) zoom 3; weight `lut[c] * (3 - zoom)` with
   `lut` = `0x1002467c` (256 bytes, 0 for c<5 rising to 26 at 255).
4. Result cached per vertex in a 257 x 257 ushort cache (`DirtBag+0x2c`, cleared by `memset(…, 0, 0x20402)` when the
   zoom crosses 3, `0x100140d8`).
5. **Polluted water**: if `City->PollutionLayer()` (cISC3City vt+0x16c) `vt+0x68` (`IsWaterPolluted`, SIMECO
   `0x10008e89`, threshold `DAT_10020268`) is true for cell (x-1, z-1), the colour is averaged 50/50 with palBasic
   entry `0x33` at light index 31 (`0x10013503`, `0x10013208`). Data views pass their own palBasic index in `+9`
   (same 50/50 blend).
6. **Salt vs fresh changes nothing visual.** The renderer never reads the salt bit (SIMECO `0x10008d90`, bit 30). This
   matches SALTFIX's finding (query title + pump/desal checks only).

### 1.3 Water pixels (`0x100140d8` -> `0x10013556`)

- The quad's 4 corners are Gouraud-interpolated per scanline (RGB float steps), then **each pixel adds one signed byte
  from a 1024-entry table at `0x10025740` to R, G and B alike** (`param_9 = 0`: same value on all channels).
- Table start per cell: `(x * -0x147 + z * -0xa9) & 0x3ff`, then `+0x8f` per scanline and `+1` per pixel. So the
  pattern is fixed to the cell, not to time.
- Table content (`0x100128e1`, own `cRZRandom` seeded via `0x10025b40`, run once): runs of 1..8 pixels of **+8 or -9**
  alternating with runs of 1..8 pixels of 0. This is the dashed shimmer you see on stock water.
  (Land uses a separate table `0x100252d0`: random {-8, 0, +8} per byte.)
- `param_10` = `0xfffffff0` (or `0xfffffff8` at zoom < 2) when the flag at `DirtBag+9` is set: an edge-slope branch in
  the rasterizer `[UNCERTAIN: meaning of DirtBag+9 not read]`.
- **No time input anywhere**: Draw takes buffer, rect, zoom, rotation, clip. `cSC3DirtClodX::Tick` is an empty
  12-byte body in the Linux build `[LINUX-HINT]`. Water redraws only when its cells are dirtied.

### 1.4 Shore cells (`0x100144ff`)

A shore cell has 1..3 corners under water. Dry corners take the **land** palette (`+8 & 0x3f` palette id,
row `water - terrain + 0x100`, column = hill-shade `>> 1`). **Wet corners are a hard-coded grey (160,160,160)**
(`DAT_10020900`, 3 bytes). Gouraud between them makes the pale band along every coast in the shots.

### 1.5 Per zoom and rotation

Zoom only changes the cell's projected size (tables `0x10025720/0x100252bc/0x10025b64/0x10025b88`) and the far-zoom
haze. Rotation only rotates which corner is which (`(1 - rot) & 3` indexing into `0x10025b58`). There is no per-zoom
or per-rotation water art.

### 1.6 The palette files (`Apps\Res\Dirt\PALETTE\`, loose files read from disk)

| File | Size (W x H, 24-bit) | Use |
|---|---|---|
| `PALWATER.BMP` | 1 x 256 | water depth 0..255. Stock: (45,69,122) shallow to (13,22,49) deep (top-down rows) |
| `PALBASIC.BMP` | 1 x 53 | flat colours: data-view and pollution tints |
| `PALLAND.BMP`, `ArcticLand/CaribbeanLand/DesertLand.bmp`, `455A72B1_LandPalettes.IXF` | 32 x 512 | land by altitude x light (slot 4 comes from a service, climate) |
| `PALUNDER.BMP` | 32 x 512 | under-terrain (map edge cross-section) |
| `PALEDGEL/PALEDGED.BMP` | 1 x 512 | edge shading |
| `DATA1/2/3PAL.BMP` | 64 x 32 | data-map palettes |

### 1.7 Other "water" classes (effects, not the surface)

SIMSPR `cSC3WaterSplashSimulator`, `cSC3WaterDebris` (disaster/explosion effects, whirlpool constant
`kWhirlpoolAltitudeRelativeToWaterSurface`) and `cSC3WaterSparkleSprite`. In the Linux build the sparkle sprite's
`Draw` writes **one white pixel (0xffff)** and its `Tick`/`Init` return constants; no creator was found in
`libSimSpr`'s decomp `[LINUX-HINT, UNCERTAIN whether SC3U ever instantiates it]`.

### 1.8 In-game check (2026-12-17, Liverpool, dev tree, 800 x 600 window, frame dumps)

- `stock_water_far.jpg`, `stock_water_closest_stock_zoom.jpg`, `stock_water_x2.jpg`: stock look. Sampled water at
  the closest stock zoom: (40,64,120) with dashes (48,72,128) / (32,52,104), i.e. +8/-8 around the palette colour,
  as 1.3 predicts.
- `test_palette_far.jpg`, `test_palette_closest_stock_zoom.jpg`: PALWATER.BMP in my tree replaced with a 4-band test
  palette (rows 0-63 red, then yellow, green, magenta). **All Liverpool water turned red (224,28,24)**, dashes intact,
  shores unchanged. Proves the file is live data, read at city load, and that Liverpool's water is shallower than
  64 units in the row order PIL reads (top-down) `[order consistent, a deep-water map would settle it]`. Stock file
  restored byte-identical (`cmp`).
- **Open observation:** at cityzoom x2 the sampled water was (48,56,56) grey, not blue. Not explained by this read
  (pollution tint and haze both ruled out on paper). `[UNCERTAIN]` Needs a same-cell A/B between zoom 4 and x2;
  likely in the cityzoom x2 path (memory `project-cityzoom-steps`), not in SIMDIRT.

Pictures: `verify/waterlook/owner_shots/` (local only, never committed).

## 2. Pure data vs code

| Change | Data or code | How |
|---|---|---|
| Water colour by depth (hue, saturation, depth gradient, tropical teal shallows) | **Pure data** | new `Res\Dirt\PALETTE\PALWATER.BMP`, 1 x 256 24-bit. Proven in game |
| Per-climate water colour | Code (small) | stock loads one palWater for every climate. A mod would swap the file / reload slot 6 by climate |
| Pollution tint colour | Data, shared | palBasic entry 0x33 (also used elsewhere: changing it changes other tints) |
| Shore band colour (grey 160) | Byte patch | 3 bytes at `0x10020900` (write at load from a mod, like our other patches) |
| Shimmer pattern / strength | Code (small) | overwrite the 1024-byte table at `0x10025740` after `0x100128e1` runs; any pattern of signed bytes |
| Coloured shimmer (per-channel) | Code (small) | rasterizer already has a per-channel mode (`param_9 != 0`, 3 bytes per step); water passes 0 at `0x100140d8` |
| Animation (moving shimmer, waves) | **Code (real work)** | no clock in the path. Needs a time-varying table offset or table AND periodic dirtying of water cells so they redraw |
| Texture (an image on the water) | Code | replace the noise lookup with a texture sample in a hooked water Draw |
| Foam along coasts, soft shore blend | Code | shore `getColor` `0x100144ff` + a foam term |
| Reflections, specular, transparency over terrain | Code (large) | 16-bit software rasterizer, no alpha, no reflection pass |

There is no "netpack/occart-style table at the same ids" for water: the art slot does not exist.

## 3. Upgrade options

### A. Palette pack (pure data). Cost: hours. Risk: none.
New `PALWATER.BMP` (deeper blue/teal gradient, more contrast between shallows and deep water, closer to the iPad look)
plus optionally the shore-grey bytes and a softer shimmer table through a tiny load-time patch. Ships as one loose
file (installer copies it into `Res\Dirt\PALETTE`, or our overlay folder if that covers Res\Dirt, to be checked).
Source art: none, we pick 256 colours (sample the iPad screenshots for target hues only, no asset copied).
Limit: still flat, still static. This is most of the "nicer colour" gain for almost nothing.

### B. Water shader mod (code in a mod block with an off switch). Cost: about 3 to 6 child days. Risk: medium.
Hook the water clod `Draw` (vtable `0x10020a08` slot +0x3c -> `0x100140d8`) and shore `getColor` (`0x100144ff`):
- per-channel noise from a pre-rendered tileable water texture (e.g. 64 x 64 or 1024-entry rows, rendered with the
  numpy ray-caster we used for the tunnel portals, or a procedural ripple), sampled by cell + screen position;
- foam: whiter, noisy corner colour on wet shore corners instead of grey 160;
- animation: advance the table offset every 100 to 200 ms and dirty only on-screen water cells.
Risks: repaint cost (terrain is redrawn per dirty rect, and full-view repaints have bitten us before: memories
`project-repaint8-full-repaint`, `project-vdscroll-dirty-and-diagarrows`), interplay with cityzoom x2/x3 and
sc3resize view sizes, multiplayer is unaffected (render only). Animation is the costly half: a static texture +
foam version is about half the effort and has no repaint risk.

### C. Water as sprite art (iPad/DS-like tiles). Cost: 2 to 4 weeks. Risk: high.
Draw water cells and shore transitions from art instead of clods: 5 zooms x 4 rotations x shore masks (15 corner
masks plus slopes) x N animation frames, through a new hook in the clod chooser (`0x10005b10`) or a sprite overlay
layer. Source art: **not the iPad/DS files** (EA assets, different projection and scale, and the owner's rule is we do
not ship EA files), so we would render it ourselves (numpy ray-caster, as for tunnel portals). This is a new terrain
renderer for water and does not buy much over B once B has texture and foam.

### Recommendation
A first (one file, ship with the next release), then B without animation if players want more, then animation as a
separate step measured for repaint cost.

## 4. Tracker corrections found on the way (not applied, for the orchestrator)

- SIMDIRT `0x1000e520` is `cSC3DirtBag::RecalcSaltWater` (DirtBag vtable pair, `pairs_simdirt.tsv`), tracker calls it
  `sc3_dirt_apply_edgefalloff`.
- SIMDIRT `0x1001461d` (tracker `sc3_dirt_draw_tile`) is the **shore** clod Draw; `0x10013241` (also named
  `sc3_dirt_draw_tile`) is the **land** clod Draw; `0x100140d8` (unnamed) is the **water** clod Draw.
- `0x100128e1` = GenerateBumpMaps, `0x10016a63` = GetDirtClodWater factory, `0x10013fab` = water getColor,
  `0x10013e5b` = water pregetPoints, `0x100144ff` = shore getColor, `0x1001318a` = far-zoom haze.
