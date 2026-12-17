# STATUS langany (child, round 2026-12-17 simtropolis)

## goal
LANGSEL lists and loads any language folder under Res\Text (incl. CJK), text renders, mods' own text falls back to English.

## verdict (milestone 1, static) + deciding RVAs
- The engine already supports CJK natively. GZServiceD GetLanguageEnglishName 0x1000b450 (LM vt+0x3c, called by
  GetLanguageDirectoryName 0x1000b3ec = LM vt+0x38) maps 1..20, not 1..9: 10 Norwegian, 11 Finnish, 12 Hebrew,
  13 Russian, 14 Portuguese, 15 Japanese, 16 Polish, 17 SimplifiedChinese, 18 TraditionalChinese, 19 Thai, 20 Korean.
  LM vtable = GZServiceD 0x10014b5c (+0x14 AddAvailableLanguage 0x1000aab8, +0x1c ConvertLanguageIDToLanguageType
  0x1000abb3 (LCID 0x411->15, 0x404/0xc04->18, 0x804->17, 0x412->20, 0x41e->19), +0x20 GetCurrentLanguage 0x1000aaf5,
  +0x24 SetCurrentLanguage 0x1000aaf9 (setlocale + _setmbcp(-4)), +0x28 CanSwitchToLanguage 0x1000af7e (set at LM+0x20)).
- A language is available only if Res\Text\<DirName(n)>\SC3StringsApp.IXF exists [cSC3App::FindAndRegisterAllAvailableLanguages 0x00405de7].
- Fonts: cSC3App::ctrlmgr_setup 0x0040efd8 loads Res\Text\<DirName>\font12j.fon + font16j.fon (15), font16gh.fon (17),
  font16b5.fon (18), font20th.fon (19), font12k.fon + font16k.fon (20) instead of the .fbf set. GZServiceD font sys
  FUN_100058d2 / FUN_100057a6: when the current language is 15/17/18/19/20, a ".fon"/".FON" name makes the DBCS
  bitmap font class (ctor 0x100085c6 / 0x10008510, vtable 0x1001499c); loader FUN_100089b7 reads a 14-int trailer
  (codepage at [1]); lead-byte test FUN_10008bcc and glyph index FUN_10008851 for code pages 932/936/949/950 (874 Thai);
  draw FUN_100092e5 combines lead + trail bytes across two per-byte calls (static DAT_10019bb4), 1-bit glyph rows
  (FUN_10008b16). GZWin text edit has IsLeadByte 0x00445f29.
- GDI font class FUN_10011719 = 256 single-byte cells only (DEFAULT_CHARSET); not used for CJK.
- NATIVETEXT / MENULBL detour only the single-byte glyph draw GZServiceD 0x10006e54; DBCS fonts never reach them, so
  CJK text draws stock (resampled, not re-rendered sharp). Not broken.
- Why LANGSEL misses CJK today: k_lang_ids lacks 17..20, and a folder whose SC3StringsMenu.IXF has no known
  "Load City" marker is skipped (`if (!hit) continue;`).

## built
- sc3resize.c LANGSEL/LANGANY: lists any Res\Text folder with SC3StringsApp.IXF (number by name, .fon files, menu marker,
  else 1); non-standard folder names served through an LM vt+0x38 patch for that number + AddAvailableLanguage; labels
  for 10..20; ASCII-folded caption while a DBCS language runs. SC3RESIZE_LANGANY=0 = old rule.
- sc3mods_lang.c: unknown title -> code from the game's language number (RZ::LM 0x0047048f, vt+0x20); tables converted
  to that language's code page; en.txt fallback.
- re/tools/fon_make.py (test font writer, DBCS .fon format), verify/langany/make_fake_lang.py (fake folder builder).

## proven game-side vs static only
Game-side (verify/langany/RESULTS.md): fake JapaneseTest folder picked, redirected, Shift-JIS menu + Preferences title
rendered by the game's DBCS font path, mods page in English with readable button, ASCII fold, FRENCH unchanged.
Static only: Traditional Chinese (950) and the real EA packs (not available).

## blocked on
none

## files owned
- re/harness/src/sc3resize.c
- re/harness/src/sc3mods_lang.c
- re/tools/fon_make.py (new)
- verify/langany/make_fake_lang.py (new, in MAIN)
- verify/langany/RESULTS.md (new, in MAIN)
- re/sessions/STATUS_langany.md (this file, in MAIN)
- NOT to commit: verify/langany/owner_shots/ (local shots), dev/langany/tree/Apps/Res/Text/JapaneseTest (test assets)

## game-harness need
one game in dev\langany\tree

## asks of other sessions
none
