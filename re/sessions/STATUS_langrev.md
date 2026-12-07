# STATUS: child langrev (round 2026-12-06 part 3)

Orchestrator: round 2026-12-06 part 3. Workspace `dev\langrev` (branch `child/langrev`, from main 5e586860).

## Goal
Review all 821 keys of `re/harness/lang/{de,fr,it,nl,sv}.txt` against `en.txt` / `es.txt`: wrong meaning, unnatural
wording, inconsistent terms, stock game terms per language (from `Apps\Res\Text\<LANG>\*.IXF`), length class.
Existing lines only, no new keys, no reorder, format specifiers / escapes / encoding untouched.

## Progress (DONE 2026-12-07)
- [x] stock corpus per language (IXF English-UK / ENGLISH(es) / <lang>, aligned by file+group+instance; all 5 stock
      languages are installed)
- [x] review de fr it nl sv, all 821 keys each: changed de 149, fr 69, it 119, nl 123, sv 104 (564 lines)
- [x] `sc3lang.py check`: every table 821 keys, 0 missing, 0 unknown, 0 format mismatches, 0 not cp1252 (exit 0).
      `git diff --numstat` = one line out / one in per changed key, line endings and every other byte kept
- [x] `verify/langrev/CHANGES.md`: counts, glossary per language with stock file + group:instance, unsure lists,
      every changed key with old / new / reason, game-check table
- [x] one game run per language (Roadless Paradise, LANGSEL folder per language, posted input, 800x600 windowed):
      3 overflows found and fixed (de mt_lotgrow, nl no_limit + mt_civvar, sv no_limit), re-run clean.
      `verify/langrev/owner_shots/<code>_modspages.jpg` (3 pages side by side, 1456 px wide)

## Owner calls
- R/C/I letters: graph labels now use the stock localized letters (de W/G/I, nl W/H/I, sv B/A/I); `placehints.station`
  keeps R/C/I because `placehints.land_value` gets them from code (sc3resize_placehints.c:956).
- Terms kept against the stock word (see CHANGES.md "Unsure"): de College = Hochschule (stock "Gymnasium"),
  fr landfill = décharge (stock "Site d'enfouissement"), it avenue = viale ("Corso" is already boulevard),
  nl College = hogeschool (stock inconsistent).

## Files owned
- `re/harness/lang/de.txt fr.txt it.txt nl.txt sv.txt` (value changes on existing lines only)
- `re/sessions/STATUS_langrev.md`
- `verify/langrev/CHANGES.md`, `verify/langrev/owner_shots/*.jpg` (MAIN; pictures stay local)

## Blocked on
(none)
