#!/usr/bin/env python3
"""The BaseHuman body (tools/data/basehuman.npz, from import_human.py) posed into the game's own skeleton, for the
player models to be built over: the skater's jersey, pants, socks and sleeves follow a real body's shape (chest,
shoulders, arms, hips, thighs, calves) instead of hand-made tubes.

pose(S): moves every point of the human by his own skin weights, each of his bones taking the matching game bone's
place in the bind pose S (scaled along the bone so it fits the game's lengths), and returns a Body: a signed distance
to his skin (negative inside), and for any point the nearest skin point's part of him (torso, arm, leg) and its bones.
Units: the game's (1 = 1.6 ft), x forward, y his left, z up.
"""
import os, numpy as np
from scipy.spatial import cKDTree

SU = 0.48768                       # metres in one game unit
_H = None
def human():
    global _H
    if _H is None:
        D = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'basehuman.npz'))
        H = {k: D[k] for k in D.files}
        g = lambda p: np.stack([-p[..., 1], p[..., 0], p[..., 2]], -1) / SU     # (metres, front -y -> the game's units)
        H['Vg'] = g(H['V'].astype(float)); H['J'] = {str(n): g(p.astype(float)) for n, p in zip(H['jn'], H['jp'])}
        H['W'] = H['bw'].astype(float) / 255; H['bones'] = [str(b) for b in H['bones']]
        _H = H
    return _H

def nrm(v): return v / np.linalg.norm(v, axis=-1, keepdims=True)
def _fr(a, f):
    a = nrm(a); f = nrm(f - a * (f @ a)); return np.stack([a, f, np.cross(a, f)], 1)
def _seg(a, b, A, B, kp, fw):
    """the bone a->b onto A->B: rotated (keeping fw's side), stretched along to fit, kp across"""
    u = b - a; L = np.linalg.norm(u); L2 = np.linalg.norm(B - A); un = u / L
    M = _fr(B - A, fw) @ _fr(u, fw).T @ (kp * np.eye(3) + (L2 / L - kp) * np.outer(un, un)); return M, A - M @ a

TORSO = ('pelvis', 'spine01', 'spine02', 'spine03', 'neck', 'head', 'clavicle')
def part_of(b):
    if b.startswith(TORSO): return 0
    if b.startswith(('thigh', 'calf', 'foot', 'toes')): return 2
    return 1

class Body:
    def __init__(s, V, N, Q, W, bi, bones, mask):
        s.V = V; s.N = N; s.Q = Q
        idx = np.where(mask)[0]; s.P = V[idx]; s.PN = N[idx]; s.t = cKDTree(s.P)
        part = np.array([part_of(b) for b in bones]); W = W[idx]; B_ = bi[idx]
        s.part = np.zeros((len(idx), 3))                          # how much each skin point is torso / arm / leg
        for k in range(4): np.add.at(s.part, (np.arange(len(idx)), part[B_[:, k]]), W[:, k])
        nb = len(bones); s.bw = np.zeros((len(idx), nb))
        for k in range(4): np.add.at(s.bw, (np.arange(len(idx)), B_[:, k]), W[:, k])
        s.bones = bones
    def query(s, X, k=12):
        X = np.asarray(X, float); sh = X.shape[:-1]; X = X.reshape(-1, 3)
        d, i = s.t.query(X, k=k, workers=-1)
        # the distance to the tangent planes of the nearest skin points, blended (smooth, unlike the nearest point's)
        pl = np.einsum('nkj,nkj->nk', X[:, None, :] - s.P[i], s.PN[i])
        h = np.maximum(d[:, -1:], .02); w = np.exp(-(d / h) ** 2 * 2); w /= w.sum(1, keepdims=True)
        sd = (pl * w).sum(1)
        return sd.reshape(sh), i[:, 0].reshape(sh), w, i
    def sdf(s, X): return s.query(X)[0]
    def bone(s, name): return s.bones.index(name)

def pose(S, kp_leg=1.1, kp_arm=1.15):
    H = human(); J = H['J']; V0 = H['Vg']
    hc = (J['thigh_L'] + J['thigh_R']) / 2; sh_h = (J['upperarm_L'] + J['upperarm_R']) / 2
    ky = S['SHL'][1] / J['upperarm_L'][1]
    kz = (np.linalg.inv(S['Rc']) @ (S['SHL'] - S['HC']))[2] / (sh_h[2] - hc[2])
    Sm = np.diag([ky * .92, ky, kz])
    def tor(R): M = R @ Sm; return M, S['HC'] - M @ hc
    Mp, Mc = tor(S['Rp']), tor(S['Rc'])
    A = {'pelvis': Mp, 'spine01': Mp, 'spine02': ((Mp[0] + Mc[0]) / 2, (Mp[1] + Mc[1]) / 2)}
    for b in ('spine03', 'neck', 'head'): A[b] = Mc
    up, fwd = np.array([0, 0, 1.0]), np.array([1.0, 0, 0])
    for s in 'LR':
        A['clavicle_' + s] = (Mc[0], S['SH' + s] - Mc[0] @ J['upperarm_' + s])           # (the shoulder exactly on the game's)
        A['thigh_' + s] = _seg(J['thigh_' + s], J['calf_' + s], S['H' + s], S['K' + s], kp_leg, fwd)
        A['calf_' + s] = _seg(J['calf_' + s], J['foot_' + s], S['K' + s], S['A' + s], kp_leg, fwd)
        A['foot_' + s] = A['toes_' + s] = A['calf_' + s]
        A['upperarm_' + s] = _seg(J['upperarm_' + s], J['lowerarm_' + s], S['SH' + s], S['EL' + s], kp_arm, up)
        A['lowerarm_' + s] = _seg(J['lowerarm_' + s], J['hand_' + s], S['EL' + s], S['WR' + s], 1.0, up)
    for b in H['bones']:
        if b not in A: A[b] = A['lowerarm_' + b[-1]]                                       # (the hand and fingers: in the glove)
    V = np.zeros_like(V0)
    for k in range(4):
        w = H['W'][:, k]; bi = H['bi'][:, k]
        for j, b in enumerate(H['bones']):
            m = (bi == j) & (w > 0)
            if m.any(): M, t = A[b]; V[m] += w[m, None] * (V0[m] @ M.T + t)
    Q = H['Q']
    n = np.cross(V[Q[:, 2]] - V[Q[:, 0]], V[Q[:, 3]] - V[Q[:, 1]]); N = np.zeros_like(V)
    for k in range(4): np.add.at(N, Q[:, k], n)
    N = nrm(N + 1e-12)
    skin = np.zeros(len(V), bool); skin[np.unique(Q[H['mi'] == 0])] = True                 # (the skin only: no eyes, teeth, brows)
    return Body(V, N, Q, H['W'], H['bi'], H['bones'], skin)
