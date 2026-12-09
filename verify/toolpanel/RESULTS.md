# toolpanel: tool options in the bottom bar panel (round 2026-12-09)

Branch child/toolpanel (from main bf2443ee). Owner, 2026-12-09: "quiero que agreguemos más cosas al panel de abajo, como
edificios de diferentes estilos, botón para girar el edificio, así evitamos cosas que estén solo con hotkeys".

The Roads panel of roadpanel3 (embedded in the bottom bar left of the ticker, floating window with X when the bar is too
narrow) is now a panel for the tool in hand. Road and Rail are unchanged. New block TOOLPANEL
(`re/harness/src/sc3resize_toolpanel.c`, #included after ROADMENU), off switch `SC3RESIZE_TOOLPANEL=0` /
`sc3resize.ini [toolpanel] on=0`, mods page row "Panel de edificio en la barra" (page 2, Funciones).

## 1. Inventory: what our mods expose only by a key

| action | key | code | click path before this round | panel context now |
|---|---|---|---|---|
| Turn a square plopped building while placing | TAB, Shift+TAB back | sc3resize_rotplace.c `rp_key` (now `rp_step`) | none | **Building: "Girar N°" button** |
| Switch a civic / reward building's look while placing | key left of 1 (scan 0x29: es º, en-US `, de ^), Shift back | sc3resize_ghostplace.c `gp_key` (now `gp_arm_look`) | none while placing (the civic button arms the last look) | **Building: one tick box per look, or "<" "2 de 5: name" ">"** |
| Open the look list window | Shift held on the civic button / Rewards pick | sc3resize_civic.c `cd_getcmd` (`lookmenu=0`) | Shift + click only | **Building: "Aspectos" button** |
| Placement hint text and land value halo | hold Shift | sc3resize_placehints.c `ph_shiftmsg` | none. Stock Shift at button release also cancels the placement (PLACEHINTS.md D), so the hint could not be read while placing | **Building and airport / seaport zone: "Detalles" box** |
| Road width Calle / Avenida / Bulevar | TAB with the Road tool | sc3resize_roadmenu.c `rdm_key` | Roads panel radio row | Road (unchanged) |
| Force tunnel | F9 | sc3netmod_forcetunnel.c | Roads panel box | Road / Rail (unchanged) |
| Force bridge | F10 | sc3netmod_forcebridge.c | Roads panel box | Road / Rail (unchanged) |
| Undo / Redo | Ctrl+Z / Ctrl+Y | sc3undo.c | Undo / Redo buttons on the minimap | none needed |
| Picker (eyedropper) | Ctrl+F | sc3resize.c PICKER | minimap button (`pkr_mm_notify`) | none needed |
| Pause | P | sc3resize.c PAUSEKEY | the bar's stock pause button | none needed |
| Speed 1 to 4 | 1-4, numpad 1-4 | sc3resize.c SPEEDKEYS | the bar's stock speed control (memory project-sim-hotkeys, not re-checked this round) | none needed |
| Hide the UI | none (it is the game's "_" button at the minimap corner) | stock | the button itself | none needed |
| Templates: cycle / turn | T / R | sc3netmod_tmpl.c `tm_wndproc` | none | not built: no shipped package has a template (no `tmpl` line in `stage/src/mods/netmod/tables`). Owner call 3 |
| Ver datos extra layers | V on an open Ver datos panel | sc3dataview.c | none | not a tool: belongs in the Ver datos window. Owner call 4 |
| Fullscreen | Alt+Enter | sc3resize.c FULLSCREEN | none (the state is kept in `[window] fullscreen`) | not a tool: belongs in Preferencias. Owner call 4 |
| Zoom in / out | + / - | sc3resize.c ZOOMKEYS (maps them to the stock numpad keys) | stock minimap zoom buttons | none needed |

## 2. What each context shows

```
Building (civic with 3 looks, 249 native px at es)    Building, more than 4 looks or names over 300 px
+---------------------------------------------+       +---------------------------------------------+
| [x] Europa  [ ] América  [ ] Asia           |       | [<]  4 de 4: Prueba con un nombre  [>]      |
| [Girar 90°] [Aspectos]  [ ] Detalles        |       | [Girar 0°]  [Aspectos]  [ ] Detalles        |
+---------------------------------------------+       +---------------------------------------------+
Landmark / building with no looks (168 px)            Airport or seaport zone (83 px)
| [Girar 90°]  [ ] Detalles |                         | [x] Detalles |
```

- **Building** = the city view's current tool (view +0x228) is a SIMGEOM building tool (vtables 0x10029504 / 0x100295e4 /
  0x1002968c / 0x10029734, the GHOSTPLACE / ROTPLACE test). Girar only for a square footprint (tool +0x116 == +0x117). Looks
  when the tool's key is a look of a civic or reward base (`cv_base_of` / `cv_looks`: the original, the other building
  sets' copies, bldimport looks). The Mover gets Girar only. Detalles when PLACEHINTS' plop hint is on.
- **Zone** = SIMRCI zone tool (vtable 0x1004c06c) with zone type 14 or 15 (tool +0x124): Detalles.
- **Any other tool**: hidden, as before (bulldozer checked).
- Look names are short so three fit: América / Europa / Asia (region words, new keys), Original, or the bldimport name cut
  at 21 letters. The look ticked is the tool's key, read every frame.
- Girar shows the rotation the next placement gets (`rp_rot_of`), so TAB, Shift+TAB and the Mover's start rotation show.
- Every click is posted to the game window (`WM_RZ_TOOLPANEL`) and done in `rz_wndproc`, where TAB and the style key run,
  through the same functions (`rp_step`, `gp_arm_look`). Aspectos opens the same list window as Shift + civic button
  (`cd_dialog`), with the current look selected, and arms the pick with the rotation kept.
- Detalles works like holding Shift (`ph_details` sets the flag `ph_shift` reads, then the same label re-post). It stays as
  the player left it (`sc3resize.ini [toolpanel] details=`), for every building and zone.
- Buttons: caption-only text buttons (VDTABS recipe) with a raised frame drawn into the panel's own background
  (`tbp_bevels`). The stock pill art has opaque corners in the dialog blue (GZWIND `cIGZWin::GZPaint` 0x10008935 ->
  0x10008958 three-slice blit), which showed as dark boxes on the bar's light well (first build). Widths come from the
  dialog font's glyph table (`vt_font_w`, font 0xf).
- Embedded / floating: the roadpanel3 rule unchanged (embedded when the console art starts at least (W + 4) x s from the
  client's left). Floating window title "Edificio" / "Zona", X, drag, as wide as its content (at least 236).

Widths (native px): es building with 3 looks 249, en 234, de 258. At HUD Auto on any 16:9 window there are 262 px, so all
three are embedded there (German by 4 px).

## 3. Checks in game (Mount Herrang, European skin, windowed, posted input and Frida `arm` only)

| case | result (log) | picture |
|---|---|---|
| es Auto 1800x900, Comisaría (3 looks) | embedded 292 x 56 first build, 249 x 56 after the short caption | a01 (first build), a06 |
| click América | `GHOSTPLACE> panel look: base 0xD2 look 2 of 3 (Norteamericano)` | a02 |
| click Girar | `ROTPLACE> panel Girar: rotation 1 (90 degrees)` | a02 |
| TAB after it | `ROTPLACE> TAB: rotation 2`, panel shows 180 | (crop) |
| style key after it | `GHOSTPLACE> style key: base 0xD2 look 3 of 3 (Asiático)`, Asia ticked | (crop) |
| Detalles | hint text and green halo without Shift, `details=1` saved | a03 |
| Aspectos, pick Europa, OK | `CIVDLG> picked entry 1 of 3 (Europeo)`, `GHOSTPLACE> panel look window: ... rotation 2` | a04 |
| place it | `ROTPLACE> placed occupant ... type 13130 ...: SetRotationFlag(2) 1, now 2` | a05 |
| es Auto 1920x1080 (s 1.8) | embedded 249 x 56, drawn from x 25 | a06 |
| es 1200x900 | floating 265 x 111, Girar clicked there: rotation 1 | a07 |
| reward: Mayor's House (armed by key 0xF3) | 2 looks (América, Asia), Girar, Detalles; Aspectos opens the reward look window, Esc closes it, the tool stays | b01, b02 |
| landmark: Eiffel Tower (key 9529, 5x5) | one row, Girar + Detalles (168 x 56), Girar: rotation 1, footprint 5x5 | b03 |
| airport zone | Detalles alone, 83 x 56, capacity hint shown | (crop) |
| Road / Rail tools | 242 x 56 / 214 x 56, as roadpanel3 | (crop) |
| bulldozer | panel hidden | (crop) |
| en x1 1600x900 | embedded 234 x 56; Asia clicked, Rotate twice: 180 | d01, d02 |
| de 150 % 1920x1080 | embedded 258 x 56; Ansichten opens the look window | e01, e02 |
| de 150 % 1400x900 | floating "Gebäude" 274 x 111; X closes it, picking the tool shows it again | e03 |
| imported look (test `bldimport_civic.ini` in the dev tree, one variant named "Prueba con un nombre muy largo para la barra") | 4 looks, names over 300 px: arrows. "<" arms `look 4 of 4 (Prueba con un nombre muy largo para la barra)`, label "4 de 4: Prueba con un nombre" | f05 |
| `SC3RESIZE_TOOLPANEL=0` | no panel for the Comisaría, Roads panel unchanged | (crop) |

Language tables: 11 new keys, `sc3lang.py check`: 0 missing in all 7.

## 4. Static only

- Multiplayer: nothing new is sent. A session records a building Place at the tool's Apply with the tool's key (the look)
  and `rp_rot_of` (sc3resize_mpcmd.c `sc3resize_mp_bctx`), the state TAB, the style key and the panel all change, so a
  panel pick or turn replays exactly like the key's (memory project-e2e3-crosspc-replay). Detalles only changes the label.
  Aspectos pauses the sim while open, as Shift + civic button does today.
- ROADMENU off (`[roads] widthmenu=0`): the panel still runs for buildings and zones (`rdm_tick` guard), Road / Rail have none.
- Mover, non-square plops (Girar hidden), Shift+click on a panel control: not run.
- Old saves and 1024 maps: nothing here reads or writes the city.

## 5. Owner calls

1. Look names in the panel are region words (América / Europa / Asia), shorter than the label's style words, so three fit
   the bar at HUD Auto. A small picture per look would not fit 18 px rows.
2. Tick boxes up to 4 looks within 300 native px, else "<" label ">". Kept the "Aspectos" button in both cases.
3. Templates (T / R, On-ramp tool): no shipped package has one, so no panel context. When one ships, the On-ramp tool
   could show "<" name ">" and Girar the same way.
4. V (Ver datos layers) and Alt+Enter (fullscreen) are not tools: suggest a button in the Ver datos window and a box in
   Preferencias, not this panel.
5. Detalles stays on across tools and restarts once ticked. Per tool, or session only, is the alternative.
6. The floating window's "X" log line still says "TAB reopens it". For a building TAB turns the building, so only picking
   a tool again reopens it there.

## Files (worktree dev\toolpanel\wt, not committed)

- `re/harness/src/sc3resize_toolpanel.c` **new**: ignored by the deny-by-default `.gitignore` (`/re/*`), needs `git add -f`
- `re/harness/src/sc3resize_roadmenu.c`: kinds 3 / 4, layouts 16, floating width, frames hook, ROADMENU-off guard
- `re/harness/src/sc3resize_rotplace.c`: `rp_step` (TAB and Girar share it)
- `re/harness/src/sc3resize_ghostplace.c`: `gp_arm_look` (style key and the panel share it)
- `re/harness/src/sc3resize_civic.c`: `cd_dialog` reward = 3 (reward wording with its own pause)
- `re/harness/src/sc3resize_placehints.c`: `g_tbp_det`, `ph_details`
- `re/harness/src/sc3resize.c`: include, `WM_RZ_TOOLPANEL` dispatch, mods page row
- `re/harness/lang/*.txt` (7 tables)
- `re/tools/toolpanel_drive.py` **new** (cmd / crop / hover / style key)
- MAIN `verify/toolpanel/work/lab.py` **new** (rotplace lab copy, `SC3_PID` from the environment), this file **new**,
  `re/sessions/STATUS_toolpanel.md` **new**

Pictures (local, never committed): `verify/toolpanel/owner_shots/` a01..a07, b01..b03, d01..d02, e01..e03, f05.
