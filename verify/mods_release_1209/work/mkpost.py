"""mkpost.py - the Simtropolis reply for sc3mods-2026-12-09 in the owner's bare format (simtropolis_post_1206.html):
no CSS, no links, h2 Your reports / Also new since my last post / Install, h3 per item, each picture as
<p><img src="data:image/jpeg;base64,..." alt=""></p> then <p><i>caption</i></p>. Plus the _links.html file.
Pictures: the streams' owner_shots (local JPEGs, already about 1400 px wide), re-encoded at quality 82 if wider.
Run from the repo root: py -3.12 verify/mods_release_1209/work/mkpost.py"""
import base64
import html
import io
import os

from PIL import Image

V = "verify/mods_release_1209/"
OUT = V + "simtropolis_post_1209.html"
LINKS = V + "simtropolis_post_1209_links.html"


def pic(path, cap):
    im = Image.open(path)
    if im.width > 1400:
        im = im.resize((1400, round(im.height * 1400 / im.width)), Image.LANCZOS)
    if im.mode != "RGB":
        im = im.convert("RGB")
    b = io.BytesIO()
    im.save(b, "JPEG", quality=82)
    data = base64.b64encode(b.getvalue()).decode()
    return ('<p><img src="data:image/jpeg;base64,%s" alt=""></p>\n<p><i>%s</i></p>' % (data, html.escape(cap, quote=False)))


def p(t):
    return "<p>%s</p>" % t


def ul(items):
    return "<ul>\n" + "\n".join("<li>%s</li>" % i for i in items) + "\n</ul>"


S = "verify/"
parts = [
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis reply 2026-12-09 (formatted, no links)'
    '</title></head><body>',
    p("Hi everyone,"),
    p("One release since my last post: <b>sc3mods-2026-12-09</b>, on the Releases page of <b>nanofives/sc3kre</b> on GitHub "
      "(link below). Unzipping it over any earlier release is fine."),
    ul(["<b>2026-12-09</b>: the Roads panel inside the bottom bar and a panel for the building you place, a window to pick "
        "the bridge type with prices by structure, roads and rail under every bridge, forced bridges over water pipes, the "
        "highway junctions Berlin ships unfinished, forced tunnels and bridges in multiplayer, and the garbage graph fix."]),
    "<h2>Your reports</h2>",
    "<h3>@blitzprog: the menu text over New City Options</h3>",
    p("Confirmed fixed in 2026-12-08b, checked at your window size of 1829x1141 in English and at 1200x900 in Spanish: "
      "New City Options, Load City, Preferences and the Exit box open with no label over them, and the labels are sharp "
      "again back at the menu. 2026-12-09 keeps that fix."),
    "<h2>Also new since my last post</h2>",
    "<h3>Roads panel in the bottom bar</h3>",
    p("The Roads panel now sits inside the bottom bar, left of the news ticker, at the bar's height and scale. It fits there "
      "at interface scale Auto on any 16:9 window. On a narrower window it becomes a floating window with a bigger title "
      "bar to drag and an X to close, and it remembers where you put it. The Rail tool's panel now scales like the Road "
      "tool's. Force tunnel and Force bridge untick after each build that went through, so the next drag is a normal one."),
    pic(S + "roadpanel3/owner_shots/d01_en_150_1920x1080_road_embedded_blvd.jpg",
        "The Roads panel inside the bottom bar, 1920x1080 at 150%."),
    "<h3>Building panel</h3>",
    p("The same spot shows options for the building you place, so nothing needs a key any more: Rotate (same as TAB), one "
      "box per look of a civic or reward building, Looks (the look list), and Details (the placement hint and the land "
      "value halo, same as holding Shift). Landmarks get Rotate and Details, airport and seaport zones get Details."),
    pic(S + "toolpanel/owner_shots/d02_police_en_x1_asia_180.jpg",
        "A police station being placed: the Asia look ticked and the building turned 180 degrees from the panel."),
    "<h3>Force tunnel</h3>",
    p("In 2026-12-08b Force tunnel could switch itself off for the whole session at start-up, depending on which of two "
      "mods started first, so it failed on some starts and not on others. Fixed. Forced tunnels also build under ground "
      "covered in trees, and the trees on the moved ground are cleared, as the game's own tunnels do. The highlight colour "
      "that stayed on a forced avenue tunnel until the city was loaded again is gone too."),
    pic(S + "ftberlin/owner_shots/b_road_after.jpg", "A forced road tunnel through the woods in Berlin."),
    "<h3>Choosing the bridge type</h3>",
    p("When a road bridge span fits more than one bridge type, the game's question becomes a \"Bridge\" window: every type "
      "that fits, its price, a picture, Yes and No. The type the game would pick is ticked, so Yes builds what it builds "
      "today. Bridges with more structure cost more: the price per water cell is multiplied by a factor measured from each "
      "look's art, 1.00 for the girder bridge up to 2.75 for the suspension bridges. The window adds the rest of the drag "
      "and shows the total, which is what the treasury pays. An avenue or boulevard asks once for every row. Both parts can "
      "be switched off on the mods page."),
    pic(S + "bptotal/owner_shots/10_c1_en_susp.jpg",
        "The Bridge window on a 10-cell span: six types with their prices, the suspension bridge picked, the total below."),
    "<h3>Roads and rail under bridges</h3>",
    p("A road or rail line now passes under every bridge look the release builds, the stone bridges, the lamp-lined viaduct, "
      "the game's decks, rail viaducts and the one-piece avenue and boulevard decks, also where the bridge ends are 2 or 3 "
      "levels apart: the ground at the crossing is cut or filled to fit. The Rail tool can drag a line under a road bridge. "
      "What still cannot pass, like a drag across a bridge column, is refused before anything is built, with the reason."),
    pic(S + "underbridge2/owner_shots/07_b_towers_avenue_road.jpg",
        "Roads under a one-piece avenue bridge with gate towers, four views."),
    pic(S + "underbridge2/owner_shots/06_c05_lamps_rail.jpg", "Rail under the lamp-lined viaduct, in a Spanish game."),
    "<h3>Forced bridges over water pipes</h3>",
    p("Europolis 1024 has a water pipe line every 10 to 12 cells, and most forced bridges there were refused because their "
      "ramps sat on a pipe. Now the pipes stay where they are and keep working: each one is laid again at the new ground "
      "height, for the pipe tool's own price. 6 of the 7 refused sites I tried there build now."),
    pic(S + "eu1024/owner_shots/03_sitesA_C_bridges.jpg", "Forced bridges over pipe lines on Europolis 1024."),
    pic(S + "eu1024/owner_shots/02_siteC_water_view_before_after.jpg",
        "The same place in the water view: the pipe follows the new ramps and the watered strip continues."),
    "<h3>Reasons in the road preview</h3>",
    p("A red drag over water now says which rule refuses it: an end on water, fewer than 4 land cells before or after the "
      "water (with the counts, and a hint when Force bridge can build it), a cell sloped across the drag, or a building. "
      "Before, it named the terrain of the first red cell, which pointed at the wrong thing."),
    pic(S + "wpreview/owner_shots/c02_road_x_shortbank_off_pair.jpg",
        "Left: the reason under the cost label while dragging (2 land cells past the water, Force bridge can build it). "
        "Right: only the land cells were built."),
    "<h3>Highway junctions Berlin ships unfinished</h3>",
    p("Berlin, Frankfurt and Moscow ship 10 small highway T junctions as \"Highway Construction\" hazard cells, and no "
      "traffic used them. They are now drawn complete and carry traffic: in one year of Berlin, those cells went from 0 "
      "trips to 257. The saves keep the game's own cells, so the cities still open without the mods."),
    pic(S + "berlint/owner_shots/01_before_after_view1.jpg", "The Berlin junction before and after."),
    "<h3>Multiplayer</h3>",
    p("Force tunnel and Force bridge now work in a session, on land and across water, and the bridge picked in the window "
      "is the same on every PC. Ctrl+Z on an avenue or boulevard undoes the whole drag. The session protocol changed, so "
      "every player needs 2026-12-09."),
    pic(S + "mpforce/owner_shots/mp_window_built.jpg",
        "A forced avenue bridge over land, girder type picked in the window on the host: the host (left) and the guest (right) of one session."),
    "<h3>Garbage graph</h3>",
    p("The \"Recycled\" line showed the garbage that waste-to-energy plants burnt. It now shows the recycled garbage, and "
      "the burnt garbage has its own line, \"Burnt for power\"."),
    pic(S + "garbgraph/owner_shots/7_after_madrid_both_graphs_en.jpg",
        "Madrid, which has both: Burnt for power 494,970 and Recycled 40,528 in one month."),
    "<h3>Known issues</h3>",
    ul(["A road dragged under a bridge where the ground beside the deck is not level shows a red preview and builds nothing.",
        "A single road whose preview is partly red is charged for the whole drag. The cost label shows that same amount.",
        "When a road drag cannot be paid, the game refuses it with no message, as the game itself does.",
        "Forced bridges over pipes were not tried in a multiplayer session.",
        "The new German, French, Italian, Dutch and Swedish text is a machine translation. Corrections are welcome."]),
    "<h2>Install</h2>",
    p("The install steps, for Windows, Linux and macOS, are on the GitHub page of <b>nanofives/sc3kre</b>, under Install "
      "(link below). If you already have an earlier release, unzip the new one over it and start the game: the patch is "
      "needed only once."),
    p("Bug reports are welcome here or as issues on GitHub. The log files in the Apps folder help me find the cause."),
    "</body></html>",
]
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(parts) + "\n")
open(LINKS, "w", encoding="utf-8", newline="\n").write(
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis post 2026-12-09, links</title></head><body>\n'
    '<p>Install steps: <a href="https://github.com/nanofives/sc3kre#install">https://github.com/nanofives/sc3kre#install</a></p>\n'
    '<p>sc3mods: <a href="https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-09">'
    'https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-09</a></p>\n</body></html>\n')
n = sum(x.count("<img ") for x in parts)
print(OUT, os.path.getsize(OUT), "bytes,", n, "pictures")
