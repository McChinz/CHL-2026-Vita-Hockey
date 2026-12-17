#!/usr/bin/env python3
"""Builds the CHL 2026 data pack (Android): the big extras that live beside the app instead of inside it.

    python3 tools/make_pack.py OUTDIR        (needs Pillow, numpy; the bodies also need scipy and scikit-image)

writes OUTDIR/pack/:
    pack.txt            "CHL2026 PACK 3" - the game checks this before it uses anything here
    font.png            the font atlas at twice the size: every letter in the same place (so the game's letter table
                        still fits), drawn from the font at 96 px instead of 48 - crisp text at 1080p
    arena.png           the arena atlas (crowd, boards, ads, ice) drawn again at twice the size
    player.png          the players' atlas (cloth, numbers, letters, gear) drawn again at twice the size
    skater3.bin         the skater, built from scratch: body, rig, gloves and skates (tools/make_skater.py)
    goalie_body.bin     the sculpted goalie body (tools/make_bodies.py)
    head.bin            the sculpted head: face, eyes, ears, the dials and expressions (tools/make_heads.py)
    head_skin.png       its skin, ears and irises;  head_over.png  beards, stubble, freckles, scars, brows
Copy the pack folder into the game's data folder (/storage/emulated/0/CHL2026/).
"""
import os, sys, importlib
import numpy as np
from PIL import Image, ImageFont, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
PACK_VERSION = 4


def font2x(out):
    """the font atlas at 2x: the 1x layout (make_font.py's packing, worked out the same way), each letter drawn at 96 px
    at twice its 1x place"""
    SIZE = 48
    CHARS = ''.join(chr(c) for c in range(32, 127)) + '★▲'
    f1 = ImageFont.truetype(os.path.join(HERE, 'DejaVuSans-Bold.ttf'), SIZE)
    f2 = ImageFont.truetype(os.path.join(HERE, 'DejaVuSans-Bold.ttf'), SIZE * 2)
    PAD, W = 3, 1024
    x, y, rowh, boxes = PAD, PAD, 0, []
    for ch in CHARS:
        x0, y0, x1, y1 = f1.getbbox(ch, anchor='ls'); w, h = max(1, x1 - x0), max(1, y1 - y0)
        if x + w + PAD > W: x, y, rowh = PAD, y + rowh + PAD, 0
        boxes.append((ch, x, y, w, h, x0, y0)); rowh = max(rowh, h); x += w + PAD
    H = 1
    while H < y + rowh + PAD: H *= 2
    ref = Image.open(os.path.join(HERE, 'font.png'))
    assert ref.size == (W, H), 'the font layout changed: run make_font.py first'
    img = Image.new('RGBA', (W * 2, H * 2), (255, 255, 255, 0)); d = ImageDraw.Draw(img)
    for ch, gx, gy, w, h, x0, y0 in boxes:
        if ch == ' ': continue
        # (the 96 px glyph's origin at twice the 1x origin: its box lands on twice the 1x box, to within a pixel; the
        # 2x padding of 6 px keeps neighbours apart)
        d.text((2 * (gx - x0), 2 * (gy - y0)), ch, font=f2, fill=(255, 255, 255, 255), anchor='ls')
    img.save(os.path.join(out, 'font.png'))
    print('font.png', img.size)


def atlases2x(out):
    """both texture atlases drawn again at twice the size, every picture in its same place (so the game's texture
    coordinates fit unchanged): make_textures.py's own drawing code, its supersampling doubled"""
    mt = importlib.import_module('make_textures'); Base = mt.Atlas
    # pass 1: the 1x layout (where every picture goes, and how big it is)
    P1, R1 = mt.build_player(), mt.build_arena()
    rects = {'P': dict(P1.rects), 'R': dict(R1.rects)}
    # pass 2: everything drawn with twice the supersampling, brought down by the 1x factor - twice the pixels
    SS0 = mt.SS
    mt.SS = SS0 * 2
    done0 = mt.done
    mt.done = lambda im: im.resize((im.size[0] // SS0, im.size[1] // SS0), Image.LANCZOS)
    # each picture is drawn at 2x where its code allows it; a picture whose code mixes drawn shapes with fixed-size
    # numpy layers (noise, gradients) is drawn at 1x and enlarged instead (put() below brings it to size)
    names = ['fabric', 'digits', 'letters', 'crest', 'face', 'head_tex', 'mask_tex', 'helm2_tex', 'pad_tex', 'blocker_tex', 'trapper_tex', 'cage_tex',
             'helmet_tex', 'glove_tex', 'crowd', 'ads', 'ice_scratch', 'centre_logo', 'ice_ads', 'ribbon', 'upper']
    fell = []
    def wrap(nm, f):
        def g(*a, **k):
            try: return f(*a, **k)
            except Exception:
                mt.SS = SS0; mt.done = done0
                try: fell.append(nm); return f(*a, **k)
                finally: mt.SS = SS0 * 2; mt.done = lambda im: im.resize((im.size[0] // SS0, im.size[1] // SS0), Image.LANCZOS)
        return g
    orig = {nm: getattr(mt, nm) for nm in names if hasattr(mt, nm)}
    for nm, f in orig.items(): setattr(mt, nm, wrap(nm, f))
    class Atlas2(Base):
        which = 'P'
        def __init__(self, h=None):
            super().__init__(h)
            self.W, self.H = self.W * 2, self.H * 2
            self.im = Image.new('RGBA', (self.W, self.H), (255, 255, 255, 0))
            ImageDraw.Draw(self.im).rectangle((0, 0, 95, 95), fill=(255, 255, 255, 255)); self.rects['WHITE'] = (40, 40, 56, 56)
        def put(self, name, img, x, y, wrapx=False, wrapy=False, pad=6):
            x0, y0, x1, y1 = rects[self.which][name]; tw, th = (x1 - x0) * 2, (y1 - y0) * 2
            if img.size != (tw, th):   # (a picture drawn at a fixed size: brought to 2x; the crowd's colour marks ride in its alpha, so it's never blended)
                img = img.resize((tw, th), Image.NEAREST if name in ('CROWD', 'UPPER') else Image.LANCZOS)
            Base.put(self, name, img, x * 2, y * 2, wrapx, wrapy, pad * 2)
    mt.Atlas = Atlas2
    Atlas2.which = 'P'; P2 = mt.build_player()
    Atlas2.which = 'R'; R2 = mt.build_arena()
    for (nm, A, key) in (('player.png', P2, 'P'), ('arena.png', R2, 'R')):
        for k, (a0, b0, a1, b1) in rects[key].items():
            assert A.rects[k] == (a0 * 2, b0 * 2, a1 * 2, b1 * 2), (nm, k)
        A.im.save(os.path.join(out, nm)); print(nm, A.im.size)
    mt.SS = SS0; mt.Atlas = Base; mt.done = done0
    for nm, f in orig.items(): setattr(mt, nm, f)
    print('drawn at 1x and enlarged:', sorted(set(fell)) or 'none')


def main():
    if len(sys.argv) < 2: print(__doc__); sys.exit(1)
    out = os.path.join(sys.argv[1], 'pack'); os.makedirs(out, exist_ok=True)
    only = sys.argv[2:]
    if not only or 'font' in only: font2x(out)
    if not only or 'tex' in only: atlases2x(out)
    if not only or 'bodies' in only:
        mb = importlib.import_module('make_bodies'); mb.build_all(out)
    if not only or 'skater' in only:
        msk = importlib.import_module('make_skater'); msk.build_skater(out)
    if not only or 'heads' in only:
        mh = importlib.import_module('make_heads'); mh.build(out)
    open(os.path.join(out, 'pack.txt'), 'w').write('CHL2026 PACK %d\n' % PACK_VERSION)
    print('pack written to', out)


if __name__ == '__main__':
    main()
