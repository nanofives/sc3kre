Replaces sc3mods-2026-11-27b. Changed: `Apps\sc3resize.dll`, `Apps\sc3perf.dll`, `Apps\sc3netmod.dll`, the text tables in `Apps\sc3lang`, and `mods\netmod\overlay\Apps\Sys\SYS.PAK`. New: the landmark petition texts (28 files in `mods\netmod\overlay\Apps\Res\Text`) and the road mod's Spanish texts (6 files in `mods\netmod\overlay\langtwin\es`). Nothing was removed, so unzipping over 2026-11-27b is fine.

**Landmarks by size**
- The landmark window sorts every landmark into five classes by how big it looks: Small, Medium, Large, Huge and Giant. A tab per class sits under the list, smallest first. The size is measured from each landmark's own pictures, so it works for the original landmarks, Maxis' landmark packs and the ones you import.
- The measure has misses: flat uniform roofs count as ground and trees count as building, so a few landmarks land one class off. The building importer can set the class of a landmark by hand.
- `sc3resize.ini [buildings] lmsel=0` gives the original list.

**Landmark milestone locks (off by default)**
- Turn them on with the mods page row "Landmarks: by milestones", or `[lmlock] on=1` in `Apps\sc3resize.ini`. With the locks off, every landmark is open, as in the original game.
- With the locks on, a landmark stays greyed in the landmark window until the city reaches its milestone, and the row says what is missing, for example "Unlocks at year 2033 (now 2032)." OK and double click do nothing on it.
- Default milestones: Small 2,000 people, Medium 10,000 people, Large 30,000 people and a mayor rating of 55, Huge 75,000 people, a workforce education of 100 and 2 rewards built, Giant 150,000 people, $100,000 in the treasury and 4 rewards built. You can change them per class or per landmark. Rules can use population, year, treasury, mayor rating, education, life expectancy, rewards and landmarks built, land value, crime, pollution and buildings of a type.
- When landmarks open, the City Heritage Commission brings a petition in Meet that names them. It comes back each month until you answer it and is not repeated after a reload. It follows the game's text language.
- The city keeps what it opened in its save. A city saved with the locks on opens with the locks off too. A landmark you already placed stays.
- Guide: [milestone locks](https://nanofives.github.io/sc3kre/buildings/#lmmilestone).

**Locked rewards in Rewards and Opportunities**
- The rewards and business deals you cannot build yet are listed after the open ones, greyed, each with its condition and today's figures. A reward that comes from a petition or a deal says so. OK does nothing on a locked one. The rules of the game do not change.
- The Castle stays hidden (`rewlock_secrets=1` under `[buildings]` lists it). `rewlock=0` under `[buildings]` in `Apps\sc3resize.ini` gives the original list.

**Landmarks and rewards on lots up to 12x12**
- The building importer can give landmarks and rewards lots up to 12x12, square or not, such as 8x8 or 6x9. `sc3perf` draws them whole in every view and keeps their size in the save.
- The original game stops with an error on a lot above 5x5, so such a building also carries a 5x5 core. With the mods page row "Non-square buildings" off, it stands on that core and the rest of its lot stays bare.
- A lot whose two sides differ by 2 or more can draw in the wrong order next to other buildings.

**Road mod text in your language**
- The road mod's piece names, the highway interchange question and the landmark petition now follow the game's text language, so a Spanish game shows them in Spanish. `SC3NETMOD_LANGTWIN=0` keeps them in English.

**Not tested yet**
- The original game without the mods on a city saved with the locks on or with a lot above 5x5.
- Languages other than Spanish and English in the game.

`sc3resize.dll`, `sc3perf.dll` and `sc3netmod.dll` scan clean on Jotti's malware scan (0 of 13 engines each).

**Install**
1. Unzip into the game folder, the one with `Apps` and `Cities` (`SC3U.exe` is inside `Apps`), replacing the older files.
2. First install only: in PowerShell in the game folder, `powershell -ExecutionPolicy Bypass -File .\sc3mods_patch.ps1`. On Linux or macOS: `sh sc3mods_patch.sh`.
3. Start `Apps\SC3U.exe`.

**Note**
The road and building data in `mods\netmod` is built from the game's own files. You need your own copy of SimCity 3000 Unlimited.
