"""mkpost.py - the Simtropolis reply for everything new since the owner's post #56 (releases 2026-12-08, 12-08b, 12-09,
12-10, 12-11) in ONE "What's new" section (rel1211: verify/postfix/work/mkpost.py with the 12-11 content merged by topic,
made by work/patch_post.py), bare format of simtropolis_post_1206.html: no CSS, no links, h2 sections, h3 per
feature, each picture as <p><img src="data:image/jpeg;base64,..."></p> then <p><i>caption</i></p>.
Run from the repo root: py -3.12 verify/mods_release_1211/work/mkpost.py"""
import base64, html, os

V = "verify/mods_release_1211/"
PICS = V + "work/post_pics/"
OUT = V + "simtropolis_post_1211.html"
LINKS = V + "simtropolis_post_1211_links.html"


def pic(name, cap):
    data = base64.b64encode(open(PICS + name + ".jpg", "rb").read()).decode()
    return '<p><img src="data:image/jpeg;base64,%s" alt=""></p>\n<p><i>%s</i></p>' % (data, html.escape(cap, quote=False))


def p(t): return "<p>%s</p>" % t
def ul(items): return "<ul>\n" + "\n".join("<li>%s</li>" % i for i in items) + "\n</ul>"
def h3(t): return "<h3>%s</h3>" % t


parts = [
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis reply 2026-12-11 (formatted, no links)'
    '</title></head><body>',
    p("Hi everyone,"),
    p("Thanks for the reports since my last post. Five releases came out since then. The newest is "
      "<b>sc3mods-2026-12-11</b>, on the Releases page of <b>nanofives/sc3kre</b> on GitHub (link below). Unzipping it "
      "over any earlier release is fine. Everything new is in the one section below."),
    ul(["<b>2026-12-08</b>: a Road panel with avenues and boulevards in one drag, Force tunnel and Force bridge, "
        "one-piece and decorated bridges, a new building style, two new main menu buttons, and the New City size fix.",
        "<b>2026-12-08b</b>: the main menu labels no longer show over New City Options.",
        "<b>2026-12-09</b>: the Roads panel inside the bottom bar and a panel for the building you place, a window to "
        "pick the bridge type with prices by structure, roads and rail under every bridge, forced bridges over water "
        "pipes, the highway junctions Berlin ships unfinished, forced tunnels and bridges in multiplayer, and the "
        "garbage graph fix.",
        "<b>2026-12-10</b>: avenues and boulevards on bent drags, fixes at avenue junctions and avenue bridge ends, no "
        "more bridge traces after Undo, wide avenue tunnels, rail under rail bridges, roads under the game's arch and "
        "long suspension bridges, and avenues and boulevards that keep their lanes under a bridge.",
        "<b>2026-12-11</b>: three lanes each way on boulevard bridges and cars on every lane of one-piece avenue and "
        "boulevard bridges, a wide tunnel portal redrawn from the game's own, roads and avenues under the optional "
        "material looks, avenues under bridges in multiplayer, and a partly red drag charged only for what it builds. "
        "The optional looks are now separate downloads."]),

    "<h2>What's new</h2>",

    h3("@blitzprog: the map sizes and the menu text"),
    p("Thanks for testing, and for the uptime figure. 89 days fits the cause: the New City code checked for the size "
      "option on a timer that stopped working once Windows had been up for more than 24.9 days, and with Fast Startup "
      "a Shut down does not reset that count, only Restart does. Fixed in 2026-12-08, and your post confirms it."),
    p("The menu text over New City Options was mine. 2026-12-08 draws the main menu labels sharp when the menu is "
      "scaled, and it hid them under the windows I knew about (Preferences, Styles, Multiplayer). While New City "
      "Options is open the game takes the main menu out of its window list, so the labels did not see the dialog and "
      "stayed on top. 2026-12-08b checks every window above the menu instead of a list, so New City Options, Load "
      "City, Starter Town, Play Scenario, Real City Terrain and the Exit box all cover the labels as in the stock game. "
      "I reproduced your picture here at your window size, 1829x1141."),
    pic("p00", "New City Options at 1829x1141: 2026-12-08 on the left, 2026-12-08b on the right."),

    h3("Roads panel"),
    p("Picking the Road tool opens a small Roads panel: Road, Avenue or Boulevard (3 wide), and two boxes, Force tunnel "
      "and Force bridge. TAB switches Road, Avenue and Boulevard while the Road tool is picked (Shift+TAB goes back). "
      "TAB while you place a building still turns the building. With Avenue or Boulevard one drag lays 2 or 3 rows, "
      "centred on the drag, and the cost label covers every row. The Rail tool shows the same panel with only the two "
      "boxes."),
    p("Since 2026-12-09 the panel sits inside the bottom bar, left of the news ticker, at the bar's height and scale. "
      "It fits there at interface scale Auto on any 16:9 window. On a narrower window it becomes a floating window with "
      "a bigger title bar to drag and an X to close, and it remembers where you put it. Since 2026-12-11 the X sits inside "
      "the title bar, and the floating window is as wide as its longest label in each language. Force tunnel and Force bridge "
      "untick after each build that went through, so the next drag is a normal one."),
    pic("p14", "The Roads panel inside the bottom bar, 1920x1080 at 150%."),

    h3("Building panel"),
    p("The same spot shows options for the building you place, so nothing needs a key any more: Rotate (same as TAB), "
      "one box per look of a civic or reward building, Looks (the look list), and Details (the placement hint and the "
      "land value halo, same as holding Shift). Landmarks get Rotate and Details, airport and seaport zones get "
      "Details."),
    pic("p15", "A police station being placed: the Asia look ticked and the building turned 180 degrees from the panel."),

    h3("Avenues and boulevards on bent drags"),
    p("An Avenue or Boulevard drag that goes straight and then turns 45 degrees left pieces of plain road behind: "
      "yellow lines, grey joints and stubs past the corner. The rows were right. The avenue pieces need a minimum "
      "length to convert: 4 straight cells for an avenue, 6 for a boulevard, and 4 diagonal cells. A drag with a "
      "shorter part is now laid as the nearest pure shape, all straight or all 45 degrees, and the preview shows it "
      "while you drag. The end moves at most 2 cells from the cursor for an avenue, 3 for a boulevard. A bent avenue "
      "also puts its second row on the inside of the turn, because the outside never converted."),
    pic("01_diag_before_after", "The same boulevard drag on flat ground, 10 straight cells and 3 diagonal, same camera. "
        "Left: 2026-12-09 leaves a ragged corner. Right: 2026-12-10 lays it straight."),
    pic("02_diag_snap", "Holding a boulevard drag of 3 straight and 17 diagonal cells: the preview already shows the "
        "45 degree band, and that is what gets built."),

    h3("Avenue crossing a diagonal avenue"),
    p("The paved box where a diagonal avenue crosses a straight one showed a grid of grey squares. It is repainted to "
      "match the asphalt of the roads that enter it, in all 12 shapes and all 4 views."),
    pic("03_avx_diag_box", "A diagonal avenue across a straight avenue, 4 views. Top: 2026-12-09. Bottom: 2026-12-10."),

    h3("Avenues turning two-way when you build a road nearby"),
    p("Building a road across an avenue could turn a diagonal avenue far from that road back into a two-way road with "
      "yellow lines, and the avenue it met too. The diagonal avenue was checked before the new crossing got its box, "
      "so it read the avenue as two-way and gave up. It now waits for the other road pieces. In my test a road across "
      "the avenue 19 rows from the junction changed 145 cells away from it before, and 0 now, also after a save and "
      "reload and after bulldozing that road. An avenue that crosses another avenue and a road in one drag now gets "
      "its crossing box right away, not only after a reload."),
    pic("04_road_nearby", "One road across an avenue, far from where a diagonal avenue meets it. Top: 2026-12-09. "
        "Bottom: 2026-12-10. Left a crossing, right a bend."),

    h3("Force tunnel"),
    p("With Force tunnel ticked (or F9), a road or rail drag builds a tunnel between its two ends where the game would "
      "not, and moves the ground the tunnel needs. It picks the portal height that moves the fewest terrain points: on "
      "flat land that is a ridge over the tunnel or a cut at the portals. The game asks once, with the price. Where it "
      "cannot build, the Engineer's Report says why and nothing is built. An avenue or boulevard plans every row first, "
      "and if one row cannot be built, none is. Forced tunnels also build under ground covered in trees, and the trees "
      "on the moved ground are cleared, as the game's own tunnels do. In 2026-12-08b the box could switch itself off "
      "for the whole session at start-up, depending on which of two mods started first. That is fixed."),
    pic("p02", "A forced tunnel on flat land, with its ridge."),
    pic("p16", "A forced road tunnel through the woods in Berlin."),

    h3("Wide avenue tunnels"),
    p("Two or three tunnels side by side were drawn as separate game portals, each one's side wall over the next arch. "
      "An Avenue or Boulevard tunnel now has its own wide portal across all its rows: one stone headwall with a single "
      "wide arch, the lane lines and the median running in, and stepped walls on the outer sides. Forced tunnels and "
      "the game's own tunnels both get it, along both axes and in all 4 views. A single tunnel keeps the game's "
      "portal. Saves keep the game's own pieces, so a city still opens without the mods."),
    p("In 2026-12-11 the wide portal is drawn from the game's own portal: the same sandstone grain, the walls lit by "
      "face as the game lights them, a stone ring in front of the wall with darker blocks and a keystone, and the "
      "game's light strip along the top instead of a grey ledge."),
    pic("r02_tunnel_stock_vs_wide", "At zoom 4, the two views that show the face: the game's portals side by side and "
        "the wide portal, for an avenue (top) and a boulevard (bottom)."),
    pic("r03_tunnel_game", "An avenue tunnel in the game, 4 views, zoom 4."),

    h3("Force bridge"),
    p("With Force bridge ticked, a road or rail drag builds a bridge over land, with the game's own bridges, cost "
      "question and pieces. It also crosses water where the game itself offers no bridge, a sloped bank or a short "
      "approach, as long as the drag starts and ends on land. Roads and rail pass under a bridge deck as one network, "
      "and a drag across a bridge column is refused. Refusals give their reason in the Engineer's Report."),
    p("An avenue or boulevard dragged with Force bridge from open ground has no flat row between its end and the ramp, "
      "so its ends used to stay a two-way road with yellow lines. They now convert: one-way lanes on the slopes, the "
      "avenue's U-turn end and the boulevard's end cap."),
    pic("p03", "A forced rail bridge over a road in Berlin."),

    h3("Bridge traces after Undo"),
    p("After Undo of a forced bridge, thin slivers of the ramps and railings stayed on the ground until you zoomed or "
      "rotated. The city itself was right: the save after Undo matched the save before the drag. The slivers were "
      "trees. A tree keeps a picture of the ground under it, and Undo put the trees back before it lowered the ground, "
      "so they kept the picture of the ramp. Undo now redraws those trees once the ground is back."),
    pic("07_undo_trace", "Both ends of a forced avenue bridge in Berlin, zoomed in: before the drag, after Undo in "
        "2026-12-09, and after Undo in 2026-12-10."),

    h3("Bridge columns over a road"),
    p("A forced bridge on land has its deck 2 levels below the ground, so its columns reached into the ground and "
      "their lower part was drawn over the road in front of them. A column next to a road crossing is now cut at the "
      "ground."),
    pic("12_columns", "A statues bridge over a road, 4 views, each with the column before and after."),

    h3("One-piece bridges"),
    p("Two or three road bridges side by side, an avenue or a boulevard across water, are now drawn as one bridge: one "
      "deck, no railings or gap in the middle, towers, arch and cables across the full width, ramps included. The lane "
      "lines run on from the road, with no yellow line and no sidewalk at the joint. Rail bridges side by side become "
      "one double-track deck. Highway bridges already draw as one structure in the game. Saves keep the game's own "
      "pieces, so a city still opens without the mods. Off: \"Parallel bridges as one\" on the mods page."),
    pic("p06", "Two rail bridges, before and after, four views."),

    h3("Lanes on avenue and boulevard bridges"),
    p("On a one-piece avenue or boulevard bridge each row was still a two-way road under one-way markings, so the "
      "cars of each direction used one lane. A boulevard deck also drew the avenue's markings on every row and "
      "unmarked asphalt in the middle. In 2026-12-11 such a bridge gets one-way decks: every lane of a direction "
      "carries its cars (on an avenue bridge in my test the eastbound cars split 59% and 41% over the two lanes, "
      "before all of them used one), and a boulevard deck has three lanes each way with the land boulevard's "
      "markings and a grass median without trees. The sloped cells before the bridge keep the median trees. Bridges "
      "in your cities switch when the city loads. A bridge with a road or rail line under it keeps the older deck."),
    pic("r04_boulevard_deck", "A boulevard on the long suspension bridge, same place and zoom. Left: 2026-12-10, "
        "lanes without markings in the middle. Right: 2026-12-11, three lanes each way and a grass median."),

    h3("Decorated bridges"),
    p("The game picks a bridge by the length of water it crosses. Each length now has its own look, made from the "
      "game's own art:"),
    ul(["1 to 5 cells: stone bridge with obelisks.",
        "6 to 9 cells: memorial bridge with bronze statues over every pier.",
        "10 to 17 cells: stone bridge with clock towers at both ends.",
        "18 cells and more: lamp-lined viaduct on concrete piers."]),
    p("Price, pick rule and traffic are the game's own, and bridges built before keep their look."),
    pic("p07", "Statues, obelisks and clock towers."),

    h3("Optional bridge looks"),
    p("Seven more looks are in extras\\bridge_looks: the long suspension bridge in grey or green steel, the "
      "suspension bridge with concrete or red brick towers, the arch bridge in grey or green steel, and a low viaduct "
      "for every length. Each replaces the decorated look of its length, one at a time. "
      "extras\\bridge_looks\\README.txt has the steps. An update puts the release's own bridges back, so apply the look "
      "again after updating. There is no in-game switch for them yet. Since 2026-12-11 the extras folder is a separate, "
      "optional download in two zips (see Install), and roads, rail, avenues and boulevards pass under the six material looks."),
    pic("p08", "Six of the optional looks next to the game's own bridges."),

    h3("Choosing the bridge type"),
    p("When a road bridge span fits more than one bridge type, the game's question becomes a \"Bridge\" window: every "
      "type that fits, its price, a picture, Yes and No. The type the game would pick is ticked, so Yes builds what it "
      "builds today. Bridges with more structure cost more: the price per water cell is multiplied by a factor measured "
      "from each look's art, 1.00 for the girder bridge up to 2.75 for the suspension bridges. The window adds the rest "
      "of the drag and shows the total, which is what the treasury pays. An avenue or boulevard asks once for every "
      "row. Both parts can be switched off on the mods page."),
    pic("p17", "The Bridge window on a 10-cell span: six types with their prices, the suspension bridge picked, the "
        "total below."),

    h3("Roads and rail under bridges"),
    p("A road or rail line passes under every bridge look the release builds: the stone bridges, the lamp-lined "
      "viaduct, the game's decks, rail viaducts and the one-piece avenue and boulevard decks, also where the bridge "
      "ends are 2 or 3 levels apart. The ground at the crossing is cut or filled to fit. The Rail tool can drag a line "
      "under a road bridge, and a rail line dragged under a rail viaduct now passes under it along both axes, with "
      "trains on both levels. Since 2026-12-10 the game's arch and long suspension bridges, which the Bridge window "
      "offers, pass too. A valley under an arch is filled 2 levels so the road fits. What still cannot pass, like a "
      "drag across a bridge column, is refused before anything is built, with the reason."),
    p("In 2026-12-11 the six optional material looks get their own crossing pieces in their colours, and a one-piece "
      "avenue bridge in the game's arch or long suspension look keeps its one-piece deck over a road, rail line, "
      "avenue or boulevard instead of showing the plain deck there. Two older faults went with it: a rail line under "
      "a one-piece road bridge put the bridge back to separate decks at every reload, and a boulevard under a "
      "one-piece avenue bridge stayed a two-way road."),
    pic("r05_under_susp_concrete", "A road, an avenue and a boulevard under a one-piece avenue bridge in the concrete "
        "suspension look, 4 views."),
    pic("r06_under_stock_long", "A road, rail, an avenue and a boulevard under a one-piece avenue bridge in the game's "
        "long suspension look, 4 views."),
    pic("p18", "Roads under a one-piece avenue bridge with gate towers, four views."),
    pic("p19", "Rail under the lamp-lined viaduct, in a Spanish game."),
    pic("10_rail_under_rail", "Rail lines under a rail viaduct, 4 views."),

    h3("Avenues and boulevards under bridges"),
    p("An avenue or boulevard dragged under a bridge used to turn into a plain two-way road at the bridge and on both "
      "sides of it. It now keeps its one-way lanes and its markings through the crossing, under the decorated bridges, "
      "the lamp-lined viaduct, the one-piece avenue bridges and the game's arch and long suspension bridges. Two "
      "separate roads that run side by side under a bridge join into an avenue the same way."),
    p("The Roads panel checks every row before it builds: if one row cannot pass, for example because a bridge column "
      "stands in its way, nothing is built and the Engineer's Report says why. A boulevard needs three deck cells in a "
      "row between two columns, which today means the game's arch and long suspension bridges."),
    p("Under the decorated bridges and the lamp-lined viaduct, the ground under the deck is cut or filled so an avenue "
      "or boulevard passes 2 or 3 levels below the deck. <b>extras\\avenue_underpass_more</b>, in the optional extras "
      "download, is an add-on with the pieces for 0 and 1 level, so less ground is moved there. Its README has the "
      "steps."),
    p("Since 2026-12-11 this also works in a multiplayer session, with the same result on every PC. An avenue whose "
      "dragged row was red on every cell under the deck showed the panel as ready and then built nothing. It builds "
      "now."),
    pic("13_avenue_under_arch", "An avenue under the game's arch bridge. Left: 2026-12-09. Right: 2026-12-10."),
    pic("14_boulevard_under_arch", "A boulevard under the game's arch bridge, 4 views."),

    h3("Forced bridges over water pipes"),
    p("Europolis 1024 has a water pipe line every 10 to 12 cells, and most forced bridges there were refused because "
      "their ramps sat on a pipe. Now the pipes stay where they are and keep working: each one is laid again at the new "
      "ground height, for the pipe tool's own price. 6 of the 7 refused sites I tried there build now."),
    pic("p21", "A forced bridge over a pipe line on Europolis 1024, in the water view. Left: before. Right: the same "
        "pipe follows the new ramps and the watered strip continues."),

    h3("Reasons in the road preview"),
    p("A red drag over water now says which rule refuses it: an end on water, fewer than 4 land cells before or after "
      "the water (with the counts, and a hint when Force bridge can build it), a cell sloped across the drag, or a "
      "building. Before, it named the terrain of the first red cell, which pointed at the wrong thing."),
    p("A drag that is partly red builds only its lit cells, and the game charged it for every cell. In 2026-12-11 the "
      "cost label and the charge cover only the cells that get built. I checked roads, highways and rail in the game. "
      "Subway, pipes and power lines go through the same fix. An avenue or boulevard row with a red cell is still "
      "refused whole, so nothing is charged for it."),
    pic("r01_reason_partcost", "Left: a road drag across a river with 7 and 2 land cells, the reason under the cost "
        "label and $70 for the 7 lit cells (the whole drag used to cost $260). Right: only those cells were built."),

    h3("Highway junctions Berlin ships unfinished"),
    p("Berlin, Frankfurt and Moscow ship 10 small highway T junctions as \"Highway Construction\" hazard cells, and no "
      "traffic used them. They are now drawn complete and carry traffic: in one year of Berlin, those cells went from 0 "
      "trips to 257. The saves keep the game's own cells, so the cities still open without the mods."),
    pic("p23", "The Berlin junction before and after."),

    h3("Multiplayer"),
    p("Force tunnel and Force bridge now work in a session, on land and across water, and the bridge picked in the "
      "window is the same on every PC. Ctrl+Z on an avenue or boulevard undoes the whole drag. The session's mod check "
      "covers the road and bridge packages, so a player without the host's packages is told which one at the join. "
      "The session protocol changed in 2026-12-09, so every player needs that release or newer. Since 2026-12-11 an "
      "avenue or boulevard under a bridge builds in a session too, and a player with an older sc3netmod.dll is refused "
      "at the join, with the file named."),

    h3("Building styles"),
    p("New City and City Properties have one box per style, any combination, saved per city. The new Styles window, "
      "from the main menu or in a city, lists the styles and has an editor to make your own from any buildings, with "
      "filters by zone, origin, class and size. Your styles are files in mods\\styles. There is also a new style, Brick "
      "Lane: 9 brick buildings, 6 homes and 3 shops, ticked by default."),
    pic("p09", "Making a style in the editor."),
    pic("p10", "Sacramento with only Brick Lane ticked."),

    h3("Main menu"),
    p("Two new buttons in the empty top corners, Styles and Multiplayer, animated like the game's own, with a MAXIS "
      "stamp in the stock style. When the menu is scaled, the labels are drawn sharp with the game's own font."),
    pic("p11", "The main menu at 1200x900."),

    h3("Placement hints"),
    p("Water pumps, desalination plants and water towers show before you click whether they will work there: fresh "
      "water next to them, dry, or salt water that needs a desalination plant. A Rail-to-Subway station shows whether "
      "it is an interchange, valid but unused, or not connected."),
    pic("p12", "A pump next to fresh water, in a Spanish game."),
    pic("p13", "A Rail-to-Subway station that is an interchange."),

    h3("Garbage graph"),
    p("The \"Recycled\" line showed the garbage that waste-to-energy plants burnt. It now shows the recycled garbage, "
      "and the burnt garbage has its own line, \"Burnt for power\"."),
    pic("p25", "Madrid, which has both: Burnt for power 494,970 and Recycled 40,528 in one month."),

    h3("Also"),
    ul(["Another package can add its own DLLs without replacing sc3mods.dll, through a load list in Apps\\sc3mods.d.",
        "The German, French, Italian, Dutch and Swedish text of the mods was reviewed against the game's own words."]),

    "<h2>Known issues</h2>",
    ul(["A one-piece avenue or boulevard bridge with a road or rail line under it keeps the older deck, with one lane "
        "per direction in use.",
        "Under the six material looks an avenue or boulevard passes 2 levels below the deck, and the ground is cut or "
        "filled to fit. Next to a crossing, the tower of a one-piece bridge in those looks draws as two cut towers.",
        "On boulevard slopes away from bridges, the third lanes of the middle row do not line up with the flat "
        "boulevard's.",
        "The game refuses a rail line right next to a rail bridge at most places, so rail pairs over water are hard "
        "to get.",
        "Forced bridges over pipes were not tried in a multiplayer session.",
        "The new German, French, Italian, Dutch and Swedish text is a machine translation. Corrections are welcome."]),

    "<h2>Install</h2>",
    p("The install steps, for Windows, Linux and macOS, are on the GitHub page of <b>nanofives/sc3kre</b>, under "
      "Install (link below). If you already have an earlier release, unzip the new one over it and start the game: "
      "the patch is needed only once."),
    p("<b>sc3mods_2026-12-11.zip</b> is the mods. The extras folder is now optional and comes in two more zips, "
      "because GitHub limits the size of one file: <b>sc3mods_2026-12-11_extras_1.zip</b> has the long and "
      "suspension looks, <b>sc3mods_2026-12-11_extras_2.zip</b> has the two arch looks, the low viaduct and the "
      "avenue add-on. Unzip the one you need into the game folder, next to Apps and mods, and follow the README.txt "
      "of the folder you want. Nothing in them is active until you do."),
    p("Bug reports are welcome here or as issues on GitHub. The log files in the Apps folder help me find the cause."),
    "</body></html>",
]
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(parts) + "\n")
open(LINKS, "w", encoding="utf-8", newline="\n").write(
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis post 2026-12-11, links</title>'
    '</head><body>\n'
    '<p>Install steps: <a href="https://github.com/nanofives/sc3kre#install">https://github.com/nanofives/sc3kre#install'
    '</a></p>\n'
    '<p>sc3mods: <a href="https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-11">'
    'https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-11</a></p>\n'
    '</body></html>\n')
print(OUT, os.path.getsize(OUT), "bytes")
