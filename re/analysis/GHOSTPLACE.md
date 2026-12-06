# GHOSTPLACE: building ghost while placing, the style key, no look window

Stream ghostplace, round 2026-12-03 multiplayer, 2026-12-05. Code: `re/harness/src/sc3resize_ghostplace.c` (in sc3resize),
`sc3resize_civic.c` (CIVDLG `cd_getcmd`, REWARDLOOK `rwl_pick`, `cv_label`). Results: `verify/ghostplace/RESULTS.md`.

Owner request: "add a ghost preview to a building I'm about to place, it should also display its rotation, and add
another key to switch between styles if available, and avoid opening a menu whenever I try to place a new building."
Owner decisions 2026-12-05: Q (Shift+Q back), the real building at about 50%, red-tinted where it cannot be placed.
Owner hand test 2026-12-05 (stream ghostfix): the style key moved from Q (the residential zone hotkey) to the key left of
1, matched by scan code 0x29 (es "º", en-US "`", de "^"), see section 4.

All addresses are module virtual addresses of the stock DLLs (every DLL prefers 0x10000000).

## 1. The building tool

The plopped-building tool (SIMGEOM vtables `0x10029504` plain, `0x100295e4`, `0x1002968c`, `0x10029734`; ctor
`0x10009443(key, one-shot, free)`) is the city view's current tool (view = SIMGEOM `0x1001be16()`, SIMSPR vtable
`0x10067894`, tool at view `+0x228`).

| field | meaning | evidence |
|---|---|---|
| `+0x30` | footprint not shown (the fill and the move update skip it) | `0x1000968b`, `0x10021764` `[CONFIRMED]` |
| `+0x34` | cost of the last site check | `0x10009888` `[CONFIRMED]` |
| `+0x38` / `+0x39` / `+0x3a` | refusal flags: any set = footprint colour 0x24 (red) instead of 0x23 | `0x1000968b` `[CONFIRMED]`; `+0x38` written by the site check `0x10009888`, all three cleared by `0x1002145f` |
| `+0x40` / `+0x44` / `+0x48` | the previewed cell (x, z, y), fixed point `<< 8`; `0x7fffffff` until the first move | ctor `0x100218e2`, move handler `0x10021764` `[CONFIRMED]` |
| `+0x108..+0x110` | exemplar key {type, group, instance} | ctor `0x10009443` `[CONFIRMED]` |
| `+0x114` / `+0x115` | free / one-shot | ctor `0x10009443` `[CONFIRMED]` |
| `+0x116` / `+0x117` | width - 1 / depth - 1 (footprint rect end = start + n * 0x100) | `0x1000968b` `[CONFIRMED]`; zeroed in the ctor, set after it (not located; read live, `lab.py tool`) |
| `+0x118` | cursor id (0 = `0x417ee36b`) | `CVActiveCursor 0x1000966a` `[CONFIRMED]` |

Tool vtable `0x10029504` slots used: `+0x30` `CVOnMouseMove 0x10021764`, `+0x50` site check `0x10009888` (also at
`+0x44`, `+0x4c`), `+0x54` footprint fill `0x1000968b`. The move handler, once it has a cell, writes `+0x40..+0x48`,
clears the refusal flags (`0x1002145f`), runs `+0x50(&cell)`, the status display, then `+0x54(&cell, out)`.

A new tool for a key: the building layer (city vt`+0x138`) vt`+0x54` DoPlaceBuildingTool(key*, one-shot, free)
(`lab.py arm`, measured: returns 1 and the view's current tool has the key). The Rewards list uses vt`+0x50(attrib,
one-shot, 0)` (SIMUI `0x10011a8f`).

## 2. Where the ghost is drawn

The city view buffer is the cell map's `+0x74` raster (cISC3CitySpriteCellMap, SIMSPR vtable `0x1006250c`; the same
object as sc3resize's `iso` = bridge `+0x18`; measured: `+0x74` raster 800 x 600 GZGraphicD vtable `+0x1e894`, `+0x4ec`
the frame surface vtable `+0x1f328`).

- Slot `0x148` UpdateAllDirtyRects(uchar, uchar) = `0x1000dc17`, called once per frame (measured 180 calls in 3 s at
  60 fps). It draws the queued dirty rects into `+0x74` and adds each drawn rect to the copy list
  `+0x4d0 + 0xc * [+0x4e8]` when `+0x4f0` is set (`FUN_10010586`). Its last step, when the second argument is set, is
  slot `0x154` CopyAllExtraRectsToBackBuffer `0x1000e058`: frame surface `+0x4ec` vt`+0x120(+0x74, rect, rect)` for each
  rect of both lists `[CONFIRMED @ 0x1000dc17, 0x1000e058]`.
- So only listed rects reach the frame. Measured: a ghost drawn into `+0x74` after the stock call, with no list entry,
  changed 14,786 pixels of the buffer and none of the frame.
- Slot `0x130` AddDirtyRect(const cRZRect &, uchar, ulong) = `0x1000d725`, rects in world pixels (view origin
  `+0x54` / `+0x58` added). Measured ~18,600 calls per second (cars).
- The buffer keeps its pixels between frames (only dirty rects are redrawn), so a drawn ghost has to be taken back.

GHOSTPLACE replaces slot `0x148` (no other mod uses it): restore, the stock call with its copy step held back, the
ghost, both rects into the copy list, then slot `0x154`.

- restore: the pixels under the last ghost are written back; the rect is listed after the stock call. If the view
  origin changed in between (a scroll: `MoveRelative`, slot `0x2c`), the old rect is handed to AddDirtyRect instead, in
  world pixels, and the stock call redraws it. A zoom or view-rotation change redraws the whole view.
- ghost: see section 3. The pixels under it are saved first (16 bpp; 565 or 555 from the `+0x74` surface's
  GetPixelFormat).

## 3. The sprite, the frame and the point

Sprite attrib: occupant attrib cache SIMUI `0x1008e985()` vt`+0x18(key, &attrib)` (AddRef'd), attrib vt`+0x54`
GetSpriteAttrib, a cISC3CitySpriteAttrib (SIMSPR vtable `0x100621a8`). Slots: `+0x10` W(frame), `+0x14` H(frame),
`+0x1c` GetRegPt(frame, &L, &T), `+0x28` ZoomCount, `+0x2c` RotCount, `+0x34` SprAttPrepare(frame), `+0x38`
SprAttUnprepare(frame), `+0x40` SprAttDraw(buffer, x, y, frame, flags, clip). Every civic, reward and test import key
read had ZoomCount 5, RotCount 4, 20 frames (`lab.py sprkey`).

- alpha: blit helper `0x1000163a`: `flags & 0x10000` -> image iface `0x487534f` vt`+0x58` with alpha `(flags & 0xff)/255`
  `[CONFIRMED]`; measured `0x10080` = the building at 50% (`verify/ghostplace/work/fd/g1.png`).
- frame = zoom * RotCount + ((rotation + view rotation) & 3), as a placed instance picks it (`0x1005aeab`); zoom =
  cell map `+0x28`, view rotation `+0x2c`, rotation = ROTPLACE's (`rp_rot_of`).
- point (the registration point SprAttDraw takes): registration cell (x0 + X - 1, z0) for top cell (x0, z0) and a
  lot X by Z (`0x1000be25`); view coordinates per view rotation r (`0x1000a62c`): r0 (x, z), r1 (nz - z - 1, x),
  r2 (nx - x - 1, nz - z - 1), r3 (z, nx - x - 1); lot adjust (`0x1000c678` in sc3perf LOTRECT form): r1 vz += 1 - X,
  r2 vx += X - 1 and vz += 1 - Z, r3 vx += Z - 1; screen x = ((vz - vx) << `+0x48`) - `+0x54`,
  y = ((vz + vx) << `+0x4c`) - (altitude << `+0x44`) - `+0x58`; altitude = cell record byte `+0xb`
  (record = `(*(+0x24))[x] + z * 0x14`; 75 on the flat test map = the DirtBag vertex altitude).
- Checked in game by hovering the tool over a placed copy of the same building: no doubled edge in all four view
  rotations, for a 3x3 civic and a 2x3 import (`owner_shots/04`, `08`).

Red: when a refusal flag is set, every pixel the ghost changed is pulled half way to (0xdf, 0x2c, 0x2c).

## 4. The style key and the look list

Since ghostfix the key is matched by scan code 0x29 (lParam bits 16..23, not extended) in the game window's
WM_KEYDOWN / WM_KEYUP, and its WM_CHAR / WM_DEADCHAR are swallowed with it, so it is the same physical key on every
layout (on a German layout it is a dead key). The look label shows the character the current layout gives that key
(`MapVirtualKeyW`). Q is no longer read: it always reaches the game (measured: Q with the police tool armed gives the
zoning tool, SIMRCI vtable `+0x4c06c`, zone type 1). The text below says Q for the key as it was first built.

Looks are keys (`cv_looks`: the original, the other sets' style copies +400000 / +1500000 / +2600000, bldimport looks),
so the look travels in a session's Place record by itself; the rotation travels in MPMODCMD's building context.
Q re-arms through the layer vt`+0x54` with the old tool's one-shot and free flags, keeps the ROTPLACE rotation, and
previews the old cell at once (`+0x40` copy, `0x1002145f`, `+0x50`, `+0x54`). The game then sends the new tool a move
at the real cursor's position (measured: a test whose real cursor was off the window saw the new tool preview cell
(1, 126)); for a player that is where the cursor is.

Stock Q: hotkey files map VK 81 plain to hotkey id 1 (a zoning tool of the QWE / ASD / ZXC grid, SIMSPR `0x10049a80`
command `0x42e88586`), Ctrl+Q to id 91; Shift+Q is unbound. Q is taken only while a building tool whose key has two
or more looks is current; anything else reaches the game (measured: Q with a one-look building armed the zoning
tool, SIMRCI vtable `+0x4c06c`).

## 5. Open

- Cityzoom x2 / x3 not run (the ghost is drawn before the stretch, so it should scale with the city; not measured).
- The Mover's tool shows a ghost of the moved building (same code path, ROTPLACE gives its rotation); not tested.
- Writer of tool `+0x116` / `+0x117` after the ctor not located (read live).
