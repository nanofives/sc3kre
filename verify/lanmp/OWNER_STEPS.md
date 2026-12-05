# Multiplayer on the LAN: owner steps (build "2026-12-04-mp (LAN only)")

LAN server only (`http://mariano-server.local:8088/simcity/`). Nothing of this build is on GitHub.

## 1. Update both PCs

On **each** PC (LIVING-PC and MARIANO-PA), with the game closed:

1. Open the LAN install folder (the one with `update.bat` and `sc3_update.ps1`).
2. Optional, only if you want the repaired **Europolis 1024**: delete or rename `Cities\Europolis 1024.sc3` first.
   It is a "seed" file (downloaded only when missing, so your own save over it survives updates), so an existing
   copy is never replaced by the updater.
3. Double-click `update.bat`. It updates itself first, then downloads the changed files (24 files, about 4.5 MB on a
   PC that had 2026-12-02b, plus Europolis 1024 if you deleted it, or the whole install on a new PC), patches `Apps\SC3U.exe` and ends with the install
   check. Expect "mod DLLs: all 13 present" and no WARNING lines.
4. Both PCs must end on the same build: the session refuses a player whose files or sim switches differ and names the
   file or switch ("... no es igual al del anfitrión ...").

Start the game from the "SimCity 3000 (mods)" shortcut on both PCs.

## 2. Which PC hosts

**LIVING-PC hosts** (it ran every host side of the LAN tests), MARIANO-PA joins. Either can host: the host is the PC
whose city is played, and it is the only one that needs the firewall step below.

The address to type on the guest is the **host's IPv4 address**. On 2026-12-03/04 it was:

| PC | address |
|---|---|
| LIVING-PC (Wi-Fi) | 192.168.68.124 |
| MARIANO-PA | 192.168.68.105 |

If it changed: on the host, `ipconfig`, line "IPv4 Address" of the adapter on 192.168.68.x. Port: **30300** (default).

## 3. Host: first time only, the Windows Firewall prompt

The first time the game on the host PC presses **Hospedar / Host**, Windows asks whether SC3U.exe may use the network.

- Answer **Allow** with **Private networks** ticked (the home network is Private).
- The rule is per exe path, so it asks again for any other copy of the game (each dev tree had its own prompt).
- If the prompt was closed or answered Cancel, Windows makes two **Block** rules and the guest sees "cannot connect
  (no answer in 10 s)". Fix: Windows Security > Firewall & network protection > Advanced settings > Inbound Rules,
  the two `sc3u.exe` rules for the LAN install path: set both to Allow. No game restart needed.

The guest PC needs nothing (outgoing connection, no prompt).

## 4. Play

1. **Host (LIVING-PC):** load the city to play. Open the Multiplayer window: the **globe tab** on the RCI meter
   (it opens Multiplayer by default now that sc3mp.dll is installed), or Preferencias > Opciones de mods >
   **Multijugador...** Type your name, port 30300, press **Hospedar**.
2. **Guest (MARIANO-PA):** start the game (any city or the main menu after loading one), open the same window, type
   your name, the host's address (section 2) and port 30300, press **Unirse**. Wait for the host's lobby to list you.
3. **Host:** press **Empezar**. The host's city is sent to every guest and loaded ("Enviando y cargando la ciudad").
   Do not click anything while that line shows: clicks during the load are lost.
4. Both mayors build in the same city. Enter in the city opens the chat line (Enter sends, Esc closes). Pause and
   speed affect everyone. A dialog that holds the sim (Budget, ...) on one PC makes everyone wait, and the window says
   who.
5. If a PC drops, start its game again and **Unirse** with the same name: it gets the host's current city.
6. To end: Cerrar the window and leave from it, or quit the game. Save on the host.

## 5. If something goes wrong

- "Multiplayer needs the sc3perf mod": turn sc3perf on in Activar mods on that PC and restart.
- A refusal naming a file: run `update.bat` on both PCs again.
- A refusal naming an option ("opción ... distinta"): set the same mod options on both PCs (Activar mods page,
  Opciones de mods), restart both.
- Logs to send back: `Apps\sc3mp.log` and `Apps\sc3resize.log` from both PCs.
