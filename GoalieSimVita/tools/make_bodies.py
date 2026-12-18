#!/usr/bin/env python3
"""Sculpts the CHL 2026 player bodies for the data pack (Android): one continuous surface per body, skinned to the
game's own skeleton, with the kit's stripes cut in as clean edges.

How a body is made:
  1. SCULPT  the body in gear is a signed-distance field: rounded shapes (the jersey over the shoulder pads, the chest,
             the hockey pants' girdle and legs, knee caps and shin guards under the socks, the sleeves and elbow pads)
             blended into one another with smooth unions, in the bind pose (standing, arms down and out a little)
  2. SURFACE marching cubes, then Taubin smoothing (rounds off the voxel steps without shrinking the body)
  3. SKIN    each point belongs to the bone of the shape it came from (torso, thigh, shin, upper arm, forearm), then
             the weights are diffused over the surface, so knees, elbows, hips and shoulders bend smoothly
  4. KIT     the stripes are cut into the surface along their exact lines (hem, elbow and sock bands), so their edges
             are clean however coarse the mesh, and each triangle gets its colour (jersey, stripe, trim, pants, sock)
  5. LIGHT   ambient occlusion baked into every point from the field (armpits, the hem over the pants, behind the knee)
  6. DECALS  where the crest, numbers, name and V-neck sit on this surface
Two levels of detail per body. Units: the game's player size (1 = 1.6 ft), the bind pose's feet at the origin, x forward,
y to his left, z up.  Usage: imported by make_pack.py (build_all), or  python3 tools/make_bodies.py OUTDIR
"""
import os, sys, struct, math, time
import numpy as np
from scipy import sparse
from skimage import measure

# ------------------------------------------------------------------ the skeleton (the game's own proportions)
def nrm(v): v = np.asarray(v, float); return v / np.linalg.norm(v)
TO = np.array([0, 0, 2.35])                          # the torso's frame origin (just above the hip joints)
def skater_skel():
    S = {'TO': TO}
    for sg, nm in ((1, 'L'), (-1, 'R')):
        S['H' + nm] = np.array([0, .25 * sg, 2.3]); S['K' + nm] = np.array([0, .25 * sg, 1.3]); S['A' + nm] = np.array([0, .25 * sg, .3])
        S['SH' + nm] = TO + np.array([0, .5 * sg, 1.22])
        du = nrm([.12, .6 * sg, -.79]); S['EL' + nm] = S['SH' + nm] + du * .68
        df = nrm([.42, .32 * sg, -.85]); S['WR' + nm] = S['EL' + nm] + df * .4
    return S
BONES = ['TOR', 'THIGH_L', 'THIGH_R', 'SHIN_L', 'SHIN_R', 'UARM_L', 'UARM_R', 'FARM_L', 'FARM_R']
B = {n: i for i, n in enumerate(BONES)}
MAT = {'jersey': 0, 'stripe': 1, 'trim': 2, 'pants': 3, 'sock': 4, 'inner': 5}

# ------------------------------------------------------------------ distance functions (numpy, P: (n, 3))
def sd_ell(P, c, r):
    q = (P - c) / r; k0 = np.linalg.norm(q, axis=1); k1 = np.linalg.norm((P - c) / (np.asarray(r) ** 2), axis=1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-9)
def sd_rcone(P, a, b, ra, rb):
    """a rounded cone from a (radius ra) to b (radius rb)"""
    a = np.asarray(a, float); b = np.asarray(b, float); ba = b - a; l2 = ba @ ba; rr = ra - rb; a2 = l2 - rr * rr; il2 = 1 / l2
    pa = P - a; y = pa @ ba; z = y - l2; x2v = pa * l2 - np.outer(y, ba); x2 = np.einsum('ij,ij->i', x2v, x2v); y2 = y * y * l2; z2 = z * z * l2
    k = np.sign(rr) * rr * rr * x2
    d = np.where(np.sign(z) * a2 * z2 > k, np.sqrt(x2 + z2) * il2 - rb,
        np.where(np.sign(y) * a2 * y2 < k, np.sqrt(x2 + y2) * il2 - ra, (np.sqrt(x2 * a2 * il2) + y * rr) * il2 - ra))
    return d
def sd_cut(d, P, o, n):
    """d cut flat by the plane through o, keeping the side against n"""
    return np.maximum(d, (P - o) @ nrm(n))
def sd_loft(P, frame_o, keys):
    """ellipse-ish sections stacked up a vertical axis: keys (z, x-offset, half-depth a, half-width b, exponent n),
    z from the frame origin; flat ends"""
    q = P - frame_o; z = q[:, 2]; ks = np.array(keys, float)
    x0 = np.interp(z, ks[:, 0], ks[:, 1]); a = np.interp(z, ks[:, 0], ks[:, 2]); b = np.interp(z, ks[:, 0], ks[:, 3]); ne = np.interp(z, ks[:, 0], ks[:, 4])
    ux = np.abs(q[:, 0] - x0) / a; uy = np.abs(q[:, 1]) / b
    r = (ux ** ne + uy ** ne) ** (1 / ne)
    d = (r - 1) * np.minimum(a, b) * .9
    return np.maximum(d, np.maximum(ks[0, 0] - z, z - ks[-1, 0]))
def smin(a, b, k):
    h = np.clip(.5 + .5 * (b - a) / k, 0, 1); return b * (1 - h) + a * h - k * h * (1 - h)

# ------------------------------------------------------------------ the skater, in gear
JERSEY_KEYS = [(.12, 0, .45, .575, 2.4), (.25, 0, .44, .56, 2.4), (.37, 0, .43, .545, 2.45), (.55, .005, .395, .5, 2.45), (.75, .015, .375, .485, 2.4),
               (.98, .03, .37, .51, 2.45), (1.12, .02, .35, .53, 2.6), (1.22, .01, .31, .5, 2.55), (1.3, .01, .25, .4, 2.4), (1.37, 0, .18, .27, 2.2), (1.43, 0, .15, .19, 2.1)]
PANTS_KEYS = [(-.36, 0, .22, .3, 2.2), (-.3, 0, .3, .4, 2.4), (-.18, 0, .335, .445, 2.6), (-.02, 0, .355, .465, 2.7), (.15, 0, .37, .485, 2.7), (.35, 0, .35, .455, 2.6), (.45, 0, .33, .42, 2.4)]

def skater_parts(S):
    """(name, bone, sdf(P)) for every shape, and how they are put together (see skater_field)"""
    parts = []
    def add(name, bone, f): parts.append((name, bone, f))
    add('jersey', 'TOR', lambda P: sd_loft(P, TO, JERSEY_KEYS))
    for sg, nm in ((1, 'L'), (-1, 'R')):
        add('jersey', 'TOR', lambda P, sg=sg: sd_ell(P, TO + [0, .42 * sg, 1.14], [.27, .22, .17]))      # shoulder pad caps
        add('jersey', 'TOR', lambda P, sg=sg: sd_ell(P, TO + [.13, .2 * sg, .95], [.22, .22, .2]))      # chest
    add('jersey', 'TOR', lambda P: sd_ell(P, TO + [-.1, 0, 1.0], [.28, .45, .32]))                       # upper back
    add('pants', 'TOR', lambda P: sd_loft(P, TO, PANTS_KEYS))
    for sg, nm in ((1, 'L'), (-1, 'R')):
        H, K, A = S['H' + nm], S['K' + nm], S['A' + nm]; th = K - H; hem = H + th * .7
        add('pants', 'TOR', lambda P, sg=sg: sd_ell(P, TO + [0, .44 * sg, -.05], [.27, .14, .26]))      # hip pads
        add('pantleg', 'THIGH_' + nm, lambda P, H=H, hem=hem, th=th, sg=sg: sd_cut(sd_rcone(P, H + [0, .02 * sg, 0], hem + th * .06 + [0, .03 * sg, 0], .27, .265), P, hem, th))
        add('pantleg', 'THIGH_' + nm, lambda P, H=H, th=th, sg=sg: sd_ell(P, H + th * .42 + [.08, .03 * sg, 0], [.19, .22, .27]))   # thigh guard
        add('sock', 'THIGH_' + nm, lambda P, H=H, K=K: sd_rcone(P, H + (K - H) * .55, K, .205, .215))
        A2 = A + [0, 0, -.1]
        add('sock', 'SHIN_' + nm, lambda P, K=K, A2=A2: sd_rcone(P, K, A2, .215, .112))
        add('sock', 'SHIN_' + nm, lambda P, K=K: sd_ell(P, K + [.1, 0, .02], [.13, .19, .165]))         # knee cap
        add('sock', 'SHIN_' + nm, lambda P, K=K, A=A: sd_ell(P, K + (A - K) * .42 + [.085, 0, 0], [.09, .15, .36]))   # shin guard
        add('sock', 'SHIN_' + nm, lambda P, K=K, A=A: sd_ell(P, K + (A - K) * .3 + [-.07, 0, 0], [.13, .16, .26]))    # calf
        SH, EL, WR = S['SH' + nm], S['EL' + nm], S['WR' + nm]; du = nrm(EL - SH); df = nrm(WR - EL)
        s0 = SH - np.array([0, .12 * sg, .03])
        add('uarm', 'UARM_' + nm, lambda P, s0=s0, EL=EL: sd_rcone(P, s0, EL, .225, .19))
        add('uarm', 'UARM_' + nm, lambda P, SH=SH, EL=EL: sd_ell(P, SH + (EL - SH) * .5 + [0, 0, -.04], [.18, .18, .26]))   # the loose sleeve hanging under the arm
        pt = nrm(du - df)
        add('farm', 'FARM_' + nm, lambda P, EL=EL, pt=pt: sd_ell(P, EL + pt * .05, [.175, .175, .175]))   # elbow pad
        add('farm', 'FARM_' + nm, lambda P, EL=EL, WR=WR, df=df: sd_cut(sd_rcone(P, EL, WR + df * .03, .18, .158), P, WR, df))
    return parts

def skater_field(P, parts, want=None):
    """the whole body; with want, the distance to each part too (which one a point belongs to)"""
    ds = [f(P) for _, _, f in parts]; names = [n for n, _, _ in parts]
    def group(gs, k):
        out = None
        for d, n in zip(ds, names):
            if n in gs: out = d if out is None else smin(out, d, k)
        return out
    # each side's limbs on their own (the left arm never melts into the right leg); the torso first
    jersey = group({'jersey'}, .07)
    pants = None
    for d, (n, b, _) in zip(ds, parts):
        if n == 'pants': pants = d if pants is None else smin(pants, d, .05)
    body = smin(jersey, pants, .012)
    for side in ('L', 'R'):
        leg = None; arm = None
        for d, (n, b, _) in zip(ds, parts):
            if not b.endswith('_' + side): continue
            if n in ('pantleg',): leg = d if leg is None else smin(leg, d, .05)
        sock = None
        for d, (n, b, _) in zip(ds, parts):
            if b.endswith('_' + side) and n == 'sock': sock = d if sock is None else smin(sock, d, .045)
        for d, (n, b, _) in zip(ds, parts):
            if b.endswith('_' + side) and n in ('uarm', 'farm'): arm = d if arm is None else smin(arm, d, .05)
        body = smin(body, leg, .05); body = smin(body, sock, .015); body = smin(body, arm, .08)
    if want is not None: return body, np.stack(ds, 1)
    return body

# ------------------------------------------------------------------ mesh tools
def taubin(V, F, it=6, lam=.5, mu=-.53):
    n = len(V); i = np.concatenate([F[:, 0], F[:, 1], F[:, 2], F[:, 1], F[:, 2], F[:, 0]]); j = np.concatenate([F[:, 1], F[:, 2], F[:, 0], F[:, 0], F[:, 1], F[:, 2]])
    A = sparse.coo_matrix((np.ones(len(i)), (i, j)), shape=(n, n)).tocsr(); A.data[:] = 1
    deg = np.asarray(A.sum(1)).ravel(); Dinv = sparse.diags(1 / np.maximum(deg, 1)); L = Dinv @ A
    for _ in range(it):
        V = V + lam * (L @ V - V); V = V + mu * (L @ V - V)
    return V, L
def vnormals(V, F):
    fn = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]); N = np.zeros_like(V)
    for k in range(3): np.add.at(N, F[:, k], fn)
    return N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)

def split_by(V, F, attrs, f, thresholds, ok, disc=()):
    """cut the triangles along the level lines f = t (each t in thresholds) - only triangles whose three corners all
    pass ok(t, corner) - sharing the new points between neighbours. attrs: per-point arrays carried along (lerped;
    those listed in disc - labels - copied from the nearer end)"""
    V = list(V); attrs = [list(a) for a in attrs]; f = list(f); F = [tuple(t) for t in F]
    for t in thresholds:
        cache = {}; out = []
        def mid(a, b):
            key = (min(a, b), max(a, b))
            if key in cache: return cache[key]
            fa, fb = f[a], f[b]; u = (t - fa) / (fb - fa)
            V.append(V[a] + (V[b] - V[a]) * u); f.append(t)
            for ai, arr in enumerate(attrs): arr.append((arr[a] if u < .5 else arr[b]) if ai in disc else arr[a] + (arr[b] - arr[a]) * u)
            cache[key] = len(V) - 1; return cache[key]
        kept = []
        for tri in F:
            a, b, c = tri; fs = [f[a], f[b], f[c]]
            if not (min(fs) < t < max(fs)) or not all(ok(t, k) for k in tri): kept.append(tri); continue
            below = [k for k in tri if f[k] < t]; above = [k for k in tri if f[k] >= t]
            lone, pair = (below[0], above) if len(below) == 1 else (above[0], below)
            # keep the winding: rotate so the lone corner is first
            r = tri.index(lone); a, b, c = tri[r:] + tri[:r]
            m1, m2 = mid(a, b), mid(a, c)
            out += [(a, m1, m2), (m1, b, c), (m1, c, m2)]
        # (a triangle left whole beside one that was cut shares the new point too - split at it - or the two would meet
        # in a T, and once he's posed the point drifts off the uncut edge: a crack you can see the ice through)
        for tri in kept:
            stack = [tri]
            while stack:
                a, b, c = stack.pop()
                for (p0, p1, p2) in ((a, b, c), (b, c, a), (c, a, b)):
                    m = cache.get((min(p0, p1), max(p0, p1)))
                    if m is not None: stack += [(p0, m, p2), (m, p1, p2)]; break
                else: out.append((a, b, c))
        F = out
    return np.array(V), [np.array(a) for a in attrs], np.array(f), np.array(F)

def bake_ao(field, V, N):
    """how open each point is: the field sampled a little way out along its normal (creases and tucks read darker)"""
    ao = np.zeros(len(V))
    for h, wgt in ((.04, 1), (.09, .7), (.17, .45), (.3, .25)):
        d = field(V + N * h); ao += wgt * np.clip(h - d, 0, None) / h
    return np.clip(1 - .55 * ao, .35, 1)

def ray_surface(field, o, d, maxt=1.5):
    """where a ray from inside the body leaves it, and the surface's normal there"""
    o = np.asarray(o, float); d = nrm(d); lo, hi = 0.0, maxt
    for _ in range(60):
        m = (lo + hi) / 2
        if field((o + d * m)[None])[0] < 0: lo = m
        else: hi = m
    p = o + d * hi; e = 1e-3; g = np.array([field((p + ex)[None])[0] - field((p - ex)[None])[0] for ex in np.eye(3) * e])
    return p, nrm(g)

# ------------------------------------------------------------------ the goalie, in gear
# His bind pose is his ready stance (the pose he spends most of the game in, so it bends least): every joint as the
# game places it (sk_draw3d.cpp gBody), in the frame of his pelvis - x where his chest faces, y to his left, z up his
# spine - in units of his size. (chl_host gstance with CHL_GBIND=1 prints them.)
G_UP = nrm([-.6047, 0, .7964]); G_FX = nrm([.7964, 0, .6047]); G_SPL = 1.32; G_SEAM = 1.6
def goalie_skel():
    S = {'TO': np.zeros(3)}
    J = {'HL': (.0704, .3, -.0596), 'KL': (1.0717, .6215, -.3458), 'AL': (1.365, 1.35, -1.186), 'SHL': (-.04, .52, 1.1616), 'ELL': (.4289, .9877, .7128), 'HDL': (1.1939, 1.38, .6931),
         'ELR': (.5021, -.8386, .667), 'HDR': (1.2805, -.9771, .3286)}
    for k, v in J.items(): S[k] = np.array(v, float)
    for k in ('H', 'K', 'A', 'SH'): S[k + 'R'] = S[k + 'L'] * [1, -1, 1]
    for nm, back in (('L', .3 * .8), ('R', .16)):   # (the wrist: behind the hand by the glove's cuff - the trapper's is longer)
        fz = nrm(S['HD' + nm] - S['EL' + nm]); S['WR' + nm] = S['HD' + nm] - fz * back
    return S
# the jersey's sections up his spine (goalie3d.inc G_TK: h, F ahead, Bk behind, W half-width, n) - the same numbers the
# puck's collisions use, so the body you see is the body that stops it
G_TK = [(-.1, .57, .54, .79, 2.15), (-.07, .565, .535, .78, 2.15), (-.03, .56, .53, .77, 2.2), (.005, .555, .525, .76, 2.2), (.04, .545, .515, .745, 2.25), (.2, .48, .44, .65, 2.4),
        (.36, .47, .415, .63, 2.6), (.56, .49, .425, .655, 3.0), (.72, .48, .45, .71, 3.1), (.82, .45, .455, .775, 3.1), (.9, .4, .425, .8, 3.0), (.95, .34, .37, .78, 2.9),
        (.99, .26, .29, .62, 2.7), (1.015, .17, .2, .3, 2.2), (1.05, .145, .17, .19, 2.0)]
G_PANTS = dict(h=[.62, .36, .14, -.08, -.22, -.33, -.4, -.44], F=[.36, .37, .41, .43, .4, .33, .22, .1], B=[.33, .34, .41, .47, .46, .4, .27, .12], W=[.5, .5, .52, .58, .57, .51, .34, .14])
G_LEG = [(-.34, .3, .32, .32, 2.3), (-.12, .37, .4, .4, 2.3), (.15, .41, .44, .43, 2.4), (.36, .4, .42, .42, 2.4), (.46, .385, .4, .405, 2.4), (.51, .38, .395, .4, 2.4), (.58, .35, .365, .37, 2.3), (.66, .24, .25, .25, 2.1)]
def crs(v, k, t):
    n = len(v); p0, p1, p2, p3 = v[max(0, k - 1)], v[k], v[min(n - 1, k + 1)], v[min(n - 1, k + 2)]; t2 = t * t; t3 = t2 * t
    return .5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)
def table(keys_h, cols, H, smooth=True):
    """values at heights H, Catmull-Rom through the keys as the game does it (the last column straight)"""
    kh = np.asarray(keys_h); out = []
    k = np.clip(np.searchsorted(kh, H, side='right') - 1, 0, len(kh) - 2); t = np.clip((H - kh[k]) / (kh[k + 1] - kh[k]), 0, 1)
    for ci, col in enumerate(cols):
        v = np.asarray(col, float)
        if not smooth or ci == len(cols) - 1: out.append(v[k] + (v[k + 1] - v[k]) * t)
        else: out.append(np.array([crs(v, int(kk), tt) for kk, tt in zip(k, t)]) if np.ndim(H) else crs(v, int(k), t))
    return out
def sd_sections(P, o, X, Y, Z, z0, z1, secf):
    """a body of sections up an axis: secf(z) -> (F ahead, Bk behind, W half-width, n); flat ends at z0, z1"""
    q = P - o; x = q @ X; y = q @ Y; z = q @ Z
    zz = np.clip(z, z0, z1); grid = np.linspace(z0, z1, 400); Fg, Bg, Wg, ng = secf(grid)
    F = np.interp(zz, grid, Fg); Bk = np.interp(zz, grid, Bg); W = np.interp(zz, grid, Wg); ne = np.interp(zz, grid, ng)
    A = np.where(x > 0, F, Bk); r = (np.abs(x / A) ** ne + np.abs(y / W) ** ne) ** (1 / ne)
    return np.maximum((r - 1) * np.minimum(A, W) * .9, np.maximum(z0 - z, z - z1))
def sweep(P, samples, rng=None):
    """a tube along a path of sections: samples (c, T, up, side, top, bot, wid, n, param); each point measured in the
    section nearest it. Returns distance and the path parameter there"""
    # (each section a short slab as long as the gap to the next; the slabs nearest a point blended with a smooth union,
    # so the tube is smooth along its length - no ridges where one section hands over to the next)
    from scipy.spatial import cKDTree
    C = np.array([s_[0] for s_ in samples]); tree = cKDTree(C); K = 6; dk, ik = tree.query(P, k=K)
    gap = np.median(np.linalg.norm(np.diff(C, axis=0), axis=1))
    Ta = np.array([s_[1] for s_ in samples]); Ua = np.array([s_[2] for s_ in samples]); Sa = np.array([s_[3] for s_ in samples])
    Ar = [np.array([s_[k] for s_ in samples]) for k in (4, 5, 6, 7, 8)]
    out = None; i0 = ik[:, 0]; dp = np.gradient(Ar[4]); gl = np.linalg.norm(np.gradient(C, axis=0), axis=1)
    # (the parameter from the nearest point on the path's polyline: smooth along it, so band edges come out straight)
    n_ = len(C); best = np.full(len(P), 1e9); par = Ar[4][i0].copy()
    for a_ in (i0 - 1, i0):
        a_ = np.clip(a_, 0, n_ - 2); b_ = a_ + 1; ab = C[b_] - C[a_]
        u_ = np.clip(np.einsum('ij,ij->i', P - C[a_], ab) / np.maximum(np.einsum('ij,ij->i', ab, ab), 1e-12), 0, 1)
        dd = np.linalg.norm(P - (C[a_] + ab * u_[:, None]), axis=1); w_ = dd < best
        best[w_] = dd[w_]; par[w_] = (Ar[4][a_] + (Ar[4][b_] - Ar[4][a_]) * u_)[w_]
    for j in range(K):
        i = ik[:, j]; T, U, Sd = Ta[i], Ua[i], Sa[i]; top, bot, wid, ne = Ar[0][i], Ar[1][i], Ar[2][i], Ar[3][i]
        q = P - C[i]; t = np.einsum('ij,ij->i', q, T); q = q - T * t[:, None]; u = np.einsum('ij,ij->i', q, U); v = np.einsum('ij,ij->i', q, Sd)
        A = np.where(u > 0, top, bot); r = (np.abs(u / A) ** ne + np.abs(v / wid) ** ne) ** (1 / ne)
        d = (r - 1) * np.minimum(A, wid) * .9
        half = np.where(i == 0, np.maximum(-t, t - gap * .75), np.where(i == len(samples) - 1, np.maximum(t, -t - gap * .75), np.abs(t) - gap * .75))
        d = np.maximum(d, half); out = d if out is None else smin(out, d, .025)
    return out, par
def goalie_sleeve(S, side):
    """the sleeve over his arm protector, as goalie3d.inc gSleeve cuts it: keys from inside the body at the shoulder,
    over the bicep pad, round the elbow cup, down to the cuff inside the glove; loose, more cloth hanging under the arm"""
    sg = 1 if side == 'L' else -1; sh, el, hd, wr = S['SH' + side], S['EL' + side], S['HD' + side], S['WR' + side]
    SW = np.array([0, 1.0, 0]); SD = np.array([0, 0, 1.0]); UPw = G_UP; SF = np.array([1.0, 0, 0])
    fz = nrm(hd - el); ua = nrm(el - sh); out = ua - fz; out = nrm(out) if np.linalg.norm(out) > .1 else SW * sg
    L = lambda a, b, t: a + (b - a) * t
    K = [(sh - SW * (sg * .3) - SD * .08, .2, .24, .25, 2.2), (sh - SW * (sg * .08) - UPw * .01, .23, .32, .3, 2.3), (L(sh, el, .3) - UPw * .02, .21, .4, .3, 2.3), (L(sh, el, .75), .2, .39, .285, 2.25),
         (el + out * .035, .215, .35, .27, 2.25), (L(el, wr, .22), .19, .32, .255, 2.2), (L(el, wr, .34), .185, .3, .248, 2.2), (L(el, wr, .46), .18, .28, .24, 2.2), (L(el, wr, .6), .172, .25, .228, 2.2),
         (L(el, wr, .86), .158, .2, .2, 2.15), (wr, .145, .165, .17, 2.1)]
    pts = [k[0] for k in K]; n = len(K); samples = []
    for k in range(n - 1):
        for q in range(12):
            t = q / 12; c = np.array([crs([p[d] for p in pts], k, t) for d in range(3)])
            c2 = np.array([crs([p[d] for p in pts], k, min(1, t + .05)) for d in range(3)]); c1 = np.array([crs([p[d] for p in pts], k, max(0, t - .05)) for d in range(3)])
            T = c2 - c1; T = nrm(T) if np.linalg.norm(T) > 1e-6 else nrm(pts[k + 1] - pts[k])
            up = UPw - T * (UPw @ T); ul = np.linalg.norm(up); f2 = SF - T * (SF @ T)
            up = nrm(up / .35 + nrm(f2) * (1 - ul / .35)) if ul < .35 else up / ul
            sd = np.cross(T, up); asy = np.clip(ul / .5, 0, 1)
            Lk = lambda j: K[k][j] + (K[k + 1][j] - K[k][j]) * t
            top, bot, wid, ne = Lk(1), Lk(2), Lk(3), Lk(4); mean = (top + bot) / 2; top = mean + (top - mean) * asy; bot = mean + (bot - mean) * asy
            samples.append((c, T, up, sd, top, bot, wid, ne, k + t))
    c = pts[-1]; samples.append((c, samples[-1][1], samples[-1][2], samples[-1][3], .145, .165, .17, 2.1, n - 1.0))
    return samples

def goalie_parts(S):
    parts = []
    def add(name, bone, f): parts.append((name, bone, f))
    O = np.zeros(3); X, Y, Z = np.eye(3)
    def jsec(z):
        h = z / G_SPL; F, Bk, W = table([k[0] for k in G_TK], [[k[1] for k in G_TK], [k[2] for k in G_TK], [k[3] for k in G_TK], [k[4] for k in G_TK]], h)[:3]
        ne = np.interp(h, [k[0] for k in G_TK], [k[4] for k in G_TK]); return F, Bk, W, ne
    add('jersey', 'TOR', lambda P: sd_sections(P, O, X, Y, Z, -.1 * G_SPL, 1.05 * G_SPL, jsec))
    ph = G_PANTS['h'][::-1]
    def psec(z):
        h = z / G_SPL; F, Bk, W = table(ph, [G_PANTS['F'][::-1], G_PANTS['B'][::-1], G_PANTS['W'][::-1], [2.4] * 8], h)[:3]; return F, Bk, W, np.full_like(F, 2.4)
    add('pants', 'TOR', lambda P: sd_sections(P, O, X, Y, Z, -.44 * G_SPL, .62 * G_SPL, psec))
    for side in ('L', 'R'):
        H, K = S['H' + side], S['K' + side]; ax = nrm(K - H); fw = nrm(G_FX - ax * (G_FX @ ax)); sdv = np.cross(ax, fw); ln = np.linalg.norm(K - H)
        def lsec(z, ln=ln):
            t = z / ln; F, Bk, W, ne = table([k[0] for k in G_LEG], [[k[1] for k in G_LEG], [k[2] for k in G_LEG], [k[3] for k in G_LEG], [k[4] for k in G_LEG]], t, smooth=False); return F, Bk, W, ne
        add('pantleg', 'THIGH_' + side, lambda P, H=H, fw=fw, sdv=sdv, ax=ax, ln=ln, lsec=lsec: sd_sections(P, H, fw, sdv, ax, -.34 * ln, .66 * ln, lsec))
        add('base', 'THIGH_' + side, lambda P, H=H, K=K: sd_rcone(P, H + (K - H) * .62, K, .22, .2))
        smp = goalie_sleeve(S, side)
        add('gsleeve', 'UARM_' + side, lambda P, smp=smp: sweep(P, smp)[0])
    return parts
def goalie_field(P, parts, want=None):
    ds = [f(P) for _, _, f in parts]
    body = smin(ds[0], ds[1], .02)
    for d, (n, b, _) in zip(ds[2:], parts[2:]):
        body = smin(body, d, {'pantleg': .04, 'base': .02, 'gsleeve': .07}[n])
    if want is not None: return body, np.stack(ds, 1)
    return body

# ------------------------------------------------------------------ the two bodies: how each is cut, coloured and loosened
class Spec: pass
def skater_spec():
    sp = Spec(); sp.kind = 0; sp.S = skater_skel(); sp.parts = skater_parts(sp.S); sp.field = lambda P: skater_field(P, sp.parts)
    sp.field_parts = lambda P: skater_field(P, sp.parts, want=True)
    sp.slots = ['TO', 'HL', 'HR', 'KL', 'KR', 'AL', 'AR', 'SHL', 'SHR', 'ELL', 'ELR', 'WRL', 'WRR']; sp.zfloor = .05
    return sp
def goalie_spec():
    sp = Spec(); sp.kind = 1; sp.S = goalie_skel(); sp.parts = goalie_parts(sp.S); sp.field = lambda P: goalie_field(P, sp.parts)
    sp.field_parts = lambda P: goalie_field(P, sp.parts, want=True)
    sp.slots = ['TO', 'HL', 'HR', 'KL', 'KR', 'AL', 'AR', 'SHL', 'SHR', 'ELL', 'ELR', 'WRL', 'WRR']; sp.zfloor = None
    return sp

def label_skater(sp, V, N, pname, pbone):
    S = sp.S; zt = V[:, 2] - TO[2]
    u = np.full(len(V), -100.0); tk = np.full(len(V), -100.0); reg = np.zeros(len(V), int); loose = np.zeros(len(V))
    reg[np.isin(pname, ['jersey', 'pants', 'pantleg'])] = 1
    jer = pname == 'jersey'
    loose[jer] = np.clip((.6 - zt[jer]) / .48, 0, 1) ** 1.3
    for si, (sg, nm) in enumerate(((1, 'L'), (-1, 'R'))):
        SH, EL, WR, K, A = S['SH' + nm], S['EL' + nm], S['WR' + nm], S['K' + nm], S['A' + nm]
        m = np.isin(pname, ['uarm', 'farm']) & (np.sign(V[:, 1]) == sg)
        du_, df_ = nrm(EL - SH), nrm(WR - EL); bis = nrm(du_ + df_); past = (V - EL) @ bis > 0
        ua = np.clip((V - SH) @ du_ / .68, 0, 1.3); fa = 1 + np.clip((V - EL) @ df_ / .4, -.3, 1.2); uu = np.where(past, fa, ua)
        u[m] = uu[m] + 10 * (si + 1); reg[m] = 2 + si
        upp = np.array([0, 0, 1.0]) - du_ * du_[2]; upp = nrm(upp); under = np.clip(-(N @ upp), 0, 1)
        loose[m] = (.38 * np.sin(np.pi * np.clip(uu / 1.85, 0, 1)) * under)[m]
        m2 = (pname == 'sock') & (np.sign(V[:, 1]) == sg)
        tk[m2] = (V[m2] - K) @ nrm(A - K) / np.linalg.norm(A - K) + 30 * (si + 1); reg[m2] = 4 + si
    f = np.where(reg == 1, zt, np.where(reg >= 4, tk, np.where(reg >= 2, u, -100)))
    TH = [.12, .25, .31, .37, 1.385] + [x + o for o in (10, 20) for x in (1.0, 1.18, 1.3, 1.6)] + [x + o for o in (30, 60) for x in (.3, .39, .45, .55)]
    def group(t): return 1 if t < 5 else (2, 3) if t < 25 else (4, 5)
    clreg = np.where(jer, 1, np.where(reg == 2, 2, np.where(reg == 3, 3, 0)))
    return reg, f, TH, group, loose, clreg
def mats_skater(creg, cen, V2, F2):
    mat = np.full(len(F2), MAT['jersey']); j = creg == 1; z = cen
    mat[j & (z < .12)] = MAT['pants']; mat[j & (z >= .12) & (z < .25)] = MAT['stripe']; mat[j & (z >= .25) & (z < .31)] = MAT['trim']; mat[j & (z >= .31) & (z < .37)] = MAT['stripe']
    mat[j & (z >= 1.385)] = MAT['stripe']
    for o in (10, 20):
        sl = (creg >= 2) & (creg <= 3) & (cen > o - 1) & (cen < o + 5); uu = cen - o
        mat[sl & (uu >= 1) & (uu < 1.18)] = MAT['stripe']; mat[sl & (uu >= 1.18) & (uu < 1.3)] = MAT['trim']; mat[sl & (uu >= 1.3) & (uu < 1.6)] = MAT['stripe']
    for o in (30, 60):
        sk = (creg >= 4) & (cen > o - 5) & (cen < o + 5); tt = cen - o
        mat[sk] = MAT['sock']; mat[sk & (tt >= .3) & (tt < .39)] = MAT['stripe']; mat[sk & (tt >= .39) & (tt < .45)] = MAT['trim']; mat[sk & (tt >= .45) & (tt < .55)] = MAT['stripe']
    mat[creg == 0] = MAT['pants']
    return mat
GMAT = {'jersey': 0, 'stripe': 1, 'sleeve2': 2, 'pants': 3, 'yoke': 6, 'collar': 7, 'pantsS': 8, 'yedge': 9, 'upper': 10, 'fore': 11, 'cuff': 12, 'hem': 13, 'elb': 19}
# the sweater's bands, as the skater's (make_skater.py) so a club's goalie wears its design: six at the hem (h, up his
# spine), six below the elbow (the sleeve's path: 4 the elbow, 10 the wrist), the forearm, the cuff; the yoke over the
# shoulders and down the top of the arms (height, in his rest pose: one straight line round him), a stripe on its edge
G_HEM = [-.085 + .03 * i for i in range(7)]
G_ELB = [5 + .5 * i for i in range(7)]; G_CUFF = 9.4
G_YOKE, G_YEDGE = .82, .035
def label_goalie(sp, V, N, pname, pbone):
    S = sp.S; z = V[:, 2]; reg = np.zeros(len(V), int); f = np.full(len(V), -100.0); loose = np.zeros(len(V)); sp.gpar = np.full(len(V), -100.0)
    jer = pname == 'jersey'; reg[jer | (pname == 'pants')] = 1; f[reg == 1] = z[reg == 1]
    h = z / G_SPL; loose[jer] = np.clip((.55 - h[jer]) / .62, 0, 1) ** 1.1
    for si, side in enumerate(('L', 'R')):
        m = (pname == 'gsleeve') & (np.sign(V[:, 1]) == (1 if side == 'L' else -1))
        # (where the sleeve meets the body: one clean ring at the shoulder seam, not wherever the two shapes cross -
        # the sleeve's own path parameter decides, for the body's points near it too)
        ms = ((pname == 'gsleeve') | jer) & (np.sign(V[:, 1]) == (1 if side == 'L' else -1)); ii = np.where(ms)[0]
        d_, par_ = sweep(V[ii], goalie_sleeve(S, side)); onS = (par_ >= G_SEAM) & ((pname[ii] == 'gsleeve') | ((d_ < .06) & (par_ < 3)))   # (body points join the sleeve only round the shoulder - not where his forearm passes near his chest)
        sp.gpar[ii[onS | (pname[ii] == 'gsleeve')]] = par_[onS | (pname[ii] == 'gsleeve')]
        mo = ii[(pname[ii] == 'gsleeve') & ~onS]; reg[mo] = 1; f[mo] = z[mo]; pbone[mo] = B['TOR']   # (sleeve points inside the seam: body)
        m = np.zeros(len(V), bool); m[ii[onS]] = True; par = sp.gpar[m]
        f[m] = par + 10 + 20 * si; reg[m] = 2 + si
        # the sleeve's bones: the body at the shoulder, the upper arm, the forearm past the elbow
        pbone[np.where(m)[0][par < 1.2]] = B['TOR']; pbone[np.where(m)[0][(par >= 1.2) & (par < 4)]] = B['UARM_' + side]; pbone[np.where(m)[0][par >= 4]] = B['FARM_' + side]
        upp = G_UP; under = np.clip(-(N[m] @ upp), 0, 1)
        loose[np.where(m)[0]] = .6 * np.sin(np.pi * np.clip((par - 1.5) / 8.3, 0, 1)) * under
        ml = (pname == 'pantleg') & (np.sign(V[:, 1]) == (1 if side == 'L' else -1))
        H, K = S['H' + side], S['K' + side]; f[ml] = (V[ml] - H) @ nrm(K - H) / np.linalg.norm(K - H) + 40 + 30 * si; reg[ml] = 4 + si
    reg[pname == 'base'] = 6
    gz = lambda hh: hh * G_SPL
    TH = [gz(x) for x in G_HEM + [1.015]] + [x + o for o in (10, 30) for x in G_ELB + [G_CUFF]] + [x + o for o in (40, 70) for x in (.46, .51)]
    def group(t): return 1 if t < 5 else (2, 3) if t < 38 else (4, 5)
    clreg = np.where(jer, 1, np.where(reg == 2, 2, np.where(reg == 3, 3, 0)))
    return reg, f, TH, group, loose, clreg
def mats_goalie(creg, cen, V2, F2):
    mat = np.full(len(F2), GMAT['jersey']); j = creg == 1; h = cen / G_SPL
    mat[j & (h < -.1)] = GMAT['pants']
    for i in range(6): mat[j & (h >= G_HEM[i]) & (h < G_HEM[i + 1])] = GMAT['hem'] + i
    yc = np.abs(V2[F2].mean(1)[:, 1]); zc = V2[F2].mean(1)[:, 2] / G_SPL
    for o in (10, 30):
        sl = (creg >= 2) & (creg <= 3) & (cen > o - 1) & (cen < o + 12); p = cen - o
        mat[sl] = GMAT['upper']
        for i in range(6): mat[sl & (p >= G_ELB[i]) & (p < G_ELB[i + 1])] = GMAT['elb'] + i
        mat[sl & (p >= G_ELB[-1])] = GMAT['fore']; mat[sl & (p >= G_CUFF)] = GMAT['cuff']
    # the yoke and its edge: on the body and the sleeves alike, by height (the line the build cut them along)
    js = (creg >= 1) & (creg <= 3)
    mat[js & (zc >= G_YOKE - G_YEDGE) & (zc < G_YOKE)] = GMAT['yedge']; mat[js & (zc >= G_YOKE)] = GMAT['yoke']
    mat[j & (h >= 1.015) & (yc < .3)] = GMAT['collar']   # (the collar: round his neck only, not the tops of his shoulders)
    for o in (40, 70):
        pl = (creg >= 4) & (creg <= 5) & (cen > o - 5) & (cen < o + 5); t = cen - o
        mat[pl] = GMAT['pants']; mat[pl & (t >= .46) & (t < .51)] = GMAT['stripe']
    mat[creg == 0] = GMAT['pants']; mat[creg == 6] = GMAT['pantsS']
    return mat

# ------------------------------------------------------------------ build one body
def build(sp, voxel):
    t0 = time.time(); S = sp.S; field = sp.field
    pts = np.array([v for v in S.values()]); lo = pts.min(0) - .6; hi = pts.max(0) + .6
    if sp.zfloor is not None: lo[2] = sp.zfloor
    xs = np.arange(lo[0], hi[0], voxel); ys = np.arange(lo[1], hi[1], voxel); zs = np.arange(lo[2], hi[2], voxel)
    G = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1).reshape(-1, 3)
    vol = np.concatenate([field(G[i:i + 300000]) for i in range(0, len(G), 300000)]).reshape(len(xs), len(ys), len(zs))
    V, F, _, _ = measure.marching_cubes(vol, 0, spacing=(voxel, voxel, voxel)); V = V + lo; F = F.copy()   # (skimage winds them outward for a field negative inside)
    V, L = taubin(V, F, 8)
    seam = np.zeros(len(V), bool)
    if sp.kind == 1:
        # (where two shapes of a different colour meet - his jersey over his thighs, the pant legs into the shorts - the
        # line is cut where the two shapes are equally near, so the edge is clean instead of following the voxels)
        names = np.array([pp[0] for pp in sp.parts])
        for A_, B_ in (({'jersey', 'pants'}, {'pantleg'}), ({'pantleg'}, {'base'}), ({'jersey', 'pants'}, {'base'})):
            _, D = sp.field_parts(V); own = names[np.argmin(D, 1)]
            ia = np.isin(names, list(A_)); ib = np.isin(names, list(B_)); sc = D[:, ia].min(1) - D[:, ib].min(1)
            inn = np.isin(own, list(A_ | B_)); n0 = len(V)
            V, (sm_,), _, F = split_by(V, F, [seam.astype(float)], sc, [0.0], lambda t, k: k < n0 and inn[k])
            seam = sm_ > .5; seam[n0:] = True
        _, L = taubin(V, F, 0)
    _, D = sp.field_parts(V); own = np.argmin(D, 1)
    pname = np.array([sp.parts[k][0] for k in own]); pbone = np.array([B[sp.parts[k][1]] for k in own])
    N0 = vnormals(V, F)
    reg, f, TH, group, loose, clreg = (label_skater if sp.kind == 0 else label_goalie)(sp, V, N0, pname, pbone)
    if sp.kind == 1:   # (the band scalar on each sleeve and pant leg smoothed over its own surface: no kinks where the path bends)
        for rr in (2, 3, 4, 5):
            m = (reg == rr).astype(float)
            if not m.any(): continue
            for _ in range(10):
                num = L @ (f * m); den = L @ m; ok_ = (m > 0) & (den > 0); f = np.where(ok_, .5 * f + .5 * num / np.maximum(den, 1e-9), f)
    # skin weights: each point's bone, spread over the surface so the joints bend smoothly
    W = np.zeros((len(V), len(BONES))); W[np.arange(len(V)), pbone] = 1
    spread = int(round(42 * .02 / voxel))
    for _ in range(spread): W = .5 * W + .5 * (L @ W)
    for _ in range(max(2, spread // 6)): loose = .5 * loose + .5 * (L @ loose)   # (looseness eases in: no seam where cloth starts to move)
    # (each point follows the body and the limbs of its own side only: where the weights of both legs (or both arms)
    # meet - his crotch, the middle of his back - only two bones can be kept per point, and neighbours keeping different
    # pairs tear apart in a deep stride. Toward the middle the limbs' share goes to the body)
    iL = [B[b] for b in BONES if b.endswith('_L')]; iR = [B[b] for b in BONES if b.endswith('_R')]
    for grp in (('THIGH', 'SHIN'), ('UARM', 'FARM')):
        gl_ = [B[g + '_L'] for g in grp]; gr_ = [B[g + '_R'] for g in grp]
        wl = W[:, gl_].sum(1); wr = W[:, gr_].sum(1); im = np.abs(wl - wr) / np.maximum(wl + wr, 1e-9)
        keep = np.clip(im / .5, 0, 1); keep = keep * keep * (3 - 2 * keep)
        for side, other in ((gl_, wl < wr), (gr_, wl >= wr)):
            k_ = np.where(other, 0, keep)
            for bi in side: lost = W[:, bi] * (1 - k_); W[:, bi] -= lost; W[:, B['TOR']] += lost
    top2 = np.argsort(-W, 1)[:, :2]; w2 = np.take_along_axis(W, top2, 1); w2 = w2 / w2.sum(1, keepdims=True)
    if sp.kind == 1:   # (the shoulder seams first: cut along the sleeve's parameter where it meets the body)
        n0 = len(V); rg0 = list(reg); gp = sp.gpar
        V, (N0, w0a, t0a, t1a, rga, loose, clr, f), _, F = split_by(V, F, [N0, w2[:, 0], top2[:, 0].astype(float), top2[:, 1].astype(float), reg.astype(float), loose, clreg.astype(float), f],
                                                                    gp, [G_SEAM], lambda t, k: k < len(rg0) and gp[k] > -50 and rg0[k] in (1, 2, 3), disc=(1, 2, 3, 4, 6))
        w2 = np.stack([w0a, 1 - w0a], 1); top2 = np.stack([np.round(t0a), np.round(t1a)], 1).astype(int); reg = np.round(rga).astype(int); clreg = np.round(clr).astype(int)
        seam = np.concatenate([seam, np.ones(len(V) - n0, bool)])
    if sp.kind == 1:   # (the goalie's yoke: one straight line across his chest, back and both sleeves - cut first, on height, as his torso's sections are stacked)
        rg0 = list(reg)
        V, (N0, w0a, t0a, t1a, rga, loose, clr, f), _, F = split_by(V, F, [N0, w2[:, 0], top2[:, 0].astype(float), top2[:, 1].astype(float), reg.astype(float), loose, clreg.astype(float), f],
                                                                    V[:, 2], [(G_YOKE - G_YEDGE) * G_SPL, G_YOKE * G_SPL], lambda t, k: k >= len(rg0) or rg0[k] in (1, 2, 3), disc=(1, 2, 3, 4, 6))
        w2 = np.stack([w0a, 1 - w0a], 1); top2 = np.stack([np.round(t0a), np.round(t1a)], 1).astype(int); reg = np.round(rga).astype(int); clreg = np.round(clr).astype(int)
        seam = np.concatenate([seam, np.ones(len(V) - len(seam), bool)])
    rg = list(reg); sm = list(seam)
    def ok(t, k):
        if k >= len(rg): return True   # (a point made by an earlier cut: it lies on a band line, inside its region)
        if sm[k]: return False         # (a point on a seam: its band value is a blend of two regions')
        g = group(t); return (rg[k] in g) if isinstance(g, tuple) else rg[k] == g
    attrs = [N0, w2[:, 0], top2[:, 0].astype(float), top2[:, 1].astype(float), reg.astype(float), loose, clreg.astype(float)]
    V2, (N2, wa, b0, b1, rgv, lo2, cl2), f2, F2 = split_by(V, F, attrs, f, TH, ok, disc=(1, 2, 3, 4, 6))
    b0 = np.round(b0).astype(int); b1 = np.round(b1).astype(int); rgv = np.round(rgv).astype(int); cl2 = np.round(cl2).astype(int)
    N2 = N2 / np.linalg.norm(N2, axis=1, keepdims=True)
    cr = rgv[F2]; sF = np.concatenate([seam, np.zeros(len(V2) - len(seam), bool)])[F2]   # (a triangle's region: from its corners off any seam)
    creg = np.array([np.bincount(r[~s] if (~s).any() else r).argmax() for r, s in zip(cr, sF)]); fv = f2[F2]; sel = (cr == creg[:, None]) & ~sF; sel[~sel.any(1)] = (cr == creg[:, None])[~sel.any(1)]
    cen = (fv * sel).sum(1) / np.maximum(sel.sum(1), 1)
    mat = (mats_skater if sp.kind == 0 else mats_goalie)(creg, cen, V2, F2)
    if os.environ.get('MB_DEBUG'):
        fs = f2[F2]; bad = 0
        for t in TH:
            rr = rgv[F2]; cr_ = (fs.min(1) < t - 1e-6) & (fs.max(1) > t + 1e-6) & (rr.min(1) == rr.max(1)); bad += int(cr_.sum())
            if cr_.sum(): print('  uncut at', round(t, 3), int(cr_.sum()), 'regions', np.unique(rgv[F2[cr_]]), 'seam', int(sF[cr_].any(1).sum()))
    ao = bake_ao(field, V2, N2)
    if sp.kind == 1:
        _, L2 = taubin(V2, F2, 0)
        for _ in range(4): ao = .5 * ao + .5 * (L2 @ ao)
        ao = 1 - (1 - ao) * .6
    anchors = []
    def anch(kind_, o, d, upv):
        p, n = ray_surface(field, o, d); up = nrm(upv - n * (upv @ n)); r = nrm(np.cross(up, n))
        k = int(np.argmin(np.linalg.norm(V2 - p, axis=1)))
        anchors.append((kind_, int(b0[k]), int(b1[k]), float(wa[k]), p, n, r, up))
    Zv = np.array([0, 0, 1.0])
    if sp.kind == 0:
        anch(0, TO + [0, 0, .92], [1, 0, 0], Zv); anch(1, TO + [0, 0, .74], [-1, 0, 0], Zv); anch(2, TO + [0, 0, 1.08], [-1, 0, 0], Zv); anch(3, TO + [0, 0, 1.36], [1, 0, 0], Zv)
        for sg, nm in ((1, 'L'), (-1, 'R')):
            SH, EL = S['SH' + nm], S['EL' + nm]; c = SH + (EL - SH) * .45; du = nrm(EL - SH)
            out = nrm(np.array([0, sg, 0]) - du * (du[1] * sg)); anch(4 if sg > 0 else 5, c, out, -du)
    else:
        anch(0, [0, 0, .5 * G_SPL], [1, 0, 0], Zv); anch(1, [0, 0, .52 * G_SPL], [-1, 0, 0], Zv); anch(2, [0, 0, .78 * G_SPL], [-1, 0, 0], Zv); anch(3, [0, 0, .985 * G_SPL], [1, 0, 0], Zv)
    print('  %s voxel %.3f: %d points, %d triangles, %.1fs' % (['skater', 'goalie'][sp.kind], voxel, len(V2), len(F2), time.time() - t0))
    return dict(V=V2, N=N2, b0=b0, b1=b1, w0=wa, ao=ao, F=F2, mat=mat, anchors=anchors, skel=S, loose=np.clip(lo2, 0, 1), clreg=cl2)

def cloth_cage(lods):
    """the cloth's particles: the coarsest body's loose points (and the ring of tight ones round them, which hold it on),
    its edges the links; every point of every body is tied to its three nearest particles of the same piece of cloth"""
    from scipy.spatial import cKDTree
    C = lods[-1]; lz = C['loose']; F = C['F']
    live = lz > .03; ring = np.zeros(len(lz), bool)
    for a, b in ((0, 1), (1, 2), (2, 0)):
        e = live[F[:, a]] & ~live[F[:, b]]; ring[F[e, b]] = True; e = live[F[:, b]] & ~live[F[:, a]]; ring[F[e, a]] = True
    part = np.where(live | ring)[0]; idx = -np.ones(len(lz), int); idx[part] = np.arange(len(part))
    edges = set()
    for a, b in ((0, 1), (1, 2), (2, 0)):
        for x, y in zip(F[:, a], F[:, b]):
            if idx[x] >= 0 and idx[y] >= 0 and (live[x] or live[y]): edges.add((min(idx[x], idx[y]), max(idx[x], idx[y])))
    pv = C['V'][part]; preg = C['clreg'][part]
    for L in lods:
        n = len(L['V']); cg = np.full((n, 3), 0xFFFF, int); cw = np.zeros((n, 3))
        for r in np.unique(preg):
            if r == 0: continue
            pi = np.where(preg == r)[0]; tree = cKDTree(pv[pi]); m = np.where((L['clreg'] == r) & (L['loose'] > .005))[0]
            if len(m) == 0: continue
            d, j = tree.query(L['V'][m], k=min(3, len(pi))); d = np.atleast_2d(d.T).T if d.ndim == 1 else d; j = j.reshape(len(m), -1); d = d.reshape(len(m), -1)
            w = 1 / (d + 1e-3); w /= w.sum(1, keepdims=True); cg[m, :j.shape[1]] = pi[j]; cw[m, :j.shape[1]] = w
        L['cg'] = cg; L['cw'] = cw
    print('  cloth: %d particles (%d loose), %d links' % (len(part), int(live.sum()), len(edges)))
    return part, sorted(edges)

def mirror_y(sp, lods):
    """the goalie's frame in the game is mirrored (his +y, to his left, makes it left-handed); the bones need a true
    rotation, so his body is stored mirrored back (y negated) and the game poses it with his frame's y flipped"""
    S = {k: v * [1, -1, 1] for k, v in sp.S.items()}; sp.S = S
    for L in lods:
        L['V'] = L['V'] * [1, -1, 1]; L['N'] = L['N'] * [1, -1, 1]; L['F'] = L['F'][:, ::-1].copy()
        L['anchors'] = [(k, b0, b1, w, p * [1, -1, 1], n * [1, -1, 1], r * [1, -1, 1], u * [1, -1, 1]) for k, b0, b1, w, p, n, r, u in L['anchors']]
def write(path, sp, lods):
    if sp.kind == 1: mirror_y(sp, lods)
    S = sp.S; out = bytearray(); part, edges = cloth_cage(lods)
    out += b'CHLB' + struct.pack('<IIII', 2, len(lods), len(BONES), sp.kind)
    for k in sp.slots: out += struct.pack('<3f', *S[k])
    for L in lods:
        nv, nt = len(L['V']), len(L['F']); out += struct.pack('<II', nv, nt)
        V, N = L['V'].astype('<f4'), L['N'].astype('<f4')
        rec = np.zeros(nv, dtype=np.dtype([('p', '<f4', 3), ('n', '<f4', 3), ('b0', 'u1'), ('b1', 'u1'), ('ao', 'u1'), ('c', 'u1'), ('w0', '<f4'), ('cg', '<u2', 3), ('cw', 'u1', 3), ('pad', 'u1', 3)]))   # (44 bytes, as the game's BodyV)
        rec['p'] = V; rec['n'] = N; rec['b0'] = L['b0']; rec['b1'] = L['b1']; rec['ao'] = np.round(L['ao'] * 255); rec['c'] = np.round(L['loose'] * 255); rec['w0'] = L['w0']
        rec['cg'] = L['cg']; cwq = np.round(L['cw'] * 255); rec['cw'] = cwq
        out += rec.tobytes(); out += L['F'].astype('<u4').tobytes(); out += L['mat'].astype(np.uint8).tobytes()
        out += struct.pack('<I', len(L['anchors']))
        for kind, b0, b1, w, p, n, r, u in L['anchors']: out += struct.pack('<BBBB12f', kind, b0, b1, int(round(w * 255)), *p, *n, *r, *u)
    out += struct.pack('<I', len(part)) + np.asarray(part, '<u4').tobytes()
    out += struct.pack('<I', len(edges)) + np.asarray(edges, '<u2').tobytes()
    open(path, 'wb').write(out); print('  %s: %d KB' % (os.path.basename(path), len(out) // 1024))

def build_all(outdir):
    # (the skater is tools/make_skater.py's now: skater3.bin)
    print('goalie body:'); gp = goalie_spec(); write(os.path.join(outdir, 'goalie_body.bin'), gp, [build(gp, .045), build(gp, .075), build(gp, .12)])

if __name__ == '__main__':
    os.makedirs(sys.argv[1], exist_ok=True); build_all(sys.argv[1])
