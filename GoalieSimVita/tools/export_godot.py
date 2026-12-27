#!/usr/bin/env python3
"""The Godot build's models, from the data pack (tools/make_pack.py): CHL2026-Godot/assets/models/*.glb

    python3 tools/export_godot.py PACKDIR CHL2026-Godot

skater.glb   the skater's body (jersey, pants, socks, sleeves), skinned to the game's 12 bones - the same skeleton the
             C++ game poses (make_skater.py), so the Godot poser (scripts/skater_pose.gd) is a port of the same math.
             UV2 carries, per point: x = the colour slot (0-30, the kit's mc[] - see data/kits.json), y = the baked
             shading in the folds (ao).
skater_hi.glb  the same at the finest detail (close-ups).
glove.glb, skate.glb, helmet.glb   rigid gear, each in its own frame as the game holds it (the hand's frame: x along
             the forearm, y along the stick, z the back of the hand; the foot's: x forward; the head's: x forward,
             z up) - UV2 x = the part's colour slot, y = ao.
head.glb     the BaseHuman head (make_heads.py's sculpt, its own face) with its skin picture.

Units: metres. Godot's axes: X his left, Y up, Z forward (the game's x forward, y left, z up turned round, not
mirrored). The game's skater unit is 1.6 ft (SCL): .48768 m.
"""
import json, math, os, struct, sys
import numpy as np

SU = .48768                      # metres per skater unit (1.6 ft)
FT = .3048
CM = np.array([[0, 1, 0], [0, 0, 1], [1, 0, 0]], float)    # game (x fwd, y left, z up) -> Godot (X left, Y up, Z fwd)

def g(v): return np.asarray(v, float) @ CM.T

class GLB:
    def __init__(s):
        s.bin = bytearray()
        s.j = {'asset': {'version': '2.0', 'generator': 'CHL 2026 export_godot.py'}, 'buffers': [], 'bufferViews': [], 'accessors': [],
               'meshes': [], 'nodes': [], 'scenes': [{'nodes': []}], 'scene': 0, 'materials': []}
    def view(s, data, target=None):
        while len(s.bin) % 4: s.bin += b'\0'
        bv = {'buffer': 0, 'byteOffset': len(s.bin), 'byteLength': len(data)}
        if target: bv['target'] = target
        s.bin += data; s.j['bufferViews'].append(bv); return len(s.j['bufferViews']) - 1
    def acc(s, arr, ctype, typ, norm=False, target=None, minmax=False):
        arr = np.ascontiguousarray(arr); a = {'bufferView': s.view(arr.tobytes(), target), 'componentType': ctype, 'count': int(len(arr)), 'type': typ}
        if norm: a['normalized'] = True
        if minmax: a['min'] = [float(x) for x in arr.min(0)]; a['max'] = [float(x) for x in arr.max(0)]
        s.j['accessors'].append(a); return len(s.j['accessors']) - 1
    def node(s, d, root=False):
        s.j['nodes'].append(d); i = len(s.j['nodes']) - 1
        if root: s.j['scenes'][0]['nodes'].append(i)
        return i
    def material(s, name, tex=None, rough=.6):
        m = {'name': name, 'pbrMetallicRoughness': {'baseColorFactor': [1, 1, 1, 1], 'metallicFactor': 0.0, 'roughnessFactor': rough}}
        if tex is not None: m['pbrMetallicRoughness']['baseColorTexture'] = {'index': tex}
        s.j['materials'].append(m); return len(s.j['materials']) - 1
    def image(s, png_bytes):
        s.j.setdefault('images', []).append({'bufferView': s.view(png_bytes), 'mimeType': 'image/png'})
        s.j.setdefault('samplers', [{'magFilter': 9729, 'minFilter': 9987, 'wrapS': 33071, 'wrapT': 33071}])
        s.j.setdefault('textures', []).append({'source': len(s.j['images']) - 1, 'sampler': 0}); return len(s.j['textures']) - 1
    def mesh(s, name, P, N, F, col=None, uv=None, joints=None, weights=None, mat=0, uv2=None, targets=None):
        at = {'POSITION': s.acc(P.astype('<f4'), 5126, 'VEC3', target=34962, minmax=True), 'NORMAL': s.acc(N.astype('<f4'), 5126, 'VEC3', target=34962)}
        if col is not None: at['COLOR_0'] = s.acc(col.astype(np.uint8), 5121, 'VEC4', norm=True, target=34962)
        if uv is not None: at['TEXCOORD_0'] = s.acc(uv.astype('<f4'), 5126, 'VEC2', target=34962)
        if uv2 is not None:
            if uv is None: at['TEXCOORD_0'] = s.acc(np.zeros((len(P), 2), '<f4'), 5126, 'VEC2', target=34962)
            at['TEXCOORD_1'] = s.acc(uv2.astype('<f4'), 5126, 'VEC2', target=34962)
        if joints is not None: at['JOINTS_0'] = s.acc(joints.astype(np.uint8), 5121, 'VEC4', target=34962); at['WEIGHTS_0'] = s.acc(weights.astype(np.uint8), 5121, 'VEC4', norm=True, target=34962)
        pr = {'attributes': at, 'indices': s.acc(F.reshape(-1).astype('<u4'), 5125, 'SCALAR', target=34963), 'material': mat}
        m = {'name': name, 'primitives': [pr]}
        if targets:   # (morph targets: Godot's blend shapes - [(name, dP, dN)])
            pr['targets'] = [{'POSITION': s.acc(dp.astype('<f4'), 5126, 'VEC3', target=34962, minmax=True), 'NORMAL': s.acc(dn.astype('<f4'), 5126, 'VEC3', target=34962)} for _, dp, dn in targets]
            m['weights'] = [0.0] * len(targets); m['extras'] = {'targetNames': [t[0] for t in targets]}
        s.j['meshes'].append(m)
        return len(s.j['meshes']) - 1
    def save(s, path):
        while len(s.bin) % 4: s.bin += b'\0'
        s.j['buffers'] = [{'byteLength': len(s.bin)}]
        js = json.dumps(s.j, separators=(',', ':')).encode()
        while len(js) % 4: js += b' '
        out = struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(s.bin)) + struct.pack('<II', len(js), 0x4E4F534A) + js + struct.pack('<II', len(s.bin), 0x004E4942) + bytes(s.bin)
        open(path, 'wb').write(out); print('  %s: %d KB' % (os.path.relpath(path), len(out) // 1024))

def quat(R):
    m = R; t = m[0, 0] + m[1, 1] + m[2, 2]
    if t > 0: q = [m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1], t + 1]
    elif m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]: q = [1 + m[0, 0] - m[1, 1] - m[2, 2], m[0, 1] + m[1, 0], m[0, 2] + m[2, 0], m[2, 1] - m[1, 2]]
    elif m[1, 1] > m[2, 2]: q = [m[0, 1] + m[1, 0], 1 + m[1, 1] - m[0, 0] - m[2, 2], m[1, 2] + m[2, 1], m[0, 2] - m[2, 0]]
    else: q = [m[0, 2] + m[2, 0], m[1, 2] + m[2, 1], 1 + m[2, 2] - m[0, 0] - m[1, 1], m[1, 0] - m[0, 1]]
    q = np.array(q, float); return list(q / np.linalg.norm(q))

def unweld(F, mat):
    """one point per (point, colour slot): a slot's edge is a clean line, not a blend across the corner"""
    key = F.astype(np.int64) * 64 + mat[:, None]; uk, inv = np.unique(key.reshape(-1), return_inverse=True)
    return (uk // 64).astype(np.int64), (uk % 64).astype(np.int64), inv.reshape(F.shape)

# ------------------------------------------------------------------ the pack's skater3.bin
BONES = ['PELVIS', 'CHEST', 'CLAV_L', 'CLAV_R', 'UARM_L', 'UARM_R', 'FARM_L', 'FARM_R', 'THIGH_L', 'THIGH_R', 'SHIN_L', 'SHIN_R']
PARENT = {'PELVIS': None, 'CHEST': 'PELVIS', 'CLAV_L': 'CHEST', 'CLAV_R': 'CHEST', 'UARM_L': 'CLAV_L', 'UARM_R': 'CLAV_R', 'FARM_L': 'UARM_L', 'FARM_R': 'UARM_R',
          'THIGH_L': 'PELVIS', 'THIGH_R': 'PELVIS', 'SHIN_L': 'THIGH_L', 'SHIN_R': 'THIGH_R'}
JN = ['HC', 'T0', 'HL', 'KL', 'AL', 'HR', 'KR', 'AR', 'SHL', 'ELL', 'WRL', 'GRL', 'SHR', 'ELR', 'WRR', 'GRR', 'NK']
VD = np.dtype([('p', '<f4', 3), ('n', '<f4', 3), ('b', 'u1', 4), ('w', 'u1', 4), ('ao', 'u1'), ('lo', 'u1'), ('pad', 'u1', 2)])

def read_skater(path):
    b = open(path, 'rb').read(); o = [4]
    def rd(fmt): v = struct.unpack_from(fmt, b, o[0]); o[0] += struct.calcsize(fmt); return v
    assert b[:4] == b'CHLS'; ver, nl, nb, _ = rd('<IIII'); assert ver == 3 and nb == 12
    S = {'bo': [], 'br': []}
    for i in range(nb): S['bo'].append(np.array(rd('<3f'))); S['br'].append(np.array(rd('<9f')).reshape(3, 3).T)   # (columns: x, y, z)
    S['J'] = {n: np.array(rd('<3f')) for n in JN}; S['lean'], S['pk'] = rd('<2f'); S['lods'] = []
    for l in range(nl):
        nv, nf, na = rd('<III'); V = np.frombuffer(b, VD, nv, o[0]); o[0] += nv * VD.itemsize
        F = np.frombuffer(b, '<u4', nf * 3, o[0]).reshape(-1, 3); o[0] += nf * 12; M = np.frombuffer(b, 'u1', nf, o[0]); o[0] += nf
        an = []
        for a in range(na): h = rd('<B4B4B'); an.append((h[0], h[1:5], h[5:9], np.array(rd('<12f'))))
        S['lods'].append((V, F, M, an))
    for part in ('glove', 'skate'):
        n, = rd('<I'); S[part] = []
        for i in range(n):
            nv, nf = rd('<II'); P = np.frombuffer(b, '<f4', nv * 3, o[0]).reshape(-1, 3); o[0] += nv * 12; N = np.frombuffer(b, '<f4', nv * 3, o[0]).reshape(-1, 3); o[0] += nv * 12
            A = np.frombuffer(b, 'u1', nv, o[0]); o[0] += nv; F = np.frombuffer(b, '<u4', nf * 3, o[0]).reshape(-1, 3); o[0] += nf * 12; M = np.frombuffer(b, 'u1', nf, o[0]); o[0] += nf
            S[part].append((P, N, A, F, M))
    return S

KINDS = ['crest', 'number', 'name', 'collar', 'sleeve_l', 'sleeve_r']
def decal_frames(S, lod, path, ink=None):
    """the jersey's marks (skater3.bin's anchors: the crest, the number and name on the back, the collar's V, each
    sleeve's number) as frames in the model's bind pose, metres, Godot's axes: centre, the way it faces, up, and the
    reader's right - n x u, not u x n: the game's camera shows the world mirrored (screen right is the rink's +y), so
    what reads left to right on screen runs the other way on him - written as a shader include (kit_native.gdshader
    paints them), with each glyph's ink across its cell (ink: glyph_sheet's) for spacing names like real lettering"""
    an = S['lods'][lod][3]; L = ['// made by tools/export_godot.py from the pack\'s skater3.bin - do not edit',
                                 '// the jersey\'s marks in the skater\'s bind pose (metres): centre, facing, up, the reader\'s right']
    fr = {}
    for kind, b, w, f in an:
        p, n, u = g(f[0:3] * SU), g(f[3:6]), g(f[9:12]); n = n / np.linalg.norm(n); u = u - n * (u @ n); u /= np.linalg.norm(u); r = np.cross(n, u)
        fr[kind] = (p, n, u, r)
    for kind in range(6):
        p, n, u, r = fr[kind]; nm = 'DC_' + KINDS[kind].upper()
        for k, v in (('P', p), ('N', n), ('U', u), ('R', r)): L.append('const vec3 %s_%s = vec3(%.5f, %.5f, %.5f);' % (nm, k, v[0], v[1], v[2]))
    L.append('const float DC_SU = %.5f;   // (the pack\'s skater unit, metres: the C++ sizes them in those)' % SU)
    if ink is not None:
        L.append('// each glyph of kit_glyphs.png (0-9, A-Z): where its ink starts and ends across its cell (0..1)')
        L.append('const vec2 KJ_INK[36] = vec2[36](' + ', '.join('vec2(%.3f, %.3f)' % (a, b) for a, b in ink) + ');')
    open(path, 'w').write('\n'.join(L) + '\n'); print('  %s' % os.path.relpath(path))

def glyph_sheet(pack, path):
    """the number and letter sheet for the jerseys: the pack's player.png digits (0-9) and capitals (A-Z), each in a
    100 x 136 cell (the glyph 92 x 128 in it, a clear margin round it so the smaller copies never bleed), 8 to a row:
    800 x 680. White fill, a dark outline (kit_native.gdshader colours the fill and the outline)"""
    from PIL import Image
    im = Image.open(os.path.join(pack, 'player.png')).convert('RGBA'); W, H = im.size
    def sub(r): return im.crop((int(round(r[0] * W)), int(round(r[1] * H)), int(round(r[2] * W)), int(round(r[3] * H))))
    dg = sub((0.007812, 0.260742, 0.789062, 0.309570)); lt = sub((0.007812, 0.317383, 0.682617, 0.385742))
    out = Image.new('RGBA', (800, 680), (255, 255, 255, 0))
    cells = []
    for d in range(10): cells.append(dg.crop((int((d * 80 + 4) / 800 * dg.width), 0, int((d * 80 + 76) / 800 * dg.width), dg.height)))
    for li in range(26):
        u0 = ((li % 13) * 76 + 2) / 988; v0 = (li // 13) * .5
        cells.append(lt.crop((int(u0 * lt.width), int(v0 * lt.height), int((u0 + 72 / 988) * lt.width), int((v0 + .5) * lt.height))))
    for i, c in enumerate(cells):
        c = c.resize((92, 128), Image.LANCZOS); out.paste(c, ((i % 8) * 100 + 4, (i // 8) * 136 + 4))
    a = np.asarray(out).copy(); a[a[..., 3] == 0, :3] = 0   # (clear round them: dark, like the outline they border)
    Image.fromarray(a).save(path); print('  %s' % os.path.relpath(path))
    ink = []
    for i in range(36):
        x0, y0 = (i % 8) * 100 + 4, (i // 8) * 136 + 4; cols = np.where((a[y0:y0 + 128, x0:x0 + 92, 3] > 100).any(0))[0]
        ink.append((cols[0] / 92., (cols[-1] + 1) / 92.) if len(cols) else (0., 1.))
    return ink

def skater_glb(S, lod, path):
    G = GLB(); V, F, M, an = S['lods'][lod]
    vi, slot, Fi = unweld(F, M.astype(np.int64))
    P = g(V['p'][vi] * SU); N = g(V['n'][vi])
    # (UV and UV2's y: where the point sits on him standing in the bind pose - the jersey's numbers, name and crest are
    # painted by where they fall on him then, so they ride the cloth as he moves (kit_native.gdshader); UV2's x: the
    # colour slot, plus .05 + .85 x the baked shading - floats, so the import leaves them exactly as they are)
    uv = P[:, :2].copy(); uv2 = np.stack([slot.astype(float) + .05 + .85 * V['ao'][vi] / 255., P[:, 2]], 1)
    w = V['w'][vi].astype(int); w[:, 0] += 255 - w.sum(1)
    # (COLOR_0.r: how far the point sits from the middle of the part of him it's on - his bones' segments, by their
    # weights, in metres / .4 - so a lean player's sweater, pads and breezers are taken in by a share of their own
    # thickness, the shape kept, not shrunk by the same few centimetres everywhere: kit_native.gdshader slim)
    J = S['J']; SEG = {'PELVIS': ('HL', 'HR'), 'CHEST': ('T0', 'NK'), 'CLAV_L': ('NK', 'SHL'), 'CLAV_R': ('NK', 'SHR'), 'UARM_L': ('SHL', 'ELL'), 'UARM_R': ('SHR', 'ELR'),
                       'FARM_L': ('ELL', 'WRL'), 'FARM_R': ('ELR', 'WRR'), 'THIGH_L': ('HL', 'KL'), 'THIGH_R': ('HR', 'KR'), 'SHIN_L': ('KL', 'AL'), 'SHIN_R': ('KR', 'AR')}
    Pp = V['p'][vi].astype(float); th = np.zeros(len(Pp)); tw = np.zeros(len(Pp))
    for i, bn in enumerate(BONES):
        a, b = J[SEG[bn][0]], J[SEG[bn][1]]; ab = b - a; t = np.clip(((Pp - a) @ ab) / max(ab @ ab, 1e-9), 0, 1)
        d = np.linalg.norm(Pp - (a + t[:, None] * ab), axis=1) * SU
        wi = (V['b'][vi] == i) * V['w'][vi]; wi = wi.sum(1).astype(float); th += d * wi; tw += wi
    th = th / np.maximum(tw, 1)
    col = np.zeros((len(P), 4), np.uint8); col[:, 0] = np.clip(np.round(th / .4 * 255), 0, 255); col[:, 3] = 255
    mat = G.material('kit', rough=.72)
    mi = G.mesh('skater', P, N, Fi, col=col, uv=uv, uv2=uv2, joints=V['b'][vi], weights=np.clip(w, 0, 255), mat=mat)
    # the skeleton: each bone at its bind frame (origin, x/y/z axes) - Godot's rest pose is the pack's bind pose
    Wg = {}
    for i, bn in enumerate(BONES):
        T = np.eye(4); T[:3, :3] = CM @ S['br'][i]; T[:3, 3] = g(S['bo'][i] * SU); Wg[bn] = T
    nid = {}
    for bn in BONES:
        par = PARENT[bn]; L = Wg[bn] if par is None else np.linalg.inv(Wg[par]) @ Wg[bn]
        nid[bn] = G.node({'name': bn, 'translation': [float(x) for x in L[:3, 3]], 'rotation': quat(L[:3, :3])})
    for bn in BONES:
        ch = [nid[c] for c in BONES if PARENT[c] == bn]
        if ch: G.j['nodes'][nid[bn]]['children'] = ch
    ibm = np.stack([np.linalg.inv(Wg[bn]).T for bn in BONES]).astype('<f4')   # (column-major)
    G.j['skins'] = [{'name': 'skater', 'joints': [nid[bn] for bn in BONES], 'inverseBindMatrices': G.acc(ibm.reshape(-1, 16), 5126, 'MAT4'), 'skeleton': nid['PELVIS']}]
    arm = G.node({'name': 'Skeleton', 'children': [nid['PELVIS']]}, root=True)
    G.node({'name': 'Body', 'mesh': mi, 'skin': 0}, root=True)
    G.save(path)
    return Wg

def rigid_glb(parts, k, path, name, scale, rough=.5):
    P, N, A, F, M = parts[k]; G = GLB()
    vi, slot, Fi = unweld(F, M.astype(np.int64))
    uv2 = np.stack([slot.astype(float), A[vi] / 255.], 1)
    mi = G.mesh(name, P[vi] * scale, N[vi], Fi, uv2=uv2, mat=G.material(name, rough=rough))
    G.node({'name': name, 'mesh': mi}, root=True); G.save(path)

def read_helmet(path):
    b = open(path, 'rb').read(); assert b[:4] == b'CHLM'; ver, nl = struct.unpack_from('<II', b, 4); o = 12; out = []
    for l in range(nl):
        nv, nf = struct.unpack_from('<II', b, o); o += 8
        P = np.frombuffer(b, '<f4', nv * 3, o).reshape(-1, 3); o += nv * 12; N = np.frombuffer(b, '<f4', nv * 3, o).reshape(-1, 3); o += nv * 12
        A = np.frombuffer(b, 'u1', nv, o); o += nv; F = np.frombuffer(b, '<u4', nf * 3, o).reshape(-1, 3); o += nf * 12; M = np.frombuffer(b, 'u1', nf, o); o += nf
        out.append((P, N, A, F, M))
    return out

def head_glb(path_bin, path_png, out, H, st=2):
    """the head's grid (every st-th point), its skin picture; local units: x forward, y left, z up, scaled by H metres.
    Each of the head's offsets (head.bin: the face's dials and expressions) is a blend shape (d0..), so every player's
    head is his own (nat_skater.gd sets the weights the game sends); COLOR_0.r marks the eyes' lids (.5 his left, 1 his
    right: the shader opens them to his eye's shape)"""
    b = open(path_bin, 'rb').read(); assert b[:4] == b'CHLH'; o = 4
    def rd(fmt):
        nonlocal o; v = struct.unpack_from(fmt, b, o); o += struct.calcsize(fmt); return v
    ver, NT, NP, ND = rd('<4I'); c0 = rd('<3f'); eye = rd('<3f'); er, lr, hr = rd('<3f'); earO = rd('<3f'); hairBox = rd('<4f'); browBox = rd('<4f')
    sw, sh, ow, oh = rd('<4I'); cell = rd('<%dH' % (18 * 4)); brow = rd('<%dH' % (7 * 4))
    nv = NT * NP; Pg = np.frombuffer(b, '<f4', nv * 3, o).reshape(NP, NT, 3); o += nv * 12
    ao = np.frombuffer(b, 'u1', nv, o).reshape(NP, NT); o += nv
    eyef = np.frombuffer(b, 'u1', nv, o).reshape(NP, NT); o += nv; dsc = struct.unpack_from('<f', b, o)[0]; o += 4
    D = np.frombuffer(b, '<i2', nv * 3 * ND, o).reshape(ND, NP, NT, 3).astype(float) * dsc; o += nv * 3 * ND * 2
    ii = list(range(0, NP, st))
    if ii[-1] != NP - 1: ii.append(NP - 1)
    jj = list(range(0, NT, st)); np_, nt = len(ii), len(jj)
    def wrap(A):   # (the seam column repeats, u = 1, so the picture wraps cleanly)
        A = A[np.ix_(ii, jj)]; return np.concatenate([A, A[:, :1]], 1).reshape((np_ * (nt + 1),) + A.shape[2:])
    Pf = wrap(Pg).astype(float); AOw = wrap(ao); EF = wrap(eyef)
    su, sv = 1023. / sw, 1023. / sh; u = np.array([.5 / sw + (j / NT) * su for j in jj] + [.5 / sw + su]); v = np.array([.5 / sh + i / (NP - 1) * sv for i in ii])
    UV = np.stack(np.meshgrid(u, v), -1).reshape(-1, 2)
    W = nt + 1
    F = []
    for i in range(np_ - 1):
        for j in range(nt):
            a, bq, c, d = i * W + j, i * W + j + 1, (i + 1) * W + j + 1, (i + 1) * W + j
            F += [(a, bq, c), (a, c, d)]
    F = np.array(F)
    def normals(P, F):
        Nn = np.zeros_like(P); fn = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
        for k in range(3): np.add.at(Nn, F[:, k], fn)
        # (the seam: both copies of a point get the sum of their faces)
        Nr = Nn.reshape(np_, nt + 1, 3); s_ = Nr[:, 0] + Nr[:, nt]; Nr[:, 0] = s_; Nr[:, nt] = s_
        Nn = Nr.reshape(-1, 3); return Nn / np.maximum(1e-12, np.linalg.norm(Nn, axis=1, keepdims=True))
    Nn = normals(Pf, F)
    if (np.einsum('ij,ij->i', Nn, Pf - np.array(c0)) < 0).mean() > .5: F = F[:, ::-1]; Nn = normals(Pf, F)
    targets = []
    for k in range(ND):
        dP = wrap(D[k]); Nk = normals(Pf + dP, F); targets.append(('d%d' % k, dP * H, Nk - Nn))
    G = GLB(); tex = G.image(open(path_png, 'rb').read())
    uv2 = np.stack([np.zeros(len(Pf)), AOw / 255.], 1)
    col = np.zeros((len(Pf), 4), np.uint8); col[:, 0] = np.where(EF == 1, 128, np.where(EF == 2, 255, 0)); col[:, 3] = 255
    mi = G.mesh('head', Pf * H, Nn, F, col=col, uv=UV, uv2=uv2, mat=G.material('skin', tex=tex, rough=.55), targets=targets)
    G.node({'name': 'head', 'mesh': mi}, root=True); G.save(out)
    print('  head: %d points, %d blend shapes' % (len(Pf), ND))
    return {'eye': [float(x) for x in eye], 'er': er, 'hr': hr, 'c0': [float(x) for x in c0], 'H': H, 'NT': NT, 'NP': NP, 'sw': sw, 'sh': sh, 'ow': ow, 'oh': oh,
            'hairBox': [float(x) for x in hairBox], 'browBox': [float(x) for x in browBox], 'cell': [list(cell[i * 4:i * 4 + 4]) for i in range(18)],
            'brow': [list(brow[i * 4:i * 4 + 4]) for i in range(7)], 'earO': [float(x) for x in earO]}

if __name__ == '__main__':
    pack, proj = sys.argv[1], sys.argv[2]; od = os.path.join(proj, 'assets', 'models'); os.makedirs(od, exist_ok=True)
    S = read_skater(os.path.join(pack, 'skater3.bin'))
    print('skater: %d bones, %d levels of detail' % (len(S['bo']), len(S['lods'])))
    skater_glb(S, 1, os.path.join(od, 'skater.glb')); skater_glb(S, 0, os.path.join(od, 'skater_hi.glb'))
    td = os.path.join(proj, 'assets', 'textures'); os.makedirs(td, exist_ok=True); ink = glyph_sheet(pack, os.path.join(td, 'kit_glyphs.png'))
    decal_frames(S, 1, os.path.join(proj, 'shaders', 'kit_decals.gdshaderinc'), ink)
    rigid_glb(S['glove'], 1, os.path.join(od, 'glove.glb'), 'glove', SU, .55)
    rigid_glb(S['skate'], 1, os.path.join(od, 'skate.glb'), 'skate', SU, .35)
    HEADH = .47 * 1.6 * 1.25 * FT        # chin to crown, metres (sk_draw3d: HEADH x SKHEAD)
    H = read_helmet(os.path.join(pack, 'helmet.bin')); rigid_glb(H, 0, os.path.join(od, 'helmet.glb'), 'helmet', HEADH, .3)   # (the finest: it's right by the camera in a close-up)
    face = head_glb(os.path.join(pack, 'head.bin'), os.path.join(pack, 'head_skin.png'), os.path.join(od, 'head.glb'), HEADH)
    eyes = {'eye': [x * HEADH for x in face['eye']], 'eye_r': face['er'] * HEADH, 'c0': [x * HEADH for x in face['c0']]}
    import shutil; shutil.copy(os.path.join(pack, 'head_over.png'), os.path.join(td, 'head_over.png')); print('  assets/textures/head_over.png')
    # the skeleton's joints and bind frames, for the poser (game units, the game's axes: the poser works in those)
    rig = {'bones': BONES, 'parent': PARENT, 'bo': {bn: [float(x) for x in S['bo'][i]] for i, bn in enumerate(BONES)},
           'br': {bn: [[float(x) for x in S['br'][i][:, c]] for c in range(3)] for i, bn in enumerate(BONES)},
           'J': {k: [float(x) for x in v] for k, v in S['J'].items()}, 'lean': S['lean'], 'pk': S['pk'], 'su': SU, 'headh': HEADH, 'eyes': eyes, 'face': face}
    dd = os.path.join(proj, 'data'); os.makedirs(dd, exist_ok=True)
    json.dump(rig, open(os.path.join(dd, 'skater_rig.json'), 'w'), indent=1); print('  data/skater_rig.json')
