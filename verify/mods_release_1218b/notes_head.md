Replaces sc3mods-2026-12-18. Changed: `Apps\sc3mods.dll` and `Apps\sc3resize.dll`. Nothing was added or removed, so unzipping over 2026-12-18 is fine. The other eleven mod DLLs and every data file are the 2026-12-18 files. There is one download, `sc3mods_2026-12-18b.zip`. Keep using the `sc3mods_2026-12-18_extras_1.zip` and `sc3mods_2026-12-18_extras_2.zip` you already have, or download them from the 2026-12-18 release: this release changes no data file in `mods\netmod`, so those extras still match it.

**Building importer: settings files are now .txt (nanofives/sc3kre#4)**
- Chromium browsers on Windows (Chrome, Edge, Vivaldi and others) do not let a web page create a file ending in `.ini`, so "Install into the game" stopped at the civic buildings with "Name is not allowed.". The importer now names its four settings files `.txt`: `bldimport_types`, `bldimport_civic`, `bldimport_landmarks` and `bldimport_rewards`. The contents are the same.
- `sc3mods.dll` (reward types) and `sc3resize.dll` (civic looks, new rewards and landmark rules) read the `.txt` name first and then the old `.ini` name. Games installed with the old importer keep working with no step on your side.
- The online building importer page is updated alongside this release. It writes the `.txt` names, so a game that installs from the new page needs this release. SC3KU users need the updated mods too: the SC3KU package carries its own copies of the mods, and until it has these two DLLs, installs made from the new page will not apply civic looks, rewards or landmark rules there.
- The game itself ignores a `.txt` in a plugin folder, so the new names change nothing else.

**Checks on the shipped files**
- A civic building installed with the `.txt` names gets its imported looks. The same building installed with the old `.ini` names gets them too.
- A city saved with 2026-12-18 loads, with its mixed tree styles restored.
- Jotti: sc3mods.dll and sc3resize.dll, 0 of 12 each.

The 2026-12-18 notes follow.

---

