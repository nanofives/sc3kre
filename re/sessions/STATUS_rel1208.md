# STATUS rel1208: release prep sc3mods-2026-12-08

## goal
Prepare (not publish) sc3mods-2026-12-08 from main 863b205d: 13 DLLs, stage\src packages (avenue_bridge 0.4.0, bridge
packages per the owner's order), stage\release_1208, zip, AV check, combined smoke, NOTES / README / FORUM_POST.

## verdict
**Ready to publish (2026-12-08, main 7a29ac73).** One zip `stage/sc3mods_2026-12-08.zip`, 688,394,970 bytes, 1,190
entries, SHA-256 E1E44857...B672DF6E, optional looks in `extrasridge_looks`. sc3netmod rebuilt with lowbank (FBWATER),
restaged (only sc3netmod.dll changed vs the first stage), smoke pass 2 (Force bridge across water, unchanged paths, undo,
save / reload, stock load, one extras switch and the way back from the unzipped zip) all PASS. Record:
`verify/mods_release_1208/RESULTS.md` (section 10 = publish commands for one zip). No publish, no commit, no LAN deploy.

## built
- `stage/build_1208`, `stage/bins_1208` (5 new DLLs + 8 x 12-06 bytes + sc3natworld.bin)
- `stage/src`: avenue_bridge 0.4.0, bridge_onepiece 0.3.0, bridge_onepiece_rail 0.1.0, 4 x bridge_deco_*, Brick Lane
  rebuilt after them. Backup `stage/src_backup_rel1208`.
- `stage/release_1208` (3,754 files), `stage/zip_1208`, `stage/sc3mods_2026-12-08.zip` (132,050,526 bytes, SHA-256
  755EC45E...52E661B0)
- optional looks: `stage/alt1208/<8 trees>`, `stage/bridge_looks_1208/<7>`, `stage/sc3mods_2026-12-08_bridges_<7>.zip`

## proven game-side vs static only
Game-side on the staged files: menu buttons animate and open, sharp labels x1.5, Styles lists Brick Lane, New City
Huge 512, Berlin + Europolis 1024 10-min soak / save / reload, TAB modes, decorated one-piece avenues over water (arch,
plain), forced bridges on land (spans 5, 12), forced tunnel, mods pages es + en, a 12-06 save loads, new saves load in
the stock game, an optional look applied by the README steps, the stock-looks way back.
Static only: all 56 look switches (hash simulation). Not done: long-band and boulevard bridges built by drag, rail pair.

## blocked on
Nothing.

## files owned (MAIN, not committed)
- re/sessions/STATUS_rel1208.md
- verify/mods_release_1208/{RESULTS.md,NOTES.md,FORUM_POST.md,readme_new_in.txt,bridge_look_readme.txt,
  manifest_compare_vs_lan1206.txt,check_staged_stock.txt,check_patched.txt,zip_check.txt,jotti_results.json,jotti.log,
  mkzip.log,stage.log}, verify/mods_release_1208/work/*.py|*.sh (scripts)
- local only: verify/mods_release_1208/{owner_shots,logs,work/shots,work/*.txt}

## game-harness need
None left. Claim released, no game running.

## owner calls
1. Optional bridge looks: separate assets (prepared) or `extras\` inside the zip (+ about 560 MB).
2. LAN players lose an applied look at the next update.
3. In-game switch for bridge looks.
4. Force bridge across water the game will not bridge (low banks) did not build.
5. Derived package versions not bumped.
6. VOICE.md not found at Proyectos\VOICE.md.

## asks of other sessions
None.
