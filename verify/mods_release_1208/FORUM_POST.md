# Simtropolis post for sc3mods-2026-12-08 (draft for the owner)

Thread: SimCity 3000 Unlimited Modernized (topic 764540). Pictures are listed below with their local path and where
they go. Nothing here is copied into the repo.

---

Hi everyone,

sc3mods-2026-12-08 is out, on the Releases page of nanofives/sc3kre on GitHub: <<link to the GitHub release sc3mods-2026-12-08>>. Unzipping it over 2026-12-06 is fine.

**@blitzprog: the map sizes**

The New City code checked for the size option on a timer that broke once Windows had been up for more than 24.9 days, and with Fast Startup a Shut down does not reset that count. This build fixes it. I reproduced it here by making the game see that uptime, so it is not confirmed on your PC yet. If Huge 512 still does not show, open New City once, close the game and post Apps\sc3bigcity.log again.

**New in 2026-12-08**

- Road panel: TAB switches Road, Avenue and Boulevard, one drag lays all rows, plus Force tunnel and Force bridge (bridges over land and across water the game will not bridge, roads and rail under the deck).
- Bridges: an avenue or boulevard across water is one wide deck with the lane lines running on, each bridge length has a decorated look made from the game's own art, and 7 optional looks are in the zip.
- Brick Lane: a new building style, ticked by default, and a Styles window with an editor for your own styles.
- Main menu: Styles and Multiplayer buttons animated like the others, and sharp labels when the menu is scaled.
- Placement hints: water pumps and towers show before you click whether they will get water, Rail-to-Subway stations whether they are an interchange.
- Languages and multiplayer: the German, French, Italian, Dutch and Swedish mod text was reviewed, and the session's mod check now covers the road and bridge packages.

Known limits are listed at the end of the release notes.

---

## Pictures (local paths, 7, upload in this order)

| # | after | file | caption |
|---:|---|---|---|
| 1 | the reply to @blitzprog | `verify/sizeopt/owner_shots/2_after_uptime26d_new_en_huge.jpg` | New City with the uptime past 24.9 days: Huge 512 and the slider are there. |
| 2 | "Road panel" | `verify/roadmenu/owner_shots/r4_tab_panel.jpg` | The Road tool's panel. |
| 3 | "Bridges" | `verify/bridgelanes/owner_shots/13_av_long_after_z3_4views.jpg` | An avenue across a long suspension bridge, one deck, four views. |
| 4 | "Bridges" | `verify/mods_release_1208/owner_shots/07_decorated_bridges_built_in_smoke.jpg` | Decorated bridges: statues, obelisks, gate towers. |
| 5 | "Bridges" | `verify/bridgemat/owner_shots/00_overview.jpg` | Six of the optional looks next to the game's own bridges. |
| 6 | "Brick Lane" | `verify/stylesets/owner_shots/p2_city_only_brick_lane.jpg` | Sacramento with only Brick Lane ticked: the dark brick homes. |
| 7 | "Main menu" | `verify/mods_release_1208/owner_shots/02_menu_x1.5_sharp_labels.jpg` | The main menu at 1200x900 with the two new buttons. |
