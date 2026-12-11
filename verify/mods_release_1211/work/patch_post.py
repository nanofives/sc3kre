"""patch_post.py - one-off: verify/postfix/work/mkpost.py (the 12-10b post) -> work/mkpost.py with the 12-11 content."""
import shutil
shutil.copyfile('verify/postfix/work/mkpost.py', 'verify/mods_release_1211/work/mkpost.py')
p = 'verify/mods_release_1211/work/mkpost.py'
s = open(p, encoding='utf-8').read()
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:80])
    s = s.replace(a, b)

rep('''"""mkpost.py - the Simtropolis reply for everything new since the owner's post #56 (releases 2026-12-08, 12-08b, 12-09,
12-10) in ONE "What's new" section''', '''"""mkpost.py - the Simtropolis reply for everything new since the owner's post #56 (releases 2026-12-08, 12-08b, 12-09,
12-10, 12-11) in ONE "What's new" section (rel1211: verify/postfix/work/mkpost.py with the 12-11 content merged by topic,
made by work/patch_post.py)''')
rep('Run from the repo root: py -3.12 verify/postfix/work/mkpost.py', 'Run from the repo root: py -3.12 verify/mods_release_1211/work/mkpost.py')
rep('V = "verify/postfix/"', 'V = "verify/mods_release_1211/"')
rep('PICS = V + "work/small/"', 'PICS = V + "work/post_pics/"')
rep('OUT = V + "simtropolis_post_1210b.html"', 'OUT = V + "simtropolis_post_1211.html"')
rep('LINKS = V + "simtropolis_post_1210b_links.html"', 'LINKS = V + "simtropolis_post_1211_links.html"')
rep('Simtropolis reply 2026-12-10 (formatted, no links)', 'Simtropolis reply 2026-12-11 (formatted, no links)')
rep('''Four releases came out since then. The newest is "
      "<b>sc3mods-2026-12-10</b>, on the Releases page''',
'''Five releases came out since then. The newest is "
      "<b>sc3mods-2026-12-11</b>, on the Releases page''')
rep('''long suspension bridges, and avenues and boulevards that keep their lanes under a bridge."]),''',
'''long suspension bridges, and avenues and boulevards that keep their lanes under a bridge.",
        "<b>2026-12-11</b>: three lanes each way on boulevard bridges and cars on every lane of one-piece avenue and "
        "boulevard bridges, a wide tunnel portal redrawn from the game's own, roads and avenues under the optional "
        "material looks, avenues under bridges in multiplayer, and a partly red drag charged only for what it builds. "
        "The optional looks are now a separate download."]),''')
rep('''a bigger title bar to drag and an X to close, and it remembers where you put it.''',
'''a bigger title bar to drag and an X to close, and it remembers where you put it. Since 2026-12-11 the X sits inside "
      "the title bar, and the floating window is as wide as its longest label in each language.''')
rep('''portal. Saves keep the game's own pieces, so a city still opens without the mods."),
    pic("09_tunnel_stock_vs_wide", "At zoom 4: the game's portals side by side and the new wide portal, for an "
        "avenue and for a boulevard."),
    pic("08_tunnel_closeup", "An avenue tunnel and a boulevard tunnel in the game."),''',
'''portal. Saves keep the game's own pieces, so a city still opens without the mods."),
    p("In 2026-12-11 the wide portal is drawn from the game's own portal: the same sandstone grain, the walls lit by "
      "face as the game lights them, a stone ring in front of the wall with darker blocks and a keystone, and the "
      "game's light strip along the top instead of a grey ledge."),
    pic("r02_tunnel_stock_vs_wide", "At zoom 4, the two views that show the face: the game's portals side by side and "
        "the wide portal, for an avenue (top) and a boulevard (bottom)."),
    pic("r03_tunnel_game", "An avenue tunnel in the game, 4 views, zoom 4."),''')
rep('''avenue's U-turn end and the boulevard's end cap. On the deck of a 3-row bridge the two median lines sat almost "
      "together in the middle, so each direction's third lane was close to twice as wide as on land. They are now where "
      "the land boulevard has them."),
    pic("p03", "A forced rail bridge over a road in Berlin."),
    pic("p04", "A boulevard forced across water where the game offers no bridge: 3 rows, one deck."),
    pic("05_bridge_ends", "An avenue and a boulevard across land with Force bridge and the statues bridge. Left: "
        "2026-12-09. Right: 2026-12-10."),
    pic("06_deck_median", "The middle of a boulevard deck on the plain and the long suspension bridge, 2026-12-09 "
        "above 2026-12-10: the median lines moved out."),''',
'''avenue's U-turn end and the boulevard's end cap."),
    pic("p03", "A forced rail bridge over a road in Berlin."),''')
rep('''pieces, so a city still opens without the mods. Off: \\"Parallel bridges as one\\" on the mods page."),
    pic("p06", "Two rail bridges, before and after, four views."),''',
'''pieces, so a city still opens without the mods. Off: \\"Parallel bridges as one\\" on the mods page."),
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
        "lanes without markings in the middle. Right: 2026-12-11, three lanes each way and a grass median."),''')
rep('''p("Seven more looks are in extras\\\\bridge_looks in the zip: the long suspension bridge''',
'''p("Seven more looks are in extras\\\\bridge_looks: the long suspension bridge''')
rep('''"again after updating. There is no in-game switch for them yet."),''',
'''"again after updating. There is no in-game switch for them yet. Since 2026-12-11 the extras folder is a separate, "
      "optional download (see Install), and roads, rail, avenues and boulevards pass under the six material looks."),''')
rep('''drag across a bridge column, is refused before anything is built, with the reason."),
    pic("p18",''', '''drag across a bridge column, is refused before anything is built, with the reason."),
    p("In 2026-12-11 the six optional material looks get their own crossing pieces in their colours, and a one-piece "
      "avenue bridge in the game's arch or long suspension look keeps its one-piece deck over a road, rail line, "
      "avenue or boulevard instead of showing the plain deck there. Two older faults went with it: a rail line under "
      "a one-piece road bridge put the bridge back to separate decks at every reload, and a boulevard under a "
      "one-piece avenue bridge stayed a two-way road."),
    pic("r05_under_susp_concrete", "A road, an avenue and a boulevard under a one-piece avenue bridge in the concrete "
        "suspension look, 4 views."),
    pic("r06_under_stock_long", "A road, rail, an avenue and a boulevard under a one-piece avenue bridge in the game's "
        "long suspension look, 4 views."),
    pic("p18",''')
rep('''or boulevard passes 2 or 3 levels below the deck. <b>extras\\\\avenue_underpass_more</b> in the zip is an optional "
      "add-on with the pieces for 0 and 1 level, so less ground is moved there. Its README has the steps."),''',
'''or boulevard passes 2 or 3 levels below the deck. <b>extras\\\\avenue_underpass_more</b>, in the optional extras "
      "download, is an add-on with the pieces for 0 and 1 level, so less ground is moved there. Its README has the "
      "steps."),
    p("Since 2026-12-11 this also works in a multiplayer session, with the same result on every PC. An avenue whose "
      "dragged row was red on every cell under the deck showed the panel as ready and then built nothing. It builds "
      "now."),''')
rep('''    pic("p20", "Forced bridges over pipe lines on Europolis 1024."),
    pic("p21", "The same place in the water view: the pipe follows the new ramps and the watered strip continues."),''',
'''    pic("p21", "A forced bridge over a pipe line on Europolis 1024, in the water view. Left: before. Right: the same "
        "pipe follows the new ramps and the watered strip continues."),''')
rep('''building. Before, it named the terrain of the first red cell, which pointed at the wrong thing."),
    pic("p22", "Left: the reason under the cost label while dragging (2 land cells past the water, Force bridge can "
        "build it). Right: only the land cells were built."),''',
'''building. Before, it named the terrain of the first red cell, which pointed at the wrong thing."),
    p("A drag that is partly red builds only its lit cells, and the game charged it for every cell. In 2026-12-11 the "
      "cost label and the charge cover only the cells that get built. I checked roads, highways and rail in the game. "
      "Subway, pipes and power lines go through the same fix. An avenue or boulevard row with a red cell is still "
      "refused whole, so nothing is charged for it."),
    pic("r01_reason_partcost", "Left: a road drag across a river with 7 and 2 land cells, the reason under the cost "
        "label and $70 for the 7 lit cells (the whole drag used to cost $260). Right: only those cells were built."),''')
rep('''"The session protocol changed, so every player needs 2026-12-09 or newer."),''',
'''"The session protocol changed in 2026-12-09, so every player needs that release or newer. Since 2026-12-11 an "
      "avenue or boulevard under a bridge builds in a session too, and a player with an older sc3netmod.dll is refused "
      "at the join, with the file named."),''')
rep('''    ul(["The six optional material looks in extras\\\\bridge_looks still refuse a road or avenue under them, with the "
        "reason.",
        "A one-piece avenue bridge in the arch or long suspension look shows the plain deck on a cell where a road "
        "passes under it.",
        "In a multiplayer session an avenue or boulevard drag under a bridge is refused as before. A single road "
        "passes.",
        "On a one-piece avenue bridge cars use one of the two painted lanes of their direction.",
        "The game refuses''',
'''    ul(["A one-piece avenue or boulevard bridge with a road or rail line under it keeps the older deck, with one lane "
        "per direction in use.",
        "Under the six material looks an avenue or boulevard passes 2 levels below the deck, and the ground is cut or "
        "filled to fit. Next to a crossing, the tower of a one-piece bridge in those looks draws as two cut towers.",
        "On boulevard slopes away from bridges, the third lanes of the middle row do not line up with the flat "
        "boulevard's.",
        "The game refuses''')
rep('''        "A single road whose preview is partly red is charged for the whole drag. The cost label shows that same "
        "amount.",
''', '')
rep('''"the patch is needed only once."),''',
'''"the patch is needed only once."),
    p("The release is now two downloads. <b>sc3mods_2026-12-11.zip</b> is the mods. "
      "<b>sc3mods_2026-12-11_extras.zip</b> is optional: it holds one extras folder with the bridge looks and the "
      "avenue add-on. Unzip it into the game folder, next to Apps and mods, and follow the README.txt of the folder "
      "you want. Nothing in it is active until you do."),''')
rep("Simtropolis post 2026-12-10, links", "Simtropolis post 2026-12-11, links")
rep("releases/tag/sc3mods-2026-12-10", "releases/tag/sc3mods-2026-12-11", 2)
open(p, 'w', encoding='utf-8').write(s)
print("patched")
