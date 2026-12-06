# STATUS relprep1205 (child of the multiplayer round orchestrator)

## goal
Prepare sc3mods-2026-12-05c (zip + LAN stage + notes). Do NOT publish, push, swap stage/release or deploy.

## verdict
Build ready, all smoke tests PASS incl. r5 (hospital beds, bus stop not red, º cycle, Q residential). Ready to publish
once the orchestrator scrubs origin/main..main (scrub list: RESULTS section 5, 94 screenshot files + 3 text hits).

## built
- Final source main 09dcdd14 (b63c83aa + leak fixes). sc3resize 868,352 (d0ea9f12...), sc3mp 503,808 (ef800bb9...),
  sc3netmod 564,736 (32e077e1...), other 10 = lanmp2 bytes. 655-key tables.
- stage/release_1205c: 3,718 files, 791.7 MB. vs LAN 12-05b: 10 changed. vs 12-02b: 127 changed, 3 added.
- stage/sc3mods_2026-12-05c.zip: 111,785,371 bytes, SHA-256 E6674894...48B16F74, 238 entries.

## proven game-side
Globe -> Multiplayer window (es final, en on 373fd2ce), ghost + scan-0x29 style key + CAPHINT label, two60 61/61 +
saves identical, Load City x2 Frankfurt + Europolis 1024, owner junction grids = lanmp3, soak. Jotti 0 of 13 on all 13.

## blocked on
Orchestrator: history scrub (owner_shots + mpgameover/explore/shots, public-address octet from 128e1578, home path from f941e665,
192.168.68.1 from 128e1578), then commit the section 6 files, then the publish + LAN deploy commands in RESULTS section 8.

## files owned
- dev/relprep1205/wt: verify/mpinet/PLAYER_GUIDE.md (uncommitted guide fixes, = the zip's copy)
- re/sessions/STATUS_relprep1205.md, verify/mods_release_1205c/** (commit list in RESULTS section 6)
- stage/build_1205c, stage/build_1205c_b, stage/bins_1205c, stage/bins_1205c_a, stage/release_1205c, stage/zip_1205c,
  stage/sc3mods_2026-12-05c.zip (gitignored)
- dev/rel1205c (smoke-test tree)

## game-harness need
None left. Harness claim released at the end.
