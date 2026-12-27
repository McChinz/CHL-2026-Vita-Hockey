#!/usr/bin/env python3
"""Sculpts the CHL 2026 players' heads for the data pack (Android): a real human head - skull, brow ridge, eye sockets
with eyeballs and lids, cheekbones, a nose with a bridge, tip and wings, lips, a chin, ears - and paints its skin.

How a head is made:
  1. SCULPT  a signed-distance field in the game's head frame (H units: chin 0 .. crown 1, x forward, y to his left,
             z up). The cranium is the game's own head profile (so his hair, helmet and goalie mask still fit it); the
             face is built onto it: sockets carved, brow ridge, cheekbones, cheeks, the nose, both lips, the chin
  2. SURFACE rays from the middle of the head out through a grid round it (denser across the face) - each finds the
             skin exactly. A grid is easy to thin out for distance (every 2nd, every 4th point) and its texture
             coordinates are the grid itself, so the skin picture puts its pixels where the mesh is finest
  3. EYES    each eye is a ball in its socket; the lids are a shell round it. The game opens them per player and per
             expression (almond, round, hooded, a smile lifting the lower lids...): points inside the opening sink back
             behind the eyeball, so the lid's edge rolls in to meet it like a real one
  4. SHAPES  each of the face's dials (jaw width, chin, cheeks, nose length, prominence and width, squareness, chin
             width, head width) and expressions (smile, smirk, frown, brows down, brows up, lips pressed, fuller
             lips) is an offset for every point; the game adds them up per player
  5. EARS    their own little sculpt (helix rim, the bowl of the concha, the lobe, the tragus), marching cubes
  6. SKIN    painted over the surface in 3D: the warm and cool of real skin, the lips, nostrils, lid creases, pores;
             each of the nine faces' stubble or beard, freckles, scar and age lines; seven brow styles; seven irises
Writes head.bin, head_skin.png (skin, ears, irises) and head_over.png (beards, marks, brows) into OUTDIR.
Usage: imported by make_pack.py (build_heads), or  python3 tools/make_heads.py OUTDIR
"""
import os, sys, struct, math, time
import numpy as np
from PIL import Image, ImageFilter
from skimage import measure

# ------------------------------------------------------------------ the frame and the landmarks (H units)
C0 = np.array([0.0, 0.0, .45])          # the rays' origin, in the middle of the head
EYE = np.array([.27, .124, .502])       # the left eyeball's centre (the right: y negated)
ER, LR, HR = .05, .058, .044             # eyeball, the lids' shell, where an open lid's skin sinks to (behind the eyeball)
NT, NP = 192, 161                        # grid: columns round the head, rows from straight down to straight up
# the game's head profile (drawHead's HR0): z, centre x, half depth, half width, superellipse exponent
HR0 = np.array([[0, .13, .095, .11, 2.1], [.06, .1, .175, .185, 2.3], [.16, .05, .25, .25, 2.45], [.3, .02, .3, .29, 2.35], [.45, 0, .335, .3, 2.2],
                [.58, -.01, .355, .31, 2.2], [.72, -.02, .36, .315, 2.2], [.86, -.03, .32, .29, 2.1], [.95, -.03, .22, .2, 2], [1, -.03, .08, .07, 2]])

def nrm(v): v = np.asarray(v, float); return v / np.linalg.norm(v, axis=-1, keepdims=True)
def smin(a, b, k): h = np.clip(.5 + .5 * (b - a) / k, 0, 1); return b + (a - b) * h - k * h * (1 - h)
def smax(a, b, k): return -smin(-a, -b, k)
def sd_ell(P, c, r):
    r = np.asarray(r, float); q = (P - c) / r; k0 = np.linalg.norm(q, axis=-1); k1 = np.linalg.norm((P - c) / r ** 2, axis=-1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-9)
def sd_bent(P, c, r, bend):
    """an ellipsoid whose sides sweep back (x shifted by bend*y^2): lips, the brow"""
    Q = P.copy(); Q[..., 0] = Q[..., 0] + bend * (Q[..., 1] - c[1]) ** 2; return sd_ell(Q, c, r)
def sd_cap(P, a, b, ra, rb=None):
    rb = ra if rb is None else rb; a = np.asarray(a, float); b = np.asarray(b, float); ba = b - a
    t = np.clip(((P - a) @ ba) / (ba @ ba), 0, 1); d = np.linalg.norm(P - (a + t[..., None] * ba), axis=-1); return d - (ra + (rb - ra) * t)
def sym(P):
    Q = P.copy(); Q[..., 1] = np.abs(Q[..., 1]); return Q

# ------------------------------------------------------------------ the head's field
from scipy.interpolate import PchipInterpolator
_ZS = np.linspace(0, 1, 1025); _PROF = np.stack([PchipInterpolator(HR0[:, 0], HR0[:, k])(_ZS) for k in range(1, 5)], 1)   # (smooth through the rings: no creases)
_LIN = np.stack([np.interp(_ZS, HR0[:, 0], HR0[:, k]) for k in range(1, 5)], 1); _bl = np.clip((_ZS - .45) / .35, 0, 1); _bl = (_bl * _bl * (3 - 2 * _bl))[:, None]
_PROF = _PROF * (1 - _bl) + _LIN * _bl     # (the skull exactly the game's, so his hair and helmet sit on it as before)
_PROF[:, 2] *= 1 - .13 * np.clip((.5 - _ZS) / .38, 0, 1) ** 1.1   # (the jaw narrower than the cheekbones)
from scipy.ndimage import gaussian_filter1d
_PROF[:, 1:3] = gaussian_filter1d(_PROF[:, 1:3], 18, axis=0, mode='nearest')   # (no kinks anywhere up the head: the light runs smoothly over it)
_top = np.clip((_ZS - .78) / .22, 0, 1); _PROF[:, 1:3] *= (1 - .1 * _top * _top)[:, None]   # (a rounder crown; the hair sits over it)
def sd_base(P):
    z = P[..., 2]; zc = np.clip(z, 0, 1); i = zc * 1024
    cx, a, b, n = [np.interp(i, np.arange(1025), _PROF[:, k]) for k in range(4)]
    fx = P[..., 0] - cx; n = np.where(fx > 0, n - (n - 2.0) * smooth01((.88 - zc) / .4), n)   # (the face rounder than the skull)
    n = n - (n - 1.9) * smooth01((zc - .55) / .25)                                                  # (the crown and the back of the skull round, not square)
    r = (np.abs(fx / a) ** n + np.abs(P[..., 1] / b) ** n) ** (1 / n)
    d = (r - 1) * np.minimum(a, b) * .92
    return np.maximum(d, z - 1.0)

def sd_face(P, parts=False):
    """the head with its face, the eyes' sockets carved (the lids and eyeballs are added by sd_head)"""
    Q = sym(P); d = sd_base(P)
    d = smin(d, sd_cap(P, [-.07, 0, -.3], [-.07, 0, .36], .19), .06)                                  # the neck, up into the skull
    d = np.maximum(d, -.02 - P[..., 2])                                                              # (cut flat inside the game's neck)
    d = smin(d, sd_ell(P, [.25, 0, .26], [.085, .125, .12]), .06)                                    # the muzzle: the arch of the teeth under the lips
    d = smin(d, sd_ell(Q, [.205, .21, .43], [.05, .04, .03]), .07)                                   # the cheekbones
    d = smin(d, sd_ell(P, [.27, 0, .085], [.05, .07, .06]), .05)                                     # the chin
    d = smin(d, sd_cap(Q, [.255, .055, .07], [.06, .215, .17], .022, .016), .06)                     # the jawline, chin to the angle under the ear
    d = smax(d, -sd_ell(Q, [.335, .12, .518], [.04, .05, .034]), .025)                               # the eye sockets
    d = smin(d, sd_bent(P, np.array([.318, 0, .586]), [.026, .21, .02], 1.1), .045)                  # the brow ridge
    d = smin(d, sd_ell(P, [.338, 0, .565], [.03, .045, .035]), .03)                                  # between the brows
    d = smin(d, sd_cap(P, [.326, 0, .548], [.386, 0, .412], .015, .021), .022)                        # the bridge of the nose
    d = smin(d, sd_ell(P, [.335, 0, .405], [.038, .042, .055]), .028)                                # the nose's root in the face
    d = smin(d, sd_ell(P, [.386, 0, .396], [.031, .029, .027]), .018)                                # the tip
    d = smin(d, sd_ell(Q, [.356, .034, .372], [.025, .021, .019]), .016)                             # the wings round the nostrils
    d = smin(d, sd_ell(P, [.31, 0, .31], [.03, .05, .042]), .025)                                    # over the upper lip
    d = smin(d, sd_bent(P, np.array([.333, 0, .268]), [.025, .08, .018], 1.6), .012)                # the upper lip
    d = smin(d, sd_bent(P, np.array([.326, 0, .229]), [.027, .068, .019], 1.9), .012)               # the lower lip
    d = smax(d, -sd_bent(P, np.array([.354, 0, .2475]), [.02, .07, .003], 1.5), .004)               # the line between them
    d = smax(d, -sd_ell(P, [.336, 0, .177], [.02, .06, .02]), .018)                                  # the hollow under the lower lip
    d = smax(d, -sd_cap(Q, [.352, .055, .372], [.332, .09, .255], .0035), .012)                       # the folds from the nose to the mouth
    return d

def sd_head(P, lids=True):
    """the face, the eyeballs in their sockets, and (lids) the lids closed over them - the shape the rays find"""
    d = sd_face(P); Q = sym(P)
    eb = np.linalg.norm(Q - EYE, axis=-1)
    d = smin(d, eb - (LR if lids else ER), .008 if lids else .002)
    return d

# ------------------------------------------------------------------ the grid of rays
def _warp(lo, hi, dens, f0, f1):
    """t 0..1 -> angle lo..hi, with the points spread by the density dens(angle): the face gets most of them"""
    a = np.linspace(lo, hi, 4001); w = dens(a); c = np.concatenate([[0], np.cumsum((w[1:] + w[:-1]) / 2 * np.diff(a))]); c /= c[-1]
    return (lambda t: np.interp(t, c, a)), (lambda ang: np.interp(ang, a, c))
_sm = lambda x, e0, e1: np.clip((x - e0) / (e1 - e0), 0, 1) ** 2 * (3 - 2 * np.clip((x - e0) / (e1 - e0), 0, 1))
warp_th, tu_of = _warp(-math.pi, math.pi, lambda a: 1 + 3.2 * _sm(np.radians(95) - np.abs(a), 0, np.radians(30)), 0, 0)   # (round the head: the face in the middle, the seam at the back)
warp_ph, tv_of = _warp(-math.pi / 2, math.pi / 2, lambda a: 1 + 2.6 * _sm(a, np.radians(-66), np.radians(-52)) * _sm(-a, np.radians(-40), np.radians(-28)), 0, 0)   # (bottom to top: chin to brow densest - the eyes' lids and the lips get the finest rows)
def ray_dirs(tu, tv):
    th = warp_th(tu); ph = warp_ph(tv)
    return np.stack([np.cos(ph) * np.cos(th), np.cos(ph) * np.sin(th), np.sin(ph)], -1)

def cast(D, f, r0=.03, r1=1.1, step=.002):
    """for each ray (D: (n, 3) unit), where it first leaves the shape f"""
    n = len(D); out = np.full(n, np.nan); prev = f(C0 + D * r0); r = r0
    lo = np.full(n, r0);
    while r < r1 and np.isnan(out).any():
        r2 = r + step; cur = f(C0 + D * r2); hit = np.isnan(out) & (prev < 0) & (cur >= 0)
        if hit.any():
            a = np.full(hit.sum(), r); b = np.full(hit.sum(), r2); Dh = D[hit]
            for _ in range(22):
                m = (a + b) / 2; fm = f(C0 + Dh * m[:, None]); ins = fm < 0; a = np.where(ins, m, a); b = np.where(ins, b, m)
            out[hit] = (a + b) / 2
        prev = cur; r = r2
    return out

def grid():
    tu = np.arange(NT) / NT; tv = np.linspace(0, 1, NP)
    TV, TU = np.meshgrid(tv, tu, indexing='ij'); D = ray_dirs(TU, TV).reshape(-1, 3)
    t0 = time.time(); r = cast(D, sd_head); print('  rays: %d in %.1fs' % (len(D), time.time() - t0))
    assert not np.isnan(r).any(), 'a ray missed the head'
    return TU, TV, D.reshape(NP, NT, 3), r.reshape(NP, NT)

# ------------------------------------------------------------------ the face's dials and expressions, as offsets
def gauss3(P, c, r):
    q = (P - np.asarray(c)) / np.asarray(r); return np.exp(-np.einsum('...i,...i->...', q, q))
def smooth01(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
DELTAS = ['jaw width', 'chin length', 'cheeks', 'nose length', 'nose prominence', 'nose width', 'squareness', 'chin width', 'head width',
          'smile', 'smirk (his left)', 'mouth down', 'brows in and down', 'brows up', 'lips pressed', 'fuller lips',
          'eyes apart', 'cheekbones', 'brow ridge', 'face length', 'nose hump', 'nose tip up', 'flat nose', 'mouth width',
          'upper lip length', 'forehead slope', 'gaunt', 'chin cleft']
EYE_DY = .011     # (eyes apart: how far each eye moves out; the game moves the eyeballs to match)
def deltas(P):
    x, y, z = P[..., 0], P[..., 1], P[..., 2]; Q = sym(P); sg = np.sign(y) + (y == 0)
    D = np.zeros((len(DELTAS),) + P.shape)
    front = smooth01((x + .05) / .15)                     # the face, not the back of the skull
    eyez = np.exp(-((np.linalg.norm(Q - EYE, axis=-1) - .04) / .03).clip(0) ** 2)   # (the lids and eyes stay put: the game opens them)
    keep = 1 - eyez * smooth01((x - .2) / .05)
    # jaw width: the lower face wider, most at the angle of the jaw
    w = smooth01((.38 - z) / .3) * smooth01((np.abs(y) - .02) / .1); D[0, ..., 1] = y * .14 * w * keep
    # chin length: the chin and the jaw's front drop
    w = smooth01((.2 - z) / .2) * smooth01((x - .05) / .15); D[1, ..., 2] = -.035 * w
    D[1, ..., 0] = .008 * w * smooth01((x - .2) / .08)
    # cheeks: fuller over the cheek
    D[2, ..., 0] = .012 * gauss3(Q, [.25, .17, .32], [.07, .07, .08]); D[2, ..., 1] = sg * .016 * gauss3(Q, [.22, .19, .32], [.08, .07, .09])
    # the nose: longer (the tip and wings drop), more prominent (out), wider (the wings and tip out sideways)
    nose = smooth01((x - .325) / .03) * smooth01((.56 - z) / .04) * smooth01((.07 - np.abs(y)) / .03) * smooth01((z - .33) / .02)
    tip = nose * smooth01((.47 - z) / .08)
    D[3, ..., 2] = -.028 * tip; D[3, ..., 0] = .006 * tip
    D[4, ..., 0] = .03 * nose * smooth01((x - .33) / .06) + .006 * nose
    D[5, ..., 1] = y * .45 * tip
    # squareness: a sharper, wider angle of the jaw
    D[6, ..., 1] = sg * .02 * gauss3(Q, [.03, .27, .16], [.12, .08, .08])
    D[6, ..., 2] = -.01 * gauss3(Q, [.03, .27, .16], [.12, .08, .08])
    # chin width
    w = gauss3(Q, [.27, .03, .09], [.08, .08, .07]); D[7, ..., 1] = y * .6 * w
    # head width: everything out sideways (the hair and helmet do the same)
    D[8, ..., 1] = y * .05
    # the mouth: corners and the lips round them
    mouth = gauss3(Q, [.31, .068, .245], [.05, .03, .035])
    D[9, ..., 2] = .022 * mouth; D[9, ..., 1] = sg * .012 * mouth; D[9, ..., 0] = -.008 * mouth
    ch = gauss3(Q, [.27, .15, .36], [.06, .06, .05]); D[9, ..., 2] += .012 * ch; D[9, ..., 0] += .006 * ch   # (the cheeks bunch up)
    w = (y > 0); D[10] = D[9] * (w * 1.0)[..., None]; D[10, ..., 2] += .006 * gauss3(Q, [.31, .03, .245], [.04, .03, .03]) * w
    D[11, ..., 2] = -.018 * mouth; D[11, ..., 1] = -sg * .004 * mouth
    brows = gauss3(Q, [.33, .08, .585], [.04, .08, .03]); inner = gauss3(Q, [.335, .04, .575], [.04, .045, .035])
    D[12, ..., 2] = -.016 * inner - .004 * brows; D[12, ..., 1] = -sg * .006 * inner; D[12, ..., 0] = .004 * inner
    up = gauss3(Q, [.31, .11, .6], [.06, .1, .05]); D[13, ..., 2] = .016 * up
    lips = gauss3(P, [.34, 0, .248], [.03, .09, .03]); ul = lips * (z > .2475); ll = lips * (z <= .2475)
    D[14, ..., 2] = -.006 * ul + .006 * ll; D[14, ..., 0] = -.006 * lips
    D[15, ..., 0] = .008 * lips; D[15, ..., 2] = .004 * ul - .004 * ll
    # eyes apart: everything round each eye out sideways (lids, socket), fading by the cheek and the bridge
    ew = smooth01((.085 - np.linalg.norm((Q - EYE) * [1, .9, 1.1], axis=-1)) / .035); D[16, ..., 1] = sg * EYE_DY * ew
    # cheekbones: higher and fuller, out and forward
    cb = gauss3(Q, [.21, .2, .44], [.06, .05, .035]); D[17, ..., 1] = sg * .02 * cb; D[17, ..., 0] = .014 * cb; D[17, ..., 2] = .006 * cb
    # a heavy brow ridge, forward over the eyes
    br = gauss3(Q, [.325, .1, .585], [.04, .12, .022]); D[18, ..., 0] = .018 * br; D[18, ..., 2] = -.004 * br
    # face length: everything under the eyes stretched down (the eyes stay)
    lw = smooth01((.47 - z) / .1); D[19, ..., 2] = -.05 * lw * np.clip((.47 - z) / .47, 0, 1) * 1.6 * smooth01((x + .2) / .15)
    # the nose: a hump on the bridge; the tip turned up; a flat, broad boxer's nose
    hump = gauss3(P, [.37, 0, .465], [.03, .025, .03]); D[20, ..., 0] = .02 * hump
    tipm = gauss3(P, [.385, 0, .39], [.035, .045, .03]); D[21, ..., 2] = .018 * tipm; D[21, ..., 0] = -.005 * tipm
    brg = gauss3(P, [.37, 0, .46], [.04, .03, .07]); D[22, ..., 0] = -.022 * brg; D[22, ..., 1] = y * 1.6 * brg
    # mouth width: the corners out
    mc = gauss3(Q, [.31, .07, .247], [.04, .035, .03]); D[23, ..., 1] = sg * .016 * mc; D[23, ..., 0] = -.004 * mc
    # upper lip length: the mouth and chin lower against the nose
    ml = smooth01((.33 - z) / .05) * smooth01((x - .15) / .1) * smooth01((.16 - np.abs(y)) / .06); D[24, ..., 2] = -.014 * ml
    # forehead slope: the forehead back, most toward the hairline
    fs = smooth01((z - .58) / .12) * smooth01((.8 - z) / .06) * smooth01((x - .15) / .1); D[25, ..., 0] = -.016 * fs   # (below the hairline: the hair keeps its place)
    # gaunt: hollows under the cheekbones
    ga = gauss3(Q, [.25, .19, .32], [.05, .05, .06]); D[26, ..., 0] = -.011 * ga; D[26, ..., 1] = -sg * .02 * ga
    # a cleft in the chin
    cl = gauss3(P, [.31, 0, .085], [.03, .007, .035]); D[27, ..., 0] = -.008 * cl
    return D * front[None, ..., None]

# ------------------------------------------------------------------ the ears
EAR_O = np.array([-.035, .292, .478])      # the root of the left ear
def sd_ear(P):
    """in head units, the left ear (y > 0): a thin plate of cartilage in the x-z plane standing out toward the back,
    the helix rolled round its top and back (not its front, where it joins the head), the antihelix ridge inside it
    forking at the top, the deep bowl of the concha, the soft lobe and the little flap in front (the tragus)"""
    q = P - EAR_O; x, y, z = q[..., 0], q[..., 1], q[..., 2]
    ex = .05 * (1 + .25 * np.clip(z / .12, -1, 1)); ez = .122
    e2 = np.sqrt((x + .01) ** 2 / ex ** 2 + (z - .008) ** 2 / ez ** 2)
    d2 = (e2 - 1) * np.minimum(ex, ez)                                  # the outline in the plate
    yp = .004 + .2 * np.clip(-(x + .005), -.02, .2) + .012 * np.clip(z / .12, 0, 1)   # how far the plate stands out (more toward the back)
    plate = np.maximum(d2, np.abs(y - yp - .003) - .0055)
    front = smooth01((x - .004) / .012) * smooth01((.07 - z) / .03)    # (no rim along the front, where the ear meets the head)
    rr = .0095; rim = np.sqrt((d2 + rr) ** 2 + (y - yp - rr * .9) ** 2) - rr
    rim = rim + front * .03
    d = smin(plate, rim, .006)
    # the antihelix: a ridge inside the rim, up from above the concha, forking under the top of the rim
    yq = yp + .009
    ah = np.minimum(sd_cap(np.stack([x, y - yq, z], -1), [-.012, 0, -.045], [-.026, 0, .03], .0075, .006),
                    sd_cap(np.stack([x, y - yq, z], -1), [-.026, 0, .03], [-.008, 0, .075], .006, .004))
    ah = np.minimum(ah, sd_cap(np.stack([x, y - yq, z], -1), [-.026, 0, .03], [-.036, 0, .074], .0055, .004))
    d = smin(d, ah, .008)
    d = smin(d, sd_ell(q, [-.006, .014, -.102], [.026, .011, .026]), .012)          # the lobe
    d = smax(d, -sd_ell(q, [.006, .028, -.016], [.024, .02, .032]), .008)           # the concha
    d = smin(d, sd_ell(q, [.03, .012, -.024], [.01, .011, .016]), .006)             # the tragus
    d = smin(d, sd_ell(q, [.004, -.008, -.012], [.034, .018, .07]), .016)          # the root, into the head
    return d
def ear_mesh(vox):
    lo = EAR_O + np.array([-.11, -.03, -.17]); hi = EAR_O + np.array([.08, .08, .17])
    xs = np.arange(lo[0], hi[0], vox); ys = np.arange(lo[1], hi[1], vox); zs = np.arange(lo[2], hi[2], vox)
    G = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1)
    vol = sd_ear(G)
    V, F, N, _ = measure.marching_cubes(vol, 0, spacing=(vox, vox, vox)); V = V + lo
    # keep only what's outside the head (the root's inner half is hidden in it)
    keep = sd_face(V) > -.004
    m = keep[F].any(1); F = F[m]
    used = np.unique(F); remap = -np.ones(len(V), int); remap[used] = np.arange(len(used)); V = V[used]; F = remap[F]
    # normals from the field
    e = 1e-3; N = np.stack([sd_ear(V + [e, 0, 0]) - sd_ear(V - [e, 0, 0]), sd_ear(V + [0, e, 0]) - sd_ear(V - [0, e, 0]), sd_ear(V + [0, 0, e]) - sd_ear(V - [0, 0, e])], 1)
    N = nrm(N); return V, F, N

# ------------------------------------------------------------------ ambient occlusion from the field
def ao_of(f, V, N):
    ao = np.zeros(len(V))
    for h, w in ((.012, 1), (.03, .7), (.06, .45), (.1, .25)):
        d = f(V + N * h); ao += w * np.clip(h - d, 0, None) / h
    return np.clip(1 - .38 * ao, .56, 1)   # (deep enough that the eyes sit in the shade of the brow: flat light is what makes a face a mask)

# ------------------------------------------------------------------ painting
SKIN = np.array((242, 199, 155), np.float32)   # (the lightest tone: the game tints it to each player's)
def vnoise(w, h, scale, seed):
    rng = np.random.RandomState(seed); g = rng.rand(max(2, h // scale + 2), max(2, w // scale + 2)).astype(np.float32)
    return np.asarray(Image.fromarray((g * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) / 255
class Canvas:
    def __init__(s, P, N, w, h): s.P, s.N = P, N; s.a = np.zeros((h, w, 3), np.float32); s.a[:] = SKIN; s.al = np.zeros((h, w), np.float32); s.w, s.h = w, h
    def mix(s, k, col):
        k = np.clip(k, 0, 1)[..., None]; s.a[:] = s.a + (np.asarray(col, np.float32) - s.a) * k
    def g(s, c, r, sym_=True):
        P = sym(s.P) if sym_ else s.P; return gauss3(P, c, r)
def seg_d(P, a, b):
    a = np.asarray(a, float); b = np.asarray(b, float); ba = b - a; t = np.clip(((P - a) @ ba) / (ba @ ba), 0, 1); return np.linalg.norm(P - (a + t[..., None] * ba), axis=-1)

FACES = [dict(brow=1.0, bz=0, stub=.55, age=0, grey=0),
         dict(brow=1.45, bz=-.006, stub=.85, age=.35, grey=0),
         dict(brow=.75, bz=.005, stub=0, age=0, grey=0),
         dict(brow=1.15, bz=0, stub=.4, age=.15, grey=0),
         dict(brow=1.3, bz=-.004, stub=.7, age=1.0, grey=.55),
         dict(brow=1.1, bz=0, stub=.35, age=.2, grey=0),
         dict(brow=1.2, bz=-.003, stub=.2, age=.25, grey=0),
         dict(brow=1.0, bz=.003, stub=.15, age=0, grey=0),
         dict(brow=.85, bz=.004, stub=0, age=0, grey=0)]
# (the game's own tables: nose and lip size by face, brow styles)
FACE_NOSE = [1, 1.12, .94, 1, 1.08, 1, 1, 1, 1]; FACE_LIP = [1, 1.1, .95, 1, .92, 1, .95, 1.05, .98]
BROWS = [(.017, .009, .004, 1, 0, 0), (.014, .006, .016, 1, .004, 0), (.009, .004, .009, 1, .003, 0), (.025, .015, .006, 1.05, -.002, 1),
         (.016, .007, .012, 1, .002, .2), (.024, .013, .002, 1.08, -.008, .6), (.012, .008, .008, .72, 0, 0)]
IRIS = ["#6b4426", "#3a2416", "#7d6436", "#4f7448", "#4a74a2", "#74808a", "#9a6a2a"]

def surface_at(TUg, TVg, Pg, Ng, w, h, box=(0, 0, 1, 1)):
    """the surface point and normal under each pixel of a picture covering (u0, v0, u1, v1) of the head's grid"""
    u0, v0, u1, v1 = box
    # the grid with its seam column repeated (u = 1)
    Pw = np.concatenate([Pg, Pg[:, :1]], 1); Nw = np.concatenate([Ng, Ng[:, :1]], 1)
    gu = (u0 + (np.arange(w) + .5) / w * (u1 - u0)) * NT; gv = (v0 + (np.arange(h) + .5) / h * (v1 - v0)) * (NP - 1)
    GU, GV = np.meshgrid(gu, gv)
    import cv2
    P = np.stack([cv2.remap(Pw[..., k].astype(np.float32), GU.astype(np.float32), GV.astype(np.float32), cv2.INTER_CUBIC) for k in range(3)], -1)
    N = np.stack([cv2.remap(Nw[..., k].astype(np.float32), GU.astype(np.float32), GV.astype(np.float32), cv2.INTER_LINEAR) for k in range(3)], -1)
    return P, nrm(N)

def paint_skin(P, N, ao, Hp=None, LM=None):
    """P: the point under each pixel where the hand-sculpted face's features are; Hp, LM (BaseHuman): the same points
    on his own face, and his features - his lips, nostrils and the creases round them are painted on those"""
    h, w = P.shape[:2]; c = Canvas(P, N, w, h); Q = sym(P); x, y, z = P[..., 0], P[..., 1], P[..., 2]
    RED = (232, 118, 100); SH = (172, 104, 82); LT = (255, 228, 204)
    hum = Hp is not None
    # the warm and cool of real skin (blood under it everywhere, more in the cheeks, nose, ears, lips)
    c.mix(np.full(c.a.shape[:2], .07), RED)
    c.mix(c.g([.27, .16, .36], [.08, .08, .08]) * .09, RED)             # cheeks
    c.mix(c.g([.37, .0, .4], [.04, .05, .05]) * .2, RED)               # the nose
    c.mix(c.g([.35, .03, .372], [.02, .02, .02]) * .25, RED)           # its wings
    c.mix(c.g([-.03, .32, .48], [.08, .06, .14]) * .25, RED)           # the ears
    c.mix(c.g([.2, .2, .62], [.1, .06, .08]) * .07, (168, 150, 150))   # temples, a little cool
    c.mix(c.g([.3, .1, .2], [.08, .08, .06]) * .05, (150, 140, 150))   # round the mouth: the faint blue of a shave
    # small creases the mesh is too coarse for (its own shading does the rest)
    if not hum: c.mix(np.exp(-(seg_d(Q, [.352, .055, .372], [.332, .09, .255]) / .006) ** 2) * .22, SH)   # nose to mouth
    if not hum: c.mix(c.g([.37, .0, .355], [.03, .05, .012]) * .3, SH)             # under the nose
    if not hum: c.mix(np.exp(-(np.abs(y) / .006) ** 2) * c.g([.34, 0, .31], [.04, .04, .03]) * .14, SH)  # the philtrum's groove
    if not hum: c.mix(np.exp(-((z - .2) / .008) ** 2) * c.g([.33, 0, .2], [.05, .05, .05]) * .2, SH)     # under the lower lip
    c.mix(c.g([.315, .12, .538], [.03, .05, .007]) * .2, SH); c.mix(c.g([.3, .12, .53], [.04, .07, .03]) * .14, SH)   # (the lid crease, the shade of the brow)          # the crease of the upper lid
    c.mix(c.g([.31, .125, .465], [.03, .045, .012]) * .04, (150, 112, 118))   # under the eyes
    c.mix(c.g([.32, .066, .505], [.015, .012, .02]) * .12, SH)         # the inner corner of the eye, by the bridge
    c.mix(smooth01((.06 - z) / .06) * smooth01((.3 - x) / .2) * .3, SH)   # under the chin
    c.mix(c.g([.39, 0, .45], [.02, .012, .06]) * .18, LT); c.mix(c.g([.4, 0, .395], [.02, .015, .015]) * .3, LT)   # the bridge and tip of the nose
    c.mix(c.g([.33, 0, .72], [.05, .12, .08]) * .1, LT); c.mix(c.g([.31, 0, .09], [.04, .05, .03]) * .14, LT)       # forehead, chin
    c.mix(c.g([.26, .2, .455], [.04, .05, .02]) * .14, LT)            # the cheekbones catch the light
    # the nostrils
    if not hum: nos = c.g([.353, .026, .355], [.014, .011, .006]); c.mix(nos * .85, (70, 34, 30))
    # the lips: upper a little darker, lower fuller and lit; the corners, the line between
    if hum: paint_lips_human(c, Hp, LM); yy = None
    else: yy = np.clip(1 - (y / .078) ** 2, 0, 1); front = smooth01((x - .29) / .02)
    if yy is not None:
        ut = .2475 + .021 * yy ** .55 * (1 - .25 * np.exp(-(y / .012) ** 2)) + .002 * np.exp(-((np.abs(y) - .014) / .006) ** 2)   # the upper lip's edge: the cupid's bow
        lb = .2475 - .026 * np.clip(1 - (y / .066) ** 2, 0, 1) ** .7
        ul = smooth01((ut - z) / .0025) * smooth01((z - .2475 + .001) / .002) * front
        ll = smooth01((z - lb) / .003) * smooth01((.2475 + .001 - z) / .002) * front
        c.mix(ul * .45, SKIN * np.array([.8, .6, .58])); c.mix(ll * .42, SKIN * np.array([.88, .68, .64]))
        c.mix(ll * c.g([.35, 0, .23], [.02, .03, .01]) * .3, SKIN * np.array([.96, .74, .72]))
        c.mix(np.exp(-((z - .2475) / .0025) ** 2) * c.g([.34, 0, .2475], [.05, .075, .02], False) * .75, SKIN * np.array([.36, .2, .19]))
    # the eyes read from a distance: the upper lid and its lash line darker, the socket in shade (as a photo of a face has them)
    c.mix(np.exp(-((eb_ := np.linalg.norm(Q - EYE, axis=-1)) - LR) ** 2 / .008 ** 2) * smooth01((Q[..., 2] - EYE[2] - .004) / .008) * smooth01((Q[..., 0] - EYE[0] - .015) / .02) * .45, (110, 70, 58))
    c.mix(c.g([.3, .125, .515], [.035, .07, .04]) * .16, (150, 100, 85))
    # the lids' edges where they meet the eye (the game rolls the open lid in; this is the skin round it)
    eb = np.linalg.norm(Q - EYE, axis=-1); lid = np.exp(-((eb - LR) / .006) ** 2) * smooth01((Q[..., 0] - EYE[0] - .02) / .02)
    c.mix(lid * .1, (200, 150, 140))
    # pores and blotches, the shade of the field's own creases
    c.a += (vnoise(w, h, 3, 71)[..., None] - .5) * 4 + (vnoise(w, h, 24, 72)[..., None] - .5) * 5
    return np.clip(c.a, 0, 255)

def lips_mask_human(Hp, L, pad=.006):
    """where his lips are (0..1), on his own shape: beards and moustaches keep off them"""
    x, y, z = Hp[..., 0], Hp[..., 1], Hp[..., 2]; ay = np.abs(y); cy = L['corner'][1]; t = np.clip(ay / cy, 0, 1.2)
    zm = L['st'][2] + (L['corner'][2] - L['st'][2]) * np.clip(t, 0, 1) ** 2
    hu = (L['ub'][2] - L['st'][2]) * (1 - .82 * t ** 2.2) + pad; hl = (L['st'][2] - L['lb'][2]) * np.clip(1 - t ** 2.4, 0, 1) ** .7 + pad
    fr = smooth01((x - (L['st'][0] - .08)) / .03) * smooth01((1.1 - t) / .08)
    return smooth01((zm + hu - z) / .006) * smooth01((z - (zm - hl)) / .006) * fr

def paint_lips_human(c, Hp, L):
    """BaseHuman's lips, nostrils and the creases by them, painted on his own shape from his features"""
    SH = (172, 104, 82); x, y, z = Hp[..., 0], Hp[..., 1], Hp[..., 2]; ay = np.abs(y)
    cy = L['corner'][1]; t = np.clip(ay / cy, 0, 1.2)
    zm = L['st'][2] + (L['corner'][2] - L['st'][2]) * np.clip(t, 0, 1) ** 2   # the line between them
    hu = (L['ub'][2] - L['st'][2]) * (1 - .82 * t ** 2.2) * (1 - .18 * np.exp(-(ay / .016) ** 2)) + .003 * np.exp(-((ay - .02) / .01) ** 2)   # the upper lip's height (the cupid's bow)
    hl = (L['st'][2] - L['lb'][2]) * np.clip(1 - t ** 2.4, 0, 1) ** .7
    fr = smooth01((x - (L['st'][0] - .08)) / .03) * smooth01((1.04 - t) / .06)
    ul = smooth01((zm + hu - z) / .004) * smooth01((z - zm + .002) / .003) * fr
    ll = smooth01((z - (zm - hl)) / .005) * smooth01((zm + .002 - z) / .003) * fr
    c.mix(ul * .5, SKIN * np.array([.78, .58, .56])); c.mix(ll * .46, SKIN * np.array([.86, .66, .63]))
    c.mix(ll * np.exp(-(((z - (zm - hl * .45)) / (hl * .35 + 1e-3)) ** 2 + (ay / .05) ** 2)) * .25, SKIN * np.array([.97, .76, .74]))   # (the lower lip catches the light)
    c.mix(np.exp(-((z - zm) / .0035) ** 2) * smooth01((1.08 - t) / .1) * fr * .7, SKIN * np.array([.36, .2, .19]))                   # the line between them
    c.mix(np.exp(-((z - (zm - hl - .012)) / .01) ** 2) * smooth01((.9 - t) / .2) * fr * .18, SH)                                    # the shade under the lower lip
    # the nostrils: under the tip, either side of the middle, facing down
    nb = np.array([L['tip'][0] - .045, (L['alar'][1]) * .5, L['sn'][2] + .018])
    k = np.exp(-(((x - nb[0]) / .022) ** 2 + ((ay - nb[1]) / .016) ** 2 + ((z - nb[2]) / .009) ** 2)); c.mix(k * .8, (70, 34, 30))
    c.mix(np.exp(-(((x - L['sn'][0]) / .03) ** 2 + (ay / .05) ** 2 + ((z - L['sn'][2] - .008) / .012) ** 2)) * .22, SH)               # under the nose
    # the folds from the wings of the nose to the corners of the mouth
    a = np.array([L['alar'][0] - .01, L['alar'][1] + .008, L['alar'][2] - .01]); b = np.array([L['corner'][0] - .02, L['corner'][1] + .02, L['corner'][2] - .02])
    c.mix(np.exp(-(seg_d(np.stack([x, ay, z], -1), a, b) / .008) ** 2) * .18, SH)

def paint_hair(P, face, seed, clear=None):
    """a face's stubble and beard (white, its alpha the hair: the game tints it with his hair colour); clear: where
    it must not grow (his lips, found on his own face)"""
    h, w = P.shape[:2]; Q = sym(P); x, y, z = P[..., 0], P[..., 1], P[..., 2]; F = FACES[face]
    al = np.zeros((h, w), np.float32); th = np.degrees(np.arctan2(np.abs(y), x - .0))
    strand = vnoise(w, h * 3, 1, seed)[::3] * .5 + vnoise(w, h, 2, seed + 1) * .5
    lipz = np.exp(-((z - .248) / .03) ** 2) * np.exp(-(y / .085) ** 2) * smooth01((x - .28) / .03)
    beardline = np.minimum(np.where(th < 22, .31, .31 + (th - 22) / 60 * .2), .5)   # rises toward the ears, the sideburns to halfway up them
    under = smooth01((beardline - z) / .05) * smooth01((97 - th) / 16) * smooth01((z + .03) / .05) * smooth01((x + .12) / .08)   # (soft edges: a shave fades out)
    if F['stub'] > 0:
        dots = (np.random.RandomState(seed + 7).rand(h, w) < .35).astype(np.float32)
        dots = np.asarray(Image.fromarray((dots * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6)), np.float32) / 255
        neck = smooth01((z - .02) / .06) * smooth01((x + .02) / .1)
        al = np.maximum(al, under * neck * (1 - lipz) * F['stub'] * (.06 + .2 * dots))
    full = None
    if face == 3:     # a full beard and moustache, the lips clear
        edge = (vnoise(w, h, 10, seed + 2) - .5) * .012
        back = 84 + 14 * smooth01((.42 - z) / .25) + (vnoise(w, h, 10, seed + 6) - .5) * 4   # (its back edge: from the sideburn down behind the jaw)
        bd = smooth01((beardline + .012 + edge - z) / .035) * smooth01((back - th) / 12) * smooth01((x + .1) / .06) * smooth01((z + .01) / .05)
        mo = gauss3(P, [.35, 0, .292], [.04, .075, .022])
        full = np.clip(np.maximum(bd, mo * 1.2) - lipz * 1.4, 0, 1)
    if face == 5:     # moustache and goatee: a full moustache from under the nose to the lip, a rounded beard on the chin
        Qs = sym(P); ay = np.abs(y); fr = smooth01((x - .22) / .04); en = (vnoise(w, h, 3, seed + 3) - .5) * .012   # (ragged hair-tip edges)
        lips = smooth01((z - .224) / .006) * smooth01((.268 - z) / .005) * smooth01((.07 - ay) / .008)   # (the lips themselves stay clear)
        top = .338 - .05 * (ay / .085) ** 2; bot = .264 - .016 * (ay / .085) ** 2
        mo = smooth01((z - bot + en) / .008) * smooth01((top - z + en) / .012) * smooth01((.088 - ay + en) / .014)
        wz = .034 + .016 * smooth01((z - .08) / .12)
        e = (np.abs(y) / wz) ** 2.4 + (np.abs(z - .135) / .085) ** 2.4
        gt = smooth01((1 - e + en * 12) / .25) * smooth01((.222 - z + en) / .01)
        sides = smooth01((.006 - seg_d(Qs, [.334, .07, .265], [.312, .052, .2]) + en) / .008) * .7
        full = np.maximum.reduce([mo, gt, sides]) * fr * (1 - lips)
    if face == 6:     # the playoff moustache, down past the corners of the mouth
        mo = gauss3(P, [.35, 0, .288], [.04, .07, .02])
        for sg in (-1, 1): mo = np.maximum(mo, np.exp(-(seg_d(P, [.338, sg * .066, .28], [.326, sg * .074, .225]) / .012) ** 2))
        full = np.clip(mo * 1.3 - lipz * 1.6 + (vnoise(w, h, 5, seed + 4) - .5) * .3 - .1, 0, 1)
    if face == 7:     # a chinstrap along the jaw, ear to ear
        jl = np.where(th < 30, .045 + th / 30 * .03, .075 + (th - 30) / 60 * .3)
        full = smooth01(1 - np.abs(z - jl - .012) / .045) * smooth01((93 - th) / 6) * smooth01((x + .1) / .06)
        full = np.clip(full + (vnoise(w, h, 5, seed + 5) - .5) * .3 - .15, 0, 1) * 1.2
    if full is not None:
        full = np.clip(full, 0, 1); full = full * (.85 + .15 * smooth01(full / .5)); al = np.maximum(al, full * (.78 + .22 * strand))
    if clear is not None: al = al * (1 - np.clip(clear, 0, 1))
    lum = 175 + 80 * strand; img = np.stack([lum, lum, lum, np.clip(al, 0, 1) * 255], -1)
    return np.clip(img, 0, 255)

def paint_marks(P, face, seed):
    """a face's freckles, scar and lines of age: colours as on the lightest skin, the game tints them with his"""
    h, w = P.shape[:2]; Q = sym(P); x, y, z = P[..., 0], P[..., 1], P[..., 2]; F = FACES[face]
    rgb = np.zeros((h, w, 3), np.float32); rgb[:] = SKIN; al = np.zeros((h, w), np.float32)
    def put(k, col):
        nonlocal al; k = np.clip(k, 0, 1); rgb[:] = rgb + (np.asarray(col, np.float32) - rgb) * (k / np.maximum(k + al * (1 - k), 1e-6))[..., None]; al = al + k * (1 - al)
    if F['age'] > 0:
        A = F['age']
        for k, zz in enumerate((.665, .7, .74)):   # across the forehead
            put(np.exp(-((z - zz - .004 * np.sin(y * 20)) / .0035) ** 2) * smooth01((.14 - np.abs(y) + k * .01) / .05) * smooth01((x - .25) / .04) * .32 * A, (150, 94, 74))
        for sg in (1,):
            for k in range(3):                      # crow's feet
                a = np.array([.27, .2, .5 + (k - 1) * .01]); b = np.array([.22, .25, .5 + (k - 1) * .03])
                put(np.exp(-(seg_d(Q, a, b) / .0028) ** 2) * .34 * A, (150, 94, 74))
            put(np.exp(-(seg_d(Q, [.345, .012, .555], [.342, .016, .6]) / .0025) ** 2) * .3 * A, (140, 86, 68))   # between the brows
        put(np.exp(-(seg_d(Q, [.352, .055, .372], [.332, .09, .255]) / .005) ** 2) * .25 * A, (140, 86, 68))       # deeper folds
    if face == 8:     # freckles over the nose and cheeks
        fr = (np.random.RandomState(seed).rand(h, w) < .012).astype(np.float32)
        fr = np.asarray(Image.fromarray((fr * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.3)), np.float32) / 255 * 7
        area = np.maximum(gauss3(Q, [.33, .09, .42], [.06, .12, .07]), gauss3(P, [.37, 0, .45], [.04, .03, .07]))
        put(np.clip(fr, 0, 1) * area * .7, (168, 98, 66))
    if face == 1:     # an old scar, down through his left brow
        a = np.array([.315, .145, .64]); b = np.array([.322, .118, .545])
        d = seg_d(P, a, b); put(np.exp(-(d / .004) ** 2) * .8, (236, 190, 172)); put(np.exp(-((d - .005) / .0018) ** 2) * .35, (160, 100, 84))
    return np.clip(np.concatenate([rgb, al[..., None] * 255], -1), 0, 255)

def paint_brow(P, style, seed):
    """one brow style (white hairs, its alpha the brow: the game tints it), over the brow box"""
    h, w = P.shape[:2]; x, y, z = P[..., 0], P[..., 1], P[..., 2]
    t0, t1, arch, length, dz, rag = BROWS[style]
    al = np.zeros((h, w), np.float32)
    ay = np.abs(y); L = .19 * length; t = np.clip((ay - .03) / L, -.2, 1.2)          # 0 at the inner end, 1 at the tail
    if style == 4: ar = arch * np.where(t < .62, t / .62, 1 - (t - .62) / .38 * .8)
    else: ar = arch * np.sin(np.clip(t * 1.05, 0, 1) * math.pi * .92)
    zc = .585 + dz + ar - .01 * t * t                                                  # its middle line: rising to the arch, dropping a little to the tail
    wd = (t0 + (t1 - t0) * np.clip(t, 0, 1)) * .8
    taper = np.where(t > .8, 1 - (t - .8) / .2 * .55, 1) * (.55 + .45 * smooth01((t + .04) / .16))   # (the head rounded, the tail fine)
    rg = (vnoise(w, h, 4, seed) - .5) * rag * .006
    inside = smooth01((wd * taper + rg - np.abs(z - zc)) / .008) * smooth01((t + .06) / .07)   # (soft edges: hair thins out at a brow's edge) * smooth01((t + .05) / .06) * smooth01((1.05 - t) / .06) * smooth01((x - .2) / .05)
    hairs = vnoise(w * 1, h * 1, 1, seed + 3); fine = (np.random.RandomState(seed).rand(h, w) < .55).astype(np.float32)
    fine = np.asarray(Image.fromarray((fine * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.5)), np.float32) / 255
    streak = np.asarray(Image.fromarray((np.random.RandomState(seed + 9).rand(h, max(8, w // 7)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), np.float32) / 255   # (hairs: streaks along the brow)
    al = inside * (.35 + .3 * fine + .35 * streak)
    lum = 160 + 95 * hairs; img = np.stack([lum, lum, lum, np.clip(al, 0, 1) * 255], -1)
    return np.clip(img, 0, 255)

def paint_iris(col, n=128, seed=0):
    """an eyeball's front: white, the iris in its colour with fibres and a dark ring, the pupil, a catch-light"""
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32); u = (xx + .5) / n * 2 - 1; v = (yy + .5) / n * 2 - 1   # -1..1 across the ball's front
    r = np.sqrt(u * u + v * v); ang = np.arctan2(v, u)
    img = np.zeros((n, n, 3), np.float32); img[:] = (214, 205, 194)   # (the white of a real eye is never white: it's in the lid's shade)
    img -= (np.clip(r - .55, 0, 1) * 60)[..., None] * np.array([.2, .6, .6])        # the white: pinker and darker toward the corners
    ir, pr = .5, .2
    c = np.array([int(col[i:i + 2], 16) for i in (1, 3, 5)], np.float32)
    fib = .75 + .5 * (np.sin(ang * 23 + np.sin(ang * 7) * 2) * .5 + .5) * np.clip((r - pr) / (ir - pr), 0, 1)
    ic = c[None, None] * (fib[..., None] * (1 - .55 * np.clip((r - .8 * ir) / (.2 * ir), 0, 1))[..., None]) * 1.25
    ic = ic + (c * .5 + 60)[None, None] * np.exp(-((r - .3) / .06) ** 2)[..., None] * .35     # the lighter ring round the pupil
    m = smooth01((ir - r) / .02)[..., None]; img = img * (1 - m) + ic * m
    m = smooth01((pr - r) / .015)[..., None]; img = img * (1 - m) + np.array([8, 7, 7]) * m
    hl = np.exp(-(((u + .16) / .07) ** 2 + ((v + .16) / .06) ** 2)); img = img + (255 - img) * hl[..., None] * .95
    return np.clip(np.concatenate([img, np.full((n, n, 1), 255)], -1), 0, 255)

# ------------------------------------------------------------------ the textures' layout (the game reads it from head.bin)
SKIN_W, SKIN_H = 1536, 1024        # head_skin.png: the head (1024 x 1024) | ears (512 x 512) | irises (4 x 2 of 128)
OVER_W, OVER_H = 2048, 2048        # head_over.png: 9 beards and 9 marks (512 x 384 each, 4 to a row) | 7 brows (512 x 128)
HAIR_BOX = None   # set below, once the warps exist        # the part of the head the beards and marks cover (grid u, v)
def brow_box():
    return (tu_of(-math.radians(48)), tv_of(math.radians(9)), tu_of(math.radians(48)), tv_of(math.radians(32)))
HAIR_BOX = (float(tu_of(-math.radians(100))), float(tv_of(math.radians(-88))), float(tu_of(math.radians(100))), float(tv_of(math.radians(48))))
def over_cell(k):        # k 0..17: beards 0-8, marks 9-17
    return ((k % 4) * 512, (k // 4) * 384, 512, 384)
def brow_cell(k):
    if k < 4: return (k * 512, 1920, 512, 128)
    return (1536, 1536 + (k - 4) * 128, 512, 128)

# ------------------------------------------------------------------ the skater's helmet (a modern shell over the game's own helmet profile)
HK = np.array([[.36, -.07, .375, .35, 2.3], [.5, -.045, .4, .362, 2.3], [.63, -.02, .417, .368, 2.3], [.69, -.005, .434, .376, 2.4], [.76, -.02, .42, .368, 2.3],
               [.88, -.035, .375, .335, 2.2], [.98, -.04, .27, .24, 2.1], [1.06, -.04, .11, .09, 2]])
_HZ = np.linspace(.36, 1.06, 701); _HPROF = np.stack([PchipInterpolator(HK[:, 0], HK[:, k])(_HZ) for k in range(1, 5)], 1)
def sd_helm_outer(P):
    z = P[..., 2]; zc = np.clip(z, .36, 1.06); i = (zc - .36) / .7 * 700
    cx, a, b, n = [np.interp(i, np.arange(701), _HPROF[:, k]) for k in range(4)]
    r = (np.abs((P[..., 0] - cx) / a) ** n + np.abs(P[..., 1] / b) ** n) ** (1 / n)
    return np.maximum((r - 1) * np.minimum(a, b) * .92, z - 1.09)
def sd_rrect(x, y, cx, cy, hx, hy, r):         # a rounded rectangle in the plane (a vent's outline from above)
    qx = np.abs(x - cx) - (hx - r); qy = np.abs(y - cy) - (hy - r)
    return np.sqrt(np.maximum(qx, 0) ** 2 + np.maximum(qy, 0) ** 2) + np.minimum(np.maximum(qx, qy), 0) - r
def sd_helmet(P):
    """a modern two-piece shell (as the NHL's Bauer and CCM lids): flatter over the crown, its brim jutting over the
    visor, raised ribs along the top with slotted vents between them, the seam between the front and back halves down
    each side, long and low at the back with a ledge over the neck and the adjuster in it, open for the face above the
    brows, over the ears a black ear cover; a little under an inch thick"""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]; th = np.degrees(np.arctan2(np.abs(y), x)); ay = np.abs(y)
    Q = P.copy(); Q[..., 0] = x * .97 + .01 * smooth01((.75 - z) / .3)
    out = np.maximum(sd_helm_outer(Q), z - .9)                                           # the sides, then the crown: a broad, low dome
    out = smin(out, sd_ell(P, [-.035, 0, .84], [.39, .35, .225]), .03)
    top = smooth01((z - .8) / .12)
    out = out - .013 * np.exp(-((ay - .118) / .022) ** 2) * top * smooth01((x + .36) / .1) # the ribs along the top
    out = out - .009 * np.exp(-(y / .018) ** 2) * top                                       # (and down its middle)
    front = smooth01((64 - th) / 12)
    out = out - .02 * np.exp(-((z - .695) / .03) ** 2) * front                              # the brim over his brows
    out = smin(out, sd_ell(P, [-.405, 0, .5], [.07, .2, .07]), .035)                      # the ledge over his neck, the adjuster in it
    d = np.maximum(out, -(out + .032))                                                     # (a shell)
    d = smax(d, np.minimum(.655 - z, (64 - th) * .004), .01)                              # the face opening, above the brows
    d = np.maximum(d, .37 - z + .06 * smooth01((th - 120) / 40))                          # (its lower edge: over the ears, up at the back)
    seam = np.abs(x + .045 + .07 * (z - .6)) - .014                                        # the seam between the halves, down each side
    d = smax(d, -np.maximum(np.maximum(seam, -(out + .012)), np.maximum(.52 - z, z - .9)), .012)
    vents = np.minimum.reduce([sd_rrect(x, y, cx, cy, .07, .021, .02) for cx, cy in ((.15, 0), (.15, .062), (.15, -.062), (-.13, .06), (-.13, -.06), (.01, .18), (.01, -.18))])
    d = smax(d, -np.maximum(vents, .8 - z), .008)                                          # the vents: slots through the top (the liner dark in them)
    return d
def sd_earcover(P):
    """the black ear cover over each ear (a rounded plate, its vent holes), the chin strap from it down under the jaw"""
    Q = sym(P); x, y, z = Q[..., 0], Q[..., 1], Q[..., 2]
    plate = sd_ell(Q, [-.02, .375, .45], [.105, .035, .115])
    plate = smax(plate, -sd_ell(Q, [-.02, .415, .45], [.06, .02, .07]), .01)            # (its dish)
    strap = np.minimum(np.minimum(sd_cap(Q, [-.02, .36, .36], [.13, .31, .1], .011), sd_cap(Q, [.13, .31, .1], [.27, .15, -.015], .011)), sd_cap(Q, [.27, .15, -.015], [.3, 0, -.03], .011))
    return np.minimum(plate, strap)
def helmet_mesh(vox):
    lo = np.array([-.55, -.48, -.08]); hi = np.array([.55, .48, 1.15])   # (down to the chin strap)
    xs, ys, zs = [np.arange(lo[i], hi[i], vox) for i in range(3)]
    G = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1)
    allf = lambda Q: np.minimum(sd_helmet(Q), sd_earcover(Q))
    V, F, _, _ = measure.marching_cubes(allf(G), 0, spacing=(vox, vox, vox)); V = V + lo
    e = 1e-3; N = nrm(np.stack([allf(V + [e, 0, 0]) - allf(V - [e, 0, 0]), allf(V + [0, e, 0]) - allf(V - [0, e, 0]), allf(V + [0, 0, e]) - allf(V - [0, 0, e])], 1))
    cen = V[F].mean(1); out = sd_helm_outer(cen)
    mat = np.zeros(len(F), np.uint8); mat[out < -.012] = 1                                                      # 1 the inside (the dark liner), and the vents' and the seam's depths
    mat[sd_earcover(cen) < sd_helmet(cen)] = 2                                                                   # 2 the black ear covers, the chin strap
    ao = np.clip(1 - .5 * np.clip(.03 - allf(V + N * .03), 0, None) / .03, .55, 1)
    return V, N, F, mat, ao

# the hand-sculpted face's features (where its painting and its dials expect them): BaseHuman's are warped onto these
LAYOUT = dict(tip=[.417, 0, .39], ul=[.358, 0, .258], ll=[.352, 0, .233], ub=[.352, 0, .2685], lb=[.345, 0, .2215], chin=[.32, 0, .085], st=[.344, 0, .2475], sn=[.345, 0, .335], nasion=[.36, 0, .525],
              glab=[.371, 0, .565], corner=[.31, .07, .2475], st1=[.345, .0233, .2475], st2=[.336, .0467, .2475], alar=[.373, .055, .37], brow=[.339, .11, .585], brow_in=[.35, .05, .58], brow_out=[.31, .17, .582], eye=list(EYE))
def grid_normals(P):
    a = np.roll(P, -1, 1) - np.roll(P, 1, 1); b = np.concatenate([P[1:2] - P[0:1], P[2:] - P[:-2], P[-1:] - P[-2:-1]], 0)
    n = np.cross(a, b); n = nrm(n + 1e-12); out = np.sign((n * (P - C0)).sum(-1, keepdims=True)); return n * np.where(out == 0, 1, out)

def build(outdir):
    t0 = time.time()
    hum = None
    if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'basehuman.npz')) and not os.environ.get('CHL_SCULPTED_HEAD'):
        import human_head
        hum = human_head.Head(lambda z: np.interp(np.clip(z, 0, 1) * 1024, np.arange(1025), _PROF[:, 0] - _PROF[:, 1]))
    if hum is None:
        TU, TV, D, R = grid()
        P = C0 + D * R[..., None]
        # normals from the field (the game recomputes its own from the posed grid; these are for painting and AO)
        e = 1e-3; f = lambda Q: sd_head(Q)
        Ng = nrm(np.stack([f(P + [e, 0, 0]) - f(P - [e, 0, 0]), f(P + [0, e, 0]) - f(P - [0, e, 0]), f(P + [0, 0, e]) - f(P - [0, 0, e])], -1))
        AO = ao_of(lambda Q: np.minimum(sd_head(Q), sd_ear(sym(Q))), P.reshape(-1, 3), Ng.reshape(-1, 3)).reshape(NP, NT)
        eye_c, er, lr, hr, ear_o = EYE, ER, LR, HR, EAR_O; warp = lambda X: X
        EV, EF, EN = ear_mesh(.0028); EAO = ao_of(lambda Q: np.minimum(sd_head(Q), sd_ear(Q)), EV, EN)
        EV1, EF1, EN1 = ear_mesh(.006); EAO1 = ao_of(lambda Q: np.minimum(sd_head(Q), sd_ear(Q)), EV1, EN1)
    else:
        # BaseHuman's head: the rays find his skin; his lids closed over his eyes (the game opens them); his own ears
        eye_c = hum.EYE.copy(); eye_c[1] = abs(eye_c[1]); er = hum.ER; lr = er + .008; hr = er - .006
        def shell(D):
            out = np.full(len(D), -1.0)
            for sg in (1, -1):
                E = eye_c * [1, sg, 1]; oc = C0 - E; b = D @ oc; c = oc @ oc - lr * lr; disc = b * b - c
                out = np.maximum(out, np.where(disc > 0, -b + np.sqrt(np.maximum(disc, 0)), -1.0))
            return out
        tu = np.arange(NT) / NT; tv = np.linspace(0, 1, NP); TV, TU = np.meshgrid(tv, tu, indexing='ij'); D = ray_dirs(TU, TV)
        R = hum.radius(C0, D, shell, tu_of, tv_of, NT, NP); P = C0 + D * R[..., None]
        Ng = grid_normals(P)
        def f(Q):
            Q = np.asarray(Q); d = hum.sdf(Q)
            for sg in (1, -1): d = np.minimum(d, np.linalg.norm(Q - eye_c * [1, sg, 1], axis=-1) - lr)
            return d
        AO = ao_of(f, P.reshape(-1, 3), Ng.reshape(-1, 3)).reshape(NP, NT)
        (EV, EF, EN), (EV1, EF1, EN1) = hum.ears(.006 if hum.kind == 'basehuman' else .0035), hum.ears(.013 if hum.kind == 'basehuman' else .009)
        # the cranium behind his ears and his neck: the game's own (the hair, helmets and the goalie's mask are made
        # for it), blended in round the back; his face, sides and ears as they are
        TUo, TVo, Do, Ro = grid(); th = np.abs(np.arctan2(D[..., 1], D[..., 0])); ph = np.arcsin(np.clip(D[..., 2], -1, 1))
        wb = np.maximum(_sm(th, np.radians(105), np.radians(140)), _sm(th, np.radians(55), np.radians(95)) * _sm(-ph, .15, .45))
        wb = np.maximum(wb, _sm(ph, np.radians(62), np.radians(80)) * _sm(th, np.radians(60), np.radians(100)))
        wb = np.maximum(wb, _sm(ph, np.radians(76), np.radians(86)))   # (the crown all the game's: every column meets at its top - no pinch)
        R = R * (1 - wb) + Ro * wb; P = C0 + D * R[..., None]; Ng = grid_normals(P)
        # ambient occlusion from the surface itself (his skin, the blended cranium, his ears)
        from scipy.spatial import cKDTree as _KD
        def surf_sdf(SP, SN):
            st_ = _KD(SP)
            def f(Q):
                Q = np.asarray(Q, float); sh = Q.shape[:-1]; Q = Q.reshape(-1, 3); d, i = st_.query(Q, k=8)
                pl = np.einsum('nkj,nkj->nk', Q[:, None, :] - SP[i], SN[i]); h = np.maximum(d[:, -1:], .01); w = np.exp(-(d / h) ** 2 * 2); w /= w.sum(1, keepdims=True)
                out = (pl * w).sum(1)
                for sg in (1, -1): out = np.minimum(out, np.linalg.norm(Q - eye_c * [1, sg, 1], axis=-1) - lr)
                return out.reshape(sh)
            return f
        f = surf_sdf(np.concatenate([P.reshape(-1, 3), EV, EV * [1, -1, 1]]), np.concatenate([Ng.reshape(-1, 3), EN, EN * [1, -1, 1]]))
        fh = surf_sdf(P.reshape(-1, 3), Ng.reshape(-1, 3))     # (the head's own shade without the ears': their shadow on it was a dark smudge)
        AO = ao_of(fh, P.reshape(-1, 3), Ng.reshape(-1, 3)).reshape(NP, NT)
        Po = C0 + Do * Ro[..., None]; Pf = Po[Po[..., 0] > .1]
        from scipy.spatial import cKDTree as _KD
        tf = _KD(Pf[:, 1:])
        def old_front(y, z):
            d, i = tf.query([y, z], k=6); return np.nan if d[0] > .03 else Pf[i, 0].max()
        warp = hum.to_layout(LAYOUT, old_front)
        EAO = ao_of(f, EV, EN); EAO1 = ao_of(f, EV1, EN1)
        ear_o = np.array([EV[:, 0].min() + .11 - .015, EV[:, 1].min(), (EV[:, 2].min() + EV[:, 2].max()) / 2])   # (the ears' picture covers x from ear_o - .11)
        print('  BaseHuman head: eyes at %s, eyeball %.3f' % (np.round(eye_c, 3), er))
    Pw = warp(P)                     # (his features where the painting expects them)
    if hum is not None:              # (the dials and expressions placed on his own face's features)
        import human_head
        DL = human_head.deltas_head(P, hum.landmarks(), eye_c)
    else: DL = deltas(Pw)
    from human_head import DELTA_NAMES
    if len(DL) < len(DELTA_NAMES): DL = np.concatenate([DL, np.zeros((len(DELTA_NAMES) - len(DL),) + DL.shape[1:])])
    # the eyes: which points the lids cover (their ray passes the eyeball), and the eye-local spot of each
    Q = sym(P); eyef = np.zeros((NP, NT), np.uint8)
    near = (np.linalg.norm(Q - eye_c, axis=-1) < lr + .012) & (Q[..., 0] > eye_c[0] - .01)
    eyef[near & (P[..., 1] > 0)] = 1; eyef[near & (P[..., 1] <= 0)] = 2
    print('  eye points: %d' % int((eyef > 0).sum()))
    print('  ears: %d / %d triangles' % (len(EF), len(EF1)))
    # ---- paint: the skin
    import cv2
    t1 = time.time()
    Ps, Ns = surface_at(TU, TV, Pw, Ng, 1024, 1024)
    if hum is None: skin = paint_skin(Ps, Ns, None)
    else: Hs, _ = surface_at(TU, TV, P, Ng, 1024, 1024); skin = paint_skin(Ps, Ns, None, Hs, hum.landmarks())
    k = 24; wgt = np.linspace(0, 1, k)[None, :, None]; L, R = skin[:, :k].copy(), skin[:, -k:].copy()   # (the seam at the back of the head: both edges meet in the middle)
    mid = (skin[:, :1] + skin[:, -1:]) / 2; skin[:, :k] = mid * (1 - wgt) + L * wgt; skin[:, -k:] = R * (1 - wgt) + mid * wgt
    atlas = np.zeros((SKIN_H, SKIN_W, 4), np.float32); atlas[..., 3] = 255
    atlas[:1024, :1024, :3] = skin
    # the ears: seen from the side (u: x, v: z) - one picture, the right ear mirrors it
    yy, xx = np.mgrid[0:512, 0:512].astype(np.float32)
    ex = EAR_O[0] - .11 + (xx + .5) / 512 * .19; ez = EAR_O[2] + .17 - (yy + .5) / 512 * .34
    Pe = np.stack([ex, np.full_like(ex, EAR_O[1] + .03), ez], -1)
    ec = np.zeros((512, 512, 3), np.float32); ec[:] = SKIN
    rim = np.clip(1 - np.abs(sd_ear(Pe + [0, .0, 0])) / .02, 0, 1) if hum is None else np.full(ex.shape, .4)
    ec = ec + (np.array((226, 128, 112), np.float32) - ec) * (.22 + .1 * rim)[..., None]
    conc = gauss3(Pe - [0, 0, 0], EAR_O + [.004, .03, -.012], [.03, 1, .045]) * (hum is None); ec = ec + (np.array((150, 90, 76), np.float32) - ec) * (conc * .35)[..., None]
    ec += (vnoise(512, 512, 3, 91)[..., None] - .5) * 6
    seamc = skin[:, :1].mean(0); fw = np.clip(np.arange(512) / 24.0, 0, 1)[None, :, None]; ec = seamc + (ec - seamc) * fw   # (the seam of the head's picture sits next to it)
    atlas[:512, 1024:1536, :3] = np.clip(ec, 0, 255); atlas[512:, 1024:1536, :3] = seamc   # (the unused corner too: its black bled into the seam at a distance)
    for k, col in enumerate(IRIS):
        x0 = 1024 + (k % 4) * 128; y0 = 512 + (k // 4) * 128; atlas[y0:y0 + 128, x0:x0 + 128] = paint_iris(col, 128, k)
    Image.fromarray(atlas.astype(np.uint8), 'RGBA').save(os.path.join(outdir, 'head_skin.png'))
    # ---- paint: beards, marks, brows
    over = np.zeros((OVER_H, OVER_W, 4), np.float32); over[..., :3] = 255
    Ph, _ = surface_at(TU, TV, Pw, Ng, 512, 384, HAIR_BOX)
    clear = None
    if hum is not None: Hh, _ = surface_at(TU, TV, P, Ng, 512, 384, HAIR_BOX); clear = lips_mask_human(Hh, hum.landmarks())
    for fc in range(9):
        x0, y0, w, h = over_cell(fc); over[y0:y0 + h, x0:x0 + w] = paint_hair(Ph, fc, 300 + fc * 11, clear)
        x0, y0, w, h = over_cell(9 + fc); over[y0:y0 + h, x0:x0 + w] = paint_marks(Ph, fc, 500 + fc * 13)
    Pb, _ = surface_at(TU, TV, Pw, Ng, 512, 128, brow_box())
    for st in range(7):
        x0, y0, w, h = brow_cell(st); over[y0:y0 + h, x0:x0 + w] = paint_brow(Pb, st, 700 + st * 17)
    Image.fromarray(over.astype(np.uint8), 'RGBA').save(os.path.join(outdir, 'head_over.png'))
    print('  painted in %.1fs' % (time.time() - t1))
    # ---- write
    out = bytearray(); out += b'CHLH'; out += struct.pack('<IIII', 1, NT, NP, len(DL))
    out += struct.pack('<3f', *C0); out += struct.pack('<3f', *eye_c); out += struct.pack('<3f', er, lr, hr); out += struct.pack('<3f', *ear_o)
    for box in (HAIR_BOX, brow_box()): out += struct.pack('<4f', *box)
    out += struct.pack('<4I', SKIN_W, SKIN_H, OVER_W, OVER_H)
    for k in range(18): out += struct.pack('<4H', *over_cell(k))
    for k in range(7): out += struct.pack('<4H', *brow_cell(k))
    # grid: per point position (f32 x3), ambient occlusion (u8), eye (u8)
    out += P.astype('<f4').tobytes(); out += (AO * 255).astype(np.uint8).tobytes(); out += eyef.tobytes()
    sc = 1 / 16384.0; out += struct.pack('<f', sc)
    out += np.clip(np.round(DL / sc), -32767, 32767).astype('<i2').tobytes()
    for V, F, N, A in ((EV, EF, EN, EAO), (EV1, EF1, EN1, EAO1)):
        out += struct.pack('<II', len(V), len(F)); out += V.astype('<f4').tobytes(); out += N.astype('<f4').tobytes(); out += (A * 255).astype(np.uint8).tobytes()
        out += F.astype('<u4').tobytes()
    open(os.path.join(outdir, 'head.bin'), 'wb').write(bytes(out))
    hb = bytearray(b'CHLM'); hl = [helmet_mesh(v) for v in (.017, .026, .042)]; hb += struct.pack('<II', 1, len(hl))
    for V, N, F, M, A in hl:
        hb += struct.pack('<II', len(V), len(F)); hb += V.astype('<f4').tobytes(); hb += N.astype('<f4').tobytes(); hb += (A * 255).astype(np.uint8).tobytes(); hb += F.astype('<u4').tobytes(); hb += M.tobytes()
    open(os.path.join(outdir, 'helmet.bin'), 'wb').write(bytes(hb)); print('  helmet.bin: %d KB (%s triangles)' % (len(hb) // 1024, '/'.join(str(len(h[2])) for h in hl)))
    print('  head.bin: %d KB, head_skin.png %d KB, head_over.png %d KB (%.1fs)' % (len(out) // 1024, os.path.getsize(os.path.join(outdir, 'head_skin.png')) // 1024,
                                                                              os.path.getsize(os.path.join(outdir, 'head_over.png')) // 1024, time.time() - t0))
    return dict(P=P, N=Ng, AO=AO, DL=DL, eye=eyef, EV=EV, EF=EF, EN=EN)

if __name__ == '__main__':
    od = sys.argv[1] if len(sys.argv) > 1 else '.'; os.makedirs(od, exist_ok=True); build(od)
