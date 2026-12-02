Replaces sc3mods-2026-12-01. Changed: `Apps\sc3mods.dll`, `Apps\sc3resize.dll`, the text tables in `Apps\sc3lang`, `mods\netmod\overlay\Apps\Sys\SYS.PAK`, and two petition text files in `mods\netmod\overlay` (Italian, and the Spanish twin in `langtwin\es`). Nothing was added or removed, so unzipping over 2026-12-01 is fine. Install `sc3mods.dll` and `sc3resize.dll` together: with an older `sc3mods.dll` the landmark effects stay off.

**Landmarks give their city something**
- Every landmark now has an effect that fits what it is. The 103 landmarks of the game are sorted into 9 purposes: worship 19, government 13, culture 13, tower 7, business 19, palace 9, monument 17, square 3 and venue 3.
- Worship: homes nearby gain value, better approval, less crime and more room for homes.
- Government: shops nearby gain value, better approval and less crime.
- Culture: homes and shops nearby gain value, better approval and more room for homes.
- Tower: shops nearby gain value, more commercial demand and more room for shops.
- Business: shops and industry nearby gain value, more room for shops and some commercial demand.
- Palace: homes nearby gain value, better approval, less crime and more room for homes.
- Monument: homes nearby gain value, better approval and more room for homes.
- Square: homes and shops nearby gain value, cleaner air and some commercial demand.
- Venue: shops nearby gain value, more commercial demand, more room for homes and a little more crime.
- The size class from the landmark window sets the strength: Small 50 %, Medium 75 %, Large 100 %, Huge 125 % and Giant 150 %. The largest land value effect, a Huge palace, is under half of the Quigley Castle reward's.
- The landmark window shows the effect under the description, for example "Effect, size 1 (50 %): homes and shops nearby gain value, cleaner air and some commercial demand." With the milestone locks on, a locked row shows a short form after its condition.
- The effects work through the game's own land value, approval, crime, pollution and demand data, so the Ver datos maps show them around the landmark. Bulldozing a landmark takes its effect away. A landmark still costs nothing to place (you pay for clearing the ground, as before).
- Landmarks you placed before get their effect too. Nothing needs to be placed again.
- On by default. Mods page row "Landmarks: effects" on the Turn mods on/off page, or `lmbuff=0` under `[buildings]` in `Apps\sc3resize.ini`. The effects need the road mod (`sc3netmod.dll` and its `mods\netmod` folder): without it they stay off.
- A city saved with the effects opens with them off, and with every mod off. Its landmarks work as in the original game then.
- Landmarks you import: the building importer has a Purpose choice for landmarks (`buff=` in `bldimport_landmarks.ini`). An imported landmark with no purpose counts as a monument. `none` gives it no effect.

**Petition text**
- The Spanish landmark petition now reads "Ya puede construir" and the Italian one "Ora puoi costruire".

**Not tested yet**
- The original game without the mods (exe not patched) on a city saved with the effects. The mods-off start of the patched exe was tested.
- Maxis' landmark packs in the game. Their landmarks are in the table but were not placed in a test city.
- Languages other than Spanish and English in the game.

`sc3mods.dll` and `sc3resize.dll` scan clean on Jotti's malware scan (0 of 13 engines each).

**Install**
1. Unzip into the game folder, the one with `Apps` and `Cities` (`SC3U.exe` is inside `Apps`), replacing the older files.
2. First install only: in PowerShell in the game folder, `powershell -ExecutionPolicy Bypass -File .\sc3mods_patch.ps1`. On Linux or macOS: `sh sc3mods_patch.sh`.
3. Start `Apps\SC3U.exe`.

**Note**
The road and building data in `mods\netmod` is built from the game's own files. You need your own copy of SimCity 3000 Unlimited.
