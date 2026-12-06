NEW IN 2026-12-06
Replaces 2026-12-05c. Changed: Apps\sc3resize.dll, Apps\sc3perf.dll, Apps\sc3bigcity.dll, sc3mods_patch.ps1 and six
files of road piece names in mods\netmod\overlay. Nothing was added or removed, so unzipping over 2026-12-05c is fine.
"Reduced color mode" on SC3U.exe
- With "Reduced color mode" ticked on the Compatibility tab of SC3U.exe (the 16BITCOLOR setting: the GOG installer
  sets it, and some players tick it by hand), the main menu was not scaled in a window bigger than 800x600, clicks
  landed where the buttons are at 800x600, and the interface scale rows (Auto, 125 to 200%, Smooth, Extra zoom) did
  nothing. With that setting Windows puts its own layer in front of DirectDraw, and sc3resize turned its drawing hook
  off when it found that layer there. It now draws through it. SC3RESIZE_BLTSHIM=0 gives the old behaviour.
- sc3perf now waits for sc3resize before it hooks the same DirectDraw call, with that setting on too.
- The mods already run the game in 16-bit, so the setting is not needed. It does no harm now.
- The lines "WINDOWED: 0x117D6 pattern mismatch" and "FIX16: 0x19349 pattern mismatch" in sc3resize.log were
  harmless: the patch is applied twice and the second pass found the first one's work. sc3resize and sc3bigcity now
  log "already ... OK" there.
- sc3mods_patch.ps1 -Check lists Civic Deals, Extra Cheats and Apache Flyover as the optional community add-ons, and
  explains the 16BITCOLOR setting when it is set and no ddraw.dll is in Apps.
Road piece names in every language
- The query window named many of the mods' road pieces in English in a Spanish game (the diagonal boulevard, the
  highway interchanges, the one-way avenue crossings and slopes), and almost all of them in English in a French,
  German, Italian, Dutch or Swedish game. They now show in the game's language, for example "Bulevar diagonal",
  "Nudo de autopista" and "Avenida (un sentido)" in Spanish, "Boulevard diagonal", "Echangeur autoroutier" and
  "Avenue (sens unique)" in French. The French, German, Italian, Dutch and Swedish names are machine translations and
  need a native review.
Checks on the shipped files
- With "Reduced color mode" on: the menu at 1400x900 is scaled to 1200x900, a click on the stretched New City button
  opens New City with Huge 512 in the size list, and a city at 1584x1000 gets the interface at 1.667x.
- The query window shows the names above in a Spanish, an English and a French game.
- Two games in one session on one PC: 60 game days, 61 of 61 daily checks equal, both saves at day 60 byte-identical.
  Load City twice in Frankfurt and twice in Europolis 1024 with no failure. 5 minutes at the fastest speed with every
  mod loaded.
- Jotti: the three changed DLLs 0 of 13.
Known issue
- In the mods' garbage graph (Graphs, the garbage page), the "Recycled" line shows the garbage that waste-to-energy
  plants turned into power, not the garbage that was recycled. The other garbage lines are right. To be fixed in a
  later release.
Not tested yet
- "Reduced color mode" on Windows 10. The Windows layer may live in another file there. If the menu is still not
  scaled, the line "BLT> NOT hooked" in Apps\sc3resize.log names it: please post it.
- The German, Italian, Dutch and Swedish piece names in a running game (the files were checked, not the screen).
- No Huge 512 size in New City (same report): not reproduced with the reporter's settings. If it is missing for you,
  open New City once, close the game and post Apps\sc3bigcity.log.

