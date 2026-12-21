#!/usr/bin/env python3
"""The Godot build's ice pictures: CHL2026-Godot/assets/textures/

    python3 tools/godot_textures.py CHL2026-Godot

ice.png      the whole sheet, 4096 x 1741 (the rink's 200 x 85 ft): the cool white of polished ice, a little snow where
             the skates don't reach (along the boards, in the corners), and every line, circle, dot, crease and hash
             mark where the C++ rink has them (sk_draw3d.cpp), painted under the ice - a little frost over the colour.
ice_cuts.png a tile of skate marks, 1024 x 1024, wrapping: mid grey is "no change"; brighter cuts and darker scuffs
             (the ice shader lays it over the sheet at a few sizes, so it never reads as a repeat).
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

L, WD, CY, GL, BLUE, POST, CRS, CRD, CR = 200.0, 85.0, 42.5, 11.0, 70.0, 4.1, 3.6, 4.8, 28.0
SS = 2                                         # (drawn at twice the size, then shrunk: smooth edges)
PX = 4096 / L                                  # pixels per foot
W, H = 4096, int(round(WD * PX))
ICE = (214, 224, 234)

def under(c, m=.2): return tuple(int(round(c[i] + (ICE[i] - c[i]) * m)) for i in range(3))
RED, BLUEC, CREASE = under((210, 60, 66)), under((49, 88, 192)), under((138, 180, 236))

def crease_outline(n_arc=24):
    w, sx, top = POST, CRS, CRD; xc = (top * top - sx * sx - w * w) / (2 * (top - sx)); R = top - xc; a1 = math.atan2(w, sx - xc)
    pts = [(0, -w)] + [(xc + math.cos(-a1 + 2 * a1 * i / n_arc) * R, math.sin(-a1 + 2 * a1 * i / n_arc) * R) for i in range(n_arc + 1)] + [(0, w)]
    return pts

def sheet(out):
    S = PX * SS; img = Image.new('RGB', (W * SS, H * SS), ICE); d = ImageDraw.Draw(img)
    X = lambda x: x * S; Y = lambda y: (WD - y) * S          # (the picture's top is the far boards: y up the sheet)
    def rect(x0, y0, x1, y1, c): d.rectangle([X(x0), Y(y1), X(x1), Y(y0)], fill=c)
    def ring(cx, cy, r0, r1, c): d.ellipse([X(cx - r1), Y(cy + r1), X(cx + r1), Y(cy - r1)], outline=c, width=max(1, int((r1 - r0) * S)))
    def disc(cx, cy, r, c): d.ellipse([X(cx - r), Y(cy + r), X(cx + r), Y(cy - r)], fill=c)
    def line(x0, y0, x1, y1, w, c): d.line([X(x0), Y(y0), X(x1), Y(y1)], fill=c, width=max(1, int(w * S)))
    # the creases, then the lines over them
    for e in (0, 1):
        gx, dd = (L - GL, -1) if e else (GL, 1); P = [(X(gx + dd * x), Y(CY + y)) for x, y in crease_outline()]
        d.polygon(P, fill=CREASE); d.line(P, fill=RED, width=int(.25 * S), joint='curve')
    rect(L / 2 - .5, .6, L / 2 + .5, WD - .6, RED)
    for bx in (L / 2 - BLUE / 2, L / 2 + BLUE / 2): rect(bx - .5, .6, bx + .5, WD - .6, BLUEC)
    for gx in (GL, L - GL): rect(gx - .15, 3.5, gx + .15, WD - 3.5, RED)
    ring(L / 2, CY, 14.6, 15, BLUEC); disc(L / 2, CY, .7, BLUEC)
    for fx in (GL + 20, L - GL - 20):
        for fy in (CY - 22, CY + 22):
            ring(fx, fy, 14.6, 15, RED); disc(fx, fy, 1, RED)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    rect(fx + sx * 1.5 - .1, min(fy + sy * 15, fy + sy * 17), fx + sx * 1.5 + .1, max(fy + sy * 15, fy + sy * 17), RED)   # hash marks
                    ax, ay = fx + sx * 2, fy + sy * .75
                    rect(min(ax, ax + sx * 4), ay - .1, max(ax, ax + sx * 4), ay + .1, RED); rect(ax - .1, min(ay, ay + sy * 3), ax + .1, max(ay, ay + sy * 3), RED)
    for fx in (L / 2 - BLUE / 2 + 5, L / 2 + BLUE / 2 - 5):
        for fy in (CY - 22, CY + 22): disc(fx, fy, 1, RED)
    for e in (0, 1):
        gx, bk = (L - GL, L - .8) if e else (GL, .8)
        for sy in (-1, 1): line(gx, CY + sy * 11, bk, CY + sy * 14, .2, RED)       # the trapezoid
    d.arc([X(L / 2 - 10), Y(.7 + 10), X(L / 2 + 10), Y(.7 - 10)], 180, 360, fill=RED, width=int(.4 * S))   # the referee's crease
    # centre ice: the league's shield
    try: f = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', int(6.5 * S))
    except Exception: f = ImageFont.load_default()
    d.ellipse([X(L / 2 - 9.5), Y(CY + 9.5), X(L / 2 + 9.5), Y(CY - 9.5)], fill=under((16, 34, 74), .12), outline=under((200, 16, 46), .12), width=int(.9 * S))
    # (the lettering reads across the rink, for the broadcast camera behind the play: turned a quarter clockwise)
    tw = int(19 * S); t_img = Image.new('L', (tw, tw), 0); ImageDraw.Draw(t_img).text((tw / 2, tw / 2), 'CHL', font=f, fill=255, anchor='mm')
    t_img = t_img.transpose(Image.ROTATE_270); img.paste(Image.new('RGB', (tw, tw), under((244, 246, 250), .1)), (int(X(L / 2) - tw / 2), int(Y(CY) - tw / 2)), t_img)
    img = img.resize((W, H), Image.LANCZOS)
    # snow: where the skates don't reach - a whiter, rougher band along the boards and deep in the corners, and a
    # little in front of each crease (the goalie's scraping)
    a = np.asarray(img).astype(np.float32); yy, xx = np.mgrid[0:H, 0:W]; fx = xx / PX; fy = WD - yy / PX
    qx = np.maximum(0, np.maximum(CR - fx, fx - (L - CR))); qy = np.maximum(0, np.maximum(CR - fy, fy - (WD - CR)))
    edge = np.where((qx > 0) & (qy > 0), CR - np.hypot(qx, qy), np.minimum(np.minimum(fx, L - fx), np.minimum(fy, WD - fy)))
    rng = np.random.default_rng(7); n = np.asarray(Image.fromarray((rng.random((H // 8, W // 8)) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)).astype(np.float32) / 255
    snow = np.clip(1 - edge / 3.5, 0, 1) ** 1.6 * (.55 + .45 * n)
    for gx in (GL, L - GL):
        dd = 1 if gx < L / 2 else -1; sx = (fx - gx) * dd; snow += np.clip(1 - np.hypot((sx - 3.2) / 3.4, (fy - CY) / 5.5), 0, 1) * .35 * n
    snow = np.clip(snow, 0, 1)[..., None]; a = a + (np.array([246, 249, 252], np.float32) - a) * snow * .75
    a += (n[..., None] - .5) * 6                                           # (the faint cloudiness of thick ice)
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(out); print('  %s %dx%d' % (os.path.relpath(out), W, H))

def cuts(out, N=1024, seed=3):
    """skate marks, wrapping: long shallow arcs (strides), tight curls (stops and turns), short scuffs"""
    rng = random.Random(seed); big = N * 2; img = Image.new('L', (big, big), 128); d = ImageDraw.Draw(img)
    def arc(cx, cy, r, a0, a1, w, c):
        for ox in (-big, 0, big):
            for oy in (-big, 0, big): d.arc([cx - r + ox, cy - r + oy, cx + r + ox, cy + r + oy], a0, a1, fill=c, width=w)
    for i in range(900):    # strides: long, gentle
        r = rng.uniform(300, 2600); cx, cy = rng.uniform(0, big), rng.uniform(0, big); a0 = rng.uniform(0, 360); span = rng.uniform(3, 14) * 1400 / r
        arc(cx, cy, r, a0, a0 + span, rng.choice((1, 1, 2)), rng.choice((168, 176, 186, 150, 100)))
    for i in range(260):    # turns and stops: tight
        r = rng.uniform(40, 260); cx, cy = rng.uniform(0, big), rng.uniform(0, big); a0 = rng.uniform(0, 360)
        arc(cx, cy, r, a0, a0 + rng.uniform(30, 140), rng.choice((1, 2, 3)), rng.choice((182, 194, 112, 96)))
    img = img.filter(ImageFilter.GaussianBlur(.6)).resize((N, N), Image.LANCZOS)
    img.save(out); print('  %s %dx%d' % (os.path.relpath(out), N, N))

if __name__ == '__main__':
    od = os.path.join(sys.argv[1] if len(sys.argv) > 1 else '.', 'assets', 'textures'); os.makedirs(od, exist_ok=True)
    sheet(os.path.join(od, 'ice.png')); cuts(os.path.join(od, 'ice_cuts.png'))
