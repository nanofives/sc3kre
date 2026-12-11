# STATUS rel1211: release prep sc3mods-2026-12-11 + Simtropolis post

## goal
Prepare (not publish) sc3mods-2026-12-11 from main 4449ae6e: 13 DLLs, stage\src packages, stage `stage/release_1211`,
main zip + extras as a separate download, smoke test on the staged files, Simtropolis post. Record:
`verify/mods_release_1211/RESULTS.md` (publish commands in its section 11).

## verdict
Ready to publish as THREE GitHub assets (owner call): the extras folder zips to 2.295 GiB, over GitHub's 2 GiB limit, so
it is split by look family.
- `stage/sc3mods_2026-12-11.zip` 331,240,130 bytes, SHA-256 63C884CC...8DA1B081
- `stage/sc3mods_2026-12-11_extras_1.zip` 1,249,756,567 bytes (long / suspension looks), 4B17FA5B...3441F39F8
- `stage/sc3mods_2026-12-11_extras_2.zip` 1,214,540,389 bytes (arch looks, viaduct, avenue add-on), 6F07F06C...DF91A5F7
All testzip clean, every entry byte-checked against its source. Overlay 356,652,754 -> 446,110,780 bytes.

## built
- 13 of 13 DLLs, `stage/build_1211`. Changed vs 12-10: sc3resize, sc3netmod. `stage/bins_1211`. Jotti 0 of 13 on both.
- stage\src: bridge_onepiece 0.5.1, avenue_bridge 0.5.0, 4 bridge_deco_* 0.2.1, tunnel_twin 2.2.0, bridge_underpass_forms
  0.1.0 (backup `stage/src_backup_rel1211`). Validate exit 0, selftest 47 ok.
- Stage `stage/release_1211`, label 2026-12-11, 3,990 files; vs LAN 12-10: 76 added, 281 changed, 0 removed.
- Extras: 7 looks (material looks with their `_under` package) + avenue_underpass_more; 58 of 58 README switches exact.
- Post: `verify/mods_release_1211/simtropolis_post_1211.html` (4.6 MB, 35 pictures) + `_links.html`.

## proven game-side
Old lab save converts at load and equals owload's tested load (0 of 1,211 cells differ), save / reload 0 differ, stock
arch / long crossing forms restore, Berlin wide portals (2.2 art), PARTCOST ($20 for 2 lit of 26 cells), stock game opens
the new saves, arch_green look by its README keeps its crossing pieces.

## blocked on
nothing

## files owned (never committed by me)
- `verify/mods_release_1211/**` (logs, pictures, dumps and work data stay local; commit list in RESULTS section 11)
- `re/sessions/STATUS_rel1211.md`

## game-harness need
done: harness claimed and released as rel1211, my PIDs only, no BMP dumps left

## asks of other sessions
none
