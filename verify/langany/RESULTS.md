# langany: any language folder in the picker (CJK included), 2026-12-17

Verdict: done. LANGSEL lists every `Res\Text` folder that holds `SC3StringsApp.IXF`, whatever its name, and loads it.
Japanese text renders through the game's own DBCS font path. The mods' text falls back to English in the game's code page.
We ship no EA language files. The test used a fake folder I built myself (English-UK copy, Shift-JIS strings I wrote,
a font rasterized from Windows' MS Gothic).

## What the game already does (static, cited in re/sessions/STATUS_langany.md)
- Language numbers 1..20 (GZServiceD 0x1000b450): 15 Japanese, 17 SimplifiedChinese, 18 TraditionalChinese, 19 Thai, 20 Korean.
  These are the folder names the original CJK releases use.
- For 15/17-20, cSC3App::ctrlmgr_setup 0x0040efd8 loads `font12j.fon` + `font16j.fon` (ja), `font16b5.fon` (zh-TW),
  `font16gh.fon` (zh-CN), `font12k.fon` + `font16k.fon` (ko) or `font20th.fon` (th) from the language folder. GZServiceD
  draws them with a DBCS bitmap font class (code pages 932/936/949/950). A recovered pack renders if it includes its .fon files.

## Built
- sc3resize LANGSEL (block LANGANY, `SC3RESIZE_LANGANY=0` = old behaviour):
  - Any folder with SC3StringsApp.IXF is listed. Its number comes from the folder name, else the .fon files it holds,
    else its "Load City" text, else 1.
  - A folder the game cannot name (for example `JapaneseTest`, or a pack unpacked under another name) is served by
    patching LM vt+0x38 GetLanguageDirectoryName for that number only. Fonts, strings and every other per-language path
    then come from it. The patch also calls AddAvailableLanguage so CanSwitchToLanguage accepts the number.
  - Labels: "Japanese", "Chinese (Traditional)", and so on. A non-standard folder name is shown in brackets.
    While a DBCS language runs, the button folds to ASCII ("Espanol"), because a byte >= 0x81 would be read as a lead byte.
- sc3mods language tables: a language the Preferences-title probe does not know is named by the game's language number
  (ja, zh-cn, zh-tw, ko, th, ru, he...). Tables are converted to that language's code page (932/936/949/950/874/1251/1255/1250).
  A missing `<code>.txt` falls back to en.txt, also converted to that code page.
- Test tools: `re/tools/fon_make.py` writes a .fon in the game's DBCS format from any TrueType face. `verify/langany/make_fake_lang.py`
  builds the fake folder in a dev tree. Tests only: never publish their output.

## In-game check (dev/langany/tree, windowed 800x600, shots at native size)
| shot | case | seen |
|---|---|---|
| 01_menu_ja.jpg | folder=JapaneseTest (non-standard name, language 15 by its fonts) | main menu labels I wrote in Shift-JIS (新しい都市, 都市をロード, 設定, 終了) drawn by the game's DBCS font; untranslated ones in English; mod labels (Styles, Multiplayer) readable |
| 02_prefs_ja.jpg | Preferences | title 設定 from my SC3StringsWindow.IXF string, rest English |
| 03_modspage_ja.jpg | Mod options | mods' text in English (no ja.txt), button "Language: Japanese (JapaneseTest)" |
| 04_button_cycle.jpg | button cycled to the ENGLISH folder (Spanish text) | "Language: Espanol (on restart)", folded to ASCII |
| 05_menu_french.jpg | neighbour: folder=FRENCH | French menu as before, no vtable patch (stock name), sharp MENULBL labels |

Log, JapaneseTest run: `Res\Text\JapaneseTest = language 15 (by its fonts, fonts font12j.fon font16j.fon)`,
`LM vt+0x38 GetLanguageDirectoryName patched: language 15 -> Res\Text\JapaneseTest`, `answered 15`,
`LANG> Preferences title is no language I know; the game runs language 15 -> ja (code page 932)`, `no table ...\ja.txt` (English used).

## Limits (not fixed, reported)
- NATIVETEXT / MENULBL only re-render single-byte fonts (GZServiceD 0x10006e54), so CJK text stays the game's own resampled bitmap text.
- The DBCS fonts are monospace, so on the mod options page a few English labels sit wider and touch (for example "200%" under "Hide").
  How much depends on the pack's real fonts. This test used my own 6/12 px and 8/16 px cells.
- A pack missing its .fon files cannot render CJK: the game has no other CJK font source. A player who uses a pack must keep its .fon files.
- Non-standard folder names work only when picked through LANGSEL. Stock launch (no ini choice) still needs the game's own name.
- Not tested with the real EA packs (we do not have them). Traditional Chinese (950) goes through the same code path. make_fake_lang.py --cp 950 builds that case.
