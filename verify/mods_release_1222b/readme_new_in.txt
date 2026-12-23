NEW IN 2026-12-22b
Replaces sc3mods-2026-12-22. Changed: Apps\sc3resize.dll, Apps\sc3mp.dll and the seven text files in Apps\sc3lang.
Nothing was added or removed, so unzipping over any 2026-12-18, 2026-12-18b or 2026-12-22 install is fine. There is one
download, sc3mods_2026-12-22b.zip. The sc3mods_2026-12-18_extras_1.zip and sc3mods_2026-12-18_extras_2.zip still match
it: keep the ones you have, or download them from the 2026-12-18 release.

Roads over zoned buildings work again
- A road, avenue, boulevard, rail, highway or power line dragged over zoned buildings demolishes them and charges for
  it. One undo brings back the buildings and the money.
- This was added in an earlier release, but it stayed off when sc3netmod.dll was installed too, which is the normal
  install.
- Forced tunnel: buildings above the tunnel stay.
- Forced bridge with a zoned building under the span: refused with the usual message, and the building stays.
- A normal bridge too close to buildings is refused, as in the original game.
- Off: SC3RESIZE_ROADOVER=0.

Water colours
- A new button on Preferences, Mod options: Original, Deep ocean, Clear blue and River teal. Each click shows the next
  one, and OK applies it to the open city.
- Original is the default and leaves the game's own water as it is. No game file is changed.
- In multiplayer each player can have their own water.
- Off: SC3RESIZE_WATERSEL=0.

Slow starts
- When the game took more than about 30 seconds to load, some features turned themselves off until the next start:
  landmark effects, the Rewards list and the building ghost among them. They now wait up to 10 minutes.
- In multiplayer this could put a session out of sync when the hosting PC was the slow one. That known issue of
  2026-12-22 is fixed. If someone joins while a game is still starting, the message says to try again in a few seconds.

Language button
- A language waiting for a restart is shown without the word "Language", so the longest names fit in all seven
  languages.

Multiplayer
- Everyone in a session needs this version. The join check compares the mod files, so a PC with 2026-12-22 is refused.

Checks on the shipped files
- Every check passed on these files: 97 for closing, a 1024 city and forced bridges, 131 for roads over buildings and
  slow starts, 120 for single player and a long two-player session with trees and a rejoin, 11 for water pipes, plus the
  water colours with one player and with two players using different ones. The water pipes part ran separately, because
  its city file was missing the first time.
- The forced tunnel and some river banks were tested by giving the game the exact cells, not with a mouse drag.
- With the shipped files: two players stay in step for 40 game days, and a guest with the 2026-12-22 files is refused
  with the files named.
- Jotti: sc3resize.dll and sc3mp.dll, 0 of 13 each.

Not explained yet
- A crash while loading a city and a start that got stuck, each seen once in earlier test builds. Neither happened in
  the final tests.
