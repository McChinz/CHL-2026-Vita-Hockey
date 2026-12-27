#!/usr/bin/env python3
"""The CHL 2026 skater, built from scratch for Android: a modern NHL player in full gear, rigged to the game's own
skeleton so he bends like a person. Writes skater3.bin into the data pack.

What's in him:
  BODY    one continuous surface: the jersey over shoulder pads and chest protector (fitted, square at the shoulders,
          hanging straight to a hem over the pants), the sleeves over elbow pads, the breezers (wide at the hip pads,
          a thigh guard down the front, a short leg with an open hem), the socks over the shin guards (knee cap, the shin
          shell, the calf), the collar. Sculpted as a distance field in the bind pose, surfaced by marching cubes
  RIG     twelve bones: pelvis, chest, both clavicles (which follow the upper arm a third of the way, so a raised arm
          lifts the shoulder pad instead of tearing it), upper arms, forearms, thighs, shins. Every point is weighted
          to up to four of them by where it sits against each joint's bend plane: the knee and elbow crease cleanly,
          the hip and the belly share the pelvis and the chest, the left side never follows the right leg
  KIT     the sweater's parts cut into the surface along their exact lines, each its own colour slot for the game to
          paint per team: the yoke and the stripe on its edge, the collar and its V, the upper arm, six narrow bands at the
          hem and below the elbows, the forearm, the cuff, five bands on the socks, the pants' leg hem
  CLOTH   how loose each point is (the hem, the sleeves under the arm): the game sways them with the skater's motion
  GEAR    rigid pieces with their own frames: the glove (a flared cuff with its roll, the backhand in padded pieces,
          four finger rolls in three pieces closed round the shaft, the thumb and its lock, the palm) and the skate (boot
          with toe cap, heel cup, tendon guard, tongue and laces, the white holder and the steel)
Units: the game's player size s (1 = 1.6 ft); the bind pose's feet at the origin, x forward, y to his left, z up.
Usage: imported by make_pack.py (build), or  python3 tools/make_skater.py OUTDIR
"""
import os, sys, struct, math, time
import numpy as np
from skimage import measure
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_bodies import taubin, vnormals, split_by, smin

def nrm(v): v = np.asarray(v, float); return v / np.linalg.norm(v, axis=-1, keepdims=True)
def smax(a, b, k): return -smin(-a, -b, k)
def smooth01(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)

# ------------------------------------------------------------------ the bind pose: the game's skeleton in a skating crouch
BIND_LEAN = .5                     # the chest's lean forward (radians); the pelvis takes .35 of it
PELVIS_K = .35
def rot_pitch(a):                  # the game's pitch(): +a tips z toward +x
    c, s = math.cos(a), math.sin(a); return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])   # (columns: x, y, z axes)
def frame(xd, hinge):              # a bone's frame: x along it, z its hinge, y = z x x
    X = nrm(xd); Z = nrm(hinge - X * (hinge @ X)); Y = np.cross(Z, X); return np.stack([X, Y, Z], 1)

def skeleton():
    S = {}
    HIPX, HIPZ = -.12, 2.0
    S['HC'] = np.array([HIPX, 0, HIPZ]); S['T0'] = np.array([HIPX, 0, HIPZ + .05])
    S['Rp'] = rot_pitch(BIND_LEAN * PELVIS_K); S['Rc'] = rot_pitch(BIND_LEAN)
    Rc = S['Rc']; T0 = S['T0']
    tor = lambda p: T0 + Rc @ np.asarray(p, float)
    for sg, nm in ((1, 'L'), (-1, 'R')):
        H = np.array([HIPX, .25 * sg, HIPZ]); A = np.array([-.05, .46 * sg, .3])
        d = A - H; L = np.linalg.norm(d); mid = (H + A) / 2; fwd = nrm(np.cross(np.cross(d, [1, 0, 0]), d)) * -1
        fwd = nrm(np.array([1, 0, 0]) - nrm(d) * (nrm(d) @ [1, 0, 0])); off = math.sqrt(max(0, 1 - (L / 2) ** 2))
        K = mid + fwd * off
        S['H' + nm], S['K' + nm], S['A' + nm] = H, K, A
        SH = tor([0, .5 * sg, 1.22]); du = Rc @ nrm([.3, .62 * sg, -.72]); EL = SH + du * .68   # (arms out from his sides: the sleeves clear of the jersey)
        df = Rc @ nrm([.7, -.05 * sg, -.71]); GR = EL + df * .7; WR = EL + df * .4
        S['SH' + nm], S['EL' + nm], S['WR' + nm], S['GR' + nm] = SH, EL, WR, GR
    S['NK'] = tor([0, 0, 1.36])
    return S

BONES = ['PELVIS', 'CHEST', 'CLAV_L', 'CLAV_R', 'UARM_L', 'UARM_R', 'FARM_L', 'FARM_R', 'THIGH_L', 'THIGH_R', 'SHIN_L', 'SHIN_R']
B = {n: i for i, n in enumerate(BONES)}
def bone_frames(S):
    """each bone's bind frame: (origin, rotation with columns x, y, z)"""
    F = {'PELVIS': (S['HC'], S['Rp']), 'CHEST': (S['T0'], S['Rc'])}
    for nm in 'LR':
        sg = 1 if nm == 'L' else -1
        F['CLAV_' + nm] = (S['SH' + nm], S['Rc'])
        du = S['EL' + nm] - S['SH' + nm]; df = S['GR' + nm] - S['EL' + nm]; h = np.cross(du, df)
        F['UARM_' + nm] = (S['SH' + nm], frame(du, h)); F['FARM_' + nm] = (S['EL' + nm], frame(df, h))
        dt = S['K' + nm] - S['H' + nm]; ds = S['A' + nm] - S['K' + nm]; h = np.cross(dt, ds)
        F['THIGH_' + nm] = (S['H' + nm], frame(dt, h)); F['SHIN_' + nm] = (S['K' + nm], frame(ds, h))
    return F

# ------------------------------------------------------------------ shapes
def loc(P, O, R): return (P - O) @ R          # a point in a frame's own coordinates
def sd_ell(Q, c, r):
    r = np.asarray(r, float); q = (Q - c) / r; k0 = np.linalg.norm(q, axis=-1); k1 = np.linalg.norm((Q - c) / r ** 2, axis=-1)
    return k0 * (k0 - 1) / np.maximum(k1, 1e-9)
def sd_box(Q, c, h, r):                        # a rounded box: centre, half sizes, corner radius
    q = np.abs(Q - c) - (np.asarray(h) - r); return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(np.max(q, -1), 0) - r
def sd_cone(Q, a, b, ra, rb):                  # a capsule whose radius runs ra..rb
    a = np.asarray(a, float); b = np.asarray(b, float); ba = b - a; t = np.clip(((Q - a) @ ba) / (ba @ ba), 0, 1)
    return np.linalg.norm(Q - (a + t[..., None] * ba), axis=-1) - (ra + (rb - ra) * t)
def sd_loftz(Q, keys):
    """sections up local z: (z, x offset, half depth, half width, exponent); flat ends"""
    ks = np.array(keys, float); z = Q[..., 2]
    x0, a, b, n = [np.interp(z, ks[:, 0], ks[:, k]) for k in (1, 2, 3, 4)]
    r = (np.abs((Q[..., 0] - x0) / a) ** n + np.abs(Q[..., 1] / b) ** n) ** (1 / n)
    return np.maximum((r - 1) * np.minimum(a, b) * .92, np.maximum(ks[0, 0] - z, z - ks[-1, 0]))

# the jersey (chest frame: z up the spine from just above the hips): straight and fairly loose to the hem, the chest
# protector under it, square over the shoulder pads, in to the collar
# (an NHL player in his gear is big up top: the pads square his shoulders well out past his own, the sweater hangs
# from them roomy and straight - not fitted to him)
JERSEY = [(-.3, -.03, .35, .5, 2.6), (-.12, -.03, .34, .485, 2.6), (.15, -.02, .315, .45, 2.5), (.45, -.005, .32, .46, 2.5), (.72, .02, .345, .495, 2.7),
          (.95, .01, .34, .535, 3.0), (1.1, 0, .305, .55, 3.2), (1.22, 0, .24, .45, 2.7), (1.3, .005, .185, .27, 2.3), (1.38, .01, .155, .185, 2.1), (1.47, .015, .14, .158, 2.0)]   # (up to a neck guard: like the PS2 games, no bare neck)
# the breezers' girdle (pelvis frame, z up from the hip joints): narrow at the crotch, widest over the hip pads
PANTS = [(-.44, -.02, .23, .27, 2.2), (-.36, -.01, .32, .44, 2.5), (-.18, 0, .36, .5, 2.8), (.05, 0, .355, .5, 2.8), (.28, 0, .325, .46, 2.6)]

PADN = []
def parts(S):
    global S_; S_ = S
    F = bone_frames(S); P_ = []; PADN.clear()
    def add(name, bone, f, pad=False): P_.append((name, bone, f)); PADN.append(pad)
    Oc, Rc = F['CHEST']; Op, Rp = F['PELVIS']
    add('jersey', 'CHEST', lambda P: sd_loftz(loc(P, Oc, Rc), JERSEY))
    add('jersey', 'CHEST', lambda P: np.maximum(sd_loftz(loc(P, Oc, Rc), JERSEY), 1.2 - loc(P, Oc, Rc)[..., 2]), True)   # (the collar and neck guard)
    add('jersey', 'CHEST', lambda P: sd_ell(loc(P, Oc, Rc), [-.08, 0, .96], [.29, .46, .3]))                        # the upper back over the pads
    add('jersey', 'CHEST', lambda P: sd_ell(loc(P, Oc, Rc), [.11, 0, .78], [.27, .4, .23]), True)                        # the chest protector
    for sg in (1, -1):
        add('jersey', 'CHEST', lambda P, sg=sg: sd_ell(loc(P, Oc, Rc), [0, .48 * sg, 1.13], [.28, .22, .17]), True)     # the shoulder caps
    add('pants', 'PELVIS', lambda P: sd_loftz(loc(P, Op, Rp), PANTS))
    for nm in 'LR':
        sg = 1 if nm == 'L' else -1
        add('pants', 'PELVIS', lambda P, sg=sg: sd_ell(loc(P, Op, Rp), [0, .42 * sg, -.08], [.27, .14, .24]), True)  # hip pads
        Ot, Rt = F['THIGH_' + nm]; Os, Rs = F['SHIN_' + nm]
        # the breezer leg: from the hip to just above the knee, a little wider at the hem; the thigh guard in front
        add('pantleg', 'THIGH_' + nm, lambda P, Ot=Ot, Rt=Rt, sg=sg: np.maximum(sd_cone(loc(P, Ot, Rt), [0, 0, .02 * sg], [.64, 0, .025 * sg], .29, .275), loc(P, Ot, Rt)[..., 0] - .64))
        add('pantleg', 'THIGH_' + nm, lambda P, Ot=Ot, Rt=Rt: sd_ell(loc(P, Ot, Rt), [.34, -.07, 0], [.28, .1, .2]), True) # (its y: toward the front of the leg)
        # the sock over the shin guard: under the breezer, over the knee cap, the shin shell, the calf, into the boot
        add('sock', 'THIGH_' + nm, lambda P, Ot=Ot, Rt=Rt: sd_cone(loc(P, Ot, Rt), [.52, 0, 0], [1.0, 0, 0], .2, .205))
        add('sock', 'SHIN_' + nm, lambda P, Os=Os, Rs=Rs: sd_cone(loc(P, Os, Rs), [0, 0, 0], [1.04, 0, 0], .205, .108))
        add('sock', 'SHIN_' + nm, lambda P, Os=Os, Rs=Rs: sd_ell(loc(P, Os, Rs), [.0, -.11, 0], [.14, .1, .165]), True)    # the knee cap
        add('sock', 'SHIN_' + nm, lambda P, Os=Os, Rs=Rs: sd_ell(loc(P, Os, Rs), [.4, -.07, 0], [.36, .08, .14]), True)    # the shin shell
        add('sock', 'SHIN_' + nm, lambda P, Os=Os, Rs=Rs: sd_ell(loc(P, Os, Rs), [.3, .065, 0], [.25, .12, .14]))     # the calf
        # the sleeve: over the shoulder cap, the elbow pad (a cap round the point of the elbow), tapering to the cuff
        Ou, Ru = F['UARM_' + nm]; Of, Rf = F['FARM_' + nm]
        add('sleeve', 'UARM_' + nm, lambda P, Ou=Ou, Ru=Ru: sd_cone(loc(P, Ou, Ru), [.04, 0, 0], [.68, 0, 0], .22, .19))
        add('sleeve', 'UARM_' + nm, lambda P, Ou=Ou, Ru=Ru: sd_ell(loc(P, Ou, Ru), [.4, .06, 0], [.22, .1, .15]))      # (loose under the arm)
        add('sleeve', 'FARM_' + nm, lambda P, Of=Of, Rf=Rf: sd_ell(loc(P, Of, Rf), [.0, -.07, 0], [.16, .13, .17]), True)    # the elbow pad, behind the joint
        add('sleeve', 'FARM_' + nm, lambda P, Of=Of, Rf=Rf: np.maximum(sd_cone(loc(P, Of, Rf), [0, 0, 0], [.42, 0, 0], .18, .155), loc(P, Of, Rf)[..., 0] - .42))
    return P_

# ------------------------------------------------------------------ the body underneath: BaseHuman, posed into the bind pose
BODY = None
# how far the kit stands off his skin (game units): the jersey over the pads, the sleeves over the elbow pads, the
# breezers (big), the socks over the shin guards
T_TORSO, T_UARM, T_FARM, T_THIGH, T_SHIN = .095, .095, .07, .16, .08
def kit(P, S):
    """his skin pushed out by the kit's thickness, cut off at the collar, the cuffs (into the gloves) and the boots"""
    sd, i0, w, I = BODY.query(P)
    pw = (BODY.part[I] * w[..., None]).sum(1)                              # (torso, arm, leg: smooth across the joins)
    bw = (BODY.bw[I] * w[..., None]).sum(1); bsum = lambda pre: sum(bw[:, BODY.bone(b)] for b in BODY.bones if b.startswith(pre))
    th, ca = bsum('thigh'), bsum(('calf', 'foot', 'toes')); ua, fa = bsum('upperarm'), bsum(('lowerarm', 'hand', 'thumb', 'index', 'middle', 'ring', 'pinky'))
    F = bone_frames(S); Oc, Rc = F['CHEST']; P2 = P.reshape(-1, 3); zc = loc(P2, Oc, Rc)[:, 2]
    hang = smooth01((.35 - zc) / .55)                                          # (the jersey hangs loose from the belly down, over the breezers)
    t = pw[:, 0] * (T_TORSO + .13 * hang) + (ua * T_UARM + fa * T_FARM) + (th * (T_THIGH - .05 * hang) + ca * T_SHIN)
    g = sd.reshape(-1) - t
    g = np.maximum(g, loc(P2, Oc, Rc)[:, 2] - 1.4)                              # (the neck and head: the collar's, and the game's head)
    for nm in 'LR':
        sg = 1 if nm == 'L' else -1; Of, Rf = F['FARM_' + nm]; Os, Rs = F['SHIN_' + nm]
        mine = np.sign(P2[:, 1]) == sg
        g = np.where(mine & (pw[:, 1] > .5), np.maximum(g, loc(P2, Of, Rf)[:, 0] - .42), g)
        g = np.where(mine & (pw[:, 2] > .5), np.maximum(g, loc(P2, Os, Rs)[:, 0] - 1.04), g)
    return g.reshape(P.shape[:-1])
PADS = ('cap', 'protector', 'hip', 'guard', 'knee', 'shell', 'elbow', 'collar')

def field(P, ps, want=False):
    ds = [f(P) for _, _, f in ps]; names = [n for n, _, _ in ps]; bones = [b for _, b, _ in ps]
    def grp(sel, k):
        out = None
        for d, n, b in zip(ds, names, bones):
            if sel(n, b): out = d if out is None else smin(out, d, k)
        return out
    jersey = grp(lambda n, b: n == 'jersey', .07); pants = grp(lambda n, b: n == 'pants', .05)
    body = smin(jersey, pants, .01)
    for side in 'LR':
        leg = grp(lambda n, b: n == 'pantleg' and b.endswith(side), .05)
        sock = grp(lambda n, b: n == 'sock' and b.endswith(side), .04)
        arm = grp(lambda n, b: n == 'sleeve' and b.endswith(side), .05)
        body = smin(body, leg, .05); body = smin(body, sock, .012); body = smin(body, arm, .07)
    if BODY is not None:
        # the kit over his real shape, blended with the drawn one: mostly his (shoulders, chest, arms, thighs, calves), but
        # the jersey's hem hangs straight and the breezers stay boxy as the drawn shapes have them; the pads on top
        F = bone_frames(S_); Oc, Rc = F['CHEST']; zc = loc(P.reshape(-1, 3), Oc, Rc)[:, 2].reshape(P.shape[:-1])
        mix = .75 - .45 * smooth01((.35 - zc) / .5) * smooth01((zc + .9) / .3)
        k = kit(P, S_); body = body * (1 - mix) + k * mix
        pads = [d for d, n in zip(ds, PADN) if n]
        for d in pads: body = smin(body, d, .04)
    if want: return body, np.stack(ds, 1)
    return body

# ------------------------------------------------------------------ the rig: weights by each joint's bend plane
def joint_blend(P, J, d_par, d_ch, w):
    """0 on the parent's side of the joint's bend plane, 1 on the child's, a smooth band of half width w"""
    n = nrm(nrm(d_par) + nrm(d_ch)); return smooth01(((P - J) @ n) / (2 * w) + .5)

def weights(S, V, reg):
    """up to four bones a point: reg says which part of him it is (0 torso/pants, 1 arm, 2 leg) and side (+-1)"""
    F = bone_frames(S); W = np.zeros((len(V), len(BONES)))
    Oc, Rc = F['CHEST']
    zc = loc(V, Oc, Rc)[:, 2]
    chest = smooth01((zc - .25) / .45)                    # the belly shares pelvis and chest
    kind, side = reg[:, 0], reg[:, 1]
    tor = kind == 0
    W[tor, B['PELVIS']] = 1 - chest[tor]; W[tor, B['CHEST']] = chest[tor]
    for sg, nm in ((1, 'L'), (-1, 'R')):
        H, K, A = S['H' + nm], S['K' + nm], S['A' + nm]; SH, EL, GR = S['SH' + nm], S['EL' + nm], S['GR' + nm]
        # the leg: pelvis | thigh | shin
        m = (kind == 2) & (side == sg); P = V[m]
        hip = joint_blend(P, H + (K - H) * .02, np.array([0, 0, -1.0]), K - H, .17)
        knee = joint_blend(P, K, K - H, A - K, .13)
        zp = loc(P, Oc, Rc)[:, 2]; ch = smooth01((zp - .25) / .45)
        W[m, B['PELVIS']] = (1 - hip) * (1 - ch); W[m, B['CHEST']] = (1 - hip) * ch
        W[m, B['THIGH_' + nm]] = hip * (1 - knee); W[m, B['SHIN_' + nm]] = hip * knee
        # the arm: chest | clavicle | upper arm | forearm
        m = (kind == 1) & (side == sg); P = V[m]
        sh = joint_blend(P, SH + (EL - SH) * .05, SH - (Oc + Rc @ [0, 0, 1.0]), EL - SH, .14)
        el = joint_blend(P, EL, EL - SH, GR - EL, .1)
        near = smooth01(1 - np.linalg.norm(P - SH, axis=1) / .45)       # (the shoulder cap: the clavicle; further in, the chest)
        W[m, B['CHEST']] = (1 - sh) * (1 - near); W[m, B['CLAV_' + nm]] = (1 - sh) * near
        W[m, B['UARM_' + nm]] = sh * (1 - el); W[m, B['FARM_' + nm]] = sh * el
    # the torso's shoulders follow the clavicles too (the jersey over the shoulder pads)
    for sg, nm in ((1, 'L'), (-1, 'R')):
        m = tor & (np.sign(V[:, 1]) == sg); P = V[m]; SH = S['SH' + nm]
        near = smooth01(1 - np.linalg.norm(P - SH, axis=1) / .4) * smooth01((np.abs(P[:, 1]) - .12) / .2)
        take = W[m, B['CHEST']] * near; W[m, B['CHEST']] -= take; W[m, B['CLAV_' + nm]] += take
    idx = np.argsort(-W, 1)[:, :4]; w4 = np.take_along_axis(W, idx, 1); w4 = w4 / np.maximum(w4.sum(1, keepdims=True), 1e-9)
    return idx, w4

HEM = -.33                         # the jersey's hem (chest frame): over the real body the drawn jersey and pants no longer say where
def jersey_side(V, F_):
    """> 0 on the jersey: above the hem and on the torso's side of both hips' bend planes (so not over his thighs in
    the crouch); in game units, so the hem's stripes keep their width all round"""
    S = S_; zc = loc(V, *F_['CHEST'])[:, 2]; out = zc - HEM
    for nm in 'LR':
        H, K = S['H' + nm], S['K' + nm]; J = H + (K - H) * .02; n = nrm(nrm(np.array([0, 0, -1.0])) + nrm(K - H))
        dp = -((V - J) @ n) + .1; near = np.linalg.norm(V - H, axis=1) < np.linalg.norm(V - S['H' + ('R' if nm == 'L' else 'L')], axis=1)
        out = np.where(near, np.minimum(out, dp), out)
    return out
def owner(V, D, names, F_):
    """which part each point is: the nearest drawn shape, except that on the real body the jersey is his torso above
    the hem, and nothing else"""
    own = np.argmin(D, 1)
    if BODY is None: return own
    nm = list(names); tj = nm.index('jersey'); tp = nm.index('pants')
    js = jersey_side(V, F_) > 0; n = names[own]
    own = np.where(js & np.isin(n, ['jersey', 'pants', 'pantleg']), tj, own)
    own = np.where(~js & (n == 'jersey'), tp, own)
    return own

# ------------------------------------------------------------------ materials
MAT = {'jersey': 0, 'stripe': 1, 'trim': 2, 'pants': 3, 'sock': 4, 'collar': 5, 'pantstrim': 6, 'inner': 7,
       'yoke': 8, 'yokeedge': 9, 'forearm': 10, 'cuff': 11, 'vneck': 12, 'upperarm': 13}
# the striping: the hem's and the elbows' stripe sets each cut in six narrow bands, the socks' in five, every band its own
# slot - so each sweater's stripes are the game's to colour (one wide band, two thin with the body between, three, ...)
for i in range(6): MAT['hem%d' % i] = 14 + i; MAT['elb%d' % i] = 20 + i
for i in range(5): MAT['sock%d' % i] = 26 + i
# the sweater's design, as NHL sweaters are cut (the game colours each part per team: a yoke and dark forearms in one
# style, the body's colour in another): chest-frame heights. The yoke's edge: Y0 at the front's middle, lower over the
# shoulders and down the upper arm, higher across the back (over the nameplate); a stripe just under it. The collar,
# with a V notched down the front: its insert (the body's colour on a yoked sweater) holds the league's shield and the laces
Y0, YEDGE, COLLAR_Z = 1.1, .055, 1.37
HEM_TH = [-.27 + .04 * i for i in range(7)]               # the hem's six bands, up from the hem (each about .8")
SLV_TH = [1.08 + .5 / 6 * i for i in range(7)] + [1.88]   # (along the arm, 1 at the elbow) six bands below the elbow | forearm | cuff
SOCK_TH = [.27 + .05 * i for i in range(6)]               # (up the sock, from the boot) its five bands
def yoke_scalar(V, F_):
    """>= Y0 on the yoke: the chest frame's height, raised .2 over the shoulders and arms, lowered .11 across the back
    (so the yoke's edge runs well above the crest, down a third of the upper arm, and over the nameplate behind)"""
    q = loc(V, *F_['CHEST']); xc, yc, zc = q[:, 0], q[:, 1], q[:, 2]
    sides = smooth01((np.abs(yc) - .25) / .4); back = smooth01(-xc / .2) * (1 - smooth01((np.abs(yc) - .3) / .25))
    return zc + .2 * sides - .11 * back
VDIP, VW = .25, .15
def collar_scalar(V, F_):
    """>= COLLAR_Z on the collar and its V: the chest frame's height, with a V notched VDIP down the front"""
    q = loc(V, *F_['CHEST']); xc, yc, zc = q[:, 0], q[:, 1], q[:, 2]
    return zc + VDIP * np.clip(1 - np.abs(yc) / VW, 0, 1) * smooth01(xc / .1)
def build(S, vox):
    t0 = time.time(); ps = parts(S); F_ = bone_frames(S)
    pts = np.array([S[k] for k in ('HC', 'T0', 'NK', 'SHL', 'SHR', 'GRL', 'GRR', 'AL', 'AR')]); lo = pts.min(0) - .45; hi = pts.max(0) + .45
    lo[2] = .1
    xs, ys, zs = [np.arange(lo[i], hi[i], vox) for i in range(3)]
    G = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1).reshape(-1, 3)
    vol = np.concatenate([field(G[i:i + 250000], ps) for i in range(0, len(G), 250000)]).reshape(len(xs), len(ys), len(zs))
    V, F, _, _ = measure.marching_cubes(vol, 0, spacing=(vox, vox, vox)); V = V + lo; F = F.copy()
    V, L = taubin(V, F, 8)
    names = np.array([n for n, _, _ in ps]); bones = [b for _, b, _ in ps]
    # clean edges between parts of a different colour: cut where the two shapes are equally near
    seam = np.zeros(len(V), bool)
    for A_, B_ in (({'pantleg'}, {'sock'}), ({'jersey'}, {'pants'}), ({'jersey'}, {'pantleg'}), ({'pants'}, {'pantleg'})):
        _, D = field(V, ps, True); own = names[owner(V, D, names, F_)]
        ia = np.isin(names, list(A_)); ib = np.isin(names, list(B_)); sc = D[:, ia].min(1) - D[:, ib].min(1)
        if BODY is not None and 'jersey' in A_: sc = jersey_side(V, F_)
        inn = np.isin(own, list(A_ | B_)); n0 = len(V)
        V, (sm_,), _, F = split_by(V, F, [seam.astype(float)], sc, [0.0], lambda t, k: k < n0 and inn[k])
        seam = sm_ > .5; seam[n0:] = True
    _, L = taubin(V, F, 0)
    _, D = field(V, ps, True); own = owner(V, D, names, F_); pname = names[own]; pbone = np.array([bones[k] for k in own])
    sideof = np.array([1 if b.endswith('_L') else -1 if b.endswith('_R') else 0 for b in pbone])
    kind = np.where(np.isin(pname, ['sleeve']), 1, np.where(np.isin(pname, ['pantleg', 'sock']), 2, 0))
    sideof = np.where(kind == 0, 0, sideof)
    # the band scalar for each region, and the region (1 torso, 2 pants, 3/4 sleeve L/R, 5/6 pant leg, 7/8 sock)
    Oc, Rc = F_['CHEST']; zc = loc(V, Oc, Rc)[:, 2]
    regn = np.where(pname == 'jersey', 1, np.where(pname == 'pants', 2, 0))
    f = np.where(regn == 1, zc if BODY is None else HEM + jersey_side(V, F_), 0.0)
    for sg, nm in ((1, 'L'), (-1, 'R')):
        k = 0 if nm == 'L' else 1
        SH, EL, GR = S['SH' + nm], S['EL' + nm], S['GR' + nm]; H, K, A = S['H' + nm], S['K' + nm], S['A' + nm]
        m = (pname == 'sleeve') & (sideof == sg)
        u_up = ((V[m] - SH) @ nrm(EL - SH)) / .68; u_fa = ((V[m] - EL) @ nrm(GR - EL)) / .4
        el = ((V[m] - EL) @ nrm(nrm(EL - SH) + nrm(GR - EL)))
        u = np.where(el < 0, np.clip(u_up, -.5, 1), 1 + np.clip(u_fa, 0, 1.2))
        f[m] = 10 + 10 * k + u; regn[m] = 3 + k
        m = (pname == 'pantleg') & (sideof == sg); f[m] = 30 + 10 * k + ((V[m] - H) @ nrm(K - H)); regn[m] = 5 + k
        m = (pname == 'sock') & (sideof == sg)
        ts = np.where(((V[m] - K) @ nrm(nrm(K - H) + nrm(A - K))) < 0, ((V[m] - K) @ nrm(K - H)), ((V[m] - K) @ nrm(A - K)))
        f[m] = 50 + 10 * k + ts; regn[m] = 7 + k
    # smooth the band scalars along their own surface (no kinks at the joints: straight stripe edges)
    for r in range(1, 9):
        mm = (regn == r).astype(float)
        if not mm.any(): continue
        for _ in range(6):
            num = L @ (f * mm); den = L @ mm; ok_ = (mm > 0) & (den > 0); f = np.where(ok_, .5 * f + .5 * num / np.maximum(den, 1e-9), f)
    reg2 = np.stack([kind, sideof], 1)
    bi, bw = weights(S, V, reg2)
    # how loose: the hem (most), the jersey's lower half, the sleeves under the arm
    loose = np.where(regn == 1, smooth01((.45 - zc) / .7) ** 1.3, 0.0)
    for sg, nm in ((1, 'L'), (-1, 'R')):
        m = (regn == (3 if nm == 'L' else 4)); SH, EL = S['SH' + nm], S['EL' + nm]
        under = np.clip(-(V[m] - (SH + EL) / 2) @ (Rc @ [0, 0, 1.0]) / .2, 0, 1)
        loose[m] = .35 * under * smooth01(1 - np.abs(f[m] - (10 + (0 if nm == 'L' else 10) + .5)) / .5)
    for _ in range(3): loose = .5 * loose + .5 * (L @ loose)
    # cut the yoke's edge (and its stripe) and the collar in, along their own lines; then the stripes
    gy = yoke_scalar(V, F_); gc = collar_scalar(V, F_)
    attrs = [vnormals(V, F), bi[:, 0].astype(float), bi[:, 1].astype(float), bi[:, 2].astype(float), bi[:, 3].astype(float), bw[:, 0], bw[:, 1], bw[:, 2], bw[:, 3], regn.astype(float), loose, seam.astype(float)]
    def cut(V, F, attrs, sc, TH, regs):
        rg = list(attrs[9]); sm = list(attrs[11]); n0 = len(rg)
        def ok(t, k): return k >= n0 or (sm[k] < .5 and int(round(rg[k])) in regs)
        return split_by(V, F, attrs, sc, TH, ok, disc=(1, 2, 3, 4, 9, 11))
    V, (*attrs, f, gc), gy, F = cut(V, F, attrs + [f, gc], gy, [Y0 - YEDGE, Y0], (1, 3, 4))
    V, (*attrs, f, gy), gc, F = cut(V, F, attrs + [f, gy], gc, [COLLAR_Z], (1,))
    TH = HEM_TH + [o + x for o in (10, 20) for x in SLV_TH] + [o + x for o in (30, 40) for x in (.56, .62)] + [o + x for o in (50, 60) for x in SOCK_TH]
    def group(t): return (1,) if t < 5 else (3, 4) if t < 28 else (5, 6) if t < 48 else (7, 8)
    rg = list(attrs[9]); sm = list(attrs[11])
    def ok(t, k):
        if k >= len(rg): return True
        if sm[k] > .5: return False
        return int(round(rg[k])) in group(t)
    seam = attrs[11] > .5
    V2, (N2, b0, b1, b2, b3, w0, w1, w2, w3, rgv, lo2, _sm, gy2, gc2), f2, F2 = split_by(V, F, attrs + [gy, gc], f, TH, ok, disc=(1, 2, 3, 4, 9, 11))
    N2 = nrm(N2); bi2 = np.stack([b0, b1, b2, b3], 1).round().astype(int); bw2 = np.stack([w0, w1, w2, w3], 1); bw2 /= np.maximum(bw2.sum(1, keepdims=True), 1e-9)
    rgv = np.round(rgv).astype(int)
    seamF = np.concatenate([seam, np.zeros(len(V2) - len(seam), bool)])[F2]
    cr = rgv[F2]; creg = np.array([np.bincount(r[~s] if (~s).any() else r).argmax() for r, s in zip(cr, seamF)])
    fv = f2[F2]; sel = (cr == creg[:, None]) & ~seamF; sel[~sel.any(1)] = (cr == creg[:, None])[~sel.any(1)]
    cen = (fv * sel).sum(1) / np.maximum(sel.sum(1), 1)
    mat = np.full(len(F2), MAT['jersey'])
    j = creg == 1
    for i in range(6): mat[j & (cen >= HEM_TH[i]) & (cen < HEM_TH[i + 1])] = MAT['hem%d' % i]
    for o in (10, 20):
        m = (creg >= 3) & (creg <= 4) & (cen > o - 2) & (cen < o + 8); p = cen - o
        for i in range(6): mat[m & (p >= SLV_TH[i]) & (p < SLV_TH[i + 1])] = MAT['elb%d' % i]
        mat[m & (p >= SLV_TH[6]) & (p < SLV_TH[7])] = MAT['forearm']; mat[m & (p >= SLV_TH[7])] = MAT['cuff']
    # the yoke and its stripe (over the body's colour only: never the bands), then the collar over everything
    cg = gy2[F2].mean(1); cc = gc2[F2].mean(1); up = (creg == 1) | (creg == 3) | (creg == 4)
    mat[up & (mat == MAT['jersey']) & (cg >= Y0)] = MAT['yoke']; mat[up & (mat == MAT['jersey']) & (cg >= Y0 - YEDGE) & (cg < Y0)] = MAT['yokeedge']
    mat[(creg >= 3) & (creg <= 4) & (mat == MAT['jersey'])] = MAT['upperarm']   # (the rest of the sleeve above the elbow stripes)
    mat[j & (cc >= COLLAR_Z)] = MAT['collar']
    cz_ = (V2[F2].mean(1) - F_['CHEST'][0]) @ F_['CHEST'][1][:, 2]          # (the chest frame's own height)
    mat[j & (cc >= COLLAR_Z) & (cz_ < COLLAR_Z - .03)] = MAT['vneck']
    mat[creg == 2] = MAT['pants']
    for o in (30, 40):
        m = (creg >= 5) & (creg <= 6) & (cen > o - 3) & (cen < o + 3); p = cen - o
        mat[m] = MAT['pants']; mat[m & (p >= .56) & (p < .62)] = MAT['pantstrim']; mat[m & (p >= .62)] = MAT['inner']
    for o in (50, 60):
        m = (creg >= 7) & (creg <= 8) & (cen > o - 3) & (cen < o + 3); p = cen - o
        mat[m] = MAT['sock']
        for i in range(5): mat[m & (p >= SOCK_TH[i]) & (p < SOCK_TH[i + 1])] = MAT['sock%d' % i]
    # ambient occlusion from the field
    ao = np.zeros(len(V2))
    for h, wt in ((.04, 1), (.09, .7), (.17, .45), (.3, .25)):
        d = np.concatenate([field(V2[i:i + 200000] + N2[i:i + 200000] * h, ps) for i in range(0, len(V2), 200000)]); ao += wt * np.clip(h - d, 0, None) / h
    ao = np.clip(1 - .45 * ao, .45, 1)
    print('  skater voxel %.3f: %d points, %d triangles, %.1fs' % (vox, len(V2), len(F2), time.time() - t0))
    return dict(V=V2, N=N2, F=F2, bi=bi2, bw=bw2, mat=mat, ao=ao, loose=np.clip(lo2, 0, 1))

# ------------------------------------------------------------------ decals: where the crest, numbers, name and lace sit
def ray_hit(ps, o, d, maxt=1.5):
    o = np.asarray(o, float); d = nrm(d); t = 0.0; last = field(o[None], ps)[0]
    while t < maxt:
        t2 = t + .01; v = field((o + d * t2)[None], ps)[0]
        if last < 0 <= v:
            a, b = t, t2
            for _ in range(30):
                m = (a + b) / 2; (a, b) = (m, b) if field((o + d * m)[None], ps)[0] < 0 else (a, m)
            p = o + d * (a + b) / 2; e = 1e-3
            n = nrm(np.array([field((p + [e, 0, 0])[None], ps)[0] - field((p - [e, 0, 0])[None], ps)[0], field((p + [0, e, 0])[None], ps)[0] - field((p - [0, e, 0])[None], ps)[0],
                              field((p + [0, 0, e])[None], ps)[0] - field((p - [0, 0, e])[None], ps)[0]]))
            return p, n
        last = v; t = t2
    return o + d * maxt, d
def anchors(S, lod):
    ps = parts(S); F_ = bone_frames(S); Oc, Rc = F_['CHEST']; up = Rc @ [0, 0, 1.0]; fx = Rc @ [1.0, 0, 0]
    out = []
    def put(kind, o, d, upv):
        p, n = ray_hit(ps, o, d); u = nrm(upv - n * (upv @ n)); r = nrm(np.cross(u, n))
        k = int(np.argmin(np.linalg.norm(lod['V'] - p, axis=1))); out.append((kind, lod['bi'][k], lod['bw'][k], p, n, r, u))
    tor = lambda q: Oc + Rc @ np.asarray(q, float)
    put(0, tor([0, 0, .72]), fx, up); put(1, tor([0, 0, .62]), -fx, up); put(2, tor([0, 0, .965]), -fx, up); put(3, tor([0, 0, 1.27]), fx, up)
    for k, nm in enumerate('LR'):
        sg = 1 if nm == 'L' else -1; SH, EL = S['SH' + nm], S['EL' + nm]; c = SH + (EL - SH) * .42; du = nrm(EL - SH)
        out_d = nrm(np.cross(du, [1.0, 0, 0]) * -sg); put(4 + k, c, out_d, du * -1)
    return out

# ------------------------------------------------------------------ the gear: glove and skate (rigid, their own frames)
def _rrect(y, z, hy, hz, rc):
    qy = np.abs(y) - (hy - rc); qz = np.abs(z) - (hz - rc)
    return np.sqrt(np.maximum(qy, 0) ** 2 + np.maximum(qz, 0) ** 2) + np.minimum(np.maximum(qy, qz), 0) - rc
def _arc(Q, R, a0, a1, r0, r1, yc):
    """a piece of a finger roll curled round the shaft (the y axis): from angle a0 to a1 (degrees, from +x toward +z)"""
    p0 = np.array([R * np.cos(np.radians(a0)), yc, R * np.sin(np.radians(a0))]); p1 = np.array([R * np.cos(np.radians(a1)), yc, R * np.sin(np.radians(a1))])
    return sd_cone(Q, p0, p1, r0, r1)
GLOVE_K = .82   # (the glove's size: it was built a little big beside him; the sleeve under its cuff is only about .14 round)
def glove_field(Q):
    """the glove at GLOVE_K of its build below (the shaft's hole kept the stick's size)"""
    x, z = Q[..., 0], Q[..., 2]
    return smax(_glove_field(Q / GLOVE_K) * GLOVE_K, -(np.sqrt(x ** 2 + z ** 2) - .045), .005)
def glove_mats(V): return _glove_mats(V / GLOVE_K)
def _glove_field(Q):
    """the left glove in its grip frame: x along the forearm toward the knuckles, y along the stick through the fist,
    z the back of the hand (up). The shaft runs along y through the origin; the forearm comes in along -x through it.
    As an NHL glove is made: a wide cuff round the sleeve, a little flared, rolled at its mouth; the backhand in puffy
    pads, two across and three down; four big finger rolls, each in three padded pieces, curled round the shaft; a
    two-piece thumb with its lock; the palm's leather under the shaft"""
    x, y, z = Q[..., 0], Q[..., 1], Q[..., 2]
    # the cuff: round the forearm's line (the sleeve, about .2 across, goes in under it), wider toward its mouth, closed
    k = 1 + .09 * smooth01((-.22 - x) / .25)
    cuff = np.maximum(_rrect(y, z, .226 * k, .218 * k, .1), np.maximum(-.47 - x, x + .15))
    roll = np.maximum(_rrect(y, z, .244 * k, .236 * k, .11), np.abs(x + .447) - .026)
    cuff = smin(cuff, roll, .012)
    wrist = np.maximum(_rrect(y, z - .02, .2, .185, .09), np.maximum(-.24 - x, x + .08))
    # the backhand: a base, and over it the puffy pads (two across, three down: creased between them)
    back = sd_box(Q, [-.09, 0, .06], [.12, .175, .075], .05)
    for xc in (-.17, -.098, -.026):
        for yc in (-.088, .088):
            back = np.minimum(back, sd_box(Q, [xc, yc, .122], [.034, .084, .088], .032))
    palm = sd_box(Q, [-.08, 0, -.05], [.1, .175, .07], .05)
    d = smin(cuff, wrist, .04); d = smin(d, back, .02); d = smin(d, palm, .03)
    # the four fingers: big padded rolls, each in three pieces curled round the shaft, side by side
    for yc in (-.138, -.046, .046, .138):
        R = .116
        f = np.minimum(np.minimum(_arc(Q, R, 84, 40, .05, .047, yc), _arc(Q, R, 33, -11, .047, .045, yc)), _arc(Q, R, -18, -60, .045, .04, yc))
        d = np.minimum(d, np.maximum(f, np.abs(y - yc) - .045))
    # the thumb: two pieces from the side of the hand round over the first finger, and the lock at its root
    t1 = sd_cone(Q, [-.13, -.19, .09], [-.035, -.222, .07], .056, .05)
    t2 = sd_cone(Q, [-.028, -.224, .064], [.062, -.2, .002], .048, .042)
    lock = sd_ell(Q, [-.15, -.17, .125], [.065, .05, .045])
    d = smin(d, np.minimum(t1, t2), .015); d = smin(d, lock, .03)
    d = smax(d, -(np.sqrt(x ** 2 + z ** 2) - .044), .006)          # (the shaft's hole)
    return d
def _glove_mats(V):
    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    m = np.zeros(len(V), int)                                       # 0 the glove's colour
    m[x < -.42] = 1                                                # 1 the roll round the cuff's mouth (the trim)
    m[(x > -.4) & (x < -.24) & (np.abs(y) > .2) & (np.abs(z) < .13)] = 2   # 2 the panels on the cuff's sides (the maker's name)
    m[(z < -.07) & (x < .0) & (x > -.2)] = 3                        # 3 the palm (leather)
    return m
def skate_field(Q):
    """the left skate at the ankle: x toward the toe, z up; the ice 0.3 below"""
    x, y, z = Q[..., 0], Q[..., 1], Q[..., 2]
    shell = sd_box(Q, [.07, 0, -.11], [.25, .085, .085], .06)                                     # the boot's lower shell
    toe = sd_ell(Q, [.3, 0, -.135], [.13, .088, .07])                                             # the toe cap
    heel = sd_ell(Q, [-.13, 0, -.07], [.085, .085, .13])                                          # the heel cup
    quarter = sd_cone(Q, [-.02, 0, -.12], [-.03, 0, .2], .118, .112)                              # round the ankle
    tongue = sd_cone(Q, [.12, 0, -.03], [.07, 0, .26], .065, .05)
    tendon = sd_box(Q, [-.16, 0, .19], [.025, .05, .12], .02)                                    # the tendon guard, up the back
    d = smin(shell, toe, .04); d = smin(d, heel, .04); d = smin(d, quarter, .05); d = smin(d, tongue, .03); d = smin(d, tendon, .03)
    d = np.maximum(d, -.215 - z)                                                                  # (the sole, flat)
    holder = np.maximum(sd_box(Q, [.08, 0, -.24], [.3, .03, .035], .02), -sd_box(Q, [.08, 0, -.245], [.12, .05, .02], .01))   # the holder, open between its towers
    steel = sd_box(Q, [.08, 0, -.278], [.33, .009, .022], .009)
    return np.minimum(np.minimum(d, holder), steel)
def skate_mats(V):
    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    m = np.zeros(len(V), int)                                       # 0 the boot (black)
    m[(z < -.205) & (z > -.258)] = 1                                # 1 the holder (white)
    m[z <= -.258] = 2                                               # 2 the steel
    m[(x > .03) & (z > -.04) & (np.abs(y) < .055)] = 3              # 3 the tongue and laces
    m[(x < -.13) & (z > .07)] = 4                                   # 4 the tendon guard (grey)
    return m
def rigid(fieldf, matf, lo, hi, vox):
    xs, ys, zs = [np.arange(lo[i], hi[i], vox) for i in range(3)]
    G = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1)
    V, F, _, _ = measure.marching_cubes(fieldf(G), 0, spacing=(vox, vox, vox)); V = V + lo
    V, _ = taubin(V, F.copy(), 4); N = vnormals(V, F)
    e = 1e-3; Ng = nrm(np.stack([fieldf(V + [e, 0, 0]) - fieldf(V - [e, 0, 0]), fieldf(V + [0, e, 0]) - fieldf(V - [0, e, 0]), fieldf(V + [0, 0, e]) - fieldf(V - [0, 0, e])], 1))
    ao = np.zeros(len(V))
    for h, wt in ((.015, 1), (.04, .6), (.08, .3)): ao += wt * np.clip(h - fieldf(V + Ng * h), 0, None) / h
    ao = np.clip(1 - .45 * ao, .5, 1)
    cen = V[F].mean(1); return V, Ng, F, matf(cen), ao

# ------------------------------------------------------------------ write
def write(path, S, lods, anc, gl, sk):
    out = bytearray(); out += b'CHLS'; out += struct.pack('<IIII', 3, len(lods), len(BONES), 0)
    F_ = bone_frames(S)
    for b in BONES:
        O, R = F_[b]; out += struct.pack('<3f', *O); out += struct.pack('<9f', *R.T.reshape(-1))   # (origin, then the x, y, z axes)
    for k in ('HC', 'T0', 'HL', 'KL', 'AL', 'HR', 'KR', 'AR', 'SHL', 'ELL', 'WRL', 'GRL', 'SHR', 'ELR', 'WRR', 'GRR', 'NK'): out += struct.pack('<3f', *S[k])
    out += struct.pack('<2f', BIND_LEAN, PELVIS_K)
    for L in lods:
        nv = len(L['V']); out += struct.pack('<III', nv, len(L['F']), len(anc))
        rec = np.zeros(nv, dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('b', 'u1', 4), ('w', 'u1', 4), ('ao', 'u1'), ('lo', 'u1'), ('pad', 'u1', 2)])
        w = np.round(L['bw'] * 255).astype(int); w[:, 0] += 255 - w.sum(1)
        rec['p'] = L['V']; rec['n'] = L['N']; rec['b'] = L['bi']; rec['w'] = np.clip(w, 0, 255); rec['ao'] = np.clip(L['ao'] * 255, 0, 255); rec['lo'] = np.clip(L['loose'] * 255, 0, 255)
        out += rec.tobytes(); out += L['F'].astype('<u4').tobytes(); out += L['mat'].astype(np.uint8).tobytes()
        for kind, bi, bw, p, n, r, u in anc:
            w = np.round(np.asarray(bw) * 255).astype(int); w[0] += 255 - w.sum()
            out += struct.pack('<B4B4B', kind, *[int(x) for x in bi], *[int(x) for x in np.clip(w, 0, 255)]); out += struct.pack('<12f', *p, *n, *r, *u)
    for parts_ in (gl, sk):
        out += struct.pack('<I', len(parts_))
        for V, N, F, M, A in parts_:
            out += struct.pack('<II', len(V), len(F)); out += V.astype('<f4').tobytes(); out += N.astype('<f4').tobytes(); out += (A * 255).astype(np.uint8).tobytes()
            out += F.astype('<u4').tobytes(); out += M.astype(np.uint8).tobytes()
    open(path, 'wb').write(bytes(out)); print('  %s: %d KB' % (os.path.basename(path), len(out) // 1024))

def build_skater(outdir):
    global BODY
    S = skeleton(); t0 = time.time()
    import human_body; BODY = human_body.pose(S); print('  BaseHuman posed into the bind pose (%.1fs)' % (time.time() - t0))
    lods = [build(S, v) for v in (.036, .06, .095, .14)]
    anc = anchors(S, lods[0])
    gl = [rigid(glove_field, glove_mats, [-.46, -.29, -.27], [.19, .29, .28], v) for v in (.013, .022, .04)]   # (the box holds all of it, at GLOVE_K, with room round it)
    sk = [rigid(skate_field, skate_mats, [-.26, -.12, -.32], [.48, .12, .35], v) for v in (.013, .024, .05)]
    print('  glove %d / %d, skate %d / %d triangles' % (len(gl[0][2]), len(gl[1][2]), len(sk[0][2]), len(sk[1][2])))
    write(os.path.join(outdir, 'skater3.bin'), S, lods, anc, gl, sk)
    print('  skater built in %.1fs' % (time.time() - t0))
    return S, lods

if __name__ == '__main__':
    od = sys.argv[1] if len(sys.argv) > 1 else '.'; os.makedirs(od, exist_ok=True); build_skater(od)
