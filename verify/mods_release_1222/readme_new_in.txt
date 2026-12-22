NEW IN 2026-12-22
Replaces sc3mods-2026-12-18b. Changed: Apps\sc3netmod.dll. Nothing was added or removed, so unzipping over any
2026-12-18 or 2026-12-18b install is fine. The other twelve mod DLLs and every data file are the 2026-12-18b files.
There is one download, sc3mods_2026-12-22.zip. The sc3mods_2026-12-18_extras_1.zip and sc3mods_2026-12-18_extras_2.zip
still match it: keep the ones you have, or download them from the 2026-12-18 release.

Forced bridges over water pipes and subways
- A forced bridge across two pipe lines laid side by side deleted some of the pipes next to the road. In the test, a
  road bridge lost 4 pipe cells. The same could happen to subway tubes.
- The pipes and tubes now stay where they were, under road, avenue and boulevard bridges. One undo puts everything back.
- Pipes already lost in a saved city don't come back on their own. Lay them again.
- Off: SC3NETMOD_FBPIPEHOLD2=0 (the old behaviour).

Multiplayer
- Everyone in a session needs this version. The join check compares the mod files, so a PC with 2026-12-18b is refused.
- Mixed tree styles were tested with two players, two games on one PC: joining, planting from both sides, changing the
  tree boxes from both sides and rejoining. Every tree was the same on both.

Known issue
- If the hosting PC takes more than about 30 seconds to load the game at the start, landmark effects can turn themselves
  off for that run and the session can go out of sync. Start the game again before hosting if it was slow. The fix is
  made and comes with a later release.

Checks on the shipped files
- 230 of 230 checks in one run: single player with the fix off and on, a 1024 city, and two-player sessions with road,
  avenue and boulevard bridges over pipes, a road bridge over subway tubes, water flow under the bridge, undo from both
  players, and 30 game days with equal saves.
- With the shipped files: a city saved with 2026-12-18 loads with its mixed trees, two players stay in step for 38 game
  days, and a guest with the 2026-12-18b file is refused with the file named.
- Jotti: sc3netmod.dll, 0 of 13.
