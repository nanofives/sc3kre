# SC3KU "Combined" v2026.11.09 source map against sc3kre

Static read of `dev/_ext_sc3ku_1109/x_source/Combined/Source` (797 files). Nothing was built, run or copied.
Paths marked **T:** are relative to `Combined/Source`. Paths marked **O:** are relative to the Simcity repo root
(`re/harness/src/...` at HEAD `e46b793f` unless a tag is named).
Method: include closure of each `runtime-entrypoints.json` entry point (scratch script `closure.py`), byte comparison
of every `work/nano-source` file against our release tags with `git show <tag>:...` (CRLF normalised), grep of every
patched offset in our HEAD sources.

## 0. Headline facts

- **Their base is our release `sc3mods-2026-11-04` (commit `176990a0`).** 57 of the 61 files in T:`work/nano-source`
  are byte-identical to that tag. T:`Notices/Provenance.txt` says so too: "Original supplied reference:
  sc3kre-sc3mods-2026-11-04.zip". Differences from the tag: T:`work/nano-source/sc3autosave.c` (+4 lines),
  T:`work/nano-source/sc3resize_graphs.c` (+25/-2, `SC3_NATIVE_GRAPHS` ifdefs), two new files
  (`sc3tripds.c`, `sc3dataview_tripdata.c`).
- **sc3resize.dll is not shipped.** It is absent from `runtime-entrypoints.json` and from the loader list
  (T:`work/release-installer/sc3mods-combined-features.c:35`). T:`work/nano-source/sc3resize.c` is kept as a reference
  copy only (identical to our 11-04 tag). Its features were re-implemented as 13 separate DLLs (section 2).
- Their 7 unchanged "nano" mods (sc3bigcity, sc3landfill, sc3restore, sc3simrun, sc3netmod (+26 parts), sc3undo,
  sc3overscroll body) are our 11-04 sources.

## 1. Origin per module (runtime-entrypoints.json)

"11-04 ==" means byte-identical to `git show sc3mods-2026-11-04:re/harness/src/<file>` after CRLF normalisation.

| Module | Entry point (T:) | Derived from (O:, our 11-04 tag unless noted) | Evidence |
|---|---|---|---|
| sc3mods.dll | work/release-installer/sc3mods-combined-features.c | sc3mods.c | diff vs tag: only list (l.35), id (l.38), include path (l.73-76), `core[]` (l.137-141), `combined_defaults` (l.145-164), working dir (l.163,170), l.184 |
| sc3nativequery.dll | work/display-controls-20261109/sc3nativequery-display.c -> nano-native-keys/sc3nativequery-move.c -> sc3nativequery.c | sc3resize.c QUERYID / RESTORE / landfill query rows / HUDOPT-PERFPREFS-MODSPAGE, sc3resize_graphs.c (as graphsampling.inc), sc3resize_vdtabs.c (11-04 ==), sc3resize_restore.c (Vida util page) | header T:nano-native-keys/sc3nativequery.c:1 "adapted from NanoFives' LANDFILL and RESTORE"; T:nano-native-keys/mod_options.inc:1 "Adapted from NanoFives' MODSPAGE/PERFPREFS"; graphsampling.inc:1-7 is our GRAPHNEW header; graphs_features.inc:98 includes our sc3resize_vdtabs.c |
| sc3nativekeys.dll | nano-native-keys/sc3nativekeys-interface-guarded.c -> sc3nativekeys.c | sc3resize.c PAUSEKEY, SPEEDKEYS, MUSICFOCUS | T:nano-native-keys/sc3nativekeys.c:1 |
| sc3nativeinterface.dll | nano-interface/sc3nativeinterface-pdf.c | sc3resize.c CITYZOOM (+ GRIDB_CLAMP/EFA1 byte recipes as a precondition check) | T:nano-interface/sc3nativeinterface-pdf.c:1, renderer_prerequisites.inc:1 |
| sc3nativewindow.dll | display-controls-20261109/sc3nativewindow-display.c -> nano-interface/sc3nativewindow.c + startup_display.inc | sc3resize.c FSKEY / WINMEM ("inspired"), EARLY / STARTRES | T:nano-interface/sc3nativewindow.c:1-3, T:display-controls-20261109/startup_display.inc:1-4 |
| sc3nativebuildings.dll | nano-native-keys/sc3nativebuildings.c | sc3resize.c RELOCATE / PLOPOVER | T:nano-native-keys/sc3nativebuildings.c:1, building_core.inc:1 |
| sc3nativehints.dll | nano-native-keys/sc3nativehints.c | sc3resize_placehints.c (PLACEHINTS, TIPLINES, GHOSTFIX), sc3resize_stationwarn.c | T:nano-native-keys/sc3nativehints.c:1, hints_core.inc:1-8, station_scan.inc:2 |
| sc3terrainguard.dll | nano-native-keys/sc3terrainguard.c | none of ours (new) | T:nano-native-keys/sc3terrainguard.c:1; its sites have 0 hits in O:re/harness/src |
| sc3tripds.dll | nano-native-keys/sc3tripds-hints.c | sc3resize_vdbars.c TRIPMODES / TRIPCELLS | T:nano-native-keys/sc3tripds-hints.c:2 "Trip counting adapted from NanoFives sc3resize_vdbars.c (MIT)"; it differs from T:work/nano-source/sc3tripds.c only by `#define SC3_NATIVE_HINTS`, include path and dropped `dllexport` |
| sc3saltwater.dll | nano-saltwater/sc3saltwater.c | sc3resize_saltfix.c (11-04, SALTFIX) | T:nano-saltwater/saltfix_generation.inc:1 is our SALTFIX header |
| sc3renderbounds.dll | nano-render-repaint/sc3renderbounds.c | sc3resize.c GRIDB_CLAMP, EFA1_GUARD, REPAINT8 | T:nano-native-keys/renderer_grid.inc:1 "unchanged GRIDB_CLAMP / EFA1 patch recipes from sc3resize.c", T:nano-render-repaint/repaint.inc:1 |
| sc3rcicleanup.dll | perf-stability/rcicleanup-detached.c | none of ours (new) | section 4 |
| sc3perf.dll | perf-stability/sc3perf.c | sc3perf.c (11-04 ==, the 11-08/11-09 tags differ by 3 lines) | diff in section 4 |
| SC3KUForestFill.dll | forest-thicken-20261109/ForestFillDirector.cpp | none of ours (their SDK C++) | |
| SC3KUTerrainForest.dll | terrain-forest-20261109/TerrainForestDirector.cpp | none of ours | |
| sc3language.dll | nano-extra-ui/sc3language.c | sc3resize.c LANGSEL | T:nano-extra-ui/sc3language.c:1-2 |
| sc3rcibars.dll | nano-extra-ui/sc3rcibars.c | sc3resize_rcibars.c (RCIBARS) | T:nano-extra-ui/rcibars_core.inc:1-4 is our header |
| sc3overscroll.dll | nano-interface/sc3overscroll-interface-msvc.c | sc3overscroll.c (11-04) | diff: view-factor lookup (l.326, 338-340), `dllexport` dropped (l.985-1034, exported by nano-interface/overscroll_exports.def), AUDIODIV macro expanded by hand (l.1070-1121) |
| sc3autosave.dll | nano-source/sc3autosave.c | sc3autosave.c 11-04 + 4 lines | T:work/nano-source/sc3autosave.c:401-404: looks up `sc3resize_graphs_write` in `sc3nativequery.dll` when sc3resize.dll is absent |
| sc3bigcity, sc3landfill, sc3restore, sc3simrun, sc3undo | nano-source/<name>.c | 11-04 == | |
| sc3netmod.dll | nano-source/sc3netmod.c + 26 parts | 11-04 == (all 27 files) | |
| (no entry) sc3dataview-native.dll | binary only, "exact rebuild mapping not established" (runtime-entrypoints.json) | T:work/nano-source/sc3dataview_tripdata.c = our 11-04 sc3dataview.c with one line changed: l.612 `GetModuleHandleA("sc3tripds.dll")` instead of `"sc3resize.dll"` | |

Dates from our side: the newest dated comments in the reused blocks are the 11-04 SALTFIX header
(T:nano-saltwater/saltfix_generation.inc:1 "child/saltfix 2026-11-04") and the GRAPHNEW / RCIBARS / TRIPCELLS 11-02
headers. Nothing of ours after 11-04 is in the tree (our 11-04b..12-06 work, e.g. sc3resize_civic/lmlock/rotplace/
natworld/terrpanel/weather, sc3perf_animrot/lotrect/lotbig, sc3netmod_davxn/ovmerge/stylepick, sc3mp*, is absent).

## 2. What changed: how sc3resize.c was split

### 2a. sc3resize features -> their DLLs

Located by grep of the feature names and by matching hook sites (section 3). "Absent" = the name does not occur in any
file of any module closure except the unused reference copy T:work/nano-source/sc3resize.c (scratch `feat.py`).

| Our block (switch) | Their DLL | Their switch / storage | Cite (T:) |
|---|---|---|---|
| PAUSEKEY, SPEEDKEYS (`SC3RESIZE_PAUSEKEY`, `_SPEEDKEYS`) | sc3nativekeys | `sc3nativekeys.ini [keys] city_shortcuts` | nano-native-keys/sc3nativekeys.c:323 (ini read), 115-157 |
| MUSICFOCUS (`SC3RESIZE_MUSICFOCUS`) | sc3nativekeys | `[audio] mute_background`, env name kept | sc3nativekeys.c:324, 327 |
| QUERYID "Copiar ID" | sc3nativequery | always on, no switch | sc3nativequery.c:311-314 |
| Landfill query rows + Empty (our sc3resize `SC3RESIZE_LANDFILL`) | sc3nativequery (calls sc3landfill exports) | none | sc3nativequery.c:303, 315-331 |
| RESTORE button in query | sc3nativequery (calls sc3restore exports) | none | sc3nativequery.c:333-347 |
| RESTORE "Vida util" page on Reunirse (sc3resize_restore.c, SIMUI 0x42f7) | sc3nativequery lifespan_page.inc | `SC3RC7_LIFESPAN_PREVIEW=1` gate (set by their loader) | nano-native-keys/lifespan_page.inc:261-266 |
| Cuadros Water/Transit text (our VDBARS area, SIMUI slot 0xa408c) | sc3nativequery `install_charts` (text labels only) | none | sc3nativequery.c:171-237 |
| GRAPHAXIS | sc3nativequery graphs_axis.inc | none | graphs_axis.inc:158-164 |
| GRAPHNEW, GRAPHTABS, VDTABS on Graficas | sc3nativequery graphs_features.inc + graphsampling.inc + our sc3resize_vdtabs.c | `SC3RC7_GRAPH_TABS_PREVIEW=1` gate; `SC3RESIZE_GRAPHTABS`, `SC3RESIZE_GRAPHNEW_LOG` kept | graphs_features.inc:125-143, graphsampling.inc:1050 |
| MODSPAGE / PERFPREFS / HUDOPT prefs, MODTOGGLE page, CAMSET controls, SALTFIX "Recalcular", LANGSEL button | sc3nativequery mod_options.inc + mod_camera.inc + mod_switches.inc + saltwater_options.inc + language_options.inc + display_options.inc + forest_options.inc | `SC3RC7_OPTIONS_PREVIEW=1` gate | mod_options.inc:381-393 |
| CITYZOOM | sc3nativeinterface | `sc3nativeinterface.ini [view] zoomextra` (0..2) | nano-interface/sc3nativeinterface-pdf.c:399 |
| FSKEY / WINMEM (window memory) | sc3nativewindow (fixed client size only) | `[window] borderless/clientwidth/...` | nano-interface/sc3nativewindow.c:1-3, sc3nativewindow-display.c:7-19 |
| EARLY / STARTRES (startup resolution) | sc3nativewindow startup_display.inc | `[display] windowed`, `size` 0..2; `-w`/`-r1920x1080` command line | startup_display.inc:1-4, 88-115 |
| RELOCATE (Mover), PLOPOVER | sc3nativebuildings | `sc3nativebuildings.ini [buildings] move / build_over_zones` | sc3nativebuildings.c:181-182 |
| PLACEHINTS, TIPLINES, GHOSTFIX, STATIONWARN | sc3nativehints | `sc3nativehints.ini [hints] enabled/stations/station_warnings/without_shift/diagnostics`; `SC3RESIZE_GHOSTFIX` kept; new `SC3RC7_HINTS_FORCE_SHIFT` | sc3nativehints.c:200-208, hints_core.inc:7 |
| VDBARS TRIPMODES / TRIPCELLS recorder | sc3tripds | `SC3RESIZE_TRIPCELLS` kept | sc3tripds-hints.c:72 |
| SALTFIX (`SC3RESIZE_SALTFIX`, `_DUMP`) | sc3saltwater | env names kept | nano-saltwater/sc3saltwater.c:57-58 |
| GRIDB_CLAMP, EFA1_GUARD, REPAINT8 | sc3renderbounds | none (always on) | sc3renderbounds.c:15-27 |
| LANGSEL | sc3language | `sc3language.ini [language] folder` (ours: `sc3resize.ini [language] folder`) | sc3language.c:118, 123 |
| RCIBARS | sc3rcibars | `sc3rcibars.ini [rci] enabled / diagnostics` | sc3rcibars.c:108-109 |

**Absent (no implementation in any shipped module):** HUDSCALE / HUDFIX / HUDREFLOW / HUDPERF, DLGSCALE, MENUSCALE,
NATIVETEXT, MENUBG, BAR800, VERDATOS_NATIVE, VDSCROLL, VDRADIO, DIAG_ARROWS, UITOGGLE, PICKER, ZONEDEMO, ROADOVER,
NULLBLIT, PRESENTFIX, SURFFREE, DIRTGUARD, INTRO, LOGOBLACK, ZOOMKEYS, ZOOMCENTER, EDGESCROLL, CELLFIX, KIDFIX, DPIAWARE,
THICKFRAME, RESHOW, MPHOVER, DLGAREA, WSNAP, WALIGN, CLOSEX, CLOSEFLY, SHAREREAD, SKIPREFRESH, VIEWFIX, RCIFIX, SUBMOVE,
CENSUS, SIMLOCK, DEFERRESIZE, CURSORMAP as a separate block (its GZWIND slot 0x2dc04 is reused by CITYZOOM, below),
and arbitrary window resize ("This deliberately does not implement arbitrary resize, HUD scaling or desktop mode
changes", T:nano-interface/sc3nativewindow.c:2-3). Mentions of DLGSCALE / NATIVETEXT / MENUSCALE / HUDOPT / MINIMAP
found by grep are comments only (T:work/nano-source/sc3resize_vdtabs.c:8, perf-stability/sc3perf.c:391, 3312,
nano-source/sc3undo.c:601).

### 2b. Renamed / new switches

- Env names that no longer exist in a shipped module: every `SC3RESIZE_*` above except `SC3RESIZE_MUSICFOCUS`,
  `_GHOSTFIX`, `_GRAPHTABS`, `_GRAPHNEW_LOG`, `_TRIPCELLS`, `_SALTFIX`, `_SALTFIX_DUMP`, `_FONTDUMP` (scratch `envmap.txt`).
- New env: `SC3RC7_OPTIONS_PREVIEW`, `SC3RC7_GRAPH_TABS_PREVIEW`, `SC3RC7_LIFESPAN_PREVIEW`, `SC3RC7_HINTS_FORCE_SHIFT`,
  `SC3NATIVEKEYS_DIAGNOSTICS`, `SC3RCI_CLEANUP_TRACE`, `SC3LANDSCAPE_PROFILES`, `SC3_LEGEND_TRACE`.
- Their loader forces six defaults when unset (T:work/release-installer/sc3mods-combined-features.c:148-164):
  the three `SC3RC7_*_PREVIEW=1`, **`SC3PERF_TRAFFIC_MT=0`, `SC3PERF_TRAFFIC_MT_SMOOTH=0`, `SC3LANDFILL_INDEPENDENT=0`**.
- New ini files: sc3nativekeys.ini, sc3nativebuildings.ini, sc3nativehints.ini, sc3nativeinterface.ini, sc3rcibars.ini,
  sc3language.ini (installer `Defaults` rows, section 6).

### 2c. New exports (from their .def files)

| DLL | Exports (T:) |
|---|---|
| sc3nativekeys | `sc3nativekeys_options_get/_set` (nano-native-keys/keys_exports.def) |
| sc3nativequery | `sc3resize_graphs_write` (nano-native-keys/graphs_exports.def; our sc3resize.dll name, now on another DLL) |
| sc3nativehints | `_install _get _set _message _station _station_summary _city_shutdown _bind_lifecycle` (hints_exports.def) |
| sc3nativebuildings | `_install _get _set _can_move _move _cancel _message` (buildings_exports.def) |
| sc3nativeinterface | `_dispatch _get _set _view_factor _extra_limit _bind_lifecycle _city_shutdown` (nano-interface/exports.def) |
| sc3nativewindow | `sc3nativewindow_dispatch _toggle _get`, `sc3display_get/_set` (display-controls-20261109/window_exports.def) |
| sc3tripds | `sc3resize_tripcell`, `sc3resize_tripcells_build`, `sc3resize_tripcells_info` (our sc3resize names), `sc3tripds_set_month_observer`, `sc3tripds_origin` (trip_hints_exports.def) |
| sc3language | `sc3language_get _count _choice _effective _label _set` |
| sc3rcibars | `sc3rcibars_install _message _get _set` |
| sc3saltwater | `sc3saltwater_get _recalculate _bind_lifecycle _city_shutdown` |
| sc3perf | `sc3perf_show_get/_set`, `sc3perf_cap_get/_set` (same four as our 11-04, moved from `dllexport` to perf-stability/exports.def) |
| sc3mods | ours plus `sc3mods_combined_list` (release-installer/loader_exports.def) |

sc3overscroll now asks `sc3nativeinterface.dll!sc3nativeinterface_view_factor` first and falls back to our
`sc3resize.dll!sc3resize_view_factor` (T:work/nano-interface/view_factor_bridge.h:7-17).

## 3. Hook sites

Module offsets are RVAs (module base 0x10000000 for DLLs, 0x00400000 for SC3U). "Ours" = where our HEAD source patches
the same place.

### 3a. Sites their DLLs patch that our code also patches (same RVA, so these collide if both run)

| Site | Theirs (T:) | Ours (O:re/harness/src/) | How |
|---|---|---|---|
| SIMUI 0x6338f query dialog messages | nano-native-keys/sc3nativequery.c:483 (inline jmp) | sc3resize.c:10170 QUERYID `ho_hook` | both inline at the entry; each checks the 6 prologue bytes, so the second one refuses |
| SIMUI vt slot 0xa408c (Cuadros build, expects 0x1f3df) | sc3nativequery.c:230 | sc3resize_vdbars.c:805 `cq_slot` | slot swap; theirs requires `*slot == 0x1f3df` |
| SIMUI 0x42f7 Reunirse list page | lifespan_page.inc:265 | sc3resize_restore.c:1458 | inline |
| SIMUI 0x2ed75 graphs render | graphs_axis.inc:162 | sc3resize.c:10439 | inline |
| SIMUI 0x2df5b / 0x2f8fd / 0x2e012 / 0x2eb59, SIMCITY 0x429d | graphsampling.inc:1054-1063 | sc3resize_graphs.c:1039-1045 | inline (same code) |
| SIMMISC 0x7d88 budget month | sc3tripds-hints.c:273 (`install_budget_hook`) | sc3resize_graphs.c:1044 | inline; in their nativequery the 0x7d88 hook is compiled out (graphsampling.inc:1059-1061 under `SC3_NATIVE_GRAPHS`) and it subscribes to sc3tripds instead (graphs_features.inc:129-142) |
| SIMUI 0x562b1 / 0x55e07 Preferences close / messages | mod_options.inc:390-391 | sc3resize.c:9685-9687 | inline |
| SIMSPR vt slots 0x633f0 / 0x633f4 (zoom in / out) | nano-interface/sc3nativeinterface-pdf.c:328 | sc3resize.c:18420-18424 (ZOOMCENTER, slots 0x633f0..0x63404) | slot swap; theirs requires stock values 0x1d2d6/0x1d365 (l.329) |
| GZGraphicD raster create, vt 0x1e894+0xc = 0x1e8a0 and 0x1f328+0xc = 0x1f334 | sc3nativeinterface-pdf.c:328 | sc3resize.c:12800-12817 (CITYZOOM, `GZ_RVA_VT_RASTER` / `_BLITDEST` +0x0c) | slot swap |
| GZWIND vt slot 0x2dc04 (cursor position) | sc3nativeinterface-pdf.c:328 | sc3resize.c:15292-15295 (CURSORMAP) | slot swap |
| GZGraphicD 0x10ed1 SetResolution | startup_display.inc:52-53 swaps the two slots 0x1edbc / 0x1ef98 that point at it, after checking 0x10ed1 bytes | sc3resize.c:16925-16932 (STARTRES, inline at 0x10ed1), sc3startsize.c:50-58 | ours inline-patches the body; if ours runs first their byte check fails (l.54) and nothing is installed |
| GZGraphicD 0x6cdac windowed flag + 0x117d6 4-byte fullscreen re-force | startup_display.inc:53, 65 (only when `[display] windowed=1`) | sc3bigcity.c:986-1000 `patch_windowed` (also in their own sc3bigcity copy, T:work/nano-source/sc3bigcity.c:984, called l.1496 when bigcity.ini `[display] windowed` is 1, l.130) | their `display_patch` requires the 4 stock bytes at 0x117d6 when windowed (l.55); if sc3bigcity NOPed them first, it returns 0 and the slots are not swapped. Which runs first is not determinable from the files (their notifier fires on GZGraphicD load, sc3bigcity polls) |
| SIMGEOM 0x76b4 (48-byte site), 0x7760 commit, layer table 0x292e4 (= 0x292c0+0x24) | nano-native-keys/sc3nativebuildings.c:78-104 | sc3resize.c:10935-10958 RELOCATE | same recipe |
| SC3U 0x442f06 / 0x443331 / 0x442f16 / 0x44314a tooltip | sc3nativehints.c:81-99 | sc3resize_placehints.c:1048-1081 | same recipe |
| SIMSPR slot 0x67894+0x50, 0x67a5c+0x30, call 0x19903; SIMRCI 0x4c06c+0x54/+0x28; SIMGEOM 0x29504/0x295e4/0x2968c/0x29734 +0x54/+0x28 | sc3nativehints.c:114-127 | sc3resize_placehints.c:1045-1115 | same slots |
| SimTransit 0x72f3 / 0x72f8 route_trip pop call | sc3tripds-hints.c:196-205 | sc3resize_vdbars.c:326-337, sc3cartrips.c:791 | byte-checked; their log says "sc3cartrips loaded?" (l.198) |
| SIMDIRT vt slot 0x20c10, call 0x18151 | nano-saltwater/saltfix_generation.inc:370-388 | sc3resize_saltfix.c:426-439 | same code |
| SIMSPR GRIDB caves 0xcfab, 0xd281, 0xc412, 0xef50, 0xefd6; branch 0xefc2 | nano-native-keys/renderer_grid.inc:52-56, 66 | sc3resize.c:17479-17506 | same recipe |
| SIMSPR REPAINT8 | repaint.inc:41-54 swaps vt slot 0x62658 that points at 0xb4b3 | sc3resize.c:17756-17766 inline jmp at 0xb4b3 | theirs checks the 0xb4b3 bytes (l.46); if ours ran first it refuses; if theirs ran first ours still patches 0xb4b3 |
| SC3U 0x406c06 Language reader | nano-extra-ui/sc3language.c:96-105 | sc3resize.c:9125-9149 LANGSEL | inline, both byte-checked |
| SIMUI RCI vtable 0xab274 +0x24 / +0x144 | sc3rcibars.c:72-90 (also +0xc8) | sc3resize_rcibars.c:303-306 | each refuses when the other owns the slots |
| SIMRCI 0x2ed56/0x2ed5e/0x2ed1f/0x2ed51/0x2ecbc/0x2e9da | perf-stability/rcicleanup-detached.c:51-59, cleanup_lifetime.inc:45-59, dispatch_lifetime.inc:35 | sc3perf.c:2468-2516 (VALVESHUT) | both byte-check; our comment sc3perf.c:2381-2382 says a site patched by their sc3rcicleanup fails our check and nothing is installed |
| sc3perf Release/AddRef bodies (LAYER_REFCOUNT scan) | perf-stability/sc3perf.c:1805-1884 | sc3perf.c:2199-2320 | same scanner, same DLL file name, so only one sc3perf.dll can be in Apps |

### 3b. Sites in their code that are NOT in our current code (0 hits for the RVA in O:re/harness/src)

| Site | Module | What it does (T:) |
|---|---|---|
| SIMGEOM vt slot 0x29fa0 (expects 0xfdb0) | sc3terrainguard | wraps the iterator Close: refuses a filter pointer below `lpMinimumApplicationAddress` (nano-native-keys/sc3terrainguard.c:20-65) |
| SIMSPR vt slot 0x67894+0xa0 = 0x67934 (SetTool, expects 0x48a2d) | sc3nativebuildings | tool-change guard for the Move tool (building_lifecycle.inc:97-114) |
| SIMCITY 0x66a0 (city shutdown entry, 5-byte jmp) | sc3nativebuildings | city teardown notice to hints / interface / saltwater (building_lifecycle.inc:99-113) |
| SIMRCI 0x2ed17 (5-byte jmp) + call to 0x2f8d2 (map erase) | sc3rcicleanup | "detach before callback" drain of both maps, back to 0x2ed77 (perf-stability/cleanup_detached.inc:12-49) |
| SIMRCI 0x2027 (9 bytes) / 0x2288 (5 bytes) | sc3rcicleanup | allocation trace, only with `SC3RCI_CLEANUP_TRACE` (rcicleanup-detached.c:126-130, nano-interface/allocation_trace-v2.inc:273-290, allocation-v2-signatures.h:2,11) |
| GZGraphicD vt slots 0x1edbc / 0x1ef98 | sc3nativewindow | SetResolution replaced by a size chooser (startup_display.inc:40-77) |
| SIMSPR vt slot 0x62658 | sc3renderbounds | REPAINT8 via slot instead of our inline patch (repaint.inc:41) |
| SIMUI RCI vt +0xc8 SetRect (0x651ba) | sc3rcibars | widens the meter rect (sc3rcibars.c:83-89) |
| sc3perf.dll + 0x2dc80 private Blt link | sc3nativeinterface | inserts the city stretch between sc3perf's Blt callback (perf+0x7930) and DDraw, only when sc3perf.dll is their exact build (PE stamp 0x6ae93862, image 0x36f000, file SHA-256 1494970..., nano-interface/perf_chain_signatures.h:2-5, perf_chain_v2.inc:73-114). With any other sc3perf.dll loaded `hook_blt` returns 0 and the zoom factor stays 1 (l.78, sc3nativeinterface-pdf.c:230) |
| Game window WndProc | sc3nativekeys | `SetWindowLongPtrA(GWLP_WNDPROC)` (sc3nativekeys.c:263, 302); our sc3resize also subclasses the game window |
| SC3U.exe file bytes 0x407684 / 0x407756 (`ret 8; nop`) | installer | only for the 49DD55E1 exe, cSC3App::FixStartupResolutionValuesIfNeeded / IsStartupResolutionOK (names from O:re/ghidra_export/functions/00407684_*, 00407756_*); result must hash to the 2.0.949 exe 42E30CE0 (Installer/Tools/ExecutableTransform.ps1:59-66). Sets IMAGE_FILE_LARGE_ADDRESS_AWARE (l.104) |

### 3c. Two of THEIR DLLs on one site

- SIMMISC 0x7d88: only sc3tripds patches it in the shipped build; their nativequery build compiles its own 0x7d88 hook
  out (`#ifndef SC3_NATIVE_GRAPHS`, graphsampling.inc:1059-1061; defined at graphs_features.inc:108).
- GRIDB caves: sc3renderbounds writes them, sc3nativeinterface only verifies them (`renderer_guards`,
  sc3nativeinterface-pdf.c:102-108).
- sc3perf Blt: sc3nativeinterface chains through it by design (above).
- GZGraphicD 0x6cdac / 0x117d6: their sc3nativewindow and their own sc3bigcity copy (3a row above).
- No other shared site found among their modules.

## 4. Perf-stability items

### rc_release guard (their sc3perf.dll)

- Their T:work/perf-stability/sc3perf.c differs from our 11-04 sc3perf.c in: l.1 pragma, l.113 include path,
  l.1811 `#include "rc_release.inc"` replacing our body, the four exports moved to exports.def (l.3325-3343),
  one log line (l.3445 "RC7 release-zero reentry guard enabled").
- T:work/perf-stability/rc_release.inc:12-16: in the CAS loop for kind 2/3 Release bodies, `if (!o) return 0;`
  instead of our `if (!o) { n = 0; break; }` which falls through to the deleting destructor
  (rc_release_upstream.inc keeps our version). Addresses: not fixed; it applies to every Release body matched by
  `rc_match` (T:sc3perf.c:1825-1846) in the LAYER_REFCOUNT scan.
- **We already have it:** O:re/harness/src/sc3perf.c:2206-2213 (RCZERO, 2026-11-10, commit `66f556d0`, credited to
  "thronevintagetech's SC3KU Enhancement Package v2026.11.09, MIT"), used at l.2246-2247, switch `rc_zero`
  (`SC3PERF_RC_ZERO`, l.4244). Ours also logs the caller (l.2214-2227).

### sc3rcicleanup.dll (rcicleanup-detached.c)

Gate: SIMRCI TimeDateStamp 0x38fd559f, SizeOfImage 0x60000 (rcicleanup-detached.c:54). All on SIMRCI (valve layer
Shutdown `sc3_valvelayer_shutdown` 0x1002ecbc per our sc3perf.c:2369):

| Part | Sites | Guard | Our equivalent |
|---|---|---|---|
| null payload in 2nd loop | 0x2ed56, 0x2ed5e (cave: `test ecx,ecx; jz 0x2ed66`) | rcicleanup-detached.c:51-71 | sc3perf.c:2468-2480 `valve_guard` (nulls[]) |
| empty-tree exit | 0x2ed1f, 0x2ed51 -> 0x2ed49 / 0x2ed77 | l.59, 72-82 | sc3perf.c:2468 `trees[]`, `exits[]` |
| lifetime hold + recursive-entry refusal | 0x2ecbc (jmp, trampoline to 0x2ecc1) | cleanup_lifetime.inc:11-61 | sc3perf.c:2383-2425 `valve_hold` (vs_shutdown l.2399) |
| dispatch serialisation, refuse after +0x38 cleared | 0x2e9da (7 bytes) | dispatch_lifetime.inc:1-47 | sc3perf.c:2426-2440, 2509 `valve_lock` (vs_dispatch l.2426) |
| detach-before-callback drain | 0x2ed17 -> drain -> 0x2ed77, erase via 0x2f8d2 | cleanup_detached.inc:1-51 | **none**: 0x2ed17 and 0x2f8d2 have 0 hits in our sources |
| allocation / boundary trace | 0x2ecbc, 0x2027, 0x2288 | env `SC3RCI_CLEANUP_TRACE` only | none (diagnostic) |

Our port comment: O:re/harness/src/sc3perf.c:2367-2382 ("Ported from thronevintagetech's sc3rcicleanup ... A site
already patched by someone else (for example the fork's own sc3rcicleanup.dll) fails the byte check and nothing is
installed"). Theirs also byte-checks every site first (rcicleanup-detached.c:55-60, cleanup_detached.inc:42-45).

## 5. Loader: sc3mods-combined-features.c vs our sc3mods.c

| | Ours (O:re/harness/src/sc3mods.c, HEAD) | Theirs (T:work/release-installer/sc3mods-combined-features.c) |
|---|---|---|
| Load trigger | static import added to SC3U.exe | same (same `sc3mods_version` import, l.41) |
| Default list | l.34-35: sc3resize, sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3netmod, sc3undo, sc3autosave, sc3landfill, sc3dataview, sc3restore, sc3mp | l.34-35: sc3language, sc3rcicleanup, sc3renderbounds, sc3nativeinterface, sc3nativewindow, sc3nativebuildings, sc3nativehints, sc3rcibars, sc3nativekeys, sc3saltwater, sc3tripds, sc3bigcity, sc3overscroll, sc3simrun, sc3perf, sc3netmod, sc3undo, sc3autosave, sc3landfill, sc3dataview-native, sc3restore, sc3nativequery, sc3terrainguard |
| Folder | own folder (Apps) or `SC3MODS_DIR` | same (l.200-220) |
| `SC3MODS_OFF/DIR/LIST/MULTI/INI/LANGTABLES` | yes | same |
| sc3mods.ini `[mods] x.dll=0` | any DLL except sc3resize.dll (l.133-135) | nine "core" DLLs cannot be turned off (l.137-141) |
| sc3mods.ini `[env]` | yes | yes, then `combined_defaults` forces 6 env values when unset (l.148-164, called l.184) |
| Working directory | not touched | `SetCurrentDirectoryA(<exe folder>)` at static load (working_directory.inc:4-31, called l.170) |
| Reward type declaration (`at_install`, SC3MODS_DECLARE) | l.195-343, 357-366 | absent (base is 11-04) |
| Exports | sc3mods_version, sc3mods_loading, sc3mods_id, sc3mods_lang, sc3mods_tr | same plus `sc3mods_combined_list` (loader_exports.def) |

Cross-loading:
- Every mod (theirs and ours) gates on `sc3mods_guard.h`, which asks `sc3mods.dll!sc3mods_loading` or
  `version.dll!sc3mods_loading` (identical file: T:work/nano-source/sc3mods_guard.h == O:re/harness/src/sc3mods_guard.h,
  11-04 and HEAD). A DLL loaded any other way stays inert unless `SC3MODS_ANYLOAD=1`.
- Our sc3mods.dll loads only names on its list (or `SC3MODS_LIST`). It would not load sc3native*, sc3renderbounds,
  sc3terrainguard, sc3rcicleanup, sc3tripds, sc3saltwater, sc3language, sc3rcibars, sc3dataview-native. It would load
  their builds of the 9 shared names if those files are in Apps. The game's own `*.dll` scan maps the rest and they
  stay inert (guard).
- Their sc3mods.dll does not load sc3resize.dll, sc3dataview.dll or sc3mp.dll. It loads our builds of the 9 shared names.
- Both files are named `sc3mods.dll` in Apps; only one can be present.
- Their SC3KU*.dll GZCOM plugins are outside the loader list; their loading path is not in the source tree.

## 6. Installer (Installer/Install.ps1, Tools/*.ps1, combined-package.json)

Package `Id sc3-combined`, `Version 20261109-p`, `RequiresAppsLayout true` (combined-package.json:1-5).
Files: 263 rows: Copy 58 Apps + 82 Apps/Res + 7 Apps/sc3lang + 85 mods/netmod + 20 mods/landscape + 3 .cmd;
Delta 1 Apps/SIMADV.DLL + 1 Apps/Sys/SYS.PAK + 22 Apps/Res + 34 mods/netmod/overlay; Defaults 11 ini (scratch `pkg.py`).

### What it writes

| Target | Kind | Accepted "before" states |
|---|---|---|
| Apps/SC3U.exe | generated: adds a `.sc3mod` section with an import of `sc3mods.dll!sc3mods_version`, sets LARGE_ADDRESS_AWARE, for the 49DD55E1 exe also patches 0x407684/0x407756 (ExecutableTransform.ps1:52-111) | current hash must be one of 4 stock hashes (ExecutableTransform.ps1:4-9), or a file their transform produces from a stock `Apps/SC3U.exe.orig` or from their own journal backup (CombinedInstaller.ps1:36-66, `SC3U.exe.orig` at l.39). Otherwise: throw "cannot be verified against a supported original. It and its backups were left intact" (l.65) |
| Apps/SIMADV.DLL | Delta | base C1183AE8... (stock, the same hash our O:re/scripts/sc3mods_patch.ps1:127 lists) or E92E8596... (their result) |
| Apps/Sys/SYS.PAK | Delta | variants 172C02D9... and 8F1E71C2...; 172C02D9 is the SYS.PAK of our releases 11-02 to 11-04 (O:stage/release_1104_old/manifest.json) |
| Apps/Res/** (palettes, Roads.DAT, CSATTRIB.IXF, EffectSprites, AUDIO.INI, TilingRules, 52DB60A0_Advisors.ixf, 4 ENGLISH Sc3StringsPetitioner*.IXF) | Delta | listed base hashes only |
| Apps/ddraw.dll (DDrawCompat 3657600E...) and other Copy rows | Copy | `AllowedBefore` list per row (below) |
| mods/netmod/** (our netmod overlay folder) | 85 Copy + 34 Delta | Delta rows accept the stock file at `LocalPath` (e.g. Apps/Res/Sprites/CSATTRIB.IXF) or listed hashes; `mods/netmod/overlay/Apps/Sys/SYS.PAK` accepts 4 bases incl. 73A49107 (our 11-02..11-10b overlay SYS.PAK) |
| 11 ini (autosave, bigcity, dataview, DDrawCompat, landfill, overscroll, perf, sc3language, sc3nativebuildings, sc3nativekeys, sc3rcibars) | Defaults | written only when the file is missing (CombinedInstaller.ps1:102) |
| Play Combined*.cmd at the game root | Copy | |

Saved cities: `Cities/` and `Buildings/` are refused as targets (CombinedInstaller.ps1:25).

### What happens when a file differs

- Planning first, nothing written: for each Copy row, a destination whose hash is not the payload hash and not in
  `AllowedBefore` throws "Unexpected file at the installation destination" (Tools/ModFileTransaction.ps1:140-144);
  a Delta row whose current file matches no variant throws "Resource original is unsupported or modified"
  (CombinedInstaller.ps1:122). Required native DLL hashes (SIMUI, SIMSPR, SIMCITY, SIMGEOM, GZGraphicD,
  combined-package.json `RequiredNative`) and `Check-Installation.ps1` must pass (CombinedInstaller.ps1:73-84).
  **Result: refuse the whole install; it never overwrites an unknown file.**
- Write: per transaction, each original is copied to `<game root>\.combined-mod-install\<guid>\backup\<index>.bin`,
  verified by hash, journal `journal.json`, then `File.Replace` (ModFileTransaction.ps1:147-190). Receipt
  `.combined-mod-install\combined-receipt.json` (CombinedInstaller.ps1:159). Rollback on failure (l.180-193),
  `-Uninstall` (`Undo-CombinedInstall`, l.196) restores in reverse after validating every hash.
- Staging goes to `%TEMP%\SC3Combined-Staging` (l.87).
- Program Files installs self-elevate with RunAs (Install.ps1:31-43).

### Against our installers' files

AllowedBefore for our DLL names contains only these hashes of ours (O:stage/release_*_old/manifest.json):
sc3mods.dll 6960C120 (our 11-03d..11-10), sc3autosave.dll EE45D02B (our 11-02d..11-10), sc3overscroll.dll BBC7BFA2
(our 11-02d..11-10), sc3perf.dll D8552F38 (our 11-02d..11-08). Every other shared name (sc3bigcity, sc3landfill,
sc3netmod, sc3restore, sc3simrun, sc3undo, sc3lang/*.txt) accepts only their own output hash.

Measured with scratch `cmpman.py` (non-Defaults rows that exist in both):

| Our manifest | Paths in common | Accepted | Refused |
|---|---|---|---|
| O:stage/release_1104_old/manifest.json | 160 | 156 | 4 (the 4 ENGLISH Sc3StringsPetitioner*.IXF) |
| O:stage/release/manifest.json (current) | 162 | 41 | 121 (incl. sc3mods, sc3perf, sc3netmod, sc3bigcity, sc3autosave, sc3overscroll, sc3restore, sc3simrun, sc3undo, sc3landfill, sc3lang/*, Apps/Sys/SYS.PAK, SC3KUApacheFlyover.dll, mods/netmod overlay files) |

So on a game with our current release installed their installer stops at planning. Files our installers own that
their package would replace when hashes match: Apps/SC3U.exe (sc3mods_patch.ps1 output, only if byte-identical to
their transform, not verified here), Apps/sc3mods.dll and the 9 shared mod DLLs, Apps/sc3lang/*, Apps/Sys/SYS.PAK,
Apps/SIMADV.DLL, the Petitioner IXFs (edited by O:re/scripts/community_patch.ps1:7-12), and `mods/netmod/**`
(our overlay). Our sc3mods_patch.ps1 keeps its backup at `Apps\SC3U.exe.orig` (sc3mods_patch.ps1:253); their
installer reads that file as a source of the original (CombinedInstaller.ps1:33) but does not write it.

## 7. Licences and notices

| Group (T:) | Notice |
|---|---|
| Notices/NanoFives-MIT.txt, Verified-Kits/*/Notices/NanoFives-MIT.txt | byte-identical to our O:LICENSE (HEAD and 11-04), including our scope paragraph that names only re/tools, re/scripts, re/analysis and trackers |
| SDK/, Verified-Kits/New-City-Forest/SDK | LGPL 2.1 (SDK/LICENSE.txt), SDK/Third Party Notices.txt |
| DDrawCompat-v0.5.3-source.zip, Notices/DDrawCompat.txt | 0BSD-style permission text |
| Verified-Kits/*/Notices/Zig-LICENSE.txt | Zig |
| Legacy-RC7/Hydro/LICENSE-plugin.txt | MIT, "Copyright (c) 2026" with no holder name |
| Legacy-RC7/Terrain/LEGAL-NOTICE.txt | fan-mod disclaimer, no licence grant |
| README.txt:51-53, Notices/Provenance.txt | "No blanket license is added", game rights stay with EA/Maxis |

Our files: our harness sources carry no per-file licence header (grep of O:re/harness/src for MIT/licence finds only
our own RCZERO / VALVESHUT credit lines, sc3perf.c:2206, 2368). The 57 identical nano-source files are unchanged, so no
header of ours was removed. Their derived files add a one-line attribution "(MIT)" naming NanoFives (e.g.
nano-native-keys/sc3nativekeys.c:1, sc3nativequery.c:1, mod_options.inc:1, sc3language.c:1-2,
sc3tripds-hints.c:2, Installer/Tools/ExecutableTransform.ps1:1). sc3resize.c is not shipped as a binary, only as source.

## 8. Preferences "Mod options" layout

The statement about 1080p overlap is not in the source tree (grep for "1080" / "overlap" finds only display-size code);
the overlap itself cannot be measured statically because the stock Preferences dialog size is not in their files.

### Theirs (sc3nativequery: nano-native-keys/mod_options.inc and includes)

- Entry: a "Mod options..." button on the stock page at `{14, h-40, 166, h-7}` (mod_options.inc:199), "Display..." at
  `{180, h-40, 332, h-7}` (display-controls-20261109/display_options.inc:26), both page 0. `h`/`w` = the dialog's local
  rect (+0x80). Footer on other pages: Back `{14,h-40,104,h-7}` (l.200), Defaults `{w-214,h-40,w-80,h-7}` (l.201-202),
  "Camera & tools..." `{110,h-40,w-224,h-7}` (mod_camera.inc:82).
- Page 1 (fixed y from the top, l.203-231): title y 42-62, Performance 69-87, FPS / profiler 91-109, FPS limit button
  115-148, Keyboard heading 161-179, two checks 183-201 / 207-225, Autosave heading 241-259, checks 265-283, interval
  button 291-324, OPT_ORIGINAL 298-316, note "OK applies..." 339-357. Also "Detailed RCI" `{240,122,...}`
  (extra_ui_options.inc:34-35, page 1 per l.53) and "Game features..." `{w-176,38,w-18,71}` (mod_switches.inc:33, visible on page 1, l.50)
  which shares y 42-62 with the title label `{18,42,w-18,62}`.
- Page 2 (mod_camera.inc:82-129): camera rows from y 72; Move / Build-over row at `235+lower` where `lower` is 24 when
  hints are loaded (l.107-118); "After restarting" heading at `236+lower`; restart rows at `263/286/309+lower`, so with
  hints and buildings both loaded the last row ends at y 375. Language button `{24,h-88,w-24,h-55}` on page 2 when
  `h >= 455` (extra_ui_options.inc:36, language_options.inc:27-30). "Landscape..." `{w-174,32,w-18,66}`
  (forest_options.inc:60, page 2, l.80).
- Page 3: salt check `{26,350,w-18,368}`, note `{26,376,...}` when `h >= 455` (saltwater_options.inc:24-36).
- Page 5: display controls y 72-318 (display_options.inc:27-32).
- No collision test: `add_button` places without a free-space check (sc3nativequery.c:118-131); `add_label` skips
  only when `stock_slot` is 0, and every options label passes 1 (mod_options.inc:203-231).
- Stock controls are hidden on pages 1+ and restored on page 0 (mod_options.inc:136-155).

### Ours (O:re/harness/src/sc3resize.c, MODSPAGE)

- Description sc3resize.c:8825-8838; switch `SC3RESIZE_MODSPAGE` (l.19232).
- Footer buttons are placed from the measured OK tick (id 0x02F95AD8): `mp_btn_y` puts their bottom on the tick's
  bottom, fallback y 434 (l.9007-9015). "Opciones de mods..." at x 6, w 150 (l.9391); "Volver" x 6, w 110 (l.9472);
  language button x 124, w 300 (l.9477).
- Content at fixed local coordinates (l.9351-9354: `MP_X0 18`, `MP_X1 30`): title y 40 (l.9393), "Activar mods..."
  button (292,34) w 176 (l.9395), Interfaz y 66 (l.9400), Rendimiento y 146 (l.9414), Move / Build-over at x 292
  y 164 / 182 (l.9423-9424), FPS limit row y 206-208 (l.9432-9433), Autoguardado y 232 (l.9438), checks y 250
  (l.9439-9442), interval y 272-274 (l.9443-9445), Camara y 298 (l.9448), push check y 342 (l.9459), "Al reiniciar"
  y 374 (l.9462), restart checks y 392 / 412 (l.9465-9470).

### Difference in one line

Ours is one page with two columns down to y 412 plus footer buttons aligned to the stock OK tick; theirs splits the
same options over up to 5 pages, each top-anchored from y 32-42 down to y 357-394, footer buttons at `h-40` regardless
of where the stock OK sits, and no overlap check.
