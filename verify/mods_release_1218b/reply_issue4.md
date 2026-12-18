Thanks for the detailed report, the log and the leftover files made this quick to pin down.

What was wrong: civic looks are listed in a small settings file, `Apps\PlugIn\bldimport\bldimport_civic.ini`. Chromium browsers on Windows (Chrome, Edge, Vivaldi and the rest) will not let a web page create a file ending in `.ini`. Chromium treats `.ini` as a dangerous file type on Windows, and its folder access refuses any such name with "Name is not allowed." The page wrote the file under a temporary name first, which is why `bldimport_civic.ini.bldimport-tmp` was left behind, and then the rename to the real name was refused. The same would have happened to the landmark and reward settings files, which also ended in `.ini`.

What changed:
- The importer now names these four files `.txt` instead of `.ini` (`bldimport_civic.txt`, `bldimport_landmarks.txt`, and `bldimport_rewards.txt` plus `bldimport_types.txt` in `Apps\PlugIn\bldimport_rewards`). The contents are the same.
- The mods read the `.txt` name first and still read the old `.ini` name, so earlier installs keep working.
- If a file cannot be written, the page now removes its temporary file and names the file that failed, instead of stopping with the bare browser error.

The fix ships in the mods release sc3mods 2026-12-18b (the GitHub release sc3mods-2026-12-18b), together with an updated importer page at nanofives.github.io/sc3kre/buildings/importer. The civic looks need that release, because only its mods read the new `.txt` name. Unzip `sc3mods_2026-12-18b.zip` over your game folder, then install again from the page. If you play through the SC3KU package, it needs the updated mods too. Before you install again, delete the three files the failed run left in `Apps\PlugIn\bldimport` (`bldimport.dat`, `bldimport.pin` and `bldimport_civic.ini.bldimport-tmp`). The run stopped before it recorded what it had written, so without that step the next install would keep the first two as if they were game files, and a later "Remove from the game" would put them back.

On LibreWolf: Firefox and the browsers built on it do not have the folder access the page uses for "Install into the game", so the page cannot write into the game folder there. In those browsers use "Make the install .zip" and unpack the .zip into the game folder.
