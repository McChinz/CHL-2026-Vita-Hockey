#!/usr/bin/env python3
"""The players' head from the BaseHuman model (tools/data/basehuman.npz) instead of the hand-sculpted one: his real face
(brow, eyes' lids, nose, lips, chin, jaw, cheeks) and his ears, placed in the game's head frame (H units: chin 0 ..
crown 1, x forward, y his left, z up).

  place      the model's head scaled to the frame; the back of his skull pulled in to the game's own head profile so
             the hair, helmets and the goalie's mask still fit it (it is hidden by them anyway); the face untouched
  radius(D)  for each ray from C0, how far out his skin is (the outermost skin along it): make_heads' grid of rays
  ears       his own two ears, cut off where they meet the head, thinned for the game (two levels of detail)
  to_layout  maps a point of his face to the same feature of the hand-sculpted face (the eyes, the nose's tip and
             wings, the corners and line of the mouth, the lips, the chin, the brows...), so that the skin painting
             (lips, nostrils, creases, beards, brows) and the face's dials and expressions land on his features
"""
import os, numpy as np
from scipy.spatial import cKDTree
from scipy.interpolate import RBFInterpolator, griddata

HU, Z0, XSHIFT = .226, 1.535, .3
HEAD_CHIN, HEAD_NARROW = -.85, .9      # (head.npz: its chin's underside; how much narrower it's made)        # his chin-to-crown in metres, his chin's height, how far back his face moves
def nrm(v): return v / np.linalg.norm(v, axis=-1, keepdims=True)
def _ramp(t, w):                          # 0 below -w, t above w, smooth between
    return np.where(t > w, t, np.where(t < -w, 0.0, (t + w) ** 2 / (4 * w)))

def landmarks(P, w0=.004):
    """his face's features, found on the model (in place), from the front-most skin at each (y, z)"""
    def front(y, z, w=w0):
        for ww in (w, 2 * w, 4 * w):
            m = (np.abs(P[:, 1] - y) < ww) & (np.abs(P[:, 2] - z) < ww)
            if m.any(): return P[m, 0].max()
        return np.nan
    def prof(z0, z1): zs = np.arange(z0, z1, .005); return zs, np.array([front(0, z) for z in zs])
    def pt(y, z): return np.array([front(y, z), y, z])
    L = {}
    zs, f = prof(.28, .45); L['tip'] = pt(0, zs[np.nanargmax(f)])
    zs, f = prof(.22, .3); L['ul'] = pt(0, zs[np.nanargmax(f)])
    zs, f = prof(.13, .22); L['ll'] = pt(0, zs[np.nanargmax(f)])
    L['chin'] = pt(0, L['ll'][2] - .08)
    zs, f = prof(L['ll'][2], L['ul'][2]); L['st'] = pt(0, zs[np.nanargmin(f)])
    zs, f = prof(L['ul'][2], L['tip'][2]); L['sn'] = pt(0, zs[np.nanargmin(f)])
    zs, f = prof(.42, .56); L['nasion'] = pt(0, zs[np.nanargmin(f)])
    zs, f = prof(.55, .66); L['glab'] = pt(0, zs[np.nanargmax(f)])
    ys = np.arange(0, .2, .005)
    f = np.array([front(y, L['st'][2]) for y in ys]); i = int(np.argmax(np.nan_to_num(L['st'][0] - f, nan=1) > .05)); L['corner'] = pt(ys[i], L['st'][2])
    za = L['sn'][2] + .035; f = np.array([front(y, za) for y in ys]); d = -np.diff(f); d[(ys[1:] < .05) | (ys[1:] > .125)] = 0
    i = int(np.nanargmax(d)); L['alar'] = pt(ys[i], za)
    for k, yb in (('brow_in', .05), ('brow', .11), ('brow_out', .17)):   # the brow ridge: its most forward point, inner end to tail
        zz = np.arange(.53, .7, .005); f = np.array([front(yb, z) for z in zz]); L[k] = pt(yb, zz[np.nanargmax(f)])
    L['ub'] = pt(0, L['ul'][2] + .3 * (L['sn'][2] - L['ul'][2])); L['lb'] = pt(0, L['ll'][2] - .025)   # (the lips' outer borders)
    # the line between the lips, out to the corners (at a third and two thirds of the way)
    for k, fr in (('st1', 1 / 3), ('st2', 2 / 3)):
        yy = L['corner'][1] * fr; zz = np.arange(L['ll'][2], L['ul'][2], .004); f = np.array([front(yy, z) for z in zz]); L[k] = pt(yy, zz[np.nanargmin(f)])
    return L


WARP_KEYS = ('tip', 'st', 'corner', 'alar', 'chin', 'brow', 'brow_in', 'brow_out')

class Head:
    def __init__(s, base_back):
        """base_back(z): the game's head profile's back (x) at height z"""
        dd = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data')
        s.kind = 'head' if os.path.exists(os.path.join(dd, 'head.npz')) and not os.environ.get('CHL_BASEHUMAN_HEAD') else 'basehuman'
        if s.kind == 'head':
            # the head model (import_head.py): triangles (kept as quads with the last corner repeated); y up, z his front.
            # His chin's underside at y = HEAD_CHIN, his crown the top; a little narrower to sit in the game's helmets
            D = np.load(os.path.join(dd, 'head.npz')); V = D['V'].astype(float); F = D['F']
            Q = np.concatenate([F, F[:, 2:3]], 1); mi = np.zeros(len(Q), np.uint8)
            G = np.stack([V[:, 2], V[:, 0], V[:, 1]], 1); top = G[:, 2].max()
            H = (G - [0, 0, HEAD_CHIN]) / (top - HEAD_CHIN); H[:, 1] *= HEAD_NARROW
            n = np.cross(H[Q[:, 2]] - H[Q[:, 0]], H[Q[:, 3]] - H[Q[:, 1]]); NH = np.zeros_like(H)
            for k in range(4): np.add.at(NH, Q[:, k], n)
            NH = nrm(NH + 1e-12)
            # the eyes: the front of each eyeball (the furthest-out skin between the lids), its centre an eyeball's radius behind
            E = H[(H[:, 1] > .085) & (H[:, 1] < .135) & (H[:, 2] > .49) & (H[:, 2] < .54)]; top = E[np.argsort(-E[:, 0])[:12]]
            best = (0, top[:, 0].mean(), top[:, 1].mean(), top[:, 2].mean())
            s.ER = .055; eye = np.array([best[1] - s.ER, best[2], best[3]])
            H[:, 0] -= eye[0] - .24; s.EYE = eye - [eye[0] - .24, 0, 0]
        else:
            D = np.load(os.path.join(dd, 'basehuman.npz'))
            V = D['V'].astype(float); Q = D['Q']; mi = D['mi']
            n = np.cross(V[Q[:, 2]] - V[Q[:, 0]], V[Q[:, 3]] - V[Q[:, 1]]); N = np.zeros_like(V)
            for k in range(4): np.add.at(N, Q[:, k], n)
            N = nrm(N + 1e-12)
            H = (np.stack([-V[:, 1], V[:, 0], V[:, 2]], 1) - [0, 0, Z0]) / HU; NH = np.stack([-N[:, 1], N[:, 0], N[:, 2]], 1)
            H[:, 0] -= XSHIFT
        s.Q = Q; s.mi = mi
        skin = np.zeros(len(V), bool); skin[np.unique(Q[mi == 0])] = True
        near = skin & (H[:, 2] > -.35)
        # the back of the skull in to the game's: how far back he goes at each height (smoothed), against the profile
        zs = np.linspace(-.1, 1.0, 45); back = np.array([H[near & (np.abs(H[:, 2] - z) < .03) & (np.abs(H[:, 1]) < .05), 0].min() for z in zs])
        back = np.convolve(np.pad(back, 3, mode='edge'), np.ones(7) / 7, 'valid')
        s.X0 = -.22
        kk = np.ones_like(zs)   # (the game's own cranium is blended in behind instead: make_heads)
        kk = 1 - (1 - kk) * np.clip((zs - .25) / .2, 0, 1)                                  # (his neck and jaw as they are)
        s.zs, s.kk = zs, kk
        H = s.place(H, raw=True)
        s.H, s.N = H, NH
        x, y, z = H[:, 0], H[:, 1], H[:, 2]; ay = np.abs(y)
        # his ears: what stands out from the side of the head behind the cheek
        if s.kind == 'head':
            ear = skin & (ay > .313) & (z > .27) & (z < .58) & (x > -.3) & (x < .02)
        else:
            thr = .303 + .02 * np.clip((z - .6) / .1, 0, 1) + .02 * np.clip((.36 - z) / .06, 0, 1)
            ear = skin & (ay > thr) & (z > .28) & (z < .74) & (x > -.3) & (x < .0)
        # (the biggest connected piece each side: no stray bits of the skull)
        from scipy.sparse import coo_matrix
        from scipy.sparse.csgraph import connected_components
        qe = Q[ear[Q].all(1)]; e = np.concatenate([qe[:, [0, 1]], qe[:, [1, 2]], qe[:, [2, 3]], qe[:, [3, 0]]])
        G = coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(V), len(V)))
        _, lab = connected_components(G, directed=False); keep = np.zeros(len(V), bool)
        for sg in (1, -1):
            m = ear & (np.sign(y) == sg); c = np.bincount(lab[m]).argmax(); keep |= m & (lab == c)
        if s.kind == 'head':
            # (that's only the rim that stands out; the whole ear - the bowl, the lobe, the flap in front - is what's
            # inside an oval round it, standing off a smooth skull fitted to the skin round the oval)
            full = np.zeros(len(V), bool)
            for sg in (1, -1):
                r = H[keep & (np.sign(y) == sg)]; lo, hi = r.min(0), r.max(0); c = (lo + hi) / 2; rad = (hi - lo) / 2 * [1.3, 1, 1.22]
                e = ((x - c[0]) / rad[0]) ** 2 + ((z - c[2]) / rad[2]) ** 2; side = skin & (np.sign(y) == sg)
                ring = side & (e > 1.3) & (e < 2.6); A = np.stack([np.ones(ring.sum()), x[ring], z[ring], x[ring] ** 2, z[ring] ** 2, x[ring] * z[ring]], 1)
                co = np.linalg.lstsq(A, ay[ring], rcond=None)[0]
                sk = co[0] + co[1] * x + co[2] * z + co[3] * x * x + co[4] * z * z + co[5] * x * z
                full |= side & (e < 1) & (ay > sk + .004)                         # (what stands off the skull: rim, lobe, the flap in front; the bowl stays in the head)
            qe = Q[full[Q].all(1)]; e = np.concatenate([qe[:, [0, 1]], qe[:, [1, 2]], qe[:, [2, 3]], qe[:, [3, 0]]])
            G = coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(V), len(V))); _, lab = connected_components(G, directed=False); keep = np.zeros(len(V), bool)
            for sg in (1, -1):
                m = full & (np.sign(y) == sg); c = np.bincount(lab[m]).argmax(); keep |= m & (lab == c)
        s.ear = keep
        # inside the mouth and the nose (rays must not stop there)
        inner = skin & (x < .4) & (x > .05) & (ay < .1) & (z > .15) & (z < .29) & (s.kind != 'head')
        inner |= (s.kind != 'head') & skin & (x < .4) & (x > .1) & (ay < .09) & (z > .25) & (z < .34) & (NH[:, 2] < .3) & ((NH * [1, 0, 0]).sum(1) < .2)
        s.skin = skin & ~s.ear & ~inner & (z > -.3)
        if s.kind != 'head':
            eyes = H[np.unique(Q[mi == 3])]; e = eyes[eyes[:, 1] > 0]
            s.EYE = (e.min(0) + e.max(0)) / 2; s.ER = float(((e.max(0) - e.min(0)) / 2).mean()) * .92
        s.P = H[s.skin]; s.PN = NH[s.skin]; s.t = cKDTree(s.P)
        # the head's own skin (not his shoulders): above the jaw, or the neck within its radius
        inhead = ((z > -.08) | (np.hypot(x + .07, y) < .27)) & (np.abs(y) < .45) & (np.hypot(x + .05, y) < .62); s.headq = (mi == 0) & inhead[Q].all(1) & (z[Q] > -.4).all(1)

    def place(s, H, raw=False):
        H = np.array(H, float); k = np.interp(H[:, 2], s.zs, s.kk)
        H[:, 0] = H[:, 0] - (1 - k) * _ramp(s.X0 - H[:, 0], .08)
        return H

    def radius(s, C0, D, r_shell, tu_of=None, tv_of=None, NT=None, NP=None):
        """the outermost skin along each ray of make_heads' grid (D: (NP, NT, 3) unit; tu_of/tv_of map its angles to
        grid coordinates), unioned with the closed lids' shells (r_shell), cut flat at the neck (z = -.02)"""
        Q = s.Q; keep = s.headq & ~s.ear[Q].any(1)
        T = np.concatenate([Q[keep][:, [0, 1, 2]], Q[keep][:, [0, 2, 3]]]); A, B, C = s.H[T[:, 0]], s.H[T[:, 1]], s.H[T[:, 2]]
        # each triangle's span of rays: its corners' angles as grid coordinates (rays all start at C0)
        def ang(P):
            d = P - C0; return np.arctan2(d[:, 1], d[:, 0]), np.arcsin(np.clip(d[:, 2] / np.linalg.norm(d, axis=1), -1, 1))
        th = np.stack([ang(A)[0], ang(B)[0], ang(C)[0]], 1); ph = np.stack([ang(A)[1], ang(B)[1], ang(C)[1]], 1)
        wrap = th.max(1) - th.min(1) > np.pi; th = np.where(wrap[:, None] & (th < 0), th + 2 * np.pi, th)
        u = np.where(th > np.pi, (tu_of(th - 2 * np.pi) + 1) * NT, tu_of(np.clip(th, -np.pi, np.pi)) * NT)
        v = tv_of(ph) * (NP - 1)
        j0 = np.floor(u.min(1)).astype(int); j1 = np.ceil(u.max(1)).astype(int); i0 = np.clip(np.floor(v.min(1)).astype(int), 0, NP - 1); i1 = np.clip(np.ceil(v.max(1)).astype(int), 0, NP - 1)
        nj = j1 - j0 + 1; ni = i1 - i0 + 1; cnt = nj * ni
        tri = np.repeat(np.arange(len(T)), cnt); off = np.arange(cnt.sum()) - np.repeat(np.cumsum(cnt) - cnt, cnt)
        jj = (j0[tri] + off % nj[tri]) % NT; ii = i0[tri] + off // nj[tri]
        Dq = D[ii, jj]; a, b, c = A[tri], B[tri], C[tri]
        e1 = b - a; e2 = c - a; pv = np.cross(Dq, e2); det = (e1 * pv).sum(1); ok = np.abs(det) > 1e-12; inv = 1 / np.where(ok, det, 1)
        tv = C0 - a; uu = (tv * pv).sum(1) * inv; qv = np.cross(tv, e1); vv = (Dq * qv).sum(1) * inv; t = (e2 * qv).sum(1) * inv
        hit = ok & (uu >= -1e-6) & (vv >= -1e-6) & (uu + vv <= 1 + 1e-6) & (t > 0)
        out = np.full(NP * NT, -1.0); np.maximum.at(out, (ii * NT + jj)[hit], t[hit]); out = out.reshape(NP, NT)
        rc = np.where(D[..., 2] < -1e-6, (-.02 - C0[2]) / np.minimum(D[..., 2], -1e-6), np.inf)
        pc = C0 + D * np.minimum(rc, 9)[..., None]; thru = (D[..., 2] < -.3) & (np.hypot(pc[..., 0] + .07, pc[..., 1]) < .3)
        out = np.where((out < 0) & thru, rc, out)                         # (straight down: out through the neck's cut)
        miss = out < 0
        # rays that found nothing (between triangles, or where the ears were taken off): filled in from round them
        out = np.where(miss, np.nan, out)
        for _ in range(400):
            m = np.isnan(out)
            if not m.any(): break
            pad = np.concatenate([out[:1], out, out[-1:]], 0); nb = np.stack([np.roll(out, 1, 1), np.roll(out, -1, 1), pad[:-2], pad[2:]])
            fill = np.nanmean(np.where(np.isnan(nb), np.nan, nb), 0)
            out = np.where(m, fill, out)
        for _ in range(20):                                              # (and smoothed, so the patch has no seam)
            pad = np.concatenate([out[:1], out, out[-1:]], 0); avg = (np.roll(out, 1, 1) + np.roll(out, -1, 1) + pad[:-2] + pad[2:]) / 4
            out = np.where(miss, avg, out)
        Df = D.reshape(-1, 3); rs = r_shell(Df).reshape(NP, NT); k = .012; h = np.clip(.5 + .5 * (rs - out) / k, 0, 1); out = out + (rs - out) * h + k * h * (1 - h)
        return np.minimum(out, rc)

    def sdf(s, X, k=10):
        """(roughly) signed distance to his skin, for ambient occlusion"""
        X = np.asarray(X, float); sh = X.shape[:-1]; X = X.reshape(-1, 3); d, i = s.t.query(X, k=k, workers=-1)
        pl = np.einsum('nkj,nkj->nk', X[:, None, :] - s.P[i], s.PN[i]); h = np.maximum(d[:, -1:], .01); w = np.exp(-(d / h) ** 2 * 2); w /= w.sum(1, keepdims=True)
        return (pl * w).sum(1).reshape(sh)

    def ears(s, vox):
        """his left ear (y > 0): points, triangles, normals, decimated by clustering to about vox"""
        Q = s.Q; m = s.ear[Q].all(1) & (s.H[Q[:, 0], 1] > 0)
        q = Q[m]; used = np.unique(q); V = s.H[used]; remap = -np.ones(len(s.H), int); remap[used] = np.arange(len(used)); q = remap[q]
        # cluster the points into cells of size vox, each cell one point (the mean); quads -> two triangles each
        cell = np.floor(V / vox).astype(np.int64); _, cid = np.unique(cell, axis=0, return_inverse=True); cid = cid.reshape(-1)
        nc = cid.max() + 1; P = np.zeros((nc, 3)); np.add.at(P, cid, V); P /= np.bincount(cid, minlength=nc)[:, None]
        if s.kind == 'head': r0 = P[:, 1].min(); P[:, 1] = r0 + (P[:, 1] - r0) / HEAD_NARROW   # (the head was made narrower, not its ears)
        T = cid[np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])]
        T = T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
        key = np.sort(T, 1); _, first = np.unique(key, axis=0, return_index=True); T = T[np.sort(first)]
        if s.kind == 'head':     # (its cut edge sunk into the head, so where it meets the head there's no ragged seam)
            ed = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); u_, cn = np.unique(ed, axis=0, return_counts=True)
            ring = np.zeros(len(P), bool); ring[u_[cn == 1].ravel()] = True
            ring2 = ring.copy(); ring2[T[ring[T].any(1)].ravel()] = True; ring3 = ring2.copy(); ring3[T[ring2[T].any(1)].ravel()] = True
            P[:, 1] -= .014 * ring + .008 * (ring2 & ~ring) + .004 * (ring3 & ~ring2)
        # the winding outward (away from the head's middle and the head's own side)
        n = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
        N = np.zeros_like(P)
        for k in range(3): np.add.at(N, T[:, k], n)
        N = nrm(N + 1e-12)
        # the model's own normals say which way is out
        Nm = np.zeros_like(P); np.add.at(Nm, cid, s.N[used]); Nm = nrm(Nm + 1e-12)
        if (N * Nm).sum() < 0: T = T[:, [0, 2, 1]]; N = -N
        return P, T, N

    def landmarks(s):
        L = landmarks(s.H[s.skin & (s.H[:, 0] > .15)])
        if s.kind == 'head':     # (its brows: level, as far over the eyes as the painting has them over its own - the ridge misleads)
            P = s.H[s.skin & (s.H[:, 0] > .15)]
            for k, yb, dz in (('brow_in', .05, -.004), ('brow', .11, .004), ('brow_out', .17, .012)):   # (a man's brow: low at its head, the tail lifted a touch)
                zb = s.EYE[2] + (.585 - .502) + dz
                for ww in (.006, .012, .025):
                    m = (np.abs(P[:, 1] - yb) < ww) & (np.abs(P[:, 2] - zb) < ww)
                    if m.any(): break
                L[k] = np.array([P[m, 0].max(), yb, zb])
        return L

    def to_layout(s, layout, old_front=None):
        """an RBF warp taking his features to the hand-sculpted face's (layout: the same names, its points)"""
        L = s.landmarks(); src, dst = [], []
        for k, p in L.items():
            if k not in WARP_KEYS: continue                              # (the lips' and nose's detail: painted on his own shape instead)
            q = np.array(layout[k], float)
            if k.startswith('brow') and old_front is not None and not np.isnan(old_front(q[1], q[2])): q[0] = old_front(q[1], q[2])   # (the brow's line, level)
            src.append(p); dst.append(q)
            if abs(p[1]) > 1e-3: src.append(p * [1, -1, 1]); dst.append(q * [1, -1, 1])
        src.append(s.EYE); dst.append(layout['eye']); src.append(s.EYE * [1, -1, 1]); dst.append(np.asarray(layout['eye']) * [1, -1, 1])
        # the rest of the face pinned: each spot of his face (y, z) to the same (y, z) of the other face's front, away
        # from the features (so the brows' tails, cheeks, forehead and jaw only move in and out)
        if old_front is not None:
            feats = np.array([p * [1, sg, 1] for k_, p in list(L.items()) + [('eye', s.EYE)] if k_ in WARP_KEYS + ('eye', 'ul', 'll') for sg in (1, -1)])
            Pf = s.H[s.skin & (s.H[:, 0] > .1)]; t = cKDTree(Pf[:, 1:])
            for y in np.arange(-.26, .27, .04):
                for z in np.arange(.05, .78, .05):
                    q = np.array([y, z]); d, i = t.query(q, k=8); hx = Pf[i, 0].max()
                    p = np.array([hx, y, z]); ox = old_front(y, z)
                    if np.isnan(ox) or np.min(np.linalg.norm(feats - p, axis=1)) < .07: continue
                    src.append(p); dst.append(np.array([ox, y, z]))
        # the head round them stays put (the warp fades out away from the face)
        for z in (.0, .3, .6, .9):
            for th in np.radians([-150, -110, 110, 150, 180]):
                p = np.array([.3 * np.cos(th), .3 * np.sin(th), z]); src.append(p); dst.append(p)
        src.append(np.array([0, 0, 1.0])); dst.append(np.array([0, 0, 1.0]))
        src = np.array(src); dst = np.array(dst)
        f = RBFInterpolator(src, dst - src, kernel='thin_plate_spline', smoothing=1e-5, degree=1)
        return lambda X: (np.asarray(X) + f(np.asarray(X).reshape(-1, 3)).reshape(np.shape(X)))


# ------------------------------------------------------------------ the face's dials and expressions, on the model's own face
DELTA_NAMES = ['jaw width', 'chin length', 'cheeks', 'nose length', 'nose prominence', 'nose width', 'squareness', 'chin width', 'head width',
               'smile', 'smirk (his left)', 'mouth down', 'brows in and down', 'brows up', 'lips pressed', 'fuller lips',
               'eyes apart', 'cheekbones', 'brow ridge', 'face length', 'nose hump', 'nose tip up', 'flat nose', 'mouth width',
               'upper lip length', 'forehead slope', 'gaunt', 'chin cleft',
               'fullness', 'heavy jaw', 'lip thickness',
               'low nose bridge', 'wide nostrils', 'flat midface', 'mouth forward', 'chin forward', 'cheek width', 'full lids', 'round nose tip']
def _sm(x): x = np.clip(x, 0, 1); return x * x * (3 - 2 * x)
def _g(P, c, r): q = (P - np.asarray(c, float)) / np.asarray(r, float); return np.exp(-np.einsum('...i,...i->...', q, q))
def deltas_head(P, L, EYE, eye_dy=.011):
    """each dial and expression as an offset for every point of the head's grid (P: (..., 3), head units), placed by
    the model's own features (L: landmarks(); EYE: the left eyeball's centre). One unit of each is a strong but real
    face; the game scales them per player (about -1.3 .. 1.3)"""
    x, y, z = P[..., 0], P[..., 1], P[..., 2]; ay = np.abs(y); sg = np.sign(y) + (y == 0); Q = P.copy(); Q[..., 1] = ay
    D = np.zeros((len(DELTA_NAMES),) + P.shape)
    st, cor, tip, sn, alar = L['st'], L['corner'], L['tip'], L['sn'], L['alar']; ub, lb = L['ub'], L['lb']
    Pf = P.reshape(-1, 3); m = (np.abs(Pf[:, 1]) < .012) & (Pf[:, 2] > 0) & (Pf[:, 2] < .17); chin = Pf[m][np.argmax(Pf[m][:, 0])]
    nas = L.get('nasion', np.array([tip[0] - .1, 0, .56])); E = np.asarray(EYE, float)
    gon = np.array([.02, .215, .13]); zyg = np.array([.19, .235, .44])
    front = _sm((x + .05) / .15)                                                 # the face, not the back of the skull
    zn = _sm((z + .01) / .14); neck = zn + (1 - zn) * _sm((x - .14) / .22)        # (the neck's cut and the throat stay where the game's neck meets them)
    neck = np.clip(neck, 0, 1)
    eyez = np.exp(-np.clip((np.linalg.norm(Q - E, axis=-1) - .045) / .03, 0, None) ** 2) * _sm((x - E[0] + .04) / .05)
    keep = 1 - eyez                                                              # (the lids and eyes stay put: the game opens them)
    below = _sm((E[2] - .06 - z) / .12)                                          # the face under the eyes
    mouthz = st[2]; my = cor[1]
    lips = _g(Q, [st[0], 0, st[2]], [.05, my * 1.15, (ub[2] - lb[2]) * .75]) * _sm((x - st[0] + .07) / .03)
    nose = _sm((.1 - ay) / .055) * _sm((nas[2] - z) / .07) * _sm((z - sn[2] + .03) / .045) * _sm((x - (nas[0] - .05)) / .07)
    tipm = nose * _sm((tip[2] + .06 - z) / .07)
    # 0 jaw width: the lower face wider, most at the angle of the jaw
    w = _sm((.42 - z) / .3) * _sm((ay - .03) / .12) * neck; D[0, ..., 1] = y * .24 * w * keep
    # 1 chin length: the chin and the front of the jaw drop
    w = _sm((mouthz - .04 - z) / .15) * _sm((x - .08) / .18) * neck; D[1, ..., 2] = -.045 * w; D[1, ..., 0] = .008 * w * _sm((x - .25) / .08)
    # 2 cheeks: fuller over the cheek, under the cheekbone
    c = _g(Q, [.27, .19, .33], [.08, .07, .09]); D[2, ..., 0] = .014 * c; D[2, ..., 1] = sg * .026 * c
    # 3 nose length: the tip and wings drop, more toward the tip
    f = np.clip((nas[2] - z) / (nas[2] - tip[2] + 1e-6), 0, 1.2); D[3, ..., 2] = -.03 * nose * f ** 1.3; D[3, ..., 0] = .006 * tipm
    # 4 nose prominence: out from the face, most at the tip
    D[4, ..., 0] = .04 * nose * _sm((x - nas[0] + .02) / .08)
    # 5 nose width: the wings and tip out sideways
    D[5, ..., 1] = sg * .016 * _g(Q, [alar[0] - .01, max(alar[1], .06), alar[2] - .005], [.04, .04, .035]) + y * .25 * nose * _sm((tip[2] + .08 - z) / .1)
    # 6 squareness: a sharper, wider, lower angle of the jaw; the chin's corners squarer
    g = _g(Q, gon, [.1, .07, .07]) * neck; D[6, ..., 1] = sg * .028 * g; D[6, ..., 2] = -.012 * g
    g = _g(Q, [chin[0] - .03, .07, chin[2] - .01], [.05, .05, .05]) * neck; D[6, ..., 1] += sg * .012 * g
    # 7 chin width
    w = _g(Q, [chin[0] - .02, .03, chin[2] - .01], [.07, .08, .07]) * neck; D[7, ..., 1] = y * .6 * w
    # 8 head width: everything out sideways (the hair and helmet do the same)
    D[8, ..., 1] = y * .06
    # the mouth's corners, and the cheeks round them
    mc = _g(Q, [cor[0] + .005, cor[1] * .9, cor[2]], [.045, .035, .035]) * keep
    # 9 smile: corners up, out and back; the cheeks bunch up under the eyes; the lips thin a little
    D[9, ..., 2] = .022 * mc; D[9, ..., 1] = sg * .014 * mc; D[9, ..., 0] = -.01 * mc
    ch = _g(Q, [.27, .16, .37], [.06, .06, .05]) * keep; D[9, ..., 2] += .012 * ch; D[9, ..., 0] += .008 * ch
    # 10 smirk: the smile on his left only, a little more
    D[10] = D[9] * (y > 0)[..., None] * 1.1
    # 11 mouth down: the corners down and in
    D[11, ..., 2] = -.018 * mc; D[11, ..., 1] = -sg * .004 * mc
    # 12 brows in and down; 13 brows up
    browz = E[2] + .083
    brows = _g(Q, [nas[0] - .03, .09, browz], [.05, .09, .035]) * keep; inner = _g(Q, [nas[0] - .01, .04, browz - .01], [.045, .045, .035]) * keep
    D[12, ..., 2] = -.016 * inner - .005 * brows; D[12, ..., 1] = -sg * .006 * inner; D[12, ..., 0] = .005 * inner
    up = _g(Q, [nas[0] - .04, .11, browz + .02], [.07, .1, .05]) * keep; D[13, ..., 2] = .018 * up
    # 14 lips pressed: thinner, pulled in; 15 fuller lips: out and thicker
    ul = lips * (z > st[2]); ll = lips * (z <= st[2])
    D[14, ..., 2] = -.006 * ul + .006 * ll; D[14, ..., 0] = -.006 * lips
    D[15, ..., 0] = .009 * lips; D[15, ..., 2] = .004 * ul - .004 * ll
    # 16 eyes apart: everything round each eye out sideways (lids, socket), fading by the cheek and the bridge
    ew = _sm((.09 - np.linalg.norm((Q - E) * [1, .9, 1.1], axis=-1)) / .035); D[16, ..., 1] = sg * eye_dy * ew
    # 17 cheekbones: higher and fuller, out and forward
    cb = _g(Q, zyg, [.1, .07, .06]) * keep; D[17, ..., 1] = sg * .016 * cb; D[17, ..., 0] = .01 * cb; D[17, ..., 2] = .005 * cb
    # 18 brow ridge: forward over the eyes
    br = _g(Q, [nas[0] - .02, .1, browz], [.06, .13, .045]) * keep; D[18, ..., 0] = .016 * br; D[18, ..., 2] = -.003 * br
    # 19 face length: everything under the eyes stretched down (the eyes stay; the neck's cut too)
    D[19, ..., 2] = -.065 * np.clip((E[2] - .03 - z) / (E[2] - .03), 0, 1) * _sm((x + .15) / .2) * neck
    # 20 nose hump; 21 the tip turned up; 22 a flat, broad boxer's nose
    hump = _g(P, [nas[0] + .04, 0, (nas[2] + tip[2]) / 2 + .02], [.035, .03, .035]); D[20, ..., 0] = .02 * hump
    tp = _g(P, [tip[0] - .02, 0, tip[2] - .01], [.035, .045, .03]); D[21, ..., 2] = .018 * tp; D[21, ..., 0] = -.006 * tp
    brg = _g(P, [nas[0] + .04, 0, (nas[2] + tip[2]) / 2], [.05, .035, .07]) * nose; D[22, ..., 0] = -.024 * brg; D[22, ..., 1] = y * 1.0 * brg
    # 23 mouth width: the corners out
    D[23, ..., 1] = sg * .016 * mc; D[23, ..., 0] = -.004 * mc
    # 24 upper lip length: the mouth and chin lower against the nose
    w = _sm((sn[2] - .01 - z) / .09) * _sm((x - .12) / .1) * _sm((.2 - ay) / .1) * neck; D[24, ..., 2] = -.016 * w
    # 25 forehead slope: the forehead back, most toward the hairline
    fs = _sm((z - browz - .02) / .14) * _sm((.9 - z) / .12) * _sm((x - .15) / .15); D[25, ..., 0] = -.016 * fs
    # 26 gaunt: hollows under the cheekbones, the temples in
    ga = _g(Q, [.22, .21, .29], [.11, .08, .1]) * keep; D[26, ..., 0] = -.006 * ga; D[26, ..., 1] = -sg * .014 * ga
    te = _g(Q, [.12, .27, .62], [.1, .06, .1]); D[26, ..., 1] -= sg * .008 * te
    # 27 a cleft in the chin
    cl = _g(P, [chin[0], 0, chin[2] - .02], [.03, .01, .035]); D[27, ..., 0] = -.006 * cl
    # 28 fullness (weight): fuller cheeks low and jowls, the jaw's line softened, under the chin filled down
    jo = _g(Q, [.2, .2, .2], [.1, .07, .1]) * neck * keep; D[28, ..., 1] = sg * .03 * jo; D[28, ..., 0] = .01 * jo
    uc = _g(P, [chin[0] - .12, 0, .03], [.1, .14, .06]) * _sm((x - .1) / .08); D[28, ..., 2] -= .025 * uc; D[28, ..., 0] += .006 * uc
    D[28, ..., 1] += sg * .012 * _g(Q, [.27, .19, .33], [.07, .06, .07]) * keep
    # 29 heavy jaw: the whole jaw bigger - its angle out and down, the chin forward and down
    g = _g(Q, gon, [.12, .08, .09]) * neck; D[29, ..., 1] = sg * .02 * g; D[29, ..., 2] = -.015 * g
    w = _sm((mouthz - .04 - z) / .1) * _sm((x - .1) / .15) * neck; D[29, ..., 0] += .018 * w * _sm((x - .25) / .1); D[29, ..., 2] -= .015 * w
    # 30 lip thickness: both lips taller and further out (whatever his face picture)
    D[30, ..., 0] = .008 * lips; D[30, ..., 2] = .006 * ul - .006 * ll
    # ---- the bones a face is built on, as they run in families (the game's heritages, sk_draw3d.cpp HER): how high the
    # nose's bridge stands, how broad its base, how flat or deep the face is in profile, how far the mouth and chin come
    # forward, how wide the cheekbones sit, how full the lids are over the eyes, how round the nose's tip
    # 31 low nose bridge: the root between the eyes and the bridge down from it back, the sides of the bridge a little
    # wider; the tip only a little
    f = (nas[2] - z) / (nas[2] - tip[2] + 1e-6)
    along = _sm((f + .35) / .3) * (1 - .75 * _sm((f - .5) / .5))
    bw = np.exp(-(ay / .038) ** 2) + .45 * _g(Q, [nas[0] - .035, .055, nas[2] - .035], [.03, .025, .04])
    fr = _sm((x - (nas[0] - .07)) / .05)
    D[31, ..., 0] = -.022 * along * bw * fr; D[31, ..., 1] = y * .3 * along * np.exp(-(ay / .05) ** 2) * fr
    # 32 wide nostrils: the wings of the nose out to the sides (a broad base), set a little back and up
    g = _g(Q, [alar[0] - .006, max(alar[1], .045), alar[2] - .004], [.032, .03, .03])
    D[32, ..., 1] = sg * .022 * g; D[32, ..., 0] = -.004 * g; D[32, ..., 2] = .002 * g
    D[32, ..., 1] += y * .12 * tipm
    # 33 flat midface: the cheeks' fronts forward, the nose and the brow back - a flatter face side on
    g = _g(Q, [.28, .145, .42], [.06, .065, .065]) * keep; D[33, ..., 0] = .014 * g
    D[33, ..., 0] -= .01 * nose
    g = _g(Q, [nas[0] - .02, .1, browz], [.06, .13, .045]) * keep; D[33, ..., 0] -= .006 * g
    # 34 mouth forward: the jaws ahead under the nose - the upper lip and the mouth out, fading to the chin and the nose's base
    g = _g(Q, [st[0] - .01, 0, (sn[2] + st[2]) / 2], [.07, my * 1.6, .07]) * _sm((x - .2) / .08) * neck
    D[34, ..., 0] = .02 * g
    # 35 chin forward: the point of the chin out (back: a receding chin)
    g = _g(Q, [chin[0] - .02, 0, chin[2] - .01], [.06, .07, .05]) * neck; D[35, ..., 0] = .022 * g; D[35, ..., 2] = -.004 * g
    # 36 cheek width: the cheekbones' arches out to the sides (a broad face at the cheeks, not the jaw)
    g = _g(Q, [.14, .26, .45], [.13, .06, .1]) * keep; D[36, ..., 1] = sg * .022 * g
    # 37 full lids: the skin between the lid and the brow full and forward, not sunken (the lids' edges stay put: the
    # game opens them); back: a deep-set eye
    lid = _g(Q, [E[0] + .02, E[1] + .004, E[2] + .046], [.032, .046, .02]) * _sm((z - (E[2] + .026)) / .014)
    D[37, ..., 0] = .009 * lid
    # 38 round nose tip: the tip broader, softer and a touch lower
    g = _g(P, [tip[0] - .015, 0, tip[2] - .005], [.03, .04, .03]); D[38, ..., 1] = y * .5 * g; D[38, ..., 2] = -.004 * g; D[38, ..., 0] = -.003 * g
    return D * front[None, ..., None]
