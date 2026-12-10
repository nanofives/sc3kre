"""mkpost.py - the Simtropolis reply for sc3mods-2026-12-10 in the owner's bare format (simtropolis_post_1206.html):
no CSS, no links, h2 sections, h3 per item, each picture as <p><img src="data:image/jpeg;base64,..." alt=""></p> then
<p><i>caption</i></p>. Plus the _links.html file. Pictures: work/post_pics (mkpics.py: the streams' owner_shots, 1000 px
wide, JPEG quality 80), embedded as they are.
Run from the repo root: py -3.12 verify/mods_release_1210/work/mkpost.py"""
import base64
import html
import os

V = "verify/mods_release_1210/"
PICS = V + "work/post_pics/"
OUT = V + "simtropolis_post_1210.html"
LINKS = V + "simtropolis_post_1210_links.html"


def pic(name, cap):
    data = base64.b64encode(open(PICS + name + ".jpg", "rb").read()).decode()
    return '<p><img src="data:image/jpeg;base64,%s" alt=""></p>\n<p><i>%s</i></p>' % (data, html.escape(cap, quote=False))


def p(t):
    return "<p>%s</p>" % t


def ul(items):
    return "<ul>\n" + "\n".join("<li>%s</li>" % i for i in items) + "\n</ul>"


parts = [
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis reply 2026-12-10 (formatted, no links)'
    '</title></head><body>',
    p("Hi everyone,"),
    p("One release since my last post: <b>sc3mods-2026-12-10</b>, on the Releases page of <b>nanofives/sc3kre</b> on "
      "GitHub (link below). Unzipping it over 2026-12-09 is fine."),
    ul(["<b>2026-12-10</b>: avenues and boulevards on bent drags, fixes at avenue junctions and avenue bridge ends, no "
        "more bridge traces after Undo, wide avenue tunnels, rail under rail bridges, roads under the game's arch and "
        "long suspension bridges, and avenues and boulevards that keep their lanes under a bridge."]),

    "<h2>From my own test of 2026-12-09</h2>",
    p("I played 2026-12-09 with the new Roads panel for a while and wrote down 11 things that looked wrong. All of "
      "them are fixed in 2026-12-10."),

    "<h3>Avenues and boulevards on bent drags</h3>",
    p("An Avenue or Boulevard drag that goes straight and then turns 45 degrees left pieces of plain road behind: "
      "yellow lines, grey joints and stubs past the corner. The rows were right. The avenue pieces need a minimum "
      "length to convert: 4 straight cells for an avenue, 6 for a boulevard, and 4 diagonal cells. A drag with a "
      "shorter part is now laid as the nearest pure shape, all straight or all 45 degrees, and the preview shows it "
      "while you drag. The end moves at most 2 cells from the cursor for an avenue, 3 for a boulevard. A bent avenue "
      "also puts its second row on the inside of the turn, because the outside never converted."),
    pic("01_diag_before_after", "A boulevard drag with only 3 diagonal cells. Left: 2026-12-09. Right: 2026-12-10 "
        "lays it straight."),
    pic("02_diag_snap", "Holding a boulevard drag of 3 straight and 17 diagonal cells: the preview already shows the "
        "45 degree band, and that is what gets built."),

    "<h3>Avenue crossing a diagonal avenue</h3>",
    p("The paved box where a diagonal avenue crosses a straight one showed a grid of grey squares. It is repainted to "
      "match the asphalt of the roads that enter it, in all 12 shapes and all 4 views."),
    pic("03_avx_diag_box", "A diagonal avenue across a straight avenue, 4 views. Top: 2026-12-09. Bottom: "
        "2026-12-10."),

    "<h3>Avenues turning two-way when you build a road nearby</h3>",
    p("Building a road across an avenue could turn a diagonal avenue far from that road back into a two-way road with "
      "yellow lines, and the avenue it met too. The diagonal avenue was checked before the new crossing got its box, "
      "so it read the avenue as two-way and gave up. It now waits for the other road pieces. In my test a road across "
      "the avenue 19 rows from the junction changed 145 cells away from it before, and 0 now, also after a save and "
      "reload and after bulldozing that road. An avenue that crosses another avenue and a road in one drag now gets "
      "its crossing box right away, not only after a reload."),
    pic("04_road_nearby", "One road across an avenue, far from where a diagonal avenue meets it. Top: 2026-12-09. "
        "Bottom: 2026-12-10. Left a crossing, right a bend."),

    "<h3>Avenue and boulevard bridge ends</h3>",
    p("An avenue or boulevard dragged with Force bridge from open ground has no flat row between its end and the "
      "ramp, so its ends stayed a two-way road with yellow lines. They now convert: one-way lanes on the slopes, the "
      "avenue's U-turn end and the boulevard's end cap. On the deck of a 3-row bridge the two median lines sat almost "
      "together in the middle, so each direction's third lane was close to twice as wide as on land. They are now "
      "where the land boulevard has them."),
    pic("05_bridge_ends", "An avenue and a boulevard across land with Force bridge and the statues bridge. Left: "
        "2026-12-09. Right: 2026-12-10."),
    pic("06_deck_median", "The middle of a boulevard deck on the plain and the long suspension bridge, 2026-12-09 "
        "above 2026-12-10: the median lines moved out."),

    "<h3>Bridge traces after Undo</h3>",
    p("After Undo of a forced bridge, thin slivers of the ramps and railings stayed on the ground until you zoomed or "
      "rotated. The city itself was right: the save after Undo matched the save before the drag. The slivers were "
      "trees. A tree keeps a picture of the ground under it, and Undo put the trees back before it lowered the ground, "
      "so they kept the picture of the ramp. Undo now redraws those trees once the ground is back."),
    pic("07_undo_trace", "Both ends of a forced avenue bridge in Berlin, zoomed in: before the drag, after Undo in "
        "2026-12-09, and after Undo in 2026-12-10."),

    "<h3>Wide avenue tunnels</h3>",
    p("Two or three tunnels side by side were drawn as separate game portals, each one's side wall over the next arch. "
      "An Avenue or Boulevard tunnel now has its own wide portal across all its rows: one stone headwall with a single "
      "wide arch, the lane lines and the median running in, and stepped walls on the outer sides. Forced tunnels and "
      "the game's own tunnels both get it, along both axes and in all 4 views. A single tunnel keeps the game's "
      "portal. Saves keep the game's own pieces, so a city still opens without the mods."),
    pic("09_tunnel_stock_vs_wide", "At zoom 4: the game's portals side by side and the new wide portal, for an "
        "avenue and for a boulevard."),
    pic("08_tunnel_closeup", "An avenue tunnel and a boulevard tunnel in the game."),

    "<h3>Rail under a rail bridge</h3>",
    p("A rail line dragged under a rail viaduct stopped at the deck, with a dead-end shed on each side. It now passes "
      "under, along both axes, and trains run on both levels."),
    pic("10_rail_under_rail", "Rail lines under a rail viaduct, 4 views."),

    "<h3>Roads under the game's arch and long suspension bridges</h3>",
    p("These two bridges, which the Bridge window offers since 2026-12-09, had no crossing pieces, so a road or rail "
      "line under them was refused. Both now pass. A valley under an arch is filled 2 levels so the road fits."),
    pic("11_road_under_arch", "Roads under the game's arch bridge, 4 views."),

    "<h3>Bridge columns over a road</h3>",
    p("A forced bridge on land has its deck 2 levels below the ground, so its columns reached into the ground and "
      "their lower part was drawn over the road in front of them. A column next to a road crossing is now cut at the "
      "ground."),
    pic("12_columns", "A statues bridge over a road, 4 views, each with the column before and after."),

    "<h2>Also new since my last post</h2>",

    "<h3>Avenues and boulevards under bridges</h3>",
    p("An avenue or boulevard dragged under a bridge used to turn into a plain two-way road at the bridge and on both "
      "sides of it. It now keeps its one-way lanes and its markings through the crossing, under the decorated bridges, "
      "the lamp-lined viaduct, the one-piece avenue bridges and the game's arch and long suspension bridges. Two "
      "separate roads that run side by side under a bridge join into an avenue the same way."),
    p("The Roads panel checks every row before it builds: if one row cannot pass, for example because a bridge column "
      "stands in its way, nothing is built and the Engineer's Report says why. A boulevard needs three deck cells in a "
      "row between two columns, which today means the game's arch and long suspension bridges."),
    p("Under the decorated bridges and the lamp-lined viaduct, the ground under the deck is cut or filled so an avenue "
      "or boulevard passes 2 or 3 levels below the deck. <b>extras\\avenue_underpass_more</b> in the zip is an optional "
      "add-on with the pieces for 0 and 1 level, so less ground is moved there. Its README has the steps."),
    pic("13_avenue_under_arch", "An avenue under the game's arch bridge. Left: 2026-12-09. Right: 2026-12-10."),
    pic("14_boulevard_under_arch", "A boulevard under the game's arch bridge, 4 views."),

    "<h2>Known issues</h2>",
    ul(["The six optional material looks in extras\\bridge_looks still refuse a road or avenue under them, with the "
        "reason.",
        "A one-piece avenue bridge in the arch or long suspension look shows the plain deck on a cell where a road "
        "passes under it.",
        "In a multiplayer session an avenue or boulevard drag under a bridge is refused as before. A single road "
        "passes.",
        "On a one-piece avenue bridge cars use one of the two painted lanes of their direction.",
        "A single road whose preview is partly red is charged for the whole drag. The cost label shows that same "
        "amount.",
        "The new German, French, Italian, Dutch and Swedish text is a machine translation. Corrections are welcome."]),

    "<h2>Install</h2>",
    p("The install steps, for Windows, Linux and macOS, are on the GitHub page of <b>nanofives/sc3kre</b>, under "
      "Install (link below). If you already have an earlier release, unzip the new one over it and start the game: "
      "the patch is needed only once."),
    p("Bug reports are welcome here or as issues on GitHub. The log files in the Apps folder help me find the cause."),
    "</body></html>",
]
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(parts) + "\n")
open(LINKS, "w", encoding="utf-8", newline="\n").write(
    '<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis post 2026-12-10, links</title>'
    '</head><body>\n'
    '<p>Install steps: <a href="https://github.com/nanofives/sc3kre#install">https://github.com/nanofives/sc3kre#install'
    '</a></p>\n'
    '<p>sc3mods: <a href="https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-10">'
    'https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-10</a></p>\n'
    '</body></html>\n')
print(OUT, os.path.getsize(OUT), "bytes;", LINKS, os.path.getsize(LINKS), "bytes")
