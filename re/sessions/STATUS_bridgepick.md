# STATUS bridgepick (round 2026-12-09, item 6)

Owner: "si al construir un puente la longitud permite varios tipos que al elegir si o no el panel muestre que tipo de
puentes hay disponibles". Branch child/bridgepick, workspace `dev\bridgepick\{wt,tree,inst}`.

## goal
When a road (or rail) bridge span fits more than one bridge type, the bridge question shows the types that fit (name,
picture, price), default = the stock pick, Sí builds the picked one for that drag (all rows of an avenue).

## verdict + deciding RVA
DONE, merge-ready. SIMNTWRK FUN_1000122a question call 0x100014fc (`call [eax+0x140]`): ESI = the matched record + 0xc,
[ebp-0x24] = water cell count, [ebp+0xf] = axis, [ebp+0x10] = netType; the decode after the question reads only ESI
[CONFIRMED @ 0x10001468..0x10001620]. The call is patched; on Sí ESI points at the picked record.

## built
- sc3netmod BRIDGEPICK: candidates (game vector + shipped records, minLen <= L), ESI swap, batch for avenue rows, hidden in
  multiplayer, skipped for a forced span with networks under it. Off `SC3NETMOD_BRIDGEPICK=0`.
- sc3resize window (modal cGZWinGenDlg, DoModalWin), rows + picture + price x rows + Sí / No; mods page row (page 2).
- 26 text keys in 7 languages; pictures tool (16 BMPs).

## proven game-side vs static only
Game-side: 18 / 10 / 7 / 6 / 4-cell spans over water, both axes, default Sí, other types picked, No, Force bridge on
land, avenue (real Road-tool drag, one window, SPB one-piece), save / reload (0 differences), stock game load, rail (no
window), English, mods row + off switch, Big One 1024 (forced). Static: multiplayer (never shown: `sc3mp_running`).
Details: `verify/bridgepick/RESULTS.md`.

## blocked on
none

## files owned (worktree dev\bridgepick\wt)
NEW: re/harness/src/sc3netmod_bridgepick.c, re/harness/src/sc3resize_bridgepick.c, re/tools/netmod/bridgepick_thumbs.py,
re/tools/netmod/bp_drive.py.
Changed: re/harness/src/sc3netmod.c (+3), re/harness/src/sc3netmod_forcebridge.c (+2, sc3_force_bridge_batch only),
re/harness/src/sc3resize.c (+3), re/harness/lang/{es,en,de,fr,it,nl,sv}.txt, re/analysis/BRIDGE_TYPES.md (section 7).
MAIN: verify/bridgepick/RESULTS.md, this file. Pictures (not committed): verify/bridgepick/owner_shots/.

## game-harness need
own tree only. The MAIN harness claim was held by ftberlin the whole time; this stream used only its worktree, tree and
inst (no MAIN harness build or link).

## asks of other sessions
- roadpanel2: keep `g_rdm_inb` / `g_rdm_ask_rows_left` (agreed).
- underbridge2: keep `g_fb_on` / `g_fb_nunder` / `g_fb_batch` (agreed); my edit in forcebridge.c is only in
  `sc3_force_bridge_batch`.
- release: generate the 16 pictures into the stage (`bridgepick_thumbs.py --out <stage>\mods\netmod\bridgepick`).
