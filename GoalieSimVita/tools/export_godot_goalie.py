#!/usr/bin/env python3
"""The Godot build's goalie, from the data pack and the C++ game's own drawing of his gear:

    chl_host goaliedump /tmp/goalie.bin          (the gear as the game draws it: sk3GoalieDump, sk_draw3d.cpp)
    python3 tools/export_godot_goalie.py PACKDIR /tmp/goalie.bin CHL2026-Godot

goalie_body.glb   his jersey over the chest protector, the sleeves over the arm pads, his pants (goalie_body.bin):
                  skinned to the game's 9 body bones (torso, thighs, shins, upper arms, forearms), each bone's bind
                  frame unturned at its joint - the C++ bodyBones turns each one from its bind direction to where it
                  points now, and scripts/goalie.gd does the same. UV and UV2's y: each point in the bind pose
                  (his sweater's marks: kit_jersey.gdshaderinc); UV2's x: his kit's part (0-24: data/kits.json
                  goalie.gmc) + .05 + .85 x the baked shading.
shaders/kit_decals_goalie.gdshaderinc  his sweater's marks (crest, number, name, collar) in that pose.
goalie_gear.glb   the pads (each in two pieces that bend at the knee: below it, the thigh rise above), the skates,
                  the trapper and its cuff, the blocker, the stick, the neck guard - skinned to one bone each (the
                  pads blended over the knee), every bone at the frame the game moves that piece with.
                  UV2: x = the gear's colour slot (data/goalie_rig.json "slots": the club's colours first, then the
                  gear's own), y = the baked shading.
goalie_mask0..3.glb  the mask in each of the game's four paint designs (cage, chin, the throat guard's clip), rigid in
                  the head's frame (x forward, y left, z up, origin at the chin line), metres.
data/goalie_rig.json  the body's bind joints, the gear's bones, the colour slots.

His space (as the game draws him): feet, x ahead of him, y across (+y his blocker side), z up, his feet at the
origin. Godot shows him mirrored across his own middle (scripts/goalie.gd), so he catches with his left hand.
"""
import json, math, os, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from export_godot import GLB, quat, g, FT, unweld

GBONES = ['TOR', 'THIGH_L', 'THIGH_R', 'SHIN_L', 'SHIN_R', 'UARM_L', 'UARM_R', 'FARM_L', 'FARM_R']
GJOINT = [0, 1, 2, 3, 4, 7, 8, 9, 10]          # (each bone's joint in the body's skeleton: TO, HL, HR, KL, KR, SHL, SHR, ELL, ELR)
GEAR = ['PAD0_LO', 'PAD0_HI', 'PAD1_LO', 'PAD1_HI', 'SKATE0', 'SKATE1', 'CUFF', 'TRAP', 'BLOCK', 'STICK', 'NECK']
ROLES = ['acc', 'acc2', 'lin', 'pantsS', 'stk', 'gfx', 'ma', 'mb', 'mline', 'mbase', 'mcage']

def read_body(path):
    b = open(path, 'rb').read(); assert b[:4] == b'CHLB'; ver, nl, nb, kind = struct.unpack_from('<4I', b, 4); o = 20
    assert ver == 2 and nb == 9 and kind == 1
    skel = np.frombuffer(b, '<f4', 39, o).reshape(13, 3).astype(float); o += 156
    vdt = np.dtype([('p', '<f4', 3), ('n', '<f4', 3), ('b0', 'u1'), ('b1', 'u1'), ('ao', 'u1'), ('c', 'u1'), ('w0', '<f4'), ('cg', '<u2', 3), ('cw', 'u1', 3), ('pad', 'u1', 3)])
    assert vdt.itemsize == 44
    lods = []
    for l in range(nl):
        nv, nt = struct.unpack_from('<2I', b, o); o += 8
        V = np.frombuffer(b, vdt, nv, o); o += nv * 44
        T = np.frombuffer(b, '<u4', nt * 3, o).reshape(-1, 3); o += nt * 12
        M = np.frombuffer(b, 'u1', nt, o); o += nt
        na, = struct.unpack_from('<I', b, o); o += 4; an = []
        for i in range(na): an.append((b[o], np.frombuffer(b, '<f4', 12, o + 4).astype(float))); o += 52
        lods.append((V, T, M, an))
    return skel, lods

def decal_frames(an, s, path):
    """his sweater's marks (goalie_body.bin's anchors: the crest, the number and name on the back, the collar's V) as
    frames in his bind pose, metres, Godot's axes - as export_godot.decal_frames writes the skater's (DC_), DG_ here"""
    KINDS = ['crest', 'number', 'name', 'collar']; fr = {}
    for kind, f in an:
        p, n, u = g(f[0:3] * s * FT), g(f[3:6]), g(f[9:12]); n = n / np.linalg.norm(n); u = u - n * (u @ n); u /= np.linalg.norm(u); fr[kind] = (p, n, u, np.cross(n, u))
    L = ['// made by tools/export_godot_goalie.py from the pack\'s goalie_body.bin - do not edit',
         '// the goalie\'s sweater marks in his bind pose (metres): centre, facing, up, the reader\'s right']
    for kind in range(4):
        p, n, u, r = fr[kind]; nm = 'DG_' + KINDS[kind].upper()
        for k, v in (('P', p), ('N', n), ('U', u), ('R', r)): L.append('const vec3 %s_%s = vec3(%.5f, %.5f, %.5f);' % (nm, k, v[0], v[1], v[2]))
    L.append('const float DG_S = %.5f;   // (his body\'s unit, metres: the C++ sizes his marks in those)' % (s * FT))
    open(path, 'w').write('\n'.join(L) + '\n'); print('  %s' % os.path.relpath(path))

def read_dump(path):
    b = open(path, 'rb').read(); assert b[:4] == b'CHLG'; o = 8
    s, yaw = struct.unpack_from('<2f', b, o); o += 8
    F = np.frombuffer(b, '<f4', 12 * 12, o).reshape(12, 4, 3).astype(float); o += 576
    J = np.frombuffer(b, '<f4', 30, o).reshape(2, 5, 3).astype(float); o += 120
    Q = np.frombuffer(b, '<f4', 30, o).reshape(10, 3).astype(float); o += 120
    nr, = struct.unpack_from('<I', b, o); o += 4; roles = {}
    for i in range(nr): roles[b[o:o + 16].split(b'\0')[0].decode()] = struct.unpack_from('<I', b, o + 16)[0]; o += 20
    nt, = struct.unpack_from('<I', b, o); o += 4
    T = np.frombuffer(b, np.dtype([('part', '<i4'), ('p', '<f4', (3, 3)), ('n', '<f4', 3), ('c', '<u4', 3)]), nt, o)
    return dict(s=s, F=F, J=J, Q=Q, roles=roles, T=T)

def rgb(k): return (k & 255, (k >> 8) & 255, (k >> 16) & 255)

def smooth_mesh(P, NN, slot, ao, ang=50.0):
    """triangles (n, 3, 3) facing NN -> welded points with normals smoothed across edges gentler than ang"""
    P = P.astype(float).copy(); fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    flip = (fn * NN).sum(1) < 0; P[flip] = P[flip][:, [0, 2, 1]]; ao = ao.copy(); ao[flip] = ao[flip][:, [0, 2, 1]]; fn[flip] = -fn[flip]
    area = np.linalg.norm(fn, axis=1); keep = area > 1e-12; P, fn, slot, ao, area = P[keep], fn[keep], slot[keep], ao[keep], area[keep]
    fu = fn / area[:, None]
    q = np.round(P.reshape(-1, 3) / 2e-4).astype(np.int64); sl = np.repeat(slot, 3)
    key = np.concatenate([q, sl[:, None]], 1); _, vid = np.unique(key, axis=0, return_inverse=True); vid = vid.reshape(-1)
    nc = len(vid); fcorner = np.repeat(np.arange(len(P)), 3); cosA = math.cos(math.radians(ang))
    order = np.argsort(vid, kind='stable'); vs = vid[order]; starts = np.flatnonzero(np.r_[True, vs[1:] != vs[:-1]]); ends = np.r_[starts[1:], len(vs)]
    N = np.zeros((nc, 3))
    for a, e in zip(starts, ends):
        cs = order[a:e]; f = fcorner[cs]; U = fu[f]; W = fn[f]
        if len(cs) == 1: N[cs[0]] = U[0]; continue
        D = U @ U.T; M = (D > cosA).astype(float); N[cs] = M @ W
    N /= np.maximum(1e-12, np.linalg.norm(N, axis=1))[:, None]
    Pf = P.reshape(-1, 3); qn = np.round(N * 200).astype(np.int64)
    key2 = np.concatenate([q, sl[:, None], qn], 1)
    uk, first, inv = np.unique(key2, axis=0, return_index=True, return_inverse=True)
    return Pf[first], N[first], sl[first], ao.reshape(-1)[first], inv.reshape(-1, 3)

def frame_mat(Fr):
    """a frame (origin, x, y, z: his space, feet) as a Godot 4x4 (metres)"""
    T = np.eye(4); T[:3, 0], T[:3, 1], T[:3, 2] = g(Fr[1]), g(Fr[2]), g(Fr[3]); T[:3, 3] = g(Fr[0] * FT); return T

def main(packdir, dump, outdir):
    D = read_dump(dump); s = D['s']; T = D['T']; roles = D['roles']
    models = os.path.join(outdir, 'assets', 'models'); os.makedirs(models, exist_ok=True)
    # ---- the colour slots: the club's (filled per club from kits.json) first, then the gear's own colours
    rk = {roles[r] & 0xffffff: i for i, r in enumerate(ROLES)}; fixed = []
    def slot_of(k):
        k &= 0xffffff
        if k in rk: return rk[k]
        c = rgb(k)
        if c not in fixed: fixed.append(c)
        return len(ROLES) + fixed.index(c)
    drop = {roles['skin'] & 0xffffff} | {int('%02x%02x%02x' % tuple(reversed(c)), 16) for c in [(0xd7, 0xa1, 0x73), (0x98, 0x72, 0x52), (0xca, 0x97, 0x6c)]}   # (the face drawn inside the mask: Godot puts the real head there)
    # ---- the body
    skel, lods = read_body(os.path.join(packdir, 'goalie_body.bin')); V, F, M, an = lods[0]
    decal_frames(an, s, os.path.join(outdir, 'shaders', 'kit_decals_goalie.gdshaderinc'))
    vi, sl, Fi = unweld(F.astype(np.int64), M.astype(np.int64))
    P = g(V['p'][vi].astype(float) * s * FT); N = g(V['n'][vi].astype(float))
    w0 = np.clip(np.round(V['w0'][vi] * 255), 0, 255).astype(int); W = np.stack([w0, 255 - w0, 0 * w0, 0 * w0], 1)
    Jt = np.stack([V['b0'][vi], V['b1'][vi], 0 * V['b0'][vi], 0 * V['b0'][vi]], 1)
    # (UV, UV2.y: where each point sits on him in the bind pose - his sweater's marks ride on it; UV2.x: the part, plus
    # .05 + .85 x the baked shading: as the skater's, export_godot.skater_glb)
    G = GLB(); mi = G.mesh('goalie_body', P, N, Fi, uv=P[:, :2].copy(), uv2=np.stack([sl.astype(float) + .05 + .85 * V['ao'][vi] / 255., P[:, 2]], 1), joints=Jt, weights=W, mat=G.material('kit', rough=.72))
    ids = []; ibm = []
    for bn, j in zip(GBONES, GJOINT):
        t = g(skel[j] * s * FT); ids.append(G.node({'name': bn, 'translation': [float(x) for x in t]})); Tm = np.eye(4); Tm[:3, 3] = t; ibm.append(np.linalg.inv(Tm).T)
    G.j['skins'] = [{'name': 'goalie', 'joints': ids, 'inverseBindMatrices': G.acc(np.stack(ibm).astype('<f4').reshape(-1, 16), 5126, 'MAT4')}]
    G.node({'name': 'Skeleton', 'children': ids}, root=True); G.node({'name': 'Body', 'mesh': mi, 'skin': 0}, root=True)
    G.save(os.path.join(models, 'goalie_body.glb'))
    # ---- the gear: one mesh, a bone a piece
    part_bone = {3: 4, 4: 5, 5: 6, 6: 7, 7: 8, 8: 9, 9: 10}
    Ps, Ns, Ss, As, Js, Ws, Fl = [], [], [], [], [], [], []
    for part in [1, 2, 3, 4, 5, 6, 7, 8, 9]:
        m = T['part'] == part; tp = T[m]
        if not len(tp): continue
        slot = np.array([slot_of(int(k)) for k in tp['c'][:, 0]]); ao = (tp['c'] >> 24).astype(float) / 255
        Pp, Np, Sp, Ap, Fp = smooth_mesh(tp['p'], tp['n'].astype(float), slot, ao)
        if part in (1, 2):   # a pad: below the knee one bone, the thigh rise the other, blended over the knee (as gPad lofts it)
            li = part - 1; lo = D['F'][2 * li]; hi = D['F'][2 * li + 1]; kn = lo[0]; nb = lo[3] + hi[3]; nb /= np.linalg.norm(nb)
            d = (Pp - kn) @ nb; u = np.clip((d + .14 * s) / (.28 * s), 0, 1); u = u * u * (3 - 2 * u)
            wh = np.round(u * 255).astype(int); J4 = np.zeros((len(Pp), 4), int); J4[:, 0] = 2 * li; J4[:, 1] = 2 * li + 1
            W4 = np.zeros((len(Pp), 4), int); W4[:, 0] = 255 - wh; W4[:, 1] = wh
        else:
            J4 = np.zeros((len(Pp), 4), int); J4[:, 0] = part_bone[part]; W4 = np.zeros((len(Pp), 4), int); W4[:, 0] = 255
        Fl.append(Fp + sum(len(x) for x in Ps)); Ps.append(Pp); Ns.append(Np); Ss.append(Sp); As.append(Ap); Js.append(J4); Ws.append(W4)
    P = np.concatenate(Ps); N = np.concatenate(Ns); Sl = np.concatenate(Ss); A = np.concatenate(As); J4 = np.concatenate(Js); W4 = np.concatenate(Ws); Fi = np.concatenate(Fl)
    G = GLB(); mi = G.mesh('goalie_gear', g(P * FT), g(N), Fi, uv2=np.stack([Sl.astype(float), A], 1), joints=J4, weights=W4, mat=G.material('gear', rough=.5))
    ids = []; ibm = []; bind = {}
    for i, bn in enumerate(GEAR):
        Tm = frame_mat(D['F'][i]); bind[bn] = D['F'][i].tolist()
        ids.append(G.node({'name': bn, 'translation': [float(x) for x in Tm[:3, 3]], 'rotation': quat(Tm[:3, :3])})); ibm.append(np.linalg.inv(Tm).T)
    G.j['skins'] = [{'name': 'gear', 'joints': ids, 'inverseBindMatrices': G.acc(np.stack(ibm).astype('<f4').reshape(-1, 16), 5126, 'MAT4')}]
    G.node({'name': 'Skeleton', 'children': ids}, root=True); G.node({'name': 'Gear', 'mesh': mi, 'skin': 0}, root=True)
    G.save(os.path.join(models, 'goalie_gear.glb'))
    print('  gear: %d triangles, %d points' % (len(Fi), len(P)))
    # ---- the masks: rigid, in the head's frame
    Mf = D['F'][11]; R = np.stack([Mf[1], Mf[2], Mf[3]], 1)
    for st in range(4):
        m = (T['part'] == 10 + 1000 * st); tp = T[m]; keep = np.array([(int(k) & 0xffffff) not in drop for k in tp['c'][:, 0]]); tp = tp[keep]
        slot = np.array([slot_of(int(k)) for k in tp['c'][:, 0]]); ao = (tp['c'] >> 24).astype(float) / 255
        Pl = ((tp['p'].astype(float) - Mf[0]) @ R) * FT; Nl = tp['n'].astype(float) @ R
        Pp, Np, Sp, Ap, Fp = smooth_mesh(Pl, Nl, slot, ao)
        G = GLB(); mi = G.mesh('mask', Pp, Np, Fp, uv2=np.stack([Sp.astype(float), Ap], 1), mat=G.material('mask', rough=.3))
        G.node({'name': 'mask', 'mesh': mi}, root=True); G.save(os.path.join(models, 'goalie_mask%d.glb' % st))
    # ---- the rig
    rig = {'s': s, 'skel': (skel * s).tolist(), 'bones': GBONES, 'joints': GJOINT, 'gear': GEAR, 'bind': bind,
           'slots': ROLES, 'fixed': [list(c) for c in fixed], 'pads': D['J'].tolist(), 'joints_at_bind': D['Q'].tolist()}
    os.makedirs(os.path.join(outdir, 'data'), exist_ok=True)
    json.dump(rig, open(os.path.join(outdir, 'data', 'goalie_rig.json'), 'w'), indent=1)
    print('  slots: %d club + %d gear colours' % (len(ROLES), len(fixed)))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3])
