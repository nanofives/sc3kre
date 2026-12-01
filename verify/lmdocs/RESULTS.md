# lmdocs results (round 2026-12-01 round 3): player text for the landmark round

Branch `child/lmdocs` from main b025c017, `dev\lmdocs\wt`. Text only, English, no RVAs, no EA art (no new pictures).
Every number below and in the pages comes from a RESULTS file or analysis note, named per section.

## Sections changed

### docs/buildings/index.html

| section | change | source |
|---|---|---|
| Landmarks, intro | new paragraph: size classes, milestone locks (off by default), lots up to 12x12, with links | |
| Landmarks table, Size class / Milestone rows | class names Small..Giant, links to the new sections | LANDMARK_SELECTOR 3 |
| **new** `#lmclasses` Size classes in the landmark window | tabs All + 5 classes, smallest first, class table (5 / 17 / 34 / 32 / 20 with examples), measure in words, first opening 0.35 to 0.43 s, kept tab, empty class no tab, 200 %, `[buildings] lmsel=0` / `SC3RESIZE_LMSEL=0`, limits (flat roofs, trees, thin wings) | verify/lmselect 1, 2, 3; LANDMARK_SELECTOR 2.1, 6, 7 |
| `#lmmilestone` Milestones -> **Milestone locks** (rewritten) | what the player sees ("Unlocks at year 2033 (now 2032)."), only unmet conditions, OK and double click refused; how to turn on (mods page row "Landmarks: by milestones", `[lmlock] on=1`, env `SC3RESIZE_LMLOCK`); default table per class; measures table (eq / le corrected to the workforce figures, rating explained); where rules come from and in which order (`[lmlock_landmarks]`, importer, `class1..class5`); bad rules; open stays open, silent on load, built stays, locks off = stock list; our test, with the stock-game check named as not looked at | verify/lmlock 1-3, 6, 7; LANDMARK_LOCKS 2.1, 3, 4; STATUS_lmlock rule syntax |
| **new** `#lmpetition` The petition | Meet list "New Landmarks Approved: <class>", City Heritage Commission, landmark named or "<n> landmarks, among them", one button; kept monthly until answered, not repeated after reload, kept out of the saved queue and raised again on load; text in `mods\netmod`, box fallback (9 s) and `[lmlock] petition=0` | verify/lmlock 6; LANDMARK_LOCKS 5, 8 |
| `#lmpetlang` petition language | follows the game's text language (Spanish / English names quoted), `SC3MODS_LANG` and `[hud] lang` override, `SC3NETMOD_LANGTWIN=0` = English everywhere, road mod questions and piece names stay English, limits (5 languages not run in game, English case on an English-UK text copy) | lmlang's final message 2026-12-01 (verify/lmlang/RESULTS.md in dev\lmlang\wt) |
| `#biglots` Lots above 5x5 | memory bullet replaced by a table (page Chrome memory and time, Python memory and time, 2x2 / 5x5 / 8x8 / 12x12), size class of the 12x12 / 6x9 / 8x8 halls, the "opens either way" claim corrected (opened with the row off, stock game not tried), "Gigantes" -> "Giant" | verify/lmbig 2, 3, 5 |
| Rewards, **new** `#rewlocked` Locked rewards in the list | greyed locked rewards after the open ones, condition with today's figures, OK refused, view only, kinds of condition (numbers, petition, deal, ordinance, holiday months, imported), Castle hidden + `rewlock_secrets=1`, `[buildings] rewlock=0` / `SC3RESIZE_REWLOCK=0`, nothing saved; our test with its limits (rewards not seen locked, double click only by posted clicks, 5 languages for review) | verify/rewlock; CIVIC_REWARD 10 |

### README.md

| section | change |
|---|---|
| Building tools (sc3resize) | 3 new bullets: landmarks by size, landmark milestone locks (off by default, row + ini, defaults, measures, petition in the game's language, save behaviour, guide link), locked rewards in Rewards and Opportunities |
| Speed and stability (sc3perf) | 1 new bullet: landmarks and rewards on lots up to 12x12, the 5x5 core with the row off |

### MAIN\verify\bldpack\work\guide_template.html (not in git)

Rebuilt from the new guide with its 13 placeholders kept (`<!--NPACK-->`, `<!--PACKTABLE-->`, `<!--CLASSTABLE-->`,
`<!--TRIMIN/TRIMAX-->`, `<!--LASTID-->`, `<!--DATE-->`, `<!--ZIPURL-->`, `<!--PACKINTRO-->`, `<!--CAP_*-->`). Script:
the diff of main's guide against the old template, placeholder hunks put back into the new guide, every other hunk
taken from the guide. That also brings in what the template still lacked from lmimport (Milestone row and step in
Classifying, Height / Size class / Milestone rows, "A pack of landmarks at once", the several-zip line in Simtropolis
packs), which lmbig had noted. Backup: `guide_template.html.pre_lmdocs`.

## Checks

- Suite `SUITE_CHANGED=1` (README.md -> none, docs/buildings/index.html -> css, fonts): **4 of 4 steps passed**, 21 s
  (`verify/lmdocs/work/suite_changed1.log`), and again after the language line and the template: 4 of 4, 24 s (`suite_changed2.log`): sync_css.py --check in sync, sc3font_check 22 of 22, build_fonts --check,
  fonts_inline 6 of 6. CSS and the importer page are not changed, so no `sync_css.py --publish`.
- Tag balance of the guide (html.parser): 0 mismatches. New text: no em-dash, no semicolon.

## For the orchestrator

- The petition paragraph says its text "comes with the road mod's files in `mods\netmod`". That holds once the release
  step of LANDMARK_LOCKS 8 runs (`netpack.py install .../landmark_petitions --tree <stage source>`).
- Limits the pages name: the measure's misses, |w - d| >= 2 draw order (already in the guide), stock game not looked at
  on a save with locks on and not tried on a save with a lot above 5x5, rewards not seen locked, posted double clicks,
  fr / de / it / nl / sv rewards texts for review.
