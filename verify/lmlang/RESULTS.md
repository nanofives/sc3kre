# RESULTS - lmlang (round 3, 2026-12-01): the landmark petition follows the game's language

Workspace `dev\lmlang` (branch child/lmlang from main b025c017), LIVING-PC. Brief: `re/sessions/ROUND_2026-12-01_landmarks.md`
"Stream lmlang". Orchestrator scope call 2026-12-01: the twin is opt-in per package, set only on landmark_petitions.

## 1. Cause

| fact | evidence |
|---|---|
| The game reads `Res\Text\English` on this install | `reg query HKLM\Software\[WOW6432Node\]Electronic Arts\Maxis\SimCity 3000 Unlimited /v Language`: not found. Missing value = default folder English (memory project-langsel-language-picker, FUN_00406c06, GZServiceD 0x1000b450). In game: every text open in `sc3netmod.log` is `...\Res\Text\English\...` |
| That folder holds Spanish | record {0x2026960B, 0x029541F4, 0x14E} of `ENGLISH\SC3StringsWindow.IXF` = "Preferencias" (`ixf_parse.py --find 0x029541f4:0x14e`); `English-UK` = "Preferences". Same note in `re/tools/ixf_parse.py` header |
| The mods' text is Spanish because they read that record | `sc3mods_lang.c` lang_decide: SIMUI 0x1008ebbd(0x14e, 0x29541f4) -> title -> code. `sc3mods.log`: `game text language: "Preferencias" -> es` |
| netpack serves English there | `netpack.py _names`, commit 70e08d1e (2026-11-17, owner "English only"): the ENGLISH folder takes the `*` / English-UK text. Why: US-English games read that same folder and the release showed them Spanish piece names and a Spanish Engineer's Report question (`ROUND_2026-11-17b_leak1024_dbvx.md` "Owner calls", `verify/mods_release_1118/RESULTS.md`) |

So the folder name cannot tell a US game from the owner's Spanish install: any install-time choice is wrong for one of them.
The language has to be decided at run time, from the folder's content, the way the mods decide theirs.

## 2. Fix

- **netpack** (`re/tools/netmod/netpack.py`, schema `netpack.schema.json`): new manifest key `"lang_twin": true`. For a package
  that sets it, every file netpack writes into `Res\Text\ENGLISH` also gets a twin with the manifest's `"ENGLISH"` values at
  `mods\netmod\overlay\langtwin\es\Apps\Res\Text\ENGLISH\<same name>`. The `Text\ENGLISH` file itself is unchanged (English,
  the 2026-11-17 rule). A twin is written only when at least one of its records differs. Overlay mode only (dropped in
  direct mode, where nothing could serve it). Without the flag nothing changes.
- **sc3netmod** (`re/harness/src/sc3netmod_langtwin.c`, 3 call lines in `sc3netmod.c`): LANGTWIN, in the OVERLAY block. An
  open of overlay file `Apps\Res\Text\<F>\X` is served from `langtwin\<code>\Apps\Res\Text\<F>\X` when that twin exists and
  `<code>` is folder F's language: `SC3MODS_LANG`, else `<mods dir>\sc3resize.ini [hud] lang`, else F's own Preferences
  title read from `SC3StringsWindow.IXF` (the record sc3mods uses; read from the file because the game opens its text before
  SIMUI.DLL is mapped). Off: `SC3NETMOD_LANGTWIN=0`. Export `sc3netmod_langtwin()` = the language ENGLISH twins are served in.
- **sc3resize** (`sc3resize_lmlock.c` PETITION): the "%d landmarks, among them %s" phrase is English only when the mods are
  in Spanish and no Spanish twin is served (older sc3netmod, switch off, package without twins); else the mods' table.
- **lmpet_pack.py**: writes `"lang_twin": true`; manifest regenerated (`--check`: up to date).

## 3. In game (Madison, `dev\lmlock\work\runC\lmpet_saved.sc3` copy, LMLOCK on, Huge petition unanswered in the save)

| case | log | picture |
|---|---|---|
| Spanish game (tree as staged) | `langtwin: Res\Text\English Preferences title "Preferencias" -> es`; the 4 petition files (026DD322, 826DD2D0, C26DD29B, C26DD2AB) served from `langtwin\es`; `LMPET> petition 0x4C4D5004 shown: 32 edificios destacados, entre ellos Ayuntamiento de San Francisco` | `owner_shots\01_es_meet_list.png` (list item "Aprobados nuevos edificios destacados: Enormes"), `02_es_petition.png` (Comisión de Patrimonio Urbano, message and phrase in Spanish, ticker "La comisión de patrimonio aprueba nuevos") |
| English game (same tree, `Text\ENGLISH` replaced by a copy of `English-UK`, no language override) | `Preferences title "Preferences" -> en`; 0 twins served, the petition files from `overlay\Apps\Res\Text\ENGLISH`; `shown: 32 landmarks, among them San Francisco City Hall`; sc3mods `"Preferences" -> en` | `03_en_meet_list.png` ("New Landmarks Approved: Huge"), `04_en_petition.png` (City Heritage Commission, English) |
| Spanish game, `SC3NETMOD_LANGTWIN=0` | `langtwin: off`; `SC3StringsNetpack_826DD2D0.IXF` from `overlay\Apps\Res\Text\ENGLISH` (English, the old behaviour) | |
| Other packages on the Spanish game | the piece-name file `SC3StringsNetpack.IXF` and highway_ask's `SC3StringsNetpack_029541F4.IXF` are served from `overlay\Apps\Res\Text\ENGLISH`, not a twin | file-level check, no picture of a piece name or the question |

Offline: the tree's overlay rebuilt by `netpack.py install landmark_petitions` (26 packages, 163 files) against `stage\src`'s
overlay: every file of the other 25 packages is byte-identical. The only differences are the 28 new petition IXF, `Apps\Sys\SYS.PAK`
(the petition's `[DBSegments]` lines and PetitionerExtraInfo rows) and the new `langtwin\` folder (4 files, landmark_petitions only).
`netpack.py build highway_ask`: its `Text\ENGLISH` file is byte-identical to stage/src's, and it gets no twin.

Not run in game: French, German, Italian, Dutch, Swedish (their records are in the package, one file per folder, untouched
by this change), a US-English install with a real ENGLISH folder (simulated here by the English-UK copy).

## 4. If the owner turns `lang_twin` on for the other packages

The flag, then `netpack.py install <pack> --tree <stage source>` (any install rebuilds the whole overlay). On a Spanish game
the twin shows the manifest's `"ENGLISH"` value instead of the English one. On a US game nothing changes. Counted from
`stage\src\mods\netmod\packs\*\manifest.json` (names = piece names in the query window and the tool tips; texts = dialog text):

| package | changes | first example (English -> twin) |
|---|---|---|
| avenue_dbv_t | 116 of 116 piece names | "Avenue junction" -> "Cruce de avenida" |
| avenue_diagonal_t | 22 of 22 | "Avenue junction" -> "Cruce de avenida" |
| avenue_diamond | 12 of 12 | "Avenue ramp junction" -> "Cruce de avenida con rampa" |
| avenue_ends | 15 of 15 | "Avenue junction" -> "Cruce de avenida" |
| avenue_junctions | 79 of 79 | "Avenue (one way)" -> "Avenida (un sentido)" |
| avenue_lanes | 18 of 35 | "Avenue (one way)" -> "Avenida (un sentido)" |
| big_roundabout | 27 of 27 | "Roundabout (3x3)" -> "Rotonda grande" |
| boulevard | 84 of 84 | "Boulevard" -> "Bulevar" |
| boulevard_diagonal | 42 of 42 | "Boulevard junction" -> "Cruce de bulevar" |
| boulevard_junctions | 77 of 77 | "Boulevard crossing" -> "Cruce de bulevar" |
| boulevard_slopes | 12 of 12 | "Boulevard (one way), slope" -> "Bulevar (un sentido), pendiente" |
| diagonal_avenue | 198 of 198 | "Diagonal avenue" -> "Avenida diagonal" |
| diagonal_boulevard | 157 of 291 | "Diagonal boulevard avenue bend" -> "Curva de bulevar diagonal" |
| diagonal_xnet | 70 of 70 | "Diagonal avenue level crossing" -> "Paso a nivel de avenida diagonal" |
| highway_ask | 2 texts (the Engineer's Report question) | "Do you want to build a highway interchange for %s? ..." -> "¿Quieres construir un enlace de autopista por %s? ..." |
| highway_avenue | 24 of 24 | "Highway to avenue (exit, deck)" -> "Highway Onramp" |
| highway_scurve | 108 of 108 | "Highway S-curve S2 0,0" -> "Highway" |
| hwt_trumpet | 114 of 114 | "Highway T (junction +0,-4)" -> "Highway Interchange" |
| hwx_cloverleaf | 52 of 52 | "Cloverleaf ramp +2,-2" -> "Highway Interchange" |
| road_slope_ends | 24 of 24 | "Road End (uphill)" -> "Fin de Carretera (cuesta arriba)" |
| roundabout | 2 of 2 | "Roundabout" -> "Rotonda" |
| bat_slots, highway_dd_cloverleaf, highway_diagonal_cloverleaf, style_mix | nothing (no separate "ENGLISH" value) | |

Docs to change with that call: lmdocs wrote "The road mod's own questions and piece names stay in English on every game" (buildings guide, "The petition", "Language").

Note for that call: in highway_avenue, highway_scurve, hwt_trumpet and hwx_cloverleaf the `"ENGLISH"` values are English
stock-style names ("Highway Onramp", "Highway", "Highway Interchange"), not Spanish. With the flag those packages would show
the generic names on a Spanish game, so they would want Spanish values written first.

## 5. Checks

- `netpack.py validate landmark_petitions`: OK. `lmpet_pack.py --check`: up to date.
- `netpack.py selftest` (U1..U12, in a test slot): `0 failure(s)`, 47 checks, run on a hard-linked copy of my tree without
  `mods\`. A first run with `--stock dev\lmlang\tree` failed only "U1 overlay: mods\ removed with the last package", and then
  stopped before the direct-mode half. That tree already holds `mods\` (the release overlay). The byte-identical round trip
  just before that check passed.
- Builds: `sc3dev build lmlang -Mods sc3netmod` and `-Mods sc3resize`, no errors.
- Game PIDs: 4176 (es), 19216 (en), 3228 (switch off): all started by `sc3dev run lmlang`, all stopped by PID.

## 6. All 22 packages (owner 2026-12-01: "All 22 packages")

Every package with Spanish text follows the game's language. A US-English game stays as it is: the `Text\ENGLISH` files
do not change, the twins only add files. Worktree brought level with main 8a23e7c3 first (fast-forward).

### 6.1 What changed

- `"lang_twin": true` in the 21 manifests of section 4 (`re/tools/netmod/examples/<pack>/manifest.json`, one line after
  `"netpack": 1`), and in the 12 build scripts that write a manifest from scratch, so a rebuild keeps it:
  avdiamond_build, avends_build, avslope_paint, bigrbt, boulevard, bvdiag_build, bvx, diagbv, hwsc_build, hwt_build, hwx_build,
  xnet_build. The others (avdiag_build, hwlight and the hand-kept manifests) read the manifest and write it back, keeping the key.
- The four highway packages had English stock names as their `"ENGLISH"` values. Their Spanish now comes from **the game's own
  Spanish strings**: the records of `Res\Text\English-UK\SC3StringsBuildings.IXF` (group 0xA1096A4F) whose text is that English
  name, read at the same key in the Spanish `Res\Text\ENGLISH\SC3StringsBuildings.IXF`. Each English name maps to one Spanish text:

  | package | values | English stock name | records | Spanish (game) |
  |---|---|---|---|---|
  | highway_avenue | 24 | Highway Onramp | 15130..15141 (12) | Incorporación autopista |
  | highway_scurve | 108 | Highway | 109 records (73 .. 18087) | Autopista |
  | hwt_trumpet | 114 | Highway Interchange | 15107..15128 (22) | Nudo de autopista |
  | hwx_cloverleaf | 52 | Highway Interchange | 15107..15128 (22) | Nudo de autopista |

  The git history is no source: before 70e08d1e these packages served the same English names in the ENGLISH folder. The three
  generators (hwsc_build, hwt_build, hwx_build) write the Spanish values too. So on a Spanish game these pieces read as the
  stock pieces do ("Nudo de autopista"), while the English game keeps the detailed names ("Highway T (ramp +5,+2)").
- **No Spanish source, English on a Spanish game too** (no new translation written): avenue_lanes 17 of 35 names ("Avenue (one
  way), slope" x8, "... rail crossing" x2, "... power line crossing" x2, "... highway crossing" x2, "... under a highway" x2,
  "Avenue corner (one way)"); diagonal_boulevard 134 of 291 ("Diagonal boulevard", its "ENGLISH" value is the same English
  text). No package text anywhere has a Spanish value for these strings. Both packages keep the flag for the rest.
  bat_slots, highway_dd_cloverleaf, highway_diagonal_cloverleaf and style_mix have no Spanish text: no flag, unchanged.
- `netpack.py remanifest <pack>... --tree T` (new): gives installed packages a new `manifest.json` and rebuilds the outputs once,
  keeping each installed copy's art (package art is gitignored, so a worktree's `examples\<pack>` may not hold it). The ledger's
  `manifest_sha256` / `version` are updated. Uninstall + install would rebuild twice per package (42 rebuilds).

### 6.2 English side unchanged (my tree = stage\src's 25 packages + landmark_petitions)

Before / after `remanifest` of the 21 packages (13 min 9 s, one rebuild): overlay 163 -> 165 files, **0 changed, 0 removed**, all 6
`Apps\Res\Text\ENGLISH\*` files byte-identical, SYS.PAK identical. Added: `langtwin\es\Apps\Res\Text\ENGLISH\SC3StringsNetpack.IXF`
(1,792 piece names, the same ids as the English file, 1,253 of them Spanish) and `...\SC3StringsNetpack_029541F4.IXF` (the 2
question texts). Every other file of the release (art, rules, tables, other languages' folders) is untouched.

### 6.3 In game (showcase city `verify\showcase\showcase_built.sc3`, a copy, never saved; query window "?" on a cell)

| item | cell / how | Spanish game | English game (Text\ENGLISH = English-UK copy) |
|---|---|---|---|
| road piece (boulevard, ROAD network) | (103,87), 20701 | "Bulevar" `06` | "Boulevard" `11` |
| avenue piece | (116,27), 21700 avenue_lanes | "Avenida (un sentido)" `07` | "Avenue (one way)" `12` |
| highway piece | (62,150), hwt_trumpet 212xx (stock 15051 next to it reads "Autopista") | "Nudo de autopista" `08` | "Highway T (ramp +5,+2)" `13` |
| roundabout | (171,15), 20400 | "Rotonda" `05` | "Roundabout" `10` |
| highway_ask question | two posted Highway drags crossing on open land, log "asking for the X cloverleaf at (119,176) ... = 5100" | "Informe de Ingeniería: ¿Quieres construir un enlace de autopista por §5,100? Si eliges No, solo se construye un puente." `09` | "Engineer's Report: Do you want to build a highway interchange for §5,100? If you choose No, only a bridge is built." `14` |
| petition | section 3 (landmark_petitions files byte-identical in this overlay) | `02` | `04` |

Pictures: `MAIN\verify\lmlang\owner_shots\05..14` (numbers in the table). Spanish log: all 6 netpack text files served from
`langtwin\es` (`verify\lmlang\work\es22_sc3netmod.log`). English log: title "Preferences" -> en, 0 twins served. Both questions
answered No (bridge). A road_slope_ends piece ("Fin de Carretera") is not in the showcase city: not run in game.
Game PIDs 19108 (es), 6328 (en): started by `sc3dev run lmlang`, stopped by PID.

### 6.4 Checks

- netpack selftest (test slot, a hard-linked copy of the tree without `mods\`): `0 failure(s)`, 47 checks. `remanifest` itself
  is not in the selftest; it was run for real on my tree (6.2: 21 packages, ledger updated, outputs as listed).
- Suite, the steps that check the changed page (`SUITE_ONLY=sync_css|sc3font|build_fonts|fonts_inline`, test slot): 4 of 4
  passed, 21 s (`verify\lmlang\work\suite_docs.log`). The bld / pack groups (which `SUITE_CHANGED` selects for any change under
  `re/tools/netmod/`) were not run: they need the SC4 inputs, and a package without the flag builds byte-identical (6.2).
- Docs: `docs/buildings/index.html` and `MAIN\verify\bldpack\work\guide_template.html`, paragraph "Language" of the petition:
  the sentence "The road mod's own questions and piece names stay in English on every game" replaced by the new behaviour and
  its limits. README.md has no such sentence (it says the mods' text follows the game's language): unchanged.
