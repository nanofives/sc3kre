"""mkpics.py (rel1218) - post pictures from the smoke run's grabs (staged 12-18 files): crop the fps bar / side panel,
JPEG q72 (the 12-11 post's setting). Also copies them to owner_shots/ (local only)."""
import os, shutil
from PIL import Image
S = 'work/smk'; O = 'work/post_pics'
PICS = [('n2_newcity_boxes.png', (80, 105, 720, 495), 'p1_newcity_tree_boxes.jpg'),
        ('n5_mix_zoom.png', (0, 20, 705, 545), 'p2_mixed_patch.jpg'),
        ('n6_mix_zoom4.png', (0, 20, 705, 545), 'p3_mixed_patch_close.jpg'),
        ('l1_menu_ja.png', (0, 20, 800, 600), 'p4_menu_selfmade_japanese.jpg')]
for src, box, out in PICS:
    im = Image.open(os.path.join(S, src)).convert('RGB').crop(box)
    im.save(os.path.join(O, out), quality=72)
    shutil.copyfile(os.path.join(O, out), os.path.join('owner_shots', out))
    print(out, im.size, os.path.getsize(os.path.join(O, out)))
