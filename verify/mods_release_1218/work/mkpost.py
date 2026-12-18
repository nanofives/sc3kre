"""mkpost.py (rel1218) - simtropolis_post_1218.html + _links.html in the bare 2-file format of the 12-06 / 12-11 posts:
no CSS, no links in the post, h2 / h3, each picture as <p><img data:...></p> + <p><i>caption</i></p>."""
import base64, os

V = 'verify/mods_release_1218/'
PICS = V + 'work/post_pics/'


def img(name, caption):
    b = base64.b64encode(open(PICS + name, 'rb').read()).decode()
    return '<p><img src="data:image/jpeg;base64,%s" alt=""></p>\n<p><i>%s</i></p>\n' % (b, caption)


P = []
P.append('<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis reply 2026-12-18 (formatted, no links)</title></head><body>\n')
P.append('<p>Hi everyone,</p>\n')
P.append('<p>Thanks for the replies since my last post. One release came out since then: <b>sc3mods-2026-12-18</b>, on the Releases page of <b>nanofives/sc3kre</b> on GitHub (link below). Unzipping it over 2026-12-11 is fine.</p>\n')
P.append('<ul>\n<li><b>2026-12-18</b>: tree styles that mix like building styles, and a language button that lists any language folder you have, Japanese and Chinese included.</li>\n</ul>\n')
P.append("<h2>What's new</h2>\n")

P.append('<h3>@NicoMT: mixing tree styles</h3>\n')
P.append('<p>Thanks for checking the Spanish text and for the words on the bridges. The tree mixing you asked for is in this release. New City Options and City Properties now have a box under each Trees icon, the same way the building styles have. Tick two or more and every new tree takes one of the ticked styles. The pick follows the cell the tree stands on, so it comes out the same on every PC in a multiplayer session. With no box ticked the game works as before: the picked icon\'s style.</p>\n')
P.append('<p>Trees that already stand keep their look, and City Properties no longer re-skins every tree in the city when you change the Trees icon. The city saves which styles are ticked and the style of each tree. A city saved with mixed trees still opens without the mods, with every tree in the city\'s own style.</p>\n')
P.append('<p>Each style gets its own copy of the game\'s 29 tree pieces, made from your own game files when the release is installed, so nothing of the game is replaced.</p>\n')
P.append(img('p1_newcity_tree_boxes.jpg', 'New City Options with three tree styles ticked.'))
P.append(img('p2_mixed_patch.jpg', 'The new city from that dialog: one patch planted with the tree tool, three styles mixed.'))
P.append(img('p3_mixed_patch_close.jpg', 'The same patch, closer.'))
P.append('<p>I have not run it in a two-player session yet, so your multiplayer test would cover that too.</p>\n')

P.append('<h3>@Koodu: the Japanese and Chinese language packs</h3>\n')
P.append('<p>The language button (Preferences, then Mod options) now lists every folder under Apps\\Res\\Text that holds SC3StringsApp.IXF, whatever its name, and the game loads it on the next start. Japanese, Simplified and Traditional Chinese, Korean and Thai are recognised by the folder name or by the font files in the folder. The game draws them with its own double-byte fonts, so a pack needs its .fon files. The mods\' own text falls back to English in those languages.</p>\n')
P.append('<p>I do not ship any EA language files. If you have a pack, put its folder in Apps\\Res\\Text and pick it with the button. I tested it only with a Japanese folder I made myself from the English one, with a few menu strings I wrote and a font made from a Windows font, because I do not have the real packs. A report with yours would help, and Apps\\sc3resize.log lists the folders it found.</p>\n')
P.append(img('p4_menu_selfmade_japanese.jpg', 'The main menu with my test Japanese folder picked: the four menu strings I wrote are in Japanese, the rest is English.'))
P.append('<p>About the iPad art: yes, thanks for the offer. Please send me the rip when you have it, by private message here or as a download link.</p>\n')

P.append('<h3>@thronekidd: iPad and DS trees, nicer water</h3>\n')
P.append('<p>Trees mix now, as above. If Koodu\'s rip has the iPad trees, I will look at them as more styles for the same boxes.</p>\n')
P.append('<p>I looked into the water too. The game has no water art to replace: it draws water itself, one cell at a time, and takes the colours from a depth palette in Res\\Dirt\\PALETTE\\PALWATER.BMP, with a fixed brightness pattern for the short dashes. A new palette can recolour it without code. Anything more, such as texture, motion or foam, means new drawing code in the game\'s terrain renderer. I parked it for now, so nothing changes in the water in this release.</p>\n')

P.append('<h2>Known issues</h2>\n<ul>\n')
for t in ['Tree style mixing was not tested in a multiplayer session with two players.',
          'The language button was tested only with a Japanese folder I made myself, not with real Japanese or Chinese packs.',
          'Japanese and Chinese text stays the game\'s own bitmap text when the interface is scaled. The sharp text the mods draw covers the other languages only.',
          'The known issues of my 2026-12-11 post still apply.']:
    P.append('<li>%s</li>\n' % t)
P.append('</ul>\n')

P.append('<h2>Install</h2>\n')
P.append('<p>The install steps, for Windows, Linux and macOS, are on the GitHub page of <b>nanofives/sc3kre</b>, under Install (link below). If you already have an earlier release, unzip the new one over it and start the game: the patch is needed only once.</p>\n')
P.append('<p><b>sc3mods_2026-12-18.zip</b> is the mods. The optional extras come in two more zips, as in 2026-12-11: <b>sc3mods_2026-12-18_extras_1.zip</b> has the long and suspension bridge looks, <b>sc3mods_2026-12-18_extras_2.zip</b> has the two arch looks, the low viaduct and the avenue add-on. If you use one of them, take the 2026-12-18 version: the 2026-12-11 folders would leave the new tree copies without their data.</p>\n')
P.append('<p>Bug reports are welcome here or as issues on GitHub. The log files in the Apps folder help me find the cause.</p>\n')
P.append('</body></html>\n')
open(V + 'simtropolis_post_1218.html', 'w', encoding='utf-8', newline='\n').write(''.join(P))

L = ('<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Simtropolis post 2026-12-18, links</title></head><body>\n'
     '<p>Install steps: <a href="https://github.com/nanofives/sc3kre#install">https://github.com/nanofives/sc3kre#install</a></p>\n'
     '<p>sc3mods: <a href="https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-18">https://github.com/nanofives/sc3kre/releases/tag/sc3mods-2026-12-18</a></p>\n'
     '</body></html>\n')
open(V + 'simtropolis_post_1218_links.html', 'w', encoding='utf-8', newline='\n').write(L)
print('post', os.path.getsize(V + 'simtropolis_post_1218.html'), 'bytes')
