# langrev: review of the de / fr / it / nl / sv mod text (round 2026-12-06 part 3)

Branch `child/langrev` from main 5e586860. Tables: `re/harness/lang/{de,fr,it,nl,sv}.txt` (821 keys each, existing lines only, no key added or moved). Values are shown in the table's escaped form.
Stock game terms come from the game's own text, `Apps\Res\Text\<LANG>\*.IXF`, aligned with English-UK and Spanish by file + group:instance (`re/tools/ixf_parse.py`). All 5 stock languages are installed on this PC.

## Counts

| language | keys reviewed | changed | unsure | over en/es length x1.3 |
|---|---|---|---|---|
| de | 821 | 149 | 5 | 33 |
| fr | 821 | 69 | 5 | 28 |
| it | 821 | 119 | 6 | 2 |
| nl | 821 | 123 | 8 | 6 |
| sv | 821 | 104 | 6 | 4 |

Checks: `py -3.12 re/tools/sc3lang.py check` = 821 keys, 0 missing, 0 unknown, 0 format mismatches, 0 not in cp1252 for every table. `git diff --numstat` = one removed and one added line per changed key (byte-identical elsewhere, line endings kept).

## Cross-language decision

- `placehints.station`: the R/C/I letters stay R/C/I in every language. The land value tooltip (`placehints.land_value`) gets its R/C/I letters from code (`sc3resize_placehints.c:956`, `cls[3] = {'R','C','I'}`), so localized letters in the station hint would disagree with it. The graph labels (`graphs.*_demand`, `*_tax`, `grp_rci_demand`, `resize.mt_rcibars`) use the stock localized letters where the reviewer chose them (de W/G/I from SC3StringsGUI 225872fe:41..43, nl W/H/I, sv B/A/I), matching the stock RCI meter. Making the code letters translatable is an owner call.

## Game check (one run per language, `dev\langrev\tree`, Roadless Paradise, windowed 800x600, posted input only)

Language set with `sc3resize.ini [language] folder=<LANG>` in the mods dir (LANGSEL), so stock and mod text are both that language. Pages: Opciones de mods, Activar mods page 1 and 2 (`re/tools/mtpages_shots.py`). Pictures: `owner_shots/<code>_modspages.jpg` (the three pages side by side).

| language | overflow found | fix |
|---|---|---|
| de | `resize.mt_lotgrow` cut at "Gebäud" (page 1 right column; the starting text was as long) | "Gebiete: nicht quadr. Gebäude", fits on the re-run |
| fr | none | |
| it | none from text ("200%" radio touches the next column, a number, not a key) | |
| nl | `resize.no_limit` "Onbeperkt" (review change) cut at the 60 px radio; `resize.mt_civvar` cut (starting text) | "Geen max" kept (original); "Openbaar: meer uiterlijken"; both fit on the re-run |
| sv | `resize.no_limit` "Obegränsat" (review change) cut | "Ingen" (old text was the cut word "Obegr."), fits on the re-run |

At the edge but readable, unchanged: de "Kein Limit", nl "Geen max" (`resize.no_limit`), fr "Bâtiments civiques : plus d'aspects". Only the three mods pages were seen in game; other changed keys (tooltips, data panels, multiplayer window) were held to the en / es length class but not shown.

## German (de): 149 changes

### Glossary (stock source: file group:instance in `Apps\Res\Text\GERMAN`)

| en | de | source |
|---|---|---|
| Residential / Commercial / Industrial | Wohngebiete / Gewerbegebiete / Industriegebiete | SC3STRINGSGUI.IXF 225872fe:1c-1e |
| R / C / I | W / G / I | SC3STRINGSGUI.IXF 225872fe:41-43 |
| Zone | Baugebiete | SC3STRINGSGUI.IXF 225872fe:2 |
| Road | Straße | SC3STRINGSGUI.IXF 225872fe:22 |
| Highway | Autobahn | SC3STRINGSGUI.IXF 225872fe:9a |
| Avenue | Allee | none in stock text (stock has no avenue) |
| Rail | Eisenbahn / Bahn, track = Gleis | SC3STRINGSGUI.IXF 225872fe:26 |
| Subway | U-Bahn | SC3STRINGSGUI.IXF 225872fe:28 |
| Train Station | Bahnhof | SC3STRINGSGUI.IXF 225872fe:27 |
| Bus Stop | Bushaltestelle | SC3STRINGSGUI.IXF 225872fe:25 |
| On-Ramp | Auffahrt | SC3STRINGSGUI.IXF 225872fe:a4 |
| Tunnel / Bridge | Tunnel / Brücke | SC3STRINGSGUI.IXF 225872fe:24, SC3STRINGSBUILDINGS.IXF a1096a4f:57 |
| Power | Strom | SC3STRINGSGUI.IXF 225872fe:2b (Stromleitung), SC3STRINGSWINDOW.IXF 29541f4:113 |
| Landfill | Deponie | SC3STRINGSGUI.IXF 225872fe:1f |
| Seaport / Airport | Hafen / Flughafen | SC3STRINGSGUI.IXF 225872fe:21, 225872fe:20 |
| Runway | Landebahn | SC3STRINGSBUILDINGS.IXF a1096a4f:2b02 |
| Landmarks | Baudenkmäler | SC3STRINGSGUI.IXF 225872fe:87 |
| Rewards | Belohnungen | SC3STRINGSGUI.IXF 225872fe:9b |
| Preferences | Einstellungen | SC3STRINGSGUI.IXF 225872fe:8d |
| Budget | Budget | SC3STRINGSGUI.IXF 225872fe:3a |
| Query | Information | SC3STRINGSGUI.IXF 225872fe:3c |
| Ordinance | Verordnung | SC3STRINGSGUI.IXF 225872fe:3b |
| Load City / New City | Stadt laden / Neue Stadt | SC3STRINGSMENU.IXF 3c09aff:2, SC3STRINGSGUI.IXF 225872fe:90 |
| Approval Rating | Bewertung | SC3STRINGSWINDOW.IXF 29541f4:1d2, 29541f4:28d |
| Workforce life expectancy | Lebenserwartung der Arbeitskräfte | SC3STRINGSWINDOW.IXF 29541f4:1fa |
| City Planner | Stadtplaner | SC3STRINGSWINDOW.IXF 29541f4:65 |
| Business Deals | Geschäftsverträge | SC3STRINGSWINDOW.IXF 29541f4:a2 |
| Bonds / Loans | Anleihen | SC3STRINGSSIM.IXF c29a6083:62 |
| Mass transit | ÖPNV / Nahverkehr | SC3STRINGSADVISORHEADING.IXF 825adc5a:11c |
| Undo | Rückgängig | BATSTRINGSMAIN.IXF 63de4715:a2 |
| Mayor | Bürgermeister | BATSTRINGSMAIN.IXF 63de4715:214 |
| Raise / Lower / Level Terrain | Gelände anheben / absenken / ebnen | SC3STRINGSGUI.IXF 225872fe:18-1a |
| Civic buildings | Öffentliche Gebäude | SC3STRINGSGUI.IXF 225872fe:5 (Öffentliche & Sondergebäude) |
| College | Gymnasium (stock) - mod keeps Hochschule, see unsure | SC3STRINGSGUI.IXF 225872fe:5c |
| Teachers / Doctors / Patients | Lehrer / Ärzte / Patienten | SC3STRINGSQUERY.IXF 82e0074c:b7, :ab, :a9 |
| Look (building variant) | Optik | none in stock text |
| Session (multiplayer) | Sitzung | none in stock text |
| Host | Host | none in stock text |
| Turn (lockstep) | Zug | none in stock text |
| Address form | Sie / impersonal infinitive | SC3STRINGSBLDCATALOG.IXF 62e69238:44 (Wählen Sie ein Baudenkmal) |

### Unsure

- `cuadros.colleges`: Stock German calls College 'Gymnasium' (225872fe:5c, 63de4715:210) and its professors/students 'Lehrer'/'Schüler'. The mod uses Hochschule/Studenten/Professoren in ~14 keys (caphint.college, cuadros.colleges*, dataview.college, graphs.*college*, dataview.professors, lifespan.professors_this_one...). Kept Hochschule because switching would collide with the school pupil/teacher terms; owner decision.
- `placehints.land_value`: Stock uses Grundstückswert (also resize.lml_landvalue); this tight tooltip uses Bodenwert. Switching adds 6 chars to a 63-char tight string, so left as is.
- `resize.lmb_n_venue`: 'Spielstätte' chosen for the Venue category; depends on which landmarks are in it (stadiums/halls). 'Arena' is a shorter alternative.
- `forcetunnel.edge`: Capitalized all forcetunnel reason strings because they only appear after 'Tunnel kann nicht erzwungen werden: %s' / 'Reihe %d von %d: %s' (German capitalizes a full sentence after a colon). Revert if they are ever shown standalone mid-sentence.
- `rewlock.lead`: Changed 'Freigeschaltet bei' to 'Freischaltung:' so that conditions like 'Jahr 1950' and 'nächster Monat' read correctly; also used before rewlock.pet ('Freischaltung: <conds> und Annahme der dann eintreffenden Petition.').

### Longer than en/es x1.3 (no shorter correct form)

`autosave.failed`, `cuadros.no`, `cuadros.tab_health`, `dataview.no`, `graphs.air_pollution`, `graphs.debt`, `graphs.grp_debt_bonds`, `lifespan.repair`, `lifespan.y`, `lifespan.y_m`, `menubtn.close`, `mp.cant_join`, `mp.cant_join_net`, `mp.close`, `mp.hold_off`, `mp.hold_query`, `mp.join`, `mp.joined`, `mp.leave`, `mp.left`, `resize.exb_hide`, `resize.lmb_n_venue`, `resize.lmb_n_worship`, `resize.move`, `resize.move_button`, `resize.roadmenu_title_rail`, `resize.roadmenu_tunnel`, `resize.ssw_c8100`, `resize.ssw_close`, `resize.ssw_e_title`, `resize.ssw_edit`, `resize.ssw_view`, `waterhint.dry`

### Changed keys

| key | old | new | reason |
|---|---|---|---|
| `caphint.incinerator` | Müll letzten Monat: %s, verbrannt %s  \|  diese verbrennt bis %s im Monat | Müll letzten Monat: %s, verbrannt %s  \|  diese verbrennt bis zu %s im Monat | wording: "bis zu" (up to), "bis" alone reads as "until" |
| `caphint.wte` | Müll letzten Monat: %s, zu Energie %s  \|  diese verbrennt bis %s im Monat | Müll letzten Monat: %s, zu Energie %s  \|  diese verbrennt bis zu %s im Monat | wording: "bis zu" (up to) |
| `caphint.treatment` | Wasserverschmutzung letzten Monat: %s, geklärt %s  \|  diese klärt bis %s im Monat | Wasserverschmutzung letzten Monat: %s, geklärt %s  \|  diese klärt bis zu %s im Monat | wording: "bis zu" (up to) |
| `caphint.recycling` | Müll letzten Monat: %s, recycelt %s  \|  dieses recycelt %lu%% davon für bis %s Einwohner | Müll letzten Monat: %s, recycelt %s  \|  diese recycelt %lu%% davon für bis zu %s Einwohner | wording: Recyclinganlage is feminine (diese), "bis zu" |
| `caphint.water` | Wasser: %s + bis %s (geliefert %s) | Wasser: %s + bis zu %s (geliefert %s) | wording: "bis zu" (up to) |
| `cuadros.tab_power` | Energie | Strom | term: stock uses Strom (Stromversorgung, Stromleitung), same as caphint.power, shorter |
| `graphs.grp_power_sup_dem` | Energie Ang./Nachfr. | Strom Ang./Bedarf | term+consistency: Strom, Bedarf as in caphint.power; shorter |
| `graphs.power_demand` | Energienachfrage | Strombedarf | term+consistency: Strom/Bedarf, shorter |
| `graphs.power_supply` | Energieangebot | Stromangebot | term: Strom |
| `graphs.power_used` | Energieverbrauch | Stromverbrauch | term: Strom |
| `forcebridge.mp` | Erzwungene Brücke ist in einer Mehrspielerpartie nicht verfügbar | Brücke erzwingen ist in einer Mehrspielerpartie nicht verfügbar | consistency: tool is named "Brücke erzwingen" (resize.roadmenu_bridge) |
| `forcebridge.net` | Erzwungene Brücke: nur Straßen und Schienen | Brücke erzwingen: nur Straßen und Schienen | consistency: tool name "Brücke erzwingen" |
| `forcebridge.off` | Erzwungene Brücke nicht verfügbar: Die Spieldateien entsprechen nicht der erwarteten Version | Brücke erzwingen nicht verfügbar: Die Spieldateien weichen von der erwarteten Version ab | consistency: tool name; shorter wording |
| `forcebridge.r_column` | Brücke nicht erzwingbar: ein Pfeiler stünde auf einem anderen Netz | Brücke nicht erzwingbar: Ein Pfeiler stünde auf einem anderen Netz | wording: full sentence after colon is capitalized |
| `forcebridge.r_edge` | Brücke nicht erzwingbar: die Strecke verlässt die Karte | Brücke nicht erzwingbar: Die Strecke verlässt die Karte | wording: capital after colon (full sentence) |
| `forcebridge.r_pier` | Hier nicht kreuzbar: ein Brückenpfeiler steht im Weg | Hier nicht kreuzbar: Ein Brückenpfeiler steht im Weg | wording: capital after colon (full sentence) |
| `forcebridge.r_beside` | Brücke nicht erzwingbar: etwas neben einer Zufahrt verhindert die Erdarbeiten | Brücke nicht erzwingbar: Etwas neben einer Zufahrt verhindert die Erdarbeiten | wording: capital after colon (full sentence) |
| `forcetunnel.mp` | Erzwungene Tunnel gibt es nicht im Mehrspielermodus | Tunnel erzwingen ist in einer Mehrspielerpartie nicht verfügbar | consistency: tool name "Tunnel erzwingen", same form as forcebridge.mp |
| `forcetunnel.off` | Erzwungene Tunnel sind abgeschaltet (SC3NETMOD_FORCETUNNEL=0) | Tunnel erzwingen ist abgeschaltet (SC3NETMOD_FORCETUNNEL=0) | consistency: tool name "Tunnel erzwingen" |
| `forcetunnel.edge` | der Tunnel verlässt die Karte | Der Tunnel verlässt die Karte | wording: shown after "...: %s", full sentence is capitalized |
| `forcetunnel.high` | das Gelände ist zu hoch | Das Gelände ist zu hoch | wording: capital after colon (shown after "...: %s") |
| `forcetunnel.long` | die Strecke ist länger als %d Felder | Die Strecke ist länger als %d Felder | wording: capital after colon |
| `forcetunnel.money` | es ist nicht genug Geld da | Nicht genug Geld | wording: same phrase as the other funds messages, shorter |
| `forcetunnel.notbuilt` | das Spiel hat die Strecke nicht angenommen, nichts wurde gebaut | Das Spiel hat die Strecke nicht angenommen, nichts wurde gebaut | wording: capital after colon |
| `forcetunnel.occupied` | ein Gebäude oder ein anderes Netz steht dort, wo das Gelände bewegt werden müsste | Ein Gebäude oder anderes Netz steht dort, wo das Gelände bewegt werden müsste | wording: capital after colon, slightly shorter |
| `forcetunnel.rows` | die Spuren der Allee brauchen unterschiedliches Gelände | Die Reihen der Allee brauchen unterschiedliches Gelände | meaning: rows (Reihen, as in forcetunnel.rowwhy), not lanes (Spuren) |
| `forcetunnel.short` | die Strecke muss mindestens 5 Felder lang sein (Straße, Portal, Tunnel, Portal, Straße) | Die Strecke muss mindestens 5 Felder lang sein (Straße, Portal, Tunnel, Portal, Straße) | wording: capital after colon |
| `forcetunnel.straight` | ein Tunnel muss gerade entlang des Rasters verlaufen | Ein Tunnel muss gerade entlang des Rasters verlaufen | wording: capital after colon |
| `forcetunnel.toomany` | das Gelände müsste an %d Punkten bewegt werden (Grenze %d) | Das Gelände müsste an %d Punkten bewegt werden (Grenze %d) | wording: capital after colon |
| `forcetunnel.toomuch` | das Gelände müsste mehr als %d Felder vom Tunnel entfernt bewegt werden | Das Gelände müsste mehr als %d Felder vom Tunnel entfernt bewegt werden | wording: capital after colon |
| `forcetunnel.tunnel` | auf dieser Linie gibt es schon einen Tunnel | Auf dieser Linie gibt es schon einen Tunnel | wording: capital after colon |
| `forcetunnel.watertable` | es müsste unter den Wasserspiegel gegraben werden | Es müsste unter den Wasserspiegel gegraben werden | wording: capital after colon |
| `landfill.not_ready_yet_let` | Noch nicht bereit: lass das Spiel kurz laufen | Noch nicht bereit: Spiel kurz laufen lassen | wording: formal/impersonal style like the stock game (no "du") |
| `lifespan.not_enough_funds_costs` | Nicht genug Geld: kostet $%s, du hast $%s | Nicht genug Geld: kostet $%s, Sie haben $%s | wording: stock game uses "Sie", not "du" |
| `restore.not_enough_funds_costs` | Nicht genug Geld: kostet $%s, du hast $%s | Nicht genug Geld: kostet $%s, Sie haben $%s | wording: stock game uses "Sie", not "du" |
| `lifespan.that_age_dead` | %d, die altern, %d verfallen. $%s | %d altern, %d verfallen. $%s | wording: "%d, die altern" was awkward; shorter |
| `lifespan.that_age_funds` | %d, die altern. Geld $%s | %d altern. Geld $%s | wording+consistency with that_age_dead |
| `lifespan.dead_date_damaged_free` | Verfallen (Datum beschädigt). Kostenlos | Verfallen (Datum defekt). Gratis | length: tight label, 39 -> 32; "gratis" as in rebuild_free |
| `lifespan.date_damaged_free_repair` | Datum beschädigt: kostenlose Reparatur | Datum defekt: kostenlose Reparatur | consistency+length with dead_date_damaged_free |
| `lifespan.cannot_build_there` | Hier kann nicht gebaut werden | Hier nicht baubar | consistency with waterhint.refused, shorter |
| `mp.cant_join_timeout` | Der Host antwortet nicht auf Port %d. Spielt er außerhalb deines Netzwerks, muss er diesen Port in seinem Router öffnen (Anleitung: Portweiterleitung / UPnP) und das Spiel in der Firewall erlauben | Der Host antwortet nicht auf Port %d. Spielt er außerhalb Ihres Netzwerks, muss er diesen Port in seinem Router öffnen (Anleitung: Portweiterleitung / UPnP) und das Spiel in der Firewall erlauben | wording: "Ihres" (Sie form), not "deines" |
| `mp.fired_guest` | Sie wurden gefeuert: Sie haben die Sitzung verlassen | Gefeuert: Sie haben die Sitzung verlassen | length: 52 -> 41 |
| `mp.go_city_comes` | Die neue Stadt des Hosts kommt: die Sitzung geht dort weiter | Die neue Stadt des Hosts kommt: Die Sitzung geht dort weiter | wording: capital after colon |
| `mp.go_fired_guest` | Sie wurden wegen Schulden gefeuert: der Host wählt für alle. Warten auf den Host | Sie wurden wegen Schulden gefeuert: Der Host wählt für alle. Warten auf den Host | wording: capital after colon |
| `mp.go_host_load` | Sie haben Stadt laden gewählt: die Stadt, die Sie laden, gehört allen | Sie haben Stadt laden gewählt: Die Stadt, die Sie laden, gehört allen | wording: capital after colon |
| `mp.go_host_new` | Sie haben Neue Stadt gewählt: sobald sie läuft, gehört sie allen | Sie haben Neue Stadt gewählt: Sobald sie läuft, gehört sie allen | wording: capital after colon |
| `mp.go_host_quit` | Der Host hat SimCity 3000 beenden gewählt: die Sitzung ist vorbei | Der Host hat SimCity 3000 beenden gewählt: Die Sitzung ist vorbei | wording: capital after colon |
| `mp.go_news_load` | %s hat Stadt laden gewählt: die geladene Stadt gehört allen | %s hat Stadt laden gewählt: Die geladene Stadt gehört allen | wording: capital after colon |
| `mp.go_news_new` | %s hat Neue Stadt gewählt: sobald sie läuft, gehört sie allen | %s hat Neue Stadt gewählt: Sobald sie läuft, gehört sie allen | wording: capital after colon |
| `mp.go_quit_host` | Sie haben Beenden gewählt: die Sitzung ist für alle vorbei | Sie haben Beenden gewählt: Die Sitzung ist für alle vorbei | wording: capital after colon |
| `mp.go_sending` | Ihre neue Stadt wird die Stadt der Sitzung: sie wird an alle gesendet | Ihre neue Stadt wird zur Sitzungsstadt und an alle gesendet | wording: "wird die Stadt der Sitzung: sie wird" was clumsy; shorter |
| `mp.hold_budget` | Haushalt | Budget | term: stock window name is "Budget" (SC3STRINGSGUI 225872fe:3a) |
| `mp.hold_query` | Abfrage | Information | term: stock Query tool is "Information" (225872fe:3c) |
| `mp.hold_list` | Wahrzeichen / Belohnungen | Baudenkmäler / Belohnungen | term: stock Landmarks = Baudenkmäler (225872fe:87) |
| `mp.joined_late` | %s ist der laufenden Sitzung beigetreten: alle laden die Stadt im nächsten Zug neu | %s ist der laufenden Sitzung beigetreten: Alle laden die Stadt im nächsten Zug neu | wording: capital after colon |
| `mp.late_wait` | Die Sitzung läuft: der Host sendet die Stadt im nächsten Zug | Die Sitzung läuft: Der Host sendet die Stadt im nächsten Zug | wording: capital after colon |
| `mp.left` | %s hat die Sitzung verlassen | %s ist gegangen | length: 28 -> 15 (en 7) |
| `mp.left_fired` | %s wurde gefeuert und hat die Sitzung verlassen | %s wurde gefeuert und ist gegangen | length+consistency with mp.left |
| `mp.left_xfer` | %s hat während der Stadtübertragung die Sitzung verlassen | %s ist während der Stadtübertragung gegangen | length+consistency with mp.left |
| `mp.no_session` | Keine Sitzung: die Nachricht wurde nicht gesendet | Keine Sitzung: Nachricht nicht gesendet | length: 49 -> 39 |
| `mp.not_now` | Jetzt nicht (zwischen Runden) | Jetzt nicht (zwischen Zügen) | consistency: turn = Zug (joined_late, late_wait) |
| `mp.queued` | In Warteschlange: nächste Runde | Wartet: nächster Zug | consistency: turn = Zug; length 31 -> 20 |
| `mp.redo_none` | Nichts von dir zum Wiederholen | Nichts von Ihnen zum Wiederholen | wording: Sie form, not "dir" |
| `mp.undo_none` | Nichts von dir zum Rückgängigmachen | Nichts von Ihnen rückgängig zu machen | wording: Sie form, natural phrasing |
| `mp.undo_pause` | Halte das Spiel an, um etwas rückgängig zu machen oder zu wiederholen | Zum Rückgängigmachen/Wiederholen Spiel anhalten | wording+length: no "du" imperative, 69 -> 47 |
| `mp.resync` | Die Städte sind nicht mehr synchron: die Stadt des Hosts wird neu geladen | Die Städte sind nicht mehr synchron: Die Stadt des Hosts wird neu geladen | wording: capital after colon |
| `mp.resync_host` | Die Städte sind nicht mehr synchron: diese Stadt wird erneut an alle gesendet | Die Städte sind nicht mehr synchron: Diese Stadt wird erneut an alle gesendet | wording: capital after colon |
| `mp.resync_join` | %s tritt bei: die Stadt des Hosts wird neu geladen | %s tritt bei: Die Stadt des Hosts wird neu geladen | wording: capital after colon |
| `mp.resync_loop` | Die Städte laufen nach 3 Neuladungen weiter auseinander: es wird nicht mehr neu geladen | Die Städte laufen nach 3 Neuladungen weiter auseinander: Neuladen gestoppt | wording+length: 87 -> 73 |
| `mp.err_onlyhost` | nur der Host kann starten, und zwar aus der Lobby | Nur der Host kann starten (aus der Lobby) | wording: capital (full sentence), shorter |
| `mp.e_save` | Die Stadt konnte nicht gespeichert werden | Speichern der Stadt fehlgeschlagen | length: 41 -> 34 |
| `mp.err_write` | %s konnte nicht geschrieben werden (Fehler %lu) | Schreiben von %s fehlgeschlagen (Fehler %lu) | length: 47 -> 44 |
| `mp.rj_ydiff` | Baustil %s: seine Gebäude weichen von denen des Gastgebers ab | Baustil %s: Seine Gebäude weichen von denen des Hosts ab | consistency: Host, not Gastgeber (all other mp keys) |
| `mp.rj_yhost` | Baustil %s: der Gastgeber hat ihn installiert, du nicht | Baustil %s: beim Host installiert, bei Ihnen nicht | consistency: Host + Sie, same pattern as rj_fhost |
| `mp.rj_yyou` | Baustil %s: du hast ihn installiert, der Gastgeber nicht | Baustil %s: bei Ihnen installiert, beim Host nicht | consistency: Host + Sie, same pattern as rj_fyou |
| `mp.rt_ask` | Freunde außerhalb deines Netzwerks | Freunde außerhalb Ihres Netzwerks | wording: Sie form |
| `mp.rt_busy2` | Frage den Router (UPnP / NAT-PMP) | Router wird abgefragt (UPnP / NAT-PMP) | wording: status style like rt_busy, not first person |
| `mp.rt_cgnat` | Dein Anbieter nutzt CGNAT | Ihr Anbieter nutzt CGNAT | wording: Sie form |
| `mp.rt_double2` | Öffne Port %d auch im Hauptrouter | Port %d auch im Hauptrouter öffnen | wording: impersonal infinitive, no "du" imperative |
| `mp.rt_lan` | In deinem Netzwerk: %s  Port %d | In Ihrem Netzwerk: %s  Port %d | wording: Sie form |
| `mp.rt_share` | Für deine Freunde: %s  Port %d | Für Ihre Freunde: %s  Port %d | wording: Sie form |
| `mp.st_lobby` | Host auf Port %s (%d Spieler) | Gehostet auf Port %s (%d Spieler) | wording: "Host auf Port" reads as a noun, not hosting |
| `mp.st_lobby1` | Host auf Port %s (1 Spieler) | Gehostet auf Port %s (1 Spieler) | wording: as mp.st_lobby |
| `mp.st_nocity` | Keine Stadt geladen. Zuerst eine Stadt öffnen. | Keine Stadt geladen. Erst Stadt öffnen oder starten. | meaning: "or start" was missing |
| `placehints.piers` | "Kai: 5 Wasserkanten, " | "Pier: 5 Randfelder am Wasser, " | meaning: 5 edge cells on water; stock word Pier |
| `placehints.runway` | "Piste: ab 3x5, " | "Landebahn: ab 3x5, " | term: stock Runway = Landebahn (SC3STRINGSBUILDINGS a1096a4f:2b02) |
| `rcibars.tooltip` | Kapazität in Gebrauch: Flughafen %ld%%, Hafen %ld%% | Auslastung: Flughafen %ld%%, Hafen %ld%% | wording: "Kapazität in Gebrauch" unidiomatic, shorter |
| `resize.cd_desc_look` | Importierte Ansicht. Gleicher Dienst und gleicher Preis wie das Original. | Importierte Optik. Gleiche Leistung und gleicher Preis wie das Original. | meaning: look = Optik (Ansicht = view); service = Leistung |
| `resize.cd_lookn` | Ansicht %d von %d | Optik %d von %d | meaning: look = Optik, not Ansicht (view) |
| `resize.cd_title` | Ansicht wählen | Optik wählen | meaning: look = Optik |
| `resize.cv_look` | Ansicht %d von %d: %s | Optik %d von %d: %s | meaning: look = Optik |
| `resize.cv_look_stock` | Ansicht %d von %d: Original | Optik %d von %d: Original | meaning: look = Optik |
| `resize.cs_desc_look` | Stil %s, mit der Grafik des Spiels. Gleicher Dienst und gleicher Preis wie das Original. | Stil %s, mit der Grafik des Spiels. Gleiche Leistung und gleicher Preis wie das Original. | consistency with cd_desc_look (service = Leistung) |
| `resize.mt_civvar` | Stadtbauten: mehr Ansichten | Öffentliche Bauten: mehr Optiken | meaning: civic = öffentlich (stock "Öffentliche & Sondergebäude"), look = Optik |
| `resize.mt_civstyle` | Bauten + Belohnungen: Stile | Öffentliche + Belohnungen: Stile | meaning: civic = öffentliche Gebäude, "Bauten" lost it |
| `resize.exb_label` | Globus-Taste (Exchange): | Globus-Knopf (Exchange): | consistency: button = Knopf elsewhere; Taste is a keyboard key |
| `resize.interface_scale` | Skalierung der Oberfläche: | Oberflächengröße: | length: tight label 26 -> 17 |
| `resize.lmb_n_venue` | Veranstaltungsort | Spielstätte | length: 17 -> 11 (en 5) |
| `resize.lmb_n_business` | Geschäft | Wirtschaft | meaning: category Business, "Geschäft" reads as shop |
| `resize.lmb_culture` | Wohnungen und Geschäfte in der Nähe gewinnen an Wert, bessere Zustimmung und mehr Platz für Wohnungen | Wohnungen und Geschäfte in der Nähe gewinnen an Wert, bessere Bewertung und mehr Platz für Wohnungen | term: stock Approval Rating = Bewertung (SC3STRINGSWINDOW 29541f4:1d2) |
| `resize.lmb_government` | Geschäfte in der Nähe gewinnen an Wert, bessere Zustimmung und viel weniger Kriminalität | Geschäfte in der Nähe gewinnen an Wert, bessere Bewertung und viel weniger Kriminalität | term: stock Approval Rating = Bewertung (SC3STRINGSWINDOW 29541f4:1d2) |
| `resize.lmb_monument` | Wohnungen in der Nähe gewinnen an Wert, bessere Zustimmung und viel mehr Platz für Wohnungen | Wohnungen in der Nähe gewinnen an Wert, bessere Bewertung und viel mehr Platz für Wohnungen | term: stock Approval Rating = Bewertung (SC3STRINGSWINDOW 29541f4:1d2) |
| `resize.lmb_palace` | Wohnungen in der Nähe gewinnen viel an Wert, bessere Zustimmung, weniger Kriminalität und mehr Platz für Wohnungen | Wohnungen in der Nähe gewinnen viel an Wert, bessere Bewertung, weniger Kriminalität und mehr Platz für Wohnungen | term: stock Approval Rating = Bewertung (SC3STRINGSWINDOW 29541f4:1d2) |
| `resize.lmb_worship` | Wohnungen in der Nähe gewinnen an Wert, bessere Zustimmung, weniger Kriminalität und mehr Platz für Wohnungen | Wohnungen in der Nähe gewinnen an Wert, bessere Bewertung, weniger Kriminalität und mehr Platz für Wohnungen | term: stock Approval Rating = Bewertung (SC3STRINGSWINDOW 29541f4:1d2) |
| `resize.lml_crime` | Kriminalität %ld oder weniger | Kriminalität max. %ld | length: 29 -> 21 |
| `resize.lml_pollution` | Verschmutzung %ld oder weniger | Verschmutzung max. %ld | length+consistency with lml_crime |
| `resize.lml_eq` | Bildung der Erwerbstätigen %ld | Bildung der Arbeitskräfte %ld | term: stock Workforce = Arbeitskräfte (29541f4:1fa) |
| `resize.lml_le` | Lebenserwartung der Erwerbstätigen %ld | Lebenserwartung der Arbeitskräfte %ld | term: stock "Lebenserwartung der Arbeitskräfte" (29541f4:1fa) |
| `resize.lml_label` | Freigeschaltet bei %.400s. | Freischaltung: %.400s. | wording: "bei nächsten Monat"/"bei Jahr X" were ungrammatical; shorter |
| `resize.lml_soon` | nächsten Monat | nächster Monat | wording: fits after "Freischaltung:" |
| `resize.lml_rating` | Beliebtheit des Bürgermeisters %ld%% | Bewertung %ld%% | term: stock Approval Rating %s%% = Bewertung %s%% (29541f4:28d); 36 -> 15 |
| `resize.lml_landmarks` | %ld Wahrzeichen gebaut | %ld Baudenkmäler gebaut | term: stock Landmarks = Baudenkmäler |
| `resize.lml_unlocked` | Neues Wahrzeichen verfügbar: %.80s | Neues Baudenkmal verfügbar: %.80s | term: Baudenkmal |
| `resize.lml_unlocked_cls` | %d neue Wahrzeichen (%.30s), darunter %.80s | %d neue Baudenkmäler (%.30s), darunter %.80s | term: Baudenkmal |
| `resize.lml_unlocked_n` | %d neue Wahrzeichen, darunter %.80s | %d neue Baudenkmäler, darunter %.80s | term: Baudenkmal |
| `resize.lmp_many` | %d Wahrzeichen, darunter %.80s | %d Baudenkmäler, darunter %.80s | term: Baudenkmal |
| `resize.mt_lmbuff` | Wahrzeichen: Wirkungen | Baudenkmäler: Wirkungen | term: Baudenkmal |
| `resize.mt_lmlock` | Wahrzeichen: nach Zielen | Baudenkmäler: nach Zielen | term: Baudenkmal |
| `rewlock.lead` | Freigeschaltet bei | Freischaltung: | wording: "Freigeschaltet bei Jahr X" ungrammatical; matches resize.lml_label |
| `rewlock.deal_any` | Geschäftsvertrag: kommt als Petition und wird freigeschaltet, wenn Sie annehmen. | Geschäftsvertrag: kommt als Petition, wird bei Annahme freigeschaltet. | wording: "wenn Sie annehmen" lacked an object |
| `rewlock.deal_end` | %.400s. Wird freigeschaltet, wenn Sie annehmen. | %.400s. Wird bei Annahme freigeschaltet. | wording: as deal_any, shorter |
| `rewlock.deal_now` | Geschäftsvertrag: angeboten, wenn die Kasse unter $%s (jetzt $%s) 3 Monate bleibt | Geschäftsvertrag: angeboten, wenn die Kasse 3 Monate unter $%s (jetzt $%s) bleibt | wording: word order |
| `rewlock.pet_due` | Eine Petition kommt (oder kam): nehmen Sie sie an, um dies freizuschalten. | Eine Petition kommt (oder kam): Annehmen schaltet dies frei. | length: 74 -> 59 |
| `mp.hold_off` | %s hat %s geschlossen: Die Sitzung geht weiter | %s hat %s geschlossen: Sitzung läuft weiter | length: 46 -> 42 |
| `resize.tp_more` | Weitere Optionen: | Mehr Optionen: | length: 17 -> 14 |
| `resize.mt_note2` | Große Städte oder Alleen brauchen ihren Mod. | Große Städte oder Städte mit Alleen laden nur mit ihrem Mod. | meaning: a city with avenues needs its mod to load, not the avenues |
| `resize.mt_rcibars` | RCI-Balken | Detaillierte WGI-Balken | term+meaning: stock RCI letters are W/G/I (225872fe:41-43); "detailed" was missing |
| `resize.mt_restore` | Gebäude renovieren | Gebäude erneuern | consistency: restore = Erneuern (lifespan.restore) |
| `resize.mt_stationwarn` | Bahnhofswarnung | Stationswarnungen | meaning: covers bus and subway stations too, not only Bahnhof |
| `resize.mt_title` | Mods und Funktionen | Mods und Funktionen an/aus | meaning: "turn on/off" was missing; as mt_button |
| `resize.build_over_zones` | Über Zonen bauen | Über Baugebiete bauen | term: stock Zone = Baugebiete (225872fe:2) |
| `resize.ssw_f_zone` | Zone: %s | Gebiet: %s | term: stock zone = Gebiet/Baugebiet |
| `resize.picker_no_build_tool` | Pipette: dafür gibt es kein Bauwerkzeug | Pipette: Dafür gibt es kein Bauwerkzeug | wording: capital after colon |
| `resize.picker_no_game_tool` | Pipette: das Spiel hat dafür kein Werkzeug | Pipette: Das Spiel hat dafür kein Werkzeug | wording: capital after colon |
| `resize.picker_nothing_here` | Pipette: hier gibt es nichts zu kopieren | Pipette: Hier gibt es nichts zu kopieren | wording: capital after colon |
| `resize.roadmenu_boulevard` | Boulevard (3 Spuren) | Boulevard (3 Reihen) | meaning: 3 rows of cells (es filas), not lanes |
| `resize.roadmenu_noforce` | Erzwungener Tunnel und Brücke: nicht installiert | Tunnel/Brücke erzwingen: nicht installiert | consistency: tool names; shorter |
| `resize.roadmenu_offmap` | Nicht möglich: Reihe %d liegt außerhalb der Karte | Nicht möglich: Reihe %d verlässt die Karte | length: 49 -> 41 |
| `resize.roadmenu_why_block` | etwas ist im Weg gebaut | etwas Gebautes im Weg | wording: "ist im Weg gebaut" unidiomatic |
| `resize.ssw_e_note` | Gespeichert gilt sofort, ohne Neustart. | Gespeicherte Änderungen gelten sofort, ohne Neustart. | wording: "Gespeichert gilt sofort" ungrammatical |
| `resize.ssw_menu` | Haken Sie die Stile an, mit denen neue Städte beginnen. | Stile anhaken, mit denen neue Städte beginnen. | length+style: impersonal, 55 -> 46 |
| `resize.ssw_mine_tag` | "  (meins)" | "  (eigen)" | wording: "(meins)" colloquial; own style |
| `resize.ssw_need_name` | Neuen Namen in die Zeile Name schreiben | Neuen Namen in der Zeile Name eingeben | wording: eingeben for typing |
| `resize.ssw_e_unsaved` | " (nicht gespeichert)" | " (ungespeichert)" | length: 20 -> 16 |
| `resize.ssw_c9300` | Bauernhof | Farm | length: 9 -> 4 (en 4) |
| `waterhint.dry_nofresh` | kein Süßwasser in 2 Feldern | kein Süßwasser bis 2 Felder weit | meaning: "in 2 Feldern" reads as "in 2 fields", not within 2 cells |
| `waterhint.ok_tower` | Wasser: ein Wasserturm braucht kein Wasser daneben | Wasser: Ein Turm braucht kein Wasser daneben | length 50 -> 44; capital after colon |
| `waterhint.dry_fresh` | Süßwasser: hier passt eine Pumpe, keine Entsalzungsanlage | Süßwasser: Hier passt eine Pumpe, keine Entsalzungsanlage | wording: capital after colon |
| `resize.mt_lotgrow` | Zonen: nicht quadratische Gebäude | Gebiete: nicht quadr. Gebäude | term: Gebiete (stock); length: clipped in game at full length (page 1 right column) |

## French (fr): 69 changes

### Glossary (stock source: file group:instance in `Apps\Res\Text\FRENCH`)

| en | fr | source |
|---|---|---|
| Mayor | Maire | SC3STRINGSADVISORHELP.IXF e26ec3b8:bbb (logiciel pour maires) |
| Preferences | Préférences | SC3STRINGSGUI.IXF 225872fe:8d |
| Budget | Budget | SC3STRINGSGUI.IXF 225872fe:3a |
| Ordinance | Arrêté | SC3STRINGSGUI.IXF 225872fe:3b |
| Query | Infos | SC3STRINGSGUI.IXF 225872fe:3c |
| View Data | Afficher données | SC3STRINGSGUI.IXF 225872fe:3d |
| Meet | Rencontrer | SC3STRINGSGUI.IXF 225872fe:6 |
| Landmarks | Monuments | SC3STRINGSGUI.IXF 225872fe:87 |
| Rewards & Opportunities | Récompenses & opportunités | SC3STRINGSGUI.IXF 225872fe:9b |
| City Options (City Properties) | Options ville | SC3STRINGSWINDOW.IXF 29541f4:21c |
| Load City | Charger une ville | SC3STRINGSMENU.IXF 3c09aff:2 |
| New City | Nouvelle ville | SC3STRINGSMENU.IXF Start New City |
| Road | Route | SC3STRINGSGUI.IXF 225872fe:22 |
| Highway | Autoroute | SC3STRINGSGUI.IXF 225872fe:9a |
| On-Ramp | Bretelle d'autoroute | SC3STRINGSGUI.IXF 225872fe:a4 |
| Rail | Voie ferrée | SC3STRINGSGUI.IXF 225872fe:26 |
| Train Station | Gare | SC3STRINGSGUI.IXF 225872fe:27 |
| Subway / Subway Station | Métro / Station de métro | SC3STRINGSGUI.IXF 225872fe:28, 225872fe:29 |
| Bus Stop | Arrêt de bus | SC3STRINGSGUI.IXF 225872fe:25 |
| Light / Medium / Dense Residential | Résidentielle faible / moyenne / dense | SC3STRINGSGUI.IXF 225872fe:4e, 4d, 4c |
| Commercial / Industrial (zone) | Commerciale / Industrielle | SC3STRINGSGUI.IXF 225872fe:1d, 1e |
| College | Lycée | SC3STRINGSGUI.IXF 225872fe:5c |
| Police Station | Poste de police | SC3STRINGSGUI.IXF 225872fe:83 |
| Fire Station | Caserne de pompiers | SC3STRINGSGUI.IXF 225872fe:35 |
| Water Tower | Château d'eau | SC3STRINGSBUILDINGS.IXF Water Tower rows |
| Desalinization Plant | Station de dessalement | SC3STRINGSBUILDINGS.IXF a1096a4f:fa |
| Water Treatment Plant | Station d'épuration | SC3STRINGSBUILDINGS.IXF Water Treatment Plant rows |
| Landfill | Site d'enfouissement (mod keeps décharge, see unsure) | SC3STRINGSBUILDINGS.IXF a1096a4f:2716 |
| Land Value | Valeur du terrain | SC3STRINGSQUERY.IXF Land Value: |
| Approval Rating | Cote de popularité | SC3STRINGSWINDOW.IXF 29541f4:1d2 |
| City Planner | Urbaniste | SC3STRINGSSIM.IXF c29a6083:57 |
| You're fired | Vous êtes limogé | SC3STRINGSADVISORHEADING.IXF 825adc5a:ce |
| Business Deals | Contrats | SC3STRINGSWINDOW.IXF 29541f4:a2 |
| Income / Expenditures | Recettes / Dépenses | SC3STRINGSWINDOW.IXF Income, Expenditures |
| Funds | Fonds | SC3STRINGSGUI.IXF 225872fe:11 |
| Congested (traffic) | Saturé(e) | SC3STRINGSQUERY.IXF Rail Usage: Congested |
| Transit | Transports en commun | SC3STRINGSWINDOW.IXF Transit |
| cell (map tile) | case | none in stock text (stock uses carré in BAT tools); mod keeps case consistently |
| drag (network) | tracé | none in stock text |
| Colon spacing | space before colon ('Fonds :') | SC3STRINGSGUI.IXF 225872fe:11 |

### Unsure

- `landfill.not_landfill`: Stock calls the landfill 'Site d'enfouissement' (GUI 'Enfouissement.'); the mod uses 'décharge' in all landfill.* keys and graphs.to_landfill. Kept décharge for length and naturalness; switch all together if stock wording is wanted.
- `resize.every`: 'Délai :' for the autosave interval label (50 px). 'Toutes les :' is closer to 'Every:' but longer; left as is.
- `dataview.teachers`: Stock says 'Instituteurs' for school teachers; mod uses 'Enseignants' (also cuadros.teachers_professors_strike, lifespan.teachers_this_one). Kept, both correct.
- `placehints.st_railsub`: Stock 'Subway to Rail Connection' = 'Connexion métro/train'; current 'Train vers métro' kept for length.
- `dataview.no_trip_data_sc3resize`: 'Pas de données' drops 'trip'; tight key, a fuller form would exceed the room.

### Longer than en/es x1.3 (no shorter correct form)

`graphs.air_pollution`, `graphs.grp_debt_bonds`, `graphs.grp_jobs_workers`, `graphs.grp_tax_rates`, `graphs.grp_unpowered`, `graphs.unpowered`, `landfill.not_landfill`, `lifespan.declines_from`, `mp.cant_join`, `mp.cant_join_net`, `mp.go_host_new`, `mp.hold_on`, `mp.not_now`, `placehints.st_dead_rail`, `resize.lmb_n_venue`, `resize.lml_crime`, `resize.move_button`, `resize.mt_newreward`, `resize.roadmenu_title_rail`, `resize.roadmenu_tunnel`, `resize.ssw_e_save`, `resize.ssw_e_unsaved`, `resize.ssw_mine_tag`, `resize.ssw_s_bat`, `rewlock.deal_year`, `rewlock.deal_year_now`, `stationwarn.rail_no_track`, `xferhint.row`

### Changed keys

| key | old | new | reason |
|---|---|---|---|
| `caphint.college` | Places universitaires : %s + %s (étudiants %s) | Places en lycée : %s + %s (lycéens %s) | term: stock College = Lycée |
| `caphint.police` | Commissariats : %ld + 1 | Postes de police : %ld + 1 | term: stock Police Station = Poste de police |
| `caphint.recycling` | Déchets le mois dernier : %s, recyclés %s  \|  celui-ci recycle %lu%% des déchets de jusqu'à %s habitants | Déchets le mois dernier : %s, recyclés %s  \|  celui-ci recycle %lu%% des déchets d'au plus %s habitants | wording: 'de jusqu'à' ungrammatical |
| `cuadros.aging_plants_capacity_falls` | Usines vieillissantes : %ld (capacité en baisse) | Stations vieillissantes : %ld (capacité en baisse) | meaning: water treatment plants, not factories |
| `cuadros.plants` | Usines (%ld) | Stations (%ld) | meaning: water treatment plants (stock Station d'épuration) |
| `cuadros.colleges` | Universités | Lycées | term: stock College = Lycée |
| `cuadros.colleges_2` | universités | lycées | term: stock College = Lycée |
| `cuadros.schools_and_colleges` | écoles et universités | écoles et lycées | term: stock College = Lycée |
| `cuadros.students_places` | étudiants / places | lycéens / places | term: stock college students = lycéens |
| `dataview.college` | Université | Lycée | term: stock College = Lycée |
| `dataview.strike_both` | école et université | école et lycée | term: stock College = Lycée |
| `dataview.strike_college` | université | lycée | term: stock College = Lycée |
| `graphs.college_capacity` | Capacité univ. | Capacité lycées | term: stock College = Lycée |
| `graphs.college_students` | Étudiants | Lycéens | term/meaning: college students, stock = lycéens |
| `graphs.grp_colleges` | Universités | Lycées | term: stock College = Lycée (shorter) |
| `dataview.cap_congestion_highways` | Embouteillages autoroutes (V) | Saturation des autoroutes (V) | consistency: congestion = saturation, as subway key |
| `dataview.cap_congestion_roads` | Embouteillages rues (V) | Saturation des rues (V) | consistency + wording: congestion = saturation |
| `dataview.cap_trips_key` | V : trajets et embouteillages par réseau | V : trajets et saturation par réseau | consistency: congestion = saturation |
| `forcebridge.r_column` | Impossible de forcer le pont : une pile tomberait sur un autre réseau | Impossible de forcer le pont : une pile reposerait sur un autre réseau | wording: 'tomberait' reads as falling |
| `forcetunnel.long` | le trajet dépasse %d cases | le tracé dépasse %d cases | consistency: drag = tracé (as forcebridge keys) |
| `forcetunnel.short` | le trajet doit faire au moins 5 cases (route, entrée, tunnel, entrée, route) | le tracé doit faire au moins 5 cases (route, entrée, tunnel, entrée, route) | consistency: drag = tracé |
| `forcetunnel.occupied` | un bâtiment ou un autre réseau se trouve là où le terrain devrait bouger | un bâtiment ou un autre réseau se trouve là où il faudrait modifier le terrain | wording: 'le terrain devrait bouger' unnatural, matches toomany |
| `forcetunnel.rows` | les voies de l'avenue demandent des terrains différents | les rangées de l'avenue demandent des terrains différents | consistency: row = rangée (rowwhy, roadmenu keys) |
| `lifespan.that_age_dead` | %d qui vieillissent, %d en ruine. $%s | %d vieillissants, %d en ruine. $%s | wording/length: shorter, tight key |
| `lifespan.that_age_funds` | %d qui vieillissent. Fonds $%s | %d vieillissants. Fonds $%s | consistency with that_age_dead |
| `mp.fired_guest` | Vous avez été viré : vous avez quitté la session | Limogé : vous avez quitté la session | term: stock YOU'RE FIRED = VOUS ETES LIMOGE |
| `mp.go_fired_guest` | Vous avez été viré pour dettes : l'hôte choisit pour tous. En attente de l'hôte | Vous avez été limogé pour dettes : l'hôte choisit pour tous. En attente de l'hôte | term: fired = limogé (stock) |
| `mp.go_fired_host` | Vous avez été viré pour dettes : votre choix (Charger, Nouvelle ou Quitter) vaut pour toute la session | Vous avez été limogé pour dettes : votre choix (Charger, Nouvelle ou Quitter) vaut pour toute la session | term: fired = limogé (stock) |
| `mp.go_news_back` | %s est revenu à la fenêtre de renvoi : choisit encore | %s est revenu à la fenêtre de limogeage : il choisit encore | term + wording: fired = limogé, missing subject |
| `mp.go_st_host` | Viré : vous choisissez pour tous | Limogés : vous choisissez pour tous | term + meaning: es plural Despedidos, fired = limogé |
| `mp.go_st_wait` | Virés : %s choisit pour tous | Limogés : %s choisit pour tous | term: fired = limogé (stock) |
| `mp.go_yours` | Votre fenêtre de renvoi fonctionne à nouveau : à vous de choisir | Fenêtre de limogeage active : à vous de choisir | term + length: fired = limogé (stock), shorter |
| `mp.hold_fired` | %s : Vous êtes viré ! (la ville est endettée) | %s : Vous êtes limogé ! (la ville est endettée) | term: stock VOUS ETES LIMOGE |
| `mp.hold_gameover` | Vous êtes viré ! | Vous êtes limogé ! | term: stock VOUS ETES LIMOGE |
| `mp.host_fired` | L'hôte a été viré : la session est terminée | L'hôte a été limogé : la session est terminée | term: fired = limogé (stock) |
| `mp.left_fired` | %s a été viré et a quitté la session | %s a été limogé et a quitté la session | term: fired = limogé (stock) |
| `mp.hold_query` | Requête | Infos | term: stock Query window = Infos |
| `mp.ramp_corner` | En multijoueur, les bretelles d'accès ne se construisent que sur des tronçons droits | En multijoueur, les bretelles d'autoroute ne se construisent que sur des tronçons droits | term: stock On-Ramp = Bretelle d'autoroute |
| `placehints.piers` | "quais : 5 bords d'eau, " | "quais : 5 cases de bord sur l'eau, " | meaning: 5 edge cells on water, not 5 edges |
| `placehints.st_dead_railsub` | ne touche ni voie ni tunnel : 0 trajet | ne touche ni voie ni métro : 0 trajet | term: subway = métro (stock), tunnel ambiguous |
| `placehints.st_dead_subway` | ne touche pas le tunnel : 0 trajet | ne touche pas le métro : 0 trajet | term: subway = métro (stock) |
| `placehints.st_nodest_railsub` | ni la voie ni le tunnel ne mènent à une autre gare ou au bord : 0 trajet | ni la voie ni le métro ne mènent à une autre gare ou au bord : 0 trajet | term: subway = métro (stock) |
| `placehints.st_nodest_subway` | le tunnel ne mène à aucune autre station ni au bord : 0 trajet | le métro ne mène à aucune autre station ni au bord : 0 trajet | term: subway = métro (stock) |
| `resize.lmb_culture` | les logements et commerces proches prennent de la valeur, meilleure approbation et plus de place pour les logements | les logements et commerces proches prennent de la valeur, meilleure popularité et plus de place pour les logements | term: stock Approval Rating = Cote de popularité |
| `resize.lmb_government` | les commerces proches prennent de la valeur, meilleure approbation et beaucoup moins de criminalité | les commerces proches prennent de la valeur, meilleure popularité et beaucoup moins de criminalité | term: approval = popularité (stock) |
| `resize.lmb_monument` | les logements proches prennent de la valeur, meilleure approbation et beaucoup plus de place pour les logements | les logements proches prennent de la valeur, meilleure popularité et beaucoup plus de place pour les logements | term: approval = popularité (stock) |
| `resize.lmb_palace` | les logements proches prennent beaucoup de valeur, meilleure approbation, moins de criminalité et plus de place pour les logements | les logements proches prennent beaucoup de valeur, meilleure popularité, moins de criminalité et plus de place pour les logements | term: approval = popularité (stock) |
| `resize.lmb_worship` | les logements proches prennent de la valeur, meilleure approbation, moins de criminalité et plus de place pour les logements | les logements proches prennent de la valeur, meilleure popularité, moins de criminalité et plus de place pour les logements | term: approval = popularité (stock) |
| `resize.lml_landvalue` | valeur foncière %ld | valeur du terrain %ld | term: stock Land Value = Valeur du terrain |
| `resize.mt_city` | Maintenant, dans cette ville (à la validation, sans redémarrer) | Maintenant, dans cette ville (via OK, sans redémarrer) | length: shorter, same meaning |
| `resize.mt_extra_more` | et %d de plus (voir sc3mods.log) | et %d autres (voir sc3mods.log) | wording/consistency with mp.rj_more |
| `resize.mt_verdatos` | Cartes nettes | Cartes de données nettes | meaning: 'data' was dropped |
| `resize.sp_ea` | EU+Asia | EU+Asie | wording: Asia in French |
| `resize.sp_na` | NA+Asia | NA+Asie | wording: Asia in French |
| `resize.ssw_c5700` | Com. moyen, pauvre | Com. moyenne, pauvre | consistency: zone is feminine (stock Commerciale moyenne) |
| `resize.ssw_c6100` | Com. moyen, riche | Com. moyenne, riche | consistency: zone is feminine (stock Commerciale moyenne) |
| `resize.ssw_city` | Cette ville : %s (Options de la ville) | Cette ville : %s (Options ville) | term: stock City Options window = Options ville |
| `resize.ssw_e_note` | Enregistré, cela s'applique aussitôt, sans redémarrer. | Enregistrement appliqué aussitôt, sans redémarrage. | wording: dangling 'Enregistré, cela' |
| `rewlock.castle` | Secret : refusez l'accord de la pétition "%.60s" et tapez le mot de code que l'on vous donne. | Secret : refusez l'accord de la pétition "%.60s" et tapez le mot de passe que l'on vous donne. | wording: 'mot de code' not idiomatic |
| `waterhint.dry_fresh` | eau douce : une pompe convient ici, pas une usine de dessalement | eau douce : une pompe convient ici, pas une station de dessalement | term: stock Desalinization Plant = Station de dessalement |
| `waterhint.dry_salt` | eau salée : il faut une usine de dessalement | eau salée : il faut une station de dessalement | term: stock Desalinization Plant = Station de dessalement |
| `xferhint.nodest_both` | Correspondance : valide mais inutile, ni le train ni le métro ne mènent à une autre gare | Correspondance : valide mais inutile, ni le train ni le métro ne mènent à une autre station | meaning: subway stops are stations, not gares |
| `xferhint.ok` | Correspondance : OUI, train et métro mènent à d'autres gares | Correspondance : OUI, train et métro mènent à d'autres stations | meaning: subway stops are stations, not gares |
| `autosave.failed` | Échec de la sauvegarde auto | Échec sauvegarde auto | length: shorter |
| `mp.go_host_load` | Vous avez choisi Charger une ville : la ville que vous chargez sera celle de tous | Vous avez choisi Charger une ville : la ville chargée sera celle de tous | length: shorter |
| `mp.joined` | %s a rejoint la session | %s est arrivé | wording/length: pairs with '%s est parti' |
| `resize.roadmenu_why_block` | quelque chose est construit sur le passage | une construction gêne le passage | length + wording |
| `waterhint.detail` | production %ld sur %ld  \|  il faut de l'électricité | production %ld sur %ld  \|  besoin d'électricité | length: shorter |
| `resize.ssw_discard` | Modifications abandonnées | Modifications annulées | wording: natural for discarded changes |

## Italian (it): 119 changes

### Glossary (stock source: file group:instance in `Apps\Res\Text\ITALIAN`)

| en | it | source |
|---|---|---|
| Mayor | Sindaco | SESTRINGSUI.IXF 41f2625:3 |
| Budget | Bilancio | SC3STRINGSGUI.IXF 225872fe:3a |
| Preferences | Preferenze | SC3STRINGSGUI.IXF 225872fe:8d |
| Ordinances | Ordinanze | SC3STRINGSGUI.IXF 225872fe:3b |
| Query | Interrogazione | SC3STRINGSGUI.IXF 225872fe:3c |
| View Data | Visualizza Dati | SC3STRINGSGUI.IXF 225872fe:3d |
| Meet | Incontra | SC3STRINGSGUI.IXF 225872fe:6 |
| Load City | Carica Città | SC3STRINGSMENU.IXF 3c09aff:2 |
| New City | Nuova Città | SC3STRINGSGUI.IXF 225872fe:90 |
| City Options (City Properties) | Opzioni Città | SC3STRINGSWINDOW.IXF 29541f4:21c |
| Graphs | Grafici | SC3STRINGSWINDOW.IXF 29541f4:160 |
| Rewards & Opportunities | Occasioni e Ricompense | SC3STRINGSGUI.IXF 225872fe:9b |
| Landmarks | Edifici Famosi | SC3STRINGSGUI.IXF 225872fe:87 |
| Tunnels | Gallerie | SC3STRINGSADVISORHELPTITLES.IXF 82b85965:1774 |
| Bridge | Ponte | SC3STRINGSBUILDINGS.IXF a1096a4f:57 |
| Cells: | Celle: | stock_it.tsv row en 'Cells:' |
| Road | Strada | SC3STRINGSBUILDINGS.IXF a1096a4f:1d |
| Highway | Autostrada | SC3STRINGSBUILDINGS.IXF a1096a4f:49 |
| Avenue | viale (stock has Corso, kept viale; see unsure) | SC3STRINGSBUILDINGS.IXF a1096a4f:2bc4 |
| Rail | Ferrovia | SC3STRINGSGUI.IXF 225872fe:26 |
| Subway | Metropolitana / metro | SC3STRINGSGUI.IXF 225872fe:7e |
| Train Station | Stazione Treni | SC3STRINGSBUILDINGS.IXF a1096a4f:ed |
| Bus Stop | Fermata Autobus | SC3STRINGSGUI.IXF 225872fe:25 |
| Landfill | Discarica | SC3STRINGSADVISORHEADING.IXF 825adc5a:e1 |
| Bonds | Titoli | SC3STRINGSSIM.IXF c29a6083:62 |
| Loans | Prestiti | SC3STRINGSADVISORHELPTITLES.IXF 82b85965:bbe |
| Income | Entrate | SC3STRINGSWINDOW.IXF 29541f4:87 |
| Approval Rating | Gradimento | SC3STRINGSWINDOW.IXF 29541f4:1d2 |
| Life Expectancy | Aspettativa di Vita | SC3STRINGSWINDOW.IXF 29541f4:1fb |
| Education Quotient | Grado Istruzione | SC3STRINGSWINDOW.IXF 29541f4:1e4 |
| Land Value | Valore Terreni | SC3STRINGSWINDOW.IXF 29541f4:16f |
| City Planner | Urbanista | SC3STRINGSSIM.IXF c29a6083:57 |
| Business Deals | Accordi d'Affari | SC3STRINGSWINDOW.IXF 29541f4:1d0 |
| Water Pipe | Conduttura d'acqua | SC3STRINGSBUILDINGS.IXF a1096a4f:14e |
| Water Pollution | Inquinamento Idrico | SC3STRINGSQUERY.IXF 82e0074c:60 |
| Light/Dense Residential | Residenziale a Bassa/Alta Densità | SC3STRINGSGUI.IXF 225872fe:4e / 4c |
| Undo | Annulla | BAMBESTRINGSMAIN.IXF 9a0884ad:17 |
| Options | Opzioni | SC3STRINGSGUI.IXF 225872fe:9e |
| Autosave | Autosalvataggio | none in stock text |
| Host / Join (multiplayer) | host, Ospita / Unisciti | none in stock text |

### Unsure

- `resize.roadmenu_avenue`: Stock SC3U has Avenue = 'Corso' (SC3STRINGSBUILDINGS a1096a4f:2bc4), but the mods use Corso for Boulevard (resize.roadmenu_boulevard) and 'viale' for avenue in ~5 keys; kept viale. Switching would need a new boulevard word.
- `forcetunnel.*`: Switched tunnel -> galleria (stock word, and forcebridge.r_ridge/forcetunnel.monorail already used it). 'tunnel' is also valid Italian; revert all together if the owner prefers it.
- `resize.lmb_n_venue`: 'Arena' for the Venue landmark class; check which landmarks the class holds (es 'Recinto').
- `mp.st_lobby`: 'In ascolto sulla porta' replaces the calque 'Ospitando'; alternative 'Host sulla porta'.
- `resize.smooth`: Checkbox for smooth HUD scaling; 'Smussato' left as is, 'Filtro morbido' is an alternative.
- `resize.ssw_e_all`: 'Tutti i mostrati' is awkward but short (button 110 px); left unchanged.

### Longer than en/es x1.3 (no shorter correct form)

`mp.hold_query`, `resize.sp_all`

### Changed keys

| key | old | new | reason |
|---|---|---|---|
| `forcetunnel.ask` | Costruire un tunnel di %d caselle per %%s? | Costruire una galleria di %d celle per %%s? | term tunnel->galleria (stock), cell->cella |
| `forcetunnel.ask_earth` | Costruire un tunnel di %d caselle per %%s? Include lo spostamento del terreno in %d punti. | Costruire una galleria di %d celle per %%s? Include lo spostamento del terreno in %d punti. | term tunnel->galleria (stock), cell->cella |
| `forcetunnel.ask_rows` | Costruire %d tunnel di %d caselle per %%s? Include lo spostamento del terreno in %d punti. | Costruire %d gallerie di %d celle per %%s? Include lo spostamento del terreno in %d punti. | term tunnel->galleria (stock), cell->cella |
| `forcetunnel.edge` | il tunnel esce dalla mappa | la galleria esce dalla mappa | term tunnel->galleria (stock) |
| `forcetunnel.long` | il percorso supera %d caselle | il tracciato supera %d celle | consistency drag=tracciato, cella (stock) |
| `forcetunnel.money` | non ci sono abbastanza soldi | i fondi non bastano | wording/length |
| `forcetunnel.mp` | Il tunnel forzato non è disponibile in una partita multigiocatore | La galleria forzata non è disponibile in una partita multigiocatore | term tunnel->galleria (stock) |
| `forcetunnel.occupied` | c'è un edificio o un'altra rete dove il terreno dovrebbe muoversi | c'è un edificio o un'altra rete dove andrebbe spostato il terreno | wording: ground does not move by itself |
| `forcetunnel.off` | Il tunnel forzato è disattivato (SC3NETMOD_FORCETUNNEL=0) | La galleria forzata è disattivata (SC3NETMOD_FORCETUNNEL=0) | term tunnel->galleria (stock) |
| `forcetunnel.refused` | Impossibile forzare il tunnel: %s | Impossibile forzare la galleria: %s | term tunnel->galleria (stock) |
| `forcetunnel.rows` | le corsie del viale richiedono terreni diversi | le file del viale richiedono terreni diversi | meaning: rows (file, as in rowwhy), not lanes |
| `forcetunnel.short` | il percorso deve essere lungo almeno 5 caselle (strada, imbocco, tunnel, imbocco, strada) | il tracciato deve avere almeno 5 celle (strada, imbocco, galleria, imbocco, strada) | term tunnel->galleria (stock), cell->cella, length |
| `forcetunnel.straight` | un tunnel deve andare in linea retta lungo la griglia | una galleria deve andare in linea retta lungo la griglia | term tunnel->galleria (stock) |
| `forcetunnel.toomuch` | bisognerebbe spostare il terreno a più di %d caselle dal tunnel | bisognerebbe spostare il terreno a più di %d celle dalla galleria | term tunnel->galleria (stock), cell->cella |
| `forcetunnel.tunnel` | su quella linea c'è già un tunnel | c'è già una galleria su quella linea | term tunnel->galleria (stock), word order |
| `resize.roadmenu_tunnel` | Forza tunnel | Forza galleria | consistency: forcebridge.r_ridge already names the tool "Forza galleria"; stock galleria |
| `resize.roadmenu_noforce` | Tunnel e ponte forzati: non installati | Galleria e ponte forzati: non installati | term tunnel->galleria (stock) |
| `resize.roadmenu_empty` | Impossibile: la fila %d non ha caselle | Impossibile: la fila %d non ha celle | term cella (stock "Celle:") |
| `resize.roadmenu_empty1` | Impossibile: la fila 1 non ha caselle | Impossibile: la fila 1 non ha celle | term cella (stock "Celle:") |
| `resize.roadmenu_refused` | Impossibile: fila %d, casella %ld,%ld (%s) | Impossibile: fila %d, cella %ld,%ld (%s) | term cella (stock "Celle:") |
| `placehints.st_dead_railsub` | non tocca binari né tunnel: 0 viaggi | non tocca binari né metro: 0 viaggi | meaning: subway line, not a road tunnel |
| `placehints.st_dead_subway` | non tocca il tunnel: 0 viaggi | non tocca la metro: 0 viaggi | meaning: subway line, not a road tunnel |
| `placehints.st_nodest_railsub` | né binari né tunnel portano a un'altra stazione o al bordo: 0 viaggi | né binari né metro portano a un'altra stazione o al bordo: 0 viaggi | meaning: subway line, not a road tunnel |
| `placehints.st_nodest_subway` | il tunnel non porta ad altre stazioni né al bordo: 0 viaggi | la metro non porta ad altre stazioni né al bordo: 0 viaggi | meaning: subway line, not a road tunnel |
| `placehints.st_rail` | Stazione ferroviaria | Stazione treni | term stock "Stazione Treni", length |
| `mp.hold_list` | Monumenti / Ricompense | Edifici famosi / Ricompense | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lml_landmarks` | %ld monumenti costruiti | %ld edifici famosi costruiti | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lml_unlocked` | Nuovo monumento disponibile: %.80s | Nuovo edificio famoso disponibile: %.80s | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lml_unlocked_cls` | %d nuovi monumenti (%.30s), tra cui %.80s | %d nuovi edifici famosi (%.30s), tra cui %.80s | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lml_unlocked_n` | %d nuovi monumenti, tra cui %.80s | %d nuovi edifici famosi, tra cui %.80s | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lmp_many` | %d monumenti, tra cui %.80s | %d edifici famosi, tra cui %.80s | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.mt_lmbuff` | Monumenti: effetti | Edifici famosi: effetti | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.mt_lmlock` | Monumenti: per traguardi | Edifici famosi: per traguardi | term Landmarks = Edifici Famosi (stock); "monumento" is one landmark class |
| `resize.lml_rewards` | %ld premi costruiti | %ld ricompense costruite | term Rewards = Ricompense (stock), consistency |
| `resize.mt_civstyle` | Civici + premi: stili del gioco | Civici + ricompense: stili | term Rewards = Ricompense (stock), consistency, length |
| `resize.rl_desc_look` | Stile %s, con la grafica del gioco. Lo stesso premio, con lo stesso effetto. | Stile %s, con la grafica del gioco. La stessa ricompensa, con lo stesso effetto. | term Rewards = Ricompense (stock), consistency |
| `resize.rl_desc_stock` | Il premio originale del gioco, nello stile di questa città (%s). | La ricompensa originale del gioco, nello stile di questa città (%s). | term Rewards = Ricompense (stock), consistency |
| `resize.ssw_cnt2` | Civici %d, premi %d | Civici %d, ricompense %d | term Rewards = Ricompense (stock), consistency |
| `resize.ssw_cnt_miss` | Civici %d, premi %d; %d non installato/i | Civici %d, ricompense %d; %d non installato/i | term Rewards = Ricompense (stock), consistency |
| `rewlock.deal` | Accordo d'affari: offerto quando il tesoro resta sotto $%s per 3 mesi | Accordo d'affari: offerto quando la cassa resta sotto $%s per 3 mesi | consistency treasury = cassa (resize.lml_funds) |
| `rewlock.deal_now` | Accordo d'affari: offerto quando il tesoro resta sotto $%s (ora $%s) per 3 mesi | Accordo d'affari: offerto quando la cassa resta sotto $%s (ora $%s) per 3 mesi | consistency treasury = cassa (resize.lml_funds) |
| `rewlock.funds_gt` | più di $%s nel tesoro | più di $%s in cassa | consistency treasury = cassa (resize.lml_funds) |
| `rewlock.le_gt` | speranza di vita sopra %s | aspettativa di vita sopra %s | term stock "Aspettativa di Vita", consistency |
| `resize.lml_le` | aspettativa di vita della forza lavoro %ld | aspettativa di vita lavoratori %ld | length, stock "Aspettativa Vita Forza Lavoro" |
| `resize.lml_eq` | istruzione della forza lavoro %ld | istruzione lavoratori %ld | length, parallel to lml_le |
| `rewlock.castle` | Segreto: rifiuta l'accordo della petizione "%.60s" e scrivi la parola chiave che ti danno. | Segreto: rifiuta l'accordo della petizione "%.60s" e scrivi la parola chiave ricevuta. | wording |
| `resize.lmb_culture` | abitazioni e negozi vicini acquistano valore, migliore approvazione e più spazio per le abitazioni | case e negozi vicini acquistano valore, più gradimento e più spazio per le case | term approval = gradimento (stock 29541f4:1d2), length |
| `resize.lmb_government` | i negozi vicini acquistano valore, migliore approvazione e molta meno criminalità | i negozi vicini acquistano valore, più gradimento e molta meno criminalità | term approval = gradimento (stock 29541f4:1d2), length |
| `resize.lmb_monument` | le abitazioni vicine acquistano valore, migliore approvazione e molto più spazio per le abitazioni | le case vicine acquistano valore, più gradimento e molto più spazio per le case | term approval = gradimento (stock 29541f4:1d2), length |
| `resize.lmb_palace` | le abitazioni vicine acquistano molto valore, migliore approvazione, meno criminalità e più spazio per le abitazioni | le case vicine acquistano molto valore, più gradimento, meno criminalità e più spazio per le case | term approval = gradimento (stock 29541f4:1d2), length |
| `resize.lmb_worship` | le abitazioni vicine acquistano valore, migliore approvazione, meno criminalità e più spazio per le abitazioni | le case vicine acquistano valore, più gradimento, meno criminalità e più spazio per le case | term approval = gradimento (stock 29541f4:1d2), length |
| `resize.lmb_square` | abitazioni e negozi vicini acquistano valore, aria più pulita e un po' di domanda commerciale | case e negozi vicini acquistano valore, aria più pulita e un po' di domanda commerciale | consistency homes = case, length |
| `resize.lmb_venue` | i negozi vicini acquistano valore, molta più domanda commerciale, più spazio per le abitazioni e un po' più di criminalità | i negozi vicini acquistano valore, molta più domanda commerciale, più spazio per le case e un po' più di criminalità | consistency homes = case, length |
| `resize.lmb_n_venue` | Luogo di eventi | Arena | length: 15 vs 5/7, venue class (stadiums, halls) |
| `autosave.failed` | Salvataggio auto fallito | Autosalvataggio fallito | wording/length: Autosalvataggio, consistent across keys |
| `autosave.saved_at` | Salvataggio auto %02d:%02d | Autosalvataggio %02d:%02d | wording/length: Autosalvataggio, consistent across keys |
| `autosave.saving` | Salvataggio auto... | Autosalvataggio... | wording/length: Autosalvataggio, consistent across keys |
| `resize.autosave` | Salvataggio auto | Autosalvataggio | wording/length: Autosalvataggio, consistent across keys (tight) |
| `resize.mt_autosave` | Salvataggio auto | Autosalvataggio | wording/length: Autosalvataggio, consistent across keys |
| `caphint.recycling` | Rifiuti il mese scorso: %s, riciclati %s  \|  questo ricicla il %lu%% di quelli di fino a %s abitanti | Rifiuti il mese scorso: %s, riciclati %s  \|  questo ricicla il %lu%% dei rifiuti di max %s abitanti | wording: "di quelli di fino a" ungrammatical |
| `cuadros.water_pollution` | Inquinamento dell'acqua: %s | Inquinamento idrico: %s | consistency with caphint.treatment, stock "Inquinamento Idrico" |
| `cuadros.no_health_data` | Nessun dato sulla sanità | Nessun dato sanitario | length |
| `dataview.no_trip_data_sc3resize` | Nessun dato (sc3resize TRIPCELLS spento) | Nessun dato viaggi (sc3resize TRIPCELLS spento) | meaning: "trip" was dropped |
| `dataview.public_transit_map` | Mappa del trasporto pubblico | Mappa trasporto pubblico | length (tight, over es) |
| `graphs.grp_debt_bonds` | Debito (obbligazioni) | Debito (titoli) | term Bonds = Titoli (stock SC3STRINGSSIM c29a6083:62), length (tight) |
| `graphs.jobs` | Posti di lavoro | Posti | length 15 vs 4/7, consistency with grp_jobs_workers |
| `landfill.already_emptying_one` | Uno svuotamento è già in corso | Svuotamento già in corso | length |
| `landfill.emptying_off_landfill_ini` | Lo svuotamento è disattivato (landfill.ini) | Svuotamento disattivato (landfill.ini) | length |
| `landfill.not_ready_yet_let` | Non ancora pronto: lascia andare il gioco per un momento | Non ancora pronto: lascia girare il gioco un momento | wording |
| `lifespan.date_damaged_free_repair` | Data danneggiata: riparazione gratuita | Data danneggiata: riparazione gratis | length, consistency "gratis" |
| `lifespan.gone` | Non esiste più | Non c'è più | wording, consistency with restore.building_gone |
| `lifespan.not_available_mover_off` | Non disponibile (Sposta spento) | Non disponibile (Sposta disattivato) | consistency "disattivato" |
| `lifespan.no_funds` | Niente fondi ($%s) | Senza fondi ($%s) | wording |
| `lifespan.output` | Rendimento: | Produzione: | meaning: plant output (cuadros uses produzione), not efficiency |
| `lifespan.previous` | Indietro | Precedente | meaning: same window also has Back = Indietro |
| `lifespan.next` | Avanti | Successivo | consistency: pairs with Precedente |
| `menubtn.styles_stub` | Disponibile con la mod degli stili. | Disponibile con il mod degli stili. | consistency: "il mod" everywhere else |
| `resize.mod_options_2` | Opzioni delle mod | Opzioni mod | consistency with resize.mod_options, "il mod" |
| `resize.mt_note2` | Una città grande o con viali richiede la sua mod. | Una città grande o con viali si carica solo con il suo mod. | meaning: needs its mod to load; consistency "il mod" |
| `mp.cant_join` | %s non è riuscito a unirsi: %s | %s non ha potuto unirsi: %s | length |
| `mp.cant_load_p` | %s non è riuscito a caricare la città: %s | %s non ha potuto caricare la città: %s | length |
| `mp.err_addr` | digitare l'indirizzo dell'host | inserisci l'indirizzo dell'host | wording: imperative tu form like other mp messages |
| `mp.err_joincity` | caricare o avviare prima una città, poi unirsi | carica o avvia prima una città, poi unisciti | wording: imperative tu form |
| `mp.err_nocity` | caricare o avviare prima una città | carica o avvia prima una città | wording: imperative tu form |
| `mp.err_port` | la porta deve essere compresa tra 1 e 65535 | la porta deve essere tra 1 e 65535 | length |
| `mp.err_chunk` | trasferimento della città interrotto (blocco al byte %lu, atteso %lu) | invio della città interrotto (blocco al byte %lu, atteso %lu) | consistency: city transfer = invio (es envío) |
| `mp.go_yours` | La tua finestra del licenziamento funziona di nuovo: scegli tu | La finestra del licenziamento è di nuovo attiva: scegli tu | length, wording |
| `mp.go_news_back` | %s è tornato alla finestra del licenziamento: sta ancora scegliendo | %s è tornato alla finestra del licenziamento: sceglie ancora | length |
| `mp.go_st_host_new` | La tua nuova città sarà quella di tutti | La tua nuova città sarà di tutti | length |
| `mp.left_fired` | %s è stato licenziato e ha lasciato la sessione | %s è stato licenziato ed è uscito | length |
| `mp.left_xfer` | %s è uscito durante il trasferimento della città | %s è uscito durante l'invio della città | length, consistency invio |
| `mp.lost_host_xfer` | Connessione all'host persa durante il trasferimento della città (%s) | Connessione all'host persa durante l'invio della città (%s) | length, consistency invio |
| `mp.lost_p_xfer` | %s ha perso la connessione durante il trasferimento della città (%s) | %s ha perso la connessione durante l'invio della città (%s) | length, consistency invio |
| `mp.no_session` | Nessuna sessione: il messaggio non è stato inviato | Nessuna sessione: messaggio non inviato | length |
| `mp.resync` | Le città non sono più sincronizzate: ricarico la città dell'host | Le città non sono più sincronizzate: ricarico quella dell'host | length |
| `mp.rj_proto` | versione del protocollo %d, l'host usa la versione %d: usa lo stesso sc3mp.dll | versione del protocollo %d, l'host usa la versione %d: usate lo stesso sc3mp.dll | meaning: es "usen" addresses both players |
| `mp.st_idle` | Nessuna sessione. Ospita una partita o unisciti a una. | Nessuna sessione. Ospita una partita o unisciti. | length |
| `mp.st_lobby` | Ospitando sulla porta %s (%d giocatori) | In ascolto sulla porta %s (%d giocatori) | wording: "Ospitando" is a calque |
| `mp.st_lobby1` | Ospitando sulla porta %s (1 giocatore) | In ascolto sulla porta %s (1 giocatore) | wording: "Ospitando" is a calque |
| `mp.st_resync` | Risincronizzazione della città | Risincronizzazione città | length |
| `mp.undo_pause` | Metti in pausa la partita per annullare o ripetere | Metti in pausa per annullare o ripetere | length |
| `resize.city_keeps_running_while` | La città continua durante lo scorrimento | La città continua mentre scorri | length, wording |
| `resize.mt_dataview` | Livelli di dati | Livelli dati extra | meaning: "extra" was dropped |
| `resize.mt_overscroll` | Camera oltre il bordo | Visuale oltre il bordo | consistency camera = visuale (resize.camera) |
| `resize.mt_simrun` | Simulazione | Ritocchi simulazione | meaning: "tweaks" was dropped |
| `resize.picker_no_build_tool` | Contagocce: questo non ha uno strumento di costruzione | Contagocce: non ha uno strumento di costruzione | length |
| `resize.sp_all` | Tutti 3 | Tutti e 3 | wording: Italian needs "e" |
| `resize.ssw_e_note` | Salvato, si applica subito, senza riavviare. | Le modifiche salvate valgono subito, senza riavvio. | wording: current is ungrammatical |
| `resize.ssw_f_size_all` | Dimensione: tutte | Misura: tutte | length |
| `waterhint.detail` | produzione %ld su %ld  \|  serve elettricità | produzione %ld su %ld  \|  serve energia | consistency power = energia (placehints.port_hint) |
| `waterhint.dry` | Acqua: ASCIUTTA, %s | Acqua: A SECCO, %s | wording: idiomatic, length |
| `waterhint.dry_polluted` | Acqua: ASCIUTTA, l'acqua è troppo inquinata | Acqua: A SECCO, l'acqua è troppo inquinata | wording, consistency with waterhint.dry |
| `waterhint.ok_tower` | Acqua: una torre idrica non ha bisogno di acqua accanto | Acqua: una torre idrica non richiede acqua accanto | length |
| `waterhint.polluted_part` | , %ld%% in meno per l'inquinamento | , %ld%% in meno per inquinamento | length |
| `xferhint.nodest_both` | Interscambio: valido ma inutile, né il treno né la metro portano a un'altra stazione | Interscambio: valido ma non usato, né il treno né la metro portano a un'altra stazione | meaning: unused, not useless |
| `xferhint.nodest_rail` | Interscambio: valido ma inutile, la ferrovia non porta ad altre stazioni né al bordo | Interscambio: valido ma non usato, la ferrovia non porta ad altre stazioni né al bordo | meaning: unused, not useless |
| `xferhint.nodest_sub` | Interscambio: valido ma inutile, la metro non porta ad altre stazioni né al bordo | Interscambio: valido ma non usato, la metro non porta ad altre stazioni né al bordo | meaning: unused, not useless |
| `forcebridge.r_beside` | Impossibile forzare il ponte: qualcosa accanto a un accesso blocca i lavori di terra | Impossibile forzare il ponte: qualcosa accanto a un accesso blocca il movimento terra | term: earthworks = movimento terra |
| `forcebridge.r_pipes` | Impossibile forzare il ponte: tubature o metropolitana sotto un accesso | Impossibile forzare il ponte: condutture o metro sotto un accesso | term water pipes = condutture (stock), length |

## Dutch (nl): 123 changes

### Glossary (stock source: file group:instance in `Apps\Res\Text\DUTCH`)

| en | nl | source |
|---|---|---|
| Budget | Budget | SC3STRINGSGUI.IXF 225872fe:3a |
| Ordinances | Verordeningen | SC3STRINGSGUI.IXF 225872fe:3b |
| Query | Onderzoek | SC3STRINGSGUI.IXF 225872fe:3c |
| Preferences | Instellingen | SC3STRINGSGUI.IXF 225872fe:8d |
| Save City | Stad bewaren | SC3STRINGSGUI.IXF 225872fe:8e |
| Load City | Stad laden | SC3STRINGSMENU.IXF 3c09aff:2 |
| Residential | Woonwijk | SC3STRINGSGUI.IXF 225872fe:1c |
| Commercial | Handel | SC3STRINGSGUI.IXF 225872fe:1d |
| Industrial | Industrie | SC3STRINGSGUI.IXF 225872fe:1e |
| R / C / I (letters) | W / H / I | SC3STRINGSGUI.IXF 225872fe:41 |
| Light Residential | Lichtbebouwde woonwijk | SC3STRINGSGUI.IXF 225872fe:4e |
| Dense Residential | Dichtbebouwde woonwijk | SC3STRINGSGUI.IXF 225872fe:4c |
| Zone | Stadsgebied | SC3STRINGSGUI.IXF 225872fe:2 |
| Road | Weg | SC3STRINGSGUI.IXF 225872fe:22 |
| Highway | Snelweg | SC3STRINGSGUI.IXF 225872fe:9a |
| Avenue | Laan | SC3STRINGSBUILDINGS.IXF a1096a4f:2bc4 |
| Rail | Spoorweg | SC3STRINGSGUI.IXF 225872fe:26 |
| Subway | Metro | SC3STRINGSGUI.IXF 225872fe:28 |
| Subway Station | Metrostation | SC3STRINGSGUI.IXF 225872fe:29 |
| Bus Stop | Bushalte | SC3STRINGSGUI.IXF 225872fe:25 |
| Tunnel | Tunnel | SC3STRINGSGUI.IXF 225872fe:24 |
| Bridge | Brug | SC3STRINGSBUILDINGS.IXF a1096a4f:57 |
| Landfill | Vuilnisbelt | SC3STRINGSGUI.IXF 225872fe:1f |
| Airport | Vliegveld | SC3STRINGSGUI.IXF 225872fe:20 |
| Seaport | Haven | SC3STRINGSGUI.IXF 225872fe:21 |
| Power Plants | Energiecentrale | SC3STRINGSGUI.IXF 225872fe:2c |
| Water Pipes | Waterleidingen | SC3STRINGSGUI.IXF 225872fe:2d |
| Desalinization Plant | Ontziltingsinstallatie | SC3STRINGSBUILDINGS.IXF a1096a4f:fa |
| Landmarks | Monumenten | SC3STRINGSGUI.IXF 225872fe:87 |
| Rewards & Opportunities | Beloningen en kansen | SC3STRINGSGUI.IXF 225872fe:9b |
| Funds: | Gemeentekas: | SC3STRINGSGUI.IXF 225872fe:11 |
| Bonds | Obligaties | SC3STRINGSSIM.IXF c29a6083:62 |
| Business Deals | Zakelijke contracten | SC3STRINGSADVISORHELPTITLES.IXF 82b85965:bbd |
| Cells: | Cellen: | SC3STRINGSQUERY.IXF 82e0074c:95 |
| Approval Rating | Goedkeuring beleid | SC3STRINGSWINDOW.IXF 29541f4:1d2 |
| City Planner | Stadsplanoloog | SC3STRINGSSIM.IXF c29a6083:57 |
| Land Value | Grondprijs | BETTERFELD.IXF fa47d792:89 |
| Workforce Life Expectancy | Levensverwachting beroepsbevolking | SC3STRINGSWINDOW.IXF 29541f4:1fa |
| Graphs | Grafieken | SC3STRINGSWINDOW.IXF 29541f4:160 |
| Abandoned Residential Building | Verlaten woning(en) | SC3STRINGSBUILDINGS.IXF a1096a4f:8a |
| Petitioner Issues: | Petities: | SC3STRINGSWINDOW.IXF 29541f4:63 |
| Undo | Ongedaan maken | BAMBESTRINGSMAIN.IXF 9a0884ad:17 |
| Demolish | Slopen | SC3STRINGSGUI.IXF 225872fe:1b |
| Meet | Ontmoeting | SC3STRINGSGUI.IXF 225872fe:6 |
| College | Hogeschool | none consistent in stock text (GUI 225872fe:5c says Middelbare school, advisors say Universiteiten); kept the mod's choice |
| Multiplayer host / session | host / sessie | none in stock text |
| Abandonment | Leegstand (stock adjective: Verlaten) | none in stock text as noun |

### Unsure

- `cuadros.colleges / dataview.college / graphs.grp_colleges (all 'hogeschool')`: Stock is inconsistent for College (GUI: Middelbare school, advisors: Universiteiten/Professoren). Kept 'hogeschool'; owner may prefer the stock GUI word.
- `resize.ssw_f_zone / resize.mt_lotgrow`: Still use 'zone'; stock word is 'Stadsgebied', which is too long for a filter label. Changed only resize.build_over_zones.
- `resize.build_over_zones`: Tight checkbox: 'Bouwen op stadsgebied' is 21 chars, within max(en,es)=21 but longer than the current 15. Revert if it clips.
- `graphs.* R/C/I letters`: Switched to the stock Dutch W/H/I letters (225872fe:41-43). If the graph legend colours are documented with RCI elsewhere, keep both in sync.
- `mp.* host/hosten`: 'host' kept as loanword (stock has no multiplayer). 'Deelnemen' (button) vs 'meedoen' (messages) both fine.
- `resize.move / resize.move_button / lifespan.not_available_mover_off`: 'Verplaats' (9) is longer than max(en,es)=5 on a tight button; no shorter Dutch verb found.
- `Save wording`: Changed opslaan -> bewaren to follow stock 'Stad bewaren'; 'Autosave' kept as loanword everywhere.
- `placehints.station`: orchestrator: R/C/I letters kept (code-built in placehints.land_value, sc3resize_placehints.c:956); localizing them needs a code change

### Longer than en/es x1.3 (no shorter correct form)

`mp.rt_hand`, `resize.lmb_n_venue`, `mp.undo_pause`, `resize.mt_civvar`, `xferhint.nodest_rail`, `mp.cant_join_timeout`

### Changed keys

| key | old | new | reason |
|---|---|---|---|
| `autosave.saving` | Autosave... | Autosave bezig... | wording: 'Autosave...' is not a sentence |
| `caphint.recycling` | Afval vorige maand: %s, gerecycled %s  \|  dit recyclet %lu%% ervan voor tot %s inwoners | Afval vorige maand: %s, gerecycled %s  \|  dit recyclet %lu%% van het afval van max. %s inwoners | meaning: garbage of up to N inhabitants |
| `dataview.public_transit_map` | Kaart van het openbaar vervoer | Kaart openbaar vervoer | length: tight control, shorter |
| `forcebridge.r_pier` | Hier kan niet worden gekruist: een brugpijler staat in de weg | Kruisen kan hier niet: een brugpijler staat in de weg | wording: active form, matches 'Brug forceren kan niet' |
| `forcetunnel.ask` | Een tunnel van %d vakken bouwen voor %%s? | Een tunnel van %d cellen bouwen voor %%s? | term: stock 'Cells' = Cellen |
| `forcetunnel.ask_earth` | Een tunnel van %d vakken bouwen voor %%s? Daarbij wordt het terrein op %d punten verplaatst. | Een tunnel van %d cellen bouwen voor %%s? Inclusief grondverzet op %d punten. | length+term: shorter, cellen |
| `forcetunnel.ask_rows` | %d tunnels van %d vakken bouwen voor %%s? Daarbij wordt het terrein op %d punten verplaatst. | %d tunnels van %d cellen bouwen voor %%s? Inclusief grondverzet op %d punten. | length+term: shorter, cellen |
| `forcetunnel.edge` | de tunnel loopt van de kaart af | de tunnel gaat buiten de kaart | consistency: same as forcebridge.r_edge |
| `forcetunnel.long` | het traject is langer dan %d vakken | het traject is langer dan %d cellen | term: cellen |
| `forcetunnel.mp` | Een geforceerde tunnel is niet beschikbaar in een multiplayerspel | Geforceerde tunnel is niet beschikbaar in een multiplayerspel | consistency: same form as forcebridge.mp |
| `forcetunnel.notbuilt` | het spel heeft het traject niet aangenomen, er is niets gebouwd | het spel accepteerde het traject niet, er is niets gebouwd | wording+length: 'aangenomen' unidiomatic |
| `forcetunnel.occupied` | er staat een gebouw of een ander netwerk waar het terrein zou moeten verschuiven | er staat een gebouw of ander netwerk waar het terrein moet verschuiven | length: shorter |
| `forcetunnel.short` | het traject moet minstens 5 vakken lang zijn (weg, ingang, tunnel, ingang, weg) | het traject moet minstens 5 cellen lang zijn (weg, ingang, tunnel, ingang, weg) | term: cellen |
| `forcetunnel.toomany` | het terrein zou op %d punten moeten verschuiven (de grens is %d) | het terrein zou op %d punten moeten verschuiven (maximum is %d) | wording: 'de grens is' unidiomatic for a limit |
| `forcetunnel.toomuch` | het terrein zou op meer dan %d vakken van de tunnel moeten verschuiven | het terrein zou op meer dan %d cellen van de tunnel moeten verschuiven | term: cellen |
| `graphs.c_demand` | Vraag C | Vraag H | term: stock RCI letters are W/H/I |
| `graphs.c_tax` | Belasting C | Belasting H | term: stock RCI letters are W/H/I |
| `graphs.r_demand` | Vraag R | Vraag W | term: stock RCI letters are W/H/I |
| `graphs.r_tax` | Belasting R | Belasting W | term: stock RCI letters are W/H/I |
| `graphs.grp_rci_demand` | Vraag RCI | Vraag WHI | term: stock RCI letters are W/H/I |
| `graphs.grp_tax_rates` | Belastingtarieven | Belastingen | length: tight tab, 17 chars vs 9 |
| `graphs.to_landfill` | Naar stortplaats | Naar vuilnisbelt | term: stock Landfill = Vuilnisbelt |
| `landfill.not_landfill` | Geen stortplaats | Geen vuilnisbelt | term: stock Landfill = Vuilnisbelt |
| `landfill.this_landfill_full` | Deze stortplaats: %d%% vol | Deze vuilnisbelt: %d%% vol | term: stock Landfill = Vuilnisbelt |
| `resize.mt_landfill` | Stortplaatsen | Vuilnisbelten | term: stock Landfill = Vuilnisbelt |
| `landfill.emptying_in_few_seconds` | Wordt over enkele seconden geleegd | Legen over enkele seconden | length: shorter |
| `lifespan.dead_date_damaged_free` | In verval (datum beschadigd). Gratis | In puin (datum beschadigd). Gratis | meaning: dead/ruins, 'in verval' means declining |
| `lifespan.dead_rebuild` | In verval. Herbouwen: $%s | In puin. Herbouwen: $%s | meaning: dead/ruins, 'in verval' means declining |
| `lifespan.no_longer_rubble` | Niet meer in verval | Niet meer in puin | meaning: rubble, not decline |
| `lifespan.that_age_dead` | %d die verouderen, %d in verval. $%s | %d die verouderen, %d in puin. $%s | meaning: dead/ruins, 'in verval' means declining |
| `mp.e_nocity` | Open een stad voor het starten | Open eerst een stad | wording: 'voor het starten' unidiomatic |
| `mp.e_save` | De stad kon niet worden opgeslagen | De stad kon niet worden bewaard | term: stock Save = bewaren |
| `mp.err_save` | Het spel kon de stad niet opslaan voor de sessie (%s) | Het spel kon de stad niet bewaren voor de sessie (%s) | term: stock Save = bewaren |
| `resize.save_original_city` | Opslaan in de originele stad | Bewaren in de originele stad | term: stock Save = bewaren |
| `resize.ssw_e_save` | Opslaan | Bewaren | term: stock Save = bewaren |
| `resize.ssw_e_unsaved` | " (niet opgeslagen)" | " (niet bewaard)" | term: stock Save = bewaren |
| `resize.ssw_saved` | Opgeslagen: %s | Bewaard: %s | term: stock Save = bewaren |
| `resize.ssw_e_note` | Opgeslagen geldt meteen, zonder herstart. | Bewaren werkt meteen, zonder herstart. | term+wording: bewaren, 'Opgeslagen geldt' ungrammatical |
| `resize.mt_autosave` | Automatisch opslaan | Autosave | consistency+length: same as resize.autosave |
| `mp.go_sending` | Je nieuwe stad wordt de stad van de sessie: wordt naar iedereen gestuurd | Je nieuwe stad wordt de sessiestad en gaat nu naar iedereen | wording+length: double 'wordt' |
| `mp.hold_budget` | Begroting | Budget | term: stock Budget = Budget |
| `mp.hold_prefs` | Voorkeuren | Instellingen | term: stock Preferences = Instellingen |
| `mp.hold_query` | Informatie | Onderzoek | term: stock Query = Onderzoek |
| `mp.queued` | In de wachtrij: volgende beurt | In wachtrij: volgende beurt | length: shorter |
| `mp.redo_conflict` | Opnieuw doen kan niet: %s heeft dezelfde vakken veranderd | Opnieuw doen kan niet: %s heeft dezelfde cellen veranderd | term: cellen |
| `mp.resync` | De steden lopen niet meer gelijk: de stad van de host wordt opnieuw geladen | De steden lopen niet meer gelijk: stad van de host wordt herladen | length: 75 vs 60 |
| `mp.resync_host` | De steden lopen niet meer gelijk: deze stad wordt opnieuw naar iedereen gestuurd | De steden lopen niet meer gelijk: deze stad gaat opnieuw naar iedereen | length: 80 vs 70 |
| `mp.resync_join` | %s doet mee: de stad van de host wordt opnieuw geladen | %s doet mee: de stad van de host wordt herladen | length: shorter |
| `mp.rt_busy2` | Router vragen (UPnP / NAT-PMP) | Router raadplegen (UPnP / NAT-PMP) | wording: 'Router vragen' unidiomatic |
| `mp.rt_hand` | Stuur TCP %d met de hand door naar %s (handleiding) | TCP %d handmatig doorsturen naar %s (handleiding) | wording+length: 'met de hand' -> handmatig |
| `mp.rt_taken2` | Hij gaat naar een ander apparaat %s: kies een andere poort | Gaat naar ander apparaat %s: kies een andere poort | length: 58 vs 46 |
| `mp.st_resync` | Stad wordt opnieuw gesynchroniseerd | Stad wordt gesynchroniseerd | length: 35 vs 25 |
| `placehints.airport` | Luchthaven | Vliegveld | term: stock Airport = Vliegveld |
| `rcibars.tooltip` | Capaciteit in gebruik: luchthaven %ld%%, haven %ld%% | Capaciteit in gebruik: vliegveld %ld%%, haven %ld%% | term: stock Airport = Vliegveld |
| `rewlock.airports_gt` | meer dan %s luchthavengebouwen | meer dan %s vliegveldgebouwen | term: stock Airport = Vliegveld |
| `placehints.land_value` | Grondwaarde %s  %s  %s  \|  %s %c %s%ld%% of meer tot %ld vakken | Grondprijs %s  %s  %s  \|  %s %c %s%ld%% of meer tot %ld cellen | term: stock Land Value = Grondprijs, cellen |
| `placehints.port_hint` | %s %ld vakken, %ld zonder weg (rood)  \|  cap. %s +%ld, gebruik %ld%% - %ld%%  \|  plafond %s %ld - %ld  \|  %snodig: stroom, water | %s %ld cellen, %ld zonder weg (rood)  \|  cap. %s +%ld, gebruik %ld%% - %ld%%  \|  plafond %s %ld - %ld  \|  %snodig: stroom, water | term: cellen |
| `placehints.piers` | "kades: 5 waterranden, " | "kades: 5 randcellen aan water, " | meaning: 5 edge cells on water |
| `placehints.st_dead_bus` | raakt geen straat: 0 ritten | raakt geen weg: 0 ritten | term: stock Road = Weg |
| `placehints.st_dead_railsub` | raakt geen spoor of tunnel: 0 ritten | raakt geen spoor of metro: 0 ritten | term: subway = Metro (stock) |
| `placehints.st_dead_subway` | raakt geen tunnel: 0 ritten | raakt geen metro: 0 ritten | term: subway = Metro (stock) |
| `placehints.st_links` | verbonden via %d vakken | verbonden via %d cellen | term: cellen |
| `placehints.st_nodest_rail` | het spoor leidt naar geen ander station en geen rand: 0 ritten | het spoor leidt niet naar een ander station of de rand: 0 ritten | wording: 'leidt naar geen' unidiomatic |
| `placehints.st_nodest_railsub` | spoor noch tunnel leidt naar een ander station of de rand: 0 ritten | spoor noch metro leidt naar een ander station of de rand: 0 ritten | term: subway = Metro |
| `placehints.st_nodest_subway` | de tunnel leidt naar geen ander station en geen rand: 0 ritten | de metro leidt niet naar een ander station of de rand: 0 ritten | term+wording: metro, not tunnel |
| `placehints.station` | %s: lopen R %d C %d I %d vakken  \|  %s  \|  %s | %s: lopen R %d C %d I %d cellen  \|  %s  \|  %s | term: cellen (stock Query "Cellen:"); R/C/I letters kept because the land value tooltip gets them from code |
| `resize.after_restarting_game` | Na het herstarten van het spel | Na herstart van het spel | length: tight, 30 vs 25 |
| `resize.interface_scale` | Schaal van de interface: | Interfaceschaal: | length: tight, 24 vs 22 |
| `resize.lmb_n_venue` | Evenementenlocatie | Evenementen | length: 18 vs 7 |
| `resize.lmb_n_monument` | Monument | Gedenkteken | consistency: Monument now means Landmark (stock Monumenten) |
| `resize.lml_crime` | criminaliteit %ld of minder | misdaad %ld of minder | term+length: stock misdaad(cijfer) |
| `resize.lml_landvalue` | grondwaarde %ld | grondprijs %ld | term: stock Land Value = Grondprijs |
| `resize.lml_rating` | populariteit burgemeester %ld%% | goedkeuring beleid %ld%% | term: stock Approval Rating = Goedkeuring beleid |
| `resize.lml_landmarks` | %ld bezienswaardigheden gebouwd | %ld monumenten gebouwd | term: stock Landmarks = Monumenten |
| `resize.lml_unlocked` | Nieuwe bezienswaardigheid beschikbaar: %.80s | Nieuw monument beschikbaar: %.80s | term: stock Landmarks = Monumenten |
| `resize.lml_unlocked_cls` | %d nieuwe bezienswaardigheden (%.30s), waaronder %.80s | %d nieuwe monumenten (%.30s), waaronder %.80s | term: stock Landmarks = Monumenten |
| `resize.lml_unlocked_n` | %d nieuwe bezienswaardigheden, waaronder %.80s | %d nieuwe monumenten, waaronder %.80s | term: stock Landmarks = Monumenten |
| `resize.lmp_many` | %d bezienswaardigheden, waaronder %.80s | %d monumenten, waaronder %.80s | term: stock Landmarks = Monumenten |
| `resize.mt_lmbuff` | Bezienswaardigheden: effecten | Monumenten: effecten | term: stock Landmarks = Monumenten |
| `resize.mt_lmlock` | Bezienswaardigheden: per mijlpaal | Monumenten: per mijlpaal | term: stock Landmarks = Monumenten |
| `resize.mt_churn` | Vernieuwing | Gebouwvernieuwing | meaning: building renewal, not just 'renewal' |
| `resize.mt_gentle` | Milder verval | Mildere leegstand | meaning: abandonment, 'verval' is decline |
| `resize.mt_sandbox` | Sandbox: geen verval | Sandbox: geen leegstand | meaning: abandonment, 'verval' is decline |
| `resize.mt_note2` | Een grote stad of met lanen heeft zijn mod nodig. | Grote steden en steden met lanen laden alleen met hun mod. | wording: current ungrammatical, drops 'to load' |
| `resize.mt_rcibars` | Gedetailleerde RCI | Detailbalken WHI | term: stock W/H/I, says 'bars' |
| `resize.mt_simrun` | Simulatie | Simulatie-aanpassingen | meaning: tweaks missing |
| `resize.roadmenu_empty` | Kan niet: rij %d heeft geen vakken | Kan niet: rij %d heeft geen cellen | term: cellen |
| `resize.roadmenu_empty1` | Kan niet: rij 1 heeft geen vakken | Kan niet: rij 1 heeft geen cellen | term: cellen |
| `resize.roadmenu_refused` | Kan niet: rij %d, vak %ld,%ld (%s) | Kan niet: rij %d, cel %ld,%ld (%s) | term: cellen |
| `resize.ssw_c3100` | Woon laag, arm | Woon licht, arm | term: stock Light = Licht(bebouwd) |
| `resize.ssw_c3300` | Woon laag, midden | Woon licht, midden | term: stock Light = Licht(bebouwd) |
| `resize.ssw_c3500` | Woon laag, rijk | Woon licht, rijk | term: stock Light = Licht(bebouwd) |
| `resize.ssw_c5100` | Comm. laag, arm | Hand. licht, arm | term: stock Commercial = Handel, Light = licht |
| `resize.ssw_c5500` | Comm. laag, rijk | Hand. licht, rijk | term: stock Commercial = Handel, Light = licht |
| `resize.ssw_c5700` | Comm. midden, arm | Hand. midden, arm | term: stock Commercial = Handel |
| `resize.ssw_c6100` | Comm. midden, rijk | Hand. midden, rijk | term: stock Commercial = Handel |
| `resize.ssw_c6300` | Comm. dicht, arm | Hand. dicht, arm | term: stock Commercial = Handel |
| `resize.ssw_c6700` | Comm. dicht, rijk | Hand. dicht, rijk | term: stock Commercial = Handel |
| `resize.ssw_c8100` | Ind. vuil, laag | Ind. vuil, licht | term: stock Light = licht |
| `resize.ssw_c8700` | Ind. schoon, laag | Ind. schoon, licht | term: stock Light = licht |
| `resize.ssw_cnt1` | Woon %d, comm. %d, ind. %d, overig %d | Woon %d, hand. %d, ind. %d, overig %d | term: stock Commercial = Handel |
| `resize.ssw_e_cnt` | In de stijl: woon %d, commercieel %d, industrie %d, overig %d%s | In de stijl: woonwijk %d, handel %d, industrie %d, overig %d%s | term: stock Woonwijk/Handel/Industrie |
| `rewlock.castle` | Geheim: wijs de deal in de petitie "%.60s" af en typ het codewoord dat u krijgt. | Geheim: wijs de deal in de petitie "%.60s" af en typ het codewoord dat je krijgt. | consistency: je, as the rest of the mod and stock UI |
| `rewlock.deal` | Zakencontract: aangeboden als de schatkist 3 maanden onder $%s blijft | Zakelijk contract: aangeboden als de gemeentekas 3 maanden onder $%s blijft | term: stock Business Deals = Zakelijke contracten, Funds = Gemeentekas |
| `rewlock.deal_now` | Zakencontract: aangeboden als de schatkist onder $%s (nu $%s) 3 maanden blijft | Zakelijk contract: aangeboden als de gemeentekas 3 maanden onder $%s (nu $%s) blijft | term: stock contract + gemeentekas |
| `rewlock.deal_any` | Zakencontract: komt als petitie en komt vrij als u het aanneemt. | Zakelijk contract: verschijnt als petitie en komt vrij als je die aanneemt. | consistency: je, stock term, no double 'komt' |
| `rewlock.deal_end` | %.400s. Komt vrij als u het aanneemt. | %.400s. Komt vrij als je die aanneemt. | consistency: je |
| `rewlock.funds_gt` | meer dan $%s in de schatkist | meer dan $%s in de gemeentekas | term: stock Funds = Gemeentekas |
| `rewlock.soon` | Komt vrij bij de volgende controle van de stadsplanner. | Komt vrij bij de volgende controle van de stadsplanoloog. | term: stock City Planner = Stadsplanoloog |
| `stationwarn.bus_no_street` | geen straat ernaast | geen weg ernaast | term: stock Road = Weg |
| `stationwarn.no_access` | geen straat of huizen | geen weg of gebouwen | meaning: buildings, not houses; stock Road = Weg |
| `cuadros.mode_streets` | Straten | Wegen | term: stock Road = Weg |
| `dataview.cap_congestion_roads` | Files op straten (V) | Files op wegen (V) | term: stock Road = Weg |
| `waterhint.dry_nofresh` | geen zoet water binnen 2 vakken | geen zoet water binnen 2 cellen | term: cellen |
| `waterhint.ok_pump2` | Water: zal pompen op %ld%% (zoet water op 2 vakken) | Water: zal pompen op %ld%% (zoet water op 2 cellen) | term: cellen |
| `waterhint.ok_tower` | Water: een watertoren heeft geen water ernaast nodig | Water: een watertoren hoeft geen water ernaast | length+wording: 52 vs 40 |
| `waterhint.refused` | Hier kan niet gebouwd worden (%s) | Kan hier niet bouwen (%s) | length+consistency: same as lifespan.cannot_build_there |
| `forcebridge.r_pipes` | Brug niet te forceren: waterleidingen of metro onder een oprit | Brug forceren kan niet: waterleidingen of metro onder een oprit | consistency: same lead-in as other forcebridge.r_* |
| `forcebridge.r_beside` | Brug niet te forceren: iets naast een oprit blokkeert het grondwerk | Brug forceren kan niet: iets naast een oprit blokkeert het grondverzet | consistency: same lead-in as other forcebridge.r_* |
| `resize.build_over_zones` | Bouwen op zones | Bouwen op stadsgebied | term: stock Zone = Stadsgebied |
| `resize.cd_desc_look` | Geïmporteerd uiterlijk. Dezelfde dienst en dezelfde prijs als het origineel. | Geïmporteerd uiterlijk. Zelfde dienst en zelfde prijs als het origineel. | consistency+length: same as resize.cs_desc_look |
| `cuadros.no_health_data` | Geen gezondheidsgegevens | Geen zorggegevens | length+consistency: tab is 'Zorg' |
| `resize.mt_civvar` | Openbare gebouwen: meer uiterlijken | Openbaar: meer uiterlijken | length: clipped in game (page 1 right column); matches Openbaar + beloningen below |

## Swedish (sv): 104 changes

### Glossary (stock source: file group:instance in `Apps\Res\Text\SWEDISH`)

| en | sv | source |
|---|---|---|
| Residential | Bostadsområde | SC3STRINGSGUI.IXF 225872fe:1c |
| Commercial | Affärsområde | SC3STRINGSGUI.IXF 225872fe:1d |
| Industrial | Industriområde | SC3STRINGSGUI.IXF 225872fe:1e |
| Light / Medium / Dense (zones) | Glest / Normalt / Tätt | SC3STRINGSGUI.IXF 225872fe:4c-54 |
| R / C / I | B / A / I | SC3STRINGSGUI.IXF 225872fe:41-43 |
| RCI Demand | BAI behov | SC3STRINGSADVISORHELPTITLES.IXF 82b85965:3eb |
| Power | El | SC3STRINGSWINDOW.IXF 29541f4:4b |
| Road | Väg | SC3STRINGSGUI.IXF 225872fe:22 |
| Highway | Motorväg | SC3STRINGSGUI.IXF 225872fe:9a |
| Avenue | Aveny | SC3STRINGSBUILDINGS.IXF a1096a4f:2bc4 |
| Rail | Järnväg | SC3STRINGSGUI.IXF 225872fe:26 |
| Subway | Tunnelbana | SC3STRINGSGUI.IXF 225872fe:28 |
| Bus Stop | Busshållplats | SC3STRINGSGUI.IXF 225872fe:25 |
| Bridge | Bro | SC3STRINGSBUILDINGS.IXF a1096a4f:57 |
| On-Ramp | Påfart | SC3STRINGSGUI.IXF 225872fe:a4 |
| Landfill | Soptipp (Soptippar) | SC3STRINGSADVISORHELPTITLES.IXF 82b85965:7d1 |
| Water Tower | Vattentorn | SC3STRINGSBUILDINGS.IXF a1096a4f:eb |
| Pumping Station | Vattenpump | SC3STRINGSBUILDINGS.IXF a1096a4f:dc |
| Budget | Budget | SC3STRINGSGUI.IXF 225872fe:3a |
| Ordinances | Förordningar | SC3STRINGSGUI.IXF 225872fe:3b |
| Query | Fråga | SC3STRINGSGUI.IXF 225872fe:3c |
| Preferences | Inställningar | SC3STRINGSMENU.IXF 3c09aff:4 |
| Load City | Ladda stad | SC3STRINGSMENU.IXF 3c09aff:2 |
| Landmarks | Landmärken | SC3STRINGSGUI.IXF 225872fe:87 |
| Rewards & Opportunities | Belöningar & möjligheter | SC3STRINGSGUI.IXF 225872fe:9b |
| Options | Alternativ | SC3STRINGSGUI.IXF 225872fe:9e |
| Funds | Tillgångar | SC3STRINGSWINDOW.IXF 29541f4:283 |
| Treasury | kassan | SC3STRINGSPETITIONERHEADING.IXF c26dd29b:aa |
| Bonds | Obligationer | SC3STRINGSSIM.IXF c29a6083:62 |
| Approval Rating | Invånarnas betyg | SC3STRINGSWINDOW.IXF 29541f4:1d2 |
| Life Expectancy | Medellivslängd | SC3STRINGSWINDOW.IXF 29541f4:1fb |
| Education Quotient | Utbildningskvot | SC3STRINGSWINDOW.IXF 29541f4:1e4 |
| Workforce | Arbetskraft | SC3STRINGSWINDOW.IXF 29541f4:1e5 |
| Land Value | Markvärde | SC3STRINGSWINDOW.IXF 29541f4:16f |
| Crime | Brott | SC3STRINGSWINDOW.IXF 29541f4:169 |
| Pollution | Förorening(ar) | SC3STRINGSWINDOW.IXF 29541f4:27c |
| City Planner | Stadsplanerare | SC3STRINGSWINDOW.IXF 29541f4:6d |
| Mayor | borgmästare | BETTERFELD.IXF fa47d792:68 |
| Cell (map square) | ruta (rutor) | none in stock text as UI term (stock Query 'Celler'); mod-wide consistent choice |
| Host / Join (multiplayer) | Var värd / Anslut (gå med) | none in stock text |

### Unsure

- `graphs.r_demand`: R/C/I letters localized to the stock Swedish B/A/I (also c_demand, r_tax, c_tax, grp_rci_demand, placehints.station, resize.mt_rcibars). Revert as a group if the graph colours or other UI expect the RCI letters.
- `resize.every`: Label before the autosave minute radio buttons; 'Varje:' chosen over 'Var:' (reads as 'Where:'). Check it fits 50 px.
- `lifespan.output`: Shown with a percentage of a plant's output; 'Produktion:' (11) fits under es length 12 but is 1 char longer than current.
- `resize.lmb_n_government`: 'Styre' kept; a landmark category, 'Förvaltning' or 'Myndigheter' could read better but is longer.
- `dataview.red_trips_with_no`: Tight key, 43 chars vs en 38; no shorter form that keeps bus/rail/subway, left unchanged.
- `placehints.station`: orchestrator: R/C/I letters kept (code-built in placehints.land_value, sc3resize_placehints.c:956); localizing them needs a code change

### Longer than en/es x1.3 (no shorter correct form)

`cuadros.mode_subway`, `lifespan.y_m`, `placehints.st_railsub`, `resize.roadmenu_title_rail`

### Changed keys

| key | old | new | reason |
|---|---|---|---|
| `caphint.college` | Studieplatser: %s + %s (studenter %s) | Högskoleplatser: %s + %s (studenter %s) | meaning: college places, matches Högskolor |
| `cuadros.tab_power` | Energi | El | term: stock Power = El (SC3STRINGSWINDOW 29541f4:4b), shorter |
| `cuadros.trip_counting_off_sc3resize` | Resräkning av (SC3RESIZE_TRIPMODES=0 eller sc3cartrips laddad) | Resräkning avstängd (SC3RESIZE_TRIPMODES=0 eller sc3cartrips laddad) | wording: 'Resräkning av' read as a fragment |
| `dataview.public_transit_map` | Karta över kollektivtrafiken | Kollektivtrafikkarta | length: tight key, shorter |
| `forcetunnel.money` | det finns inte tillräckligt med pengar | pengarna räcker inte | length: 38 -> 20, idiomatic |
| `graphs.grp_air_water_pollut` | Förorening luft/vatten | Föror. luft/vatten | length: tight key, abbreviated like en/es |
| `graphs.grp_debt_bonds` | Skuld (obligationer) | Skuld (obl.) | length: tight key 20 -> 12 |
| `graphs.grp_power_sup_dem` | Energi utbud/efterfr. | El utbud/efterfr. | term+length: stock El, tight key |
| `graphs.power_demand` | Efterfrågan energi | Efterfrågan el | term: stock El |
| `graphs.power_supply` | Utbud energi | Utbud el | term: stock El |
| `graphs.power_used` | Energiförbrukning | Elförbrukning | term: stock El |
| `graphs.grp_rci_demand` | Efterfrågan RCI | BAI-behov | term: stock RCI Demand = BAI behov, R/C/I letters = B/A/I |
| `graphs.r_demand` | Efterfrågan R | Behov B | term: stock R = B (SC3STRINGSGUI 225872fe:41) |
| `graphs.c_demand` | Efterfrågan C | Behov A | term: stock C = A (SC3STRINGSGUI 225872fe:42) |
| `graphs.i_demand` | Efterfrågan I | Behov I | consistency: with Behov B/A, stock BAI behov |
| `graphs.r_tax` | Skatt R | Skatt B | term: stock R = B |
| `graphs.c_tax` | Skatt C | Skatt A | term: stock C = A |
| `graphs.grp_tax_rates` | Skattesatser | Skatter | length: tight key 12 -> 7 |
| `graphs.to_landfill` | Till deponi | Till soptipp | term: stock Landfill = soptipp (Soptippar), as resize.mt_landfill |
| `landfill.not_landfill` | Inte en deponi | Ingen soptipp | term: stock soptipp |
| `landfill.this_landfill_full` | Denna deponi: %d%% full | Denna soptipp: %d%% full | term: stock soptipp |
| `landfill.not_enough_funds_costs` | Inte tillräckligt med pengar: kostar $%s | För lite pengar: det kostar $%s | length: 40 -> 30 |
| `lifespan.not_enough_funds_costs` | Inte tillräckligt med pengar: kostar $%s, du har $%s | För lite pengar: kostar $%s, du har $%s | length: 52 -> 39 |
| `restore.not_enough_funds_costs` | Inte tillräckligt med pengar: kostar $%s, du har $%s | För lite pengar: kostar $%s, du har $%s | length: 52 -> 39 |
| `mp.redo_funds` | Inte tillräckligt med pengar för att göra om | För lite pengar för att göra om | length: 44 -> 31 |
| `lifespan.gone` | Finns inte längre | Den är borta | length: 17 -> 12 |
| `restore.building_gone` | Byggnaden finns inte längre | Byggnaden är borta | length: 27 -> 18 |
| `lifespan.output` | Prestanda: | Produktion: | meaning: plant output %, not performance |
| `lifespan.that_age_funds` | %d som åldras. Pengar $%s | %d som åldras. Tillgångar $%s | term: stock Funds = Tillgångar |
| `menubtn.styles_stub` | Finns med stil-modden. | Tillgänglig med stilmodden. | wording: 'Finns med stil-modden' unidiomatic |
| `mp.cant_join_net` | Det gick inte att gå med: %s | Kunde inte gå med: %s | length+consistency: 28 -> 21, as mp.cant_join |
| `mp.rt_cgnat` | Din leverantör använder CGNAT | Din operatör använder CGNAT | length: 29 -> 27, ISP = operatör |
| `mp.host` | Vara värd | Var värd | wording: imperative button, matches 'klickar på Var värd' |
| `mp.cant_load_p` | %s kunde inte läsa in staden: %s | %s kunde inte ladda staden: %s | term: stock Load = Ladda, consistent with Ladda stad keys |
| `mp.err_hostload` | Värden kunde inte läsa in sessionsstaden %s | Värden kunde inte ladda sessionsstaden %s | term: stock Ladda |
| `mp.err_joincity` | läs in eller starta en stad först och gå sedan med | ladda eller starta en stad först och gå sedan med | term: stock Ladda |
| `mp.err_load` | Spelet kunde inte läsa in den mottagna staden %s | Spelet kunde inte ladda den mottagna staden %s | term: stock Ladda |
| `mp.err_loadnocity` | ingen stad är inläst att ersätta | ingen stad är laddad att ersätta | term: stock Ladda |
| `mp.err_nocity` | läs in eller starta en stad först | ladda eller starta en stad först | term: stock Ladda |
| `mp.joined_late` | %s gick med i den pågående sessionen: alla läser in staden igen vid nästa tur | %s gick med i den pågående sessionen: alla laddar om staden vid nästa tur | term: stock Ladda |
| `mp.loaded_wait` | Staden är inläst, väntar på de andra | Staden laddad, väntar på de andra | term: stock Ladda |
| `mp.resync` | Städerna är inte längre synkroniserade: värdens stad läses in igen | Städerna kom ur synk: värdens stad laddas om | length+term: 66 -> 44, Ladda |
| `mp.resync_host` | Städerna är inte längre synkroniserade: den här staden skickas till alla igen | Städerna kom ur synk: den här staden skickas till alla igen | length+consistency: with mp.resync |
| `mp.resync_join` | %s går med: värdens stad läses in igen | %s går med: värdens stad laddas om | term: stock Ladda |
| `mp.rj_fhost` | %s: inläst hos värden, inte hos dig | %s: laddad hos värden, inte hos dig | term: stock Ladda |
| `mp.rj_fyou` | %s: inläst hos dig, inte hos värden | %s: laddad hos dig, inte hos värden | term: stock Ladda |
| `mp.start_nocity` | Starten misslyckades: ingen stad är inläst | Starten misslyckades: ingen stad är laddad | term: stock Ladda |
| `mp.rj_sdiff` | omkopplaren %s skiljer sig (värd %s, din %s) | inställningen %s skiljer sig (värd %s, din %s) | meaning: switch = option (es opción), not a hardware switch |
| `mp.rj_shost` | omkopplare %s: värden har %s, du har den inte inställd | inställning %s: värden har %s, du har den inte satt | meaning: option, not hardware switch |
| `mp.rj_syou` | omkopplare %s: du har %s, värden har den inte inställd | inställning %s: du har %s, värden har den inte satt | meaning: option, not hardware switch |
| `mp.st_idle` | Ingen session. Var värd för ett spel eller anslut till ett. | Ingen session. Var värd eller anslut till ett spel. | length: 59 -> 50, matches Anslut button |
| `resize.exb_mp_tip` | Flerspelarläge: var värd för ett spel eller anslut till ett | Flerspelarläge: var värd eller anslut till ett spel | length: 59 -> 50, consistent with mp.st_idle |
| `resize.build_over_zones` | Bygg på zoner | Bygg över zoner | meaning: over zones, not on |
| `resize.every` | Var: | Varje: | wording: 'Var:' reads as 'Where:' |
| `resize.interface_scale` | Gränssnittets skala: | Gränssnittsskala: | length+wording: tight key, compound |
| `resize.lmb_culture` | bostäder och butiker i närheten ökar i värde, bättre stöd och mer plats för bostäder | bostäder och butiker i närheten ökar i värde, högre betyg och mer plats för bostäder | term: stock Approval Rating = Invånarnas betyg |
| `resize.lmb_government` | butiker i närheten ökar i värde, bättre stöd och mycket mindre brott | butiker i närheten ökar i värde, högre betyg och mycket mindre brott | term: stock approval = betyg |
| `resize.lmb_monument` | bostäder i närheten ökar i värde, bättre stöd och mycket mer plats för bostäder | bostäder i närheten ökar i värde, högre betyg och mycket mer plats för bostäder | term: stock approval = betyg |
| `resize.lmb_palace` | bostäder i närheten ökar mycket i värde, bättre stöd, mindre brott och mer plats för bostäder | bostäder i närheten ökar mycket i värde, högre betyg, mindre brott och mer plats för bostäder | term: stock approval = betyg |
| `resize.lmb_worship` | bostäder i närheten ökar i värde, bättre stöd, mindre brott och mer plats för bostäder | bostäder i närheten ökar i värde, högre betyg, mindre brott och mer plats för bostäder | term: stock approval = betyg |
| `resize.lmb_n_worship` | Gudstjänst | Gudshus | meaning+length: category of worship buildings, not a service |
| `resize.lml_crime` | brottslighet %ld eller mindre | brott högst %ld | term+length: stock Crime = Brott, 29 -> 15 |
| `resize.lml_pollution` | föroreningar %ld eller mindre | föroreningar högst %ld | length: 29 -> 22 |
| `resize.lml_le` | arbetskraftens förväntade livslängd %ld | arbetskraftens medellivslängd %ld | term: stock Workforce Life Expectancy = Arbetskraftens medellivslängd |
| `resize.lml_eq` | arbetskraftens utbildning %ld | arbetskraftens utbildningskvot %ld | term: stock Workforce Education Quotient = Arbetskraftens utbildningskvot |
| `resize.lml_rating` | borgmästarens popularitet %ld%% | invånarnas betyg %ld%% | term: stock Approval Rating = Invånarnas betyg |
| `rewlock.eq_gt` | utbildning över %s | utbildningskvot över %s | term: stock Education Quotient = Utbildningskvot |
| `resize.lms_c2` | Mellan | Medelstora | consistency: adjective like Små/Stora/Enorma |
| `resize.lms_c5` | Jättar | Jättestora | consistency: adjective, not noun 'Jättar' |
| `resize.move_button` | Knappen Flytta | Flyttknapp | length: tight key 14 -> 10 |
| `resize.mt_queryid` | Knapp Kopiera ID | Kopiera ID-knapp | wording: natural compound |
| `resize.mt_uitoggle` | Knapp dölj UI | Dölj UI-knapp | wording: natural compound |
| `resize.mt_churn` | Förnyelse | Byggnadsförnyelse | meaning: building renewal, 'Förnyelse' alone was vague |
| `resize.mt_civvar` | Offentliga byggnader: fler utseenden | Offentliga: fler utseenden | length: 36 -> 26 |
| `resize.mt_netmod` | Alléer och motorvägar | Avenyer och motorvägar | term: stock Avenue = Aveny (SC3STRINGSBUILDINGS a1096a4f:2bc4); allé is a tree-lined road |
| `resize.mt_note2` | En stor stad eller med alléer behöver sin modd. | En stor stad eller en stad med avenyer kräver sin modd. | term+wording: Aveny, fix broken 'eller med' |
| `resize.mt_rcibars` | Detaljerade RCI | Detaljerade BAI-staplar | meaning+term: bars were missing; stock RCI = BAI |
| `resize.mt_simrun` | Simulering | Justera simulering | meaning: tweaks, not just 'Simulation' |
| `resize.mt_title` | Slå på/av moddar | Slå på/av moddar och funktioner | meaning: 'and features' was dropped |
| `resize.roadmenu_boulevard` | Boulevard (3 breda) | Boulevard (3 rader) | meaning: 3 rows (es filas), as in avenue rows |
| `resize.ssw_c3100` | Bost. låg, fattig | Bost. gles, fattig | term: stock Light = Glest |
| `resize.ssw_c3300` | Bost. låg, medel | Bost. gles, medel | term: stock Light = Glest |
| `resize.ssw_c3500` | Bost. låg, rik | Bost. gles, rik | term: stock Light = Glest |
| `resize.ssw_c3700` | Bost. medel, fattig | Bost. normal, fattig | term: stock Medium = Normalt |
| `resize.ssw_c3900` | Bost. medel, medel | Bost. normal, medel | term: stock Medium = Normalt; avoids 'medel, medel' |
| `resize.ssw_c4100` | Bost. medel, rik | Bost. normal, rik | term: stock Medium = Normalt |
| `resize.ssw_c5100` | Handel låg, fattig | Handel gles, fattig | term: stock Light = Glest |
| `resize.ssw_c5500` | Handel låg, rik | Handel gles, rik | term: stock Light = Glest |
| `resize.ssw_c5700` | Handel medel, fattig | Handel normal, fattig | term: stock Medium = Normalt |
| `resize.ssw_c6100` | Handel medel, rik | Handel normal, rik | term: stock Medium = Normalt |
| `resize.ssw_c8100` | Ind. smutsig, låg | Ind. smutsig, gles | term: stock Light = Glest |
| `resize.ssw_c8300` | Ind. smutsig, medel | Ind. smutsig, normal | term: stock Medium = Normalt |
| `resize.ssw_c8700` | Ind. ren, låg | Ind. ren, gles | term: stock Light = Glest |
| `resize.ssw_c8900` | Ind. ren, medel | Ind. ren, normal | term: stock Medium = Normalt |
| `waterhint.ok_desal` | Vatten: kommer att ge vatten (saltvatten bredvid) | Vatten: ger vatten (saltvatten bredvid) | length: 49 -> 39 |
| `waterhint.ok_pump` | Vatten: kommer att pumpa (sötvatten bredvid) | Vatten: pumpar (sötvatten bredvid) | length+consistency: with ok_desal |
| `waterhint.ok_pump2` | Vatten: kommer att pumpa %ld%% (sötvatten 2 rutor bort) | Vatten: pumpar %ld%% (sötvatten 2 rutor bort) | length+consistency: with ok_pump |
| `waterhint.ok_tower` | Vatten: ett vattentorn behöver inget vatten bredvid | Vatten: ett torn behöver inget vatten bredvid | length: 51 -> 45 |
| `waterhint.polluted_part` | , %ld%% mindre på grund av föroreningar | , %ld%% mindre p.g.a. föroreningar | length: 39 -> 33 |
| `xferhint.nodest_rail` | Byte: giltigt men oanvänt, spåret leder inte till någon annan station eller kanten | Byte: giltigt men oanvänt, spåret leder inte till annan station eller kanten | length: 82 -> 77 |
| `xferhint.nodest_sub` | Byte: giltigt men oanvänt, tunnelbanan leder inte till någon annan station eller kanten | Byte: giltigt men oanvänt, tunnelbanan leder inte till annan station eller kanten | length: 87 -> 82 |
| `forcebridge.r_pipes` | Kan inte tvinga fram bron: vattenledningar eller tunnelbana under en påfart | Kan inte tvinga bron: vattenledningar eller tunnelbana under en påfart | consistency: 'Kan inte tvinga bron' as other forcebridge keys |
| `forcebridge.r_beside` | Kan inte tvinga fram bron: något bredvid en påfart hindrar markarbetet | Kan inte tvinga bron: något bredvid en påfart hindrar markarbetet | consistency: as other forcebridge keys |
| `resize.no_limit` | Obegr. | Ingen | wording+length: Obegr. was a cut word, Obegränsat clipped at the 60 px radio; FPS-gräns: Ingen |

