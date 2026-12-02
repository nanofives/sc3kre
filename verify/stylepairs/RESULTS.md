# stylepairs: two of three styles (2026-12-02)

Asked on Simtropolis (thronekidd mixes EU+NA and Asia+EU in his own package). Verdict: **done and checked in game.**
Options > City Properties (and New City, same dialog class) now has a row of five radios under the Buildings icons:
Picked / All 3 / NA+EU / NA+Asia / EU+Asia. The city saves the choice. Old saves load as before.

## What changed

- The Mix flag of the stylepick save record (third value of `{0x0525A6B9, 0x4525A6E2, 0x5354594C}`) is now a mode:
  0 picked style only, 1 all three, 2 NA+EU, 3 NA+Asia, 4 EU+Asia. Old saves hold 0 or 1 and load unchanged
  (log `no saved style` for pre-stylepick saves still loads mix on). A build without this change reads a pair as "mix on".
- Family filter (`sp_filter`, sc3netmod_stylepick.c): the wanted set S of {N, E, A} comes from the mode. A European or
  Asian copy grows when its style is in S. The North American look grows when N is in S, or when no wanted style has a
  copy of that building (the fallback the single-style rule already had). Weights are the BUILDFAM weights, only members
  are left out, so "equal weights as the mix uses them".
- sc3resize SPMIX: the Mix checkbox became the radio row (`mp_group`), at local (245, 256), 390 px wide, read back on OK
  and handed to sc3netmod before SetCityScheme. Same switches: `SC3RESIZE_SPMIX=0`, `SC3NETMOD_STYLEPICK=0`.
- Strings: `resize.sp_mix` replaced by `sp_one`, `sp_all`, `sp_ne`, `sp_na`, `sp_ea` in 7 tables (`sc3lang.py check` clean,
  470 keys). The pair names are the same in all languages (NA+EU, NA+Asia, EU+Asia) because the row has about 80 px per
  radio. de / fr / it / nl / sv words for Picked / All 3 are mine, for review.

## Growth per pair (Sacramento, set 0, speed 4, `[churn] anarchy_res=5000 anarchy_com=5000`, autosave every 90 s)

`re/tools/netmod/stylepick_count.py <before> <after>`, "new" = a building not on that cell with that key in the earlier save.
NA look = base + base-re-skinnable (a base id draws North American in set 0).

| Pair | Save pair | New NA look | New European | New Asian |
|---|---|---|---|---|
| NA+EU | ne_0 -> ne_1 | 4,549 (1,421 + 3,128) | 3,190 | 0 |
| NA+EU | ne_1 -> ne_2 | 4,236 (1,186 + 3,050) | 2,953 | 0 |
| NA+Asia | na_0 -> na_1 | 4,407 (1,245 + 3,162) | 0 | 2,835 |
| NA+Asia | na_1 -> na_2 | 4,648 (1,347 + 3,301) | 0 | 2,915 |
| EU+Asia | ea_0 -> ea_1 | 1,359 (base, no copy in E or A) | 3,391 | 3,061 |
| EU+Asia | ea_1 -> ea_2 | 1,515 (base, no copy in E or A) | 3,264 | 2,904 |

Each pair grows exactly its two styles: the missing style has 0 new buildings, and in EU+Asia the re-skinnable base
buildings (the ones with a European or Asian copy) have 0 new, only the 1,359 / 1,515 buildings no wanted style
re-skins grow as base. Every save carries `stylepick record: ... mix 2 / 3 / 4` (the mode).

## Other checks

- **Dialog**: Spanish (`sp_dialog_es_all.png`, `dlg_ne.png`, `dlg_na.png`, `dlg_ea.png`) and English (`sp_load_ne_en.png`,
  `SC3MODS_LANG=en`) both fit, the row ends at x about 565 of 639. Click NA+EU then OK logs `SetCityScheme from City
  Properties ... style North American + pair NA+EU`, no progress window, no re-skin.
- **Save / load**: `Pair NE` (a copy of ne_2) loads with `stylepick: load: the city has a saved style` and the dialog opens
  with NA+EU ticked (`sp_load_ne_en.png`, log `SPMIX> ... mode 2`).
- **Old saves**: the original Sacramento (no record) still loads `mix on` (log `no saved style ... + mix (all three)`),
  shown as "All 3" in the dialog.
- **Mods off**: `sc3dev run -Stock` loads a save with mode 4 (`sp_stock_load.png`), no fault.

## Not checked

- New City window (same dialog class, same code path as City Properties: the radio row is added by the same
  message hook). Not opened this round because of the one open New City crash in `verify/stylepick/RESULTS.md`.
- French / German / other languages on screen (row text is short: "Picked / All 3" equivalents, pair names fixed).
- Fonts: radio text overlaps nothing at 800x600. At larger HUD scale the dialog scales as a whole (stylepick behaviour).
- Pair growth in a city on a European or Asian skin (needs `style_mix` 1.1.0 copies in the stage source, see
  `verify/stylepick/RESULTS.md` "Not checked").

## Files

From `dev/stylepairs/wt` (commit by path): `re/harness/src/sc3netmod_stylepick.c`, `re/harness/src/sc3resize_stylepick.c`
(both gitignored: `git add -f`), `re/harness/src/sc3resize.c`, `re/harness/lang/{de,en,es,fr,it,nl,sv}.txt`,
`re/tools/netmod/stylepick_count.py`. MAIN: `verify/stylepairs/RESULTS.md`, `re/sessions/STATUS_stylepairs.md`.
Not to commit: `verify/stylepairs/owner_shots/*.png`, `verify/stylepairs/saves/`.
