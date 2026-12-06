NEW IN 2026-12-05c
Replaces 2026-12-02b. New: Apps\sc3mp.dll (multiplayer) and PLAYER_GUIDE.md (how to host and join). Changed: every DLL
in Apps (sc3dataview.dll and sc3overscroll.dll are only rebuilt), the text tables in Apps\sc3lang, sc3mods_patch.ps1
and mods\netmod (overlay files, 4 tables, a new VATTRIB.IXF overlay for the train sound). Nothing was removed, so
unzipping over 2026-12-02b is fine.
Multiplayer (new, Apps\sc3mp.dll)
- Two or more mayors build the same city at the same time. Every PC runs the simulation, and every action is applied
  on the same game day on every PC. One player hosts, the others type the host's address and port (TCP 30300 by
  default) and join. All mayors are equal: anyone can build, set the budget and ordinances, pause or change the speed.
- The Multiplayer window opens from the globe button on the RCI meter and from the "Multiplayer" button on the mods
  page (Preferences > Mod options). It has the game's title font, Close at the bottom right, and past 4 players the
  list goes to two columns. With sc3mp.dll installed the globe opens it by default. Without it the globe goes to
  Simtropolis as before, and a choice made on the mods page wins. The window shows the players with their ping, the
  status and the last chat lines. The city keeps running while it is open.
- Chat: in a session, Enter opens the cheat-code box with a chat line under it. Enter sends, Esc closes. Messages also
  scroll in the news ticker. Outside a session Enter does nothing new.
- At Start everyone gets the host's city. A player who drops can join again with the same name and gets the current
  city, and a new player can join a running session.
- Your own action shows at once: its cells are marked in the tool colour and its cost comes off the funds you see. It
  is applied for everyone two game days later (330 to 500 ms at the fastest speed).
- Ctrl+Z / Ctrl+Y undo and redo your own actions, only while the session is paused. An undo is refused when another
  mayor later built on the same cells.
- A window that pauses the game on one PC (budget and the like) makes everyone wait, and every PC shows who has which
  window open.
- Game over: every mayor is fired on the same day, and the host picks Load, New or Quit for the whole session.
- Earthquake, fire, toxic cloud and tornado run the same on every PC. Whirlpool, locusts, space debris, riot and UFO
  run on the host, then everyone gets the host's city. Random disasters follow the host's setting. Cheat codes are
  refused in a session, and bridge and tunnel questions are answered yes on every PC.
- While a session runs, sc3perf's system memory mode is on, so the open window no longer slows the game (60 fps
  measured, 8 to 12 fps without it).
- Over the internet: "Open port" in the window asks your home router to forward the port to your PC (UPnP or NAT-PMP).
  It is off until you click it, the port is closed again when the session ends or the game closes, and the game never
  changes the Windows firewall. The delay between a click and its effect is picked at Start from the slowest player's
  ping: 2 game days up to about 480 ms round trip, 3 up to about 820 ms. PLAYER_GUIDE.md (Spanish and English)
  explains LAN play, the router button, opening a port by hand, the firewall prompt and what to do when no player can
  open a port.
- Every player needs this same release with the same options, and sc3perf turned on. The host refuses a player whose
  files or options differ and names the file or option. Without sc3perf, Host and Join say so.
- The multiplayer texts in German, French, Italian, Dutch and Swedish are machine translations and need a native
  review.
Load City crash
- sc3resize wrote 4 bytes past the end of a game object once per game start. When that hit a zone object, the next
  Load City could crash. It was rare (the stray write landed in 3 of 30 test starts, and only two kinds of object
  crash). Fixed.
Building ghost, the look key and capacity figures
- While a building tool is armed, the building is drawn at 50% under the cursor, with the view rotation, the TAB
  rotation and the look you will get. It turns red only where the game itself refuses the spot. The bus stop and
  station previews no longer paint a spot red when the station would carry no trips (the reason is still in the Shift
  label).
- The key left of 1 (º on a Spanish keyboard,  on a US one, ^ on a German one) switches the look, with Shift it goes
  back (civic style copies, reward looks, imported looks). The ghost and the cost label follow at once, and the label
  names the key. Q stays the game's own zoning key.
- A civic or reward button no longer opens the look window: it arms the last look you used for that building. Hold
  Shift on the press to open the window.
- While you place a building that serves the city, the cost label adds what the city has now and what this one adds,
  with the demand where the game keeps one. For example a hospital shows beds + this hospital's beds (patients), a
  police station the number of stations + 1, a power plant the supply + its output (demand), a water pump the supply +
  its output (water delivered). Display only, off with SC3RESIZE_CAPHINT=0.
- No mods page row yet. ghost=0, stylekey=0 or lookmenu=1 under [buildings] in Apps\sc3resize.ini turn each part back.
Zooming keeps the tool
- After a zoom with a tool armed, its cursor, footprint and cost label used to vanish until the mouse moved, so the
  tool looked dropped (the stock game does the same). Now they come back at once. zoomkeep=0 under [view] in
  Apps\sc3resize.ini gives the stock behaviour.
Avenue junctions
- An avenue crossing a road with its two halves one row apart, and an avenue on one side of a road with a boulevard on
  the other, now get one crossing box with crosswalks and one-way lanes on both sides, from 8 new pieces. Before, both
  sides stayed two-way with a yellow centre line. Off with SC3NETMOD_AVXCOL=0.
- Avenue and boulevard rail crossings and highway underpasses no longer show a yellow centre line.
- A diagonal avenue ending in a T on a diagonal boulevard now gets a junction. The two halves of a diagonal avenue end
  square instead of one row apart. An avenue that narrows into a road gets a merge piece instead of a crossing box
  with a curb bulb. Bends from a boulevard or road into a diagonal no longer have a striped corner.
- A road bend into a diagonal avenue no longer makes the mod repeat its pass on every later edit nearby.
Other changes
- Non-square growable buildings stopped growing on a PC that had been on for 24.9 to 49.7 days without a restart.
  Fixed (sc3simrun).
- Modern trains: the lead unit now plays the steam engine's train sound. Before, it asked for a sound the game does
  not have and was silent. Off with sound=0 under [modtrain] in Apps\simrun.ini.
- The other mod DLLs changed for multiplayer only (mod actions sent as session commands, sync switches that turn on
  only in a session). Single player is unchanged there.
- sc3mods_patch.ps1 -Check now also checks sc3mp.dll.
Checks on the shipped files
- Two games in one session on one PC: 60 game days, 61 of 61 daily checks equal, both saves at day 60 byte-identical.
  Earlier builds of the same code passed 10 of 10 session tests between two PCs on a home network, and 14 sixty-day
  runs through a simulated slow link (up to 600 ms round trip and 2% loss) with byte-identical saves.
- Load City twice in Frankfurt and twice in Europolis 1024 with no failure.
- The Multiplayer window opens from the globe in Spanish and English. The ghost, the look key and the capacity figure
  work. The two avenue junctions from the bug report build the same cells as in the build where the fix was checked.
- Jotti: all 13 DLLs 0 of 13.
Known issue
- In the mods' garbage graph (Graphs, the garbage page), the "Recycled" line shows the garbage that waste-to-energy
  plants turned into power, not the garbage that was recycled. The other garbage lines are right. To be fixed in a
  later release.
Not tested yet
- A session between two homes over the internet. The router button was tried on one router only, and no player outside
  has joined through it yet.
- More than 3 players, and a guest on Wi-Fi.
- Undo / redo in a session with a real keyboard and the minimap buttons.
- A raise or lower terrain drag in a session with a real mouse.
- Zooming with a real mouse over the city (the tests posted input).
- The ghost at city zoom x2 / x3, and the Mover's ghost.
- The look key on a keyboard other than Spanish (the tests posted the key's scan code).
- The capacity figures with a real mouse.
- The modern train sound by ear (the tests read the sound the game asks for).
- The German, French, Italian, Dutch and Swedish multiplayer texts on screen.
