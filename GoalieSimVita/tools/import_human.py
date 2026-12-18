#!/usr/bin/env python3
"""Reads a rigged human from a binary FBX (the BaseHuman base mesh: made with ManuelBastioniLAB, AGPL-3) and stores
what the pack builder needs in tools/data/basehuman.npz: the mesh (quads), its materials, the skeleton's joints and
the skin weights (top four bones a vertex). Units as the FBX's mesh: metres, z up, his front toward -y, his left +x.
Usage: python3 tools/import_human.py path/to/BaseHuman.fbx
"""
import os, sys, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fbx_read import parse, find

def load_fbx(path):
    R = parse(path)
    obj = [n for n in R if n[0] == 'Objects'][0]; con = [n for n in R if n[0] == 'Connections'][0]
    byid = {k[1][0]: k for k in obj[2]}; nm = lambda k: k[1][1].split('\x00')[0]
    cl2b = {}
    for c in con[2]:
        a, b = c[1][1], c[1][2]
        if a in byid and b in byid and byid[a][0] == 'Model' and byid[b][0] == 'Deformer': cl2b[b] = nm(byid[a])
    G = [k for k in obj[2] if k[0] == 'Geometry'][0]
    V = find(G, 'Vertices')[0][1][0].reshape(-1, 3)
    P = find(G, 'PolygonVertexIndex')[0][1][0].copy(); assert (np.diff(np.r_[-1, np.where(P < 0)[0]]) == 4).all(), 'quads only'
    P[P < 0] = ~P[P < 0]; Q = P.reshape(-1, 4)
    mi = find(find(G, 'LayerElementMaterial')[0], 'Materials')[0][1][0]
    J = {}; Wd = {}
    to_m = lambda t: np.array([t[0], -t[2], t[1]]) / 100           # (the skeleton: centimetres, y up)
    for k in obj[2]:
        if k[0] == 'Deformer' and k[1][2] == 'Cluster':
            b = cl2b[k[1][0]]; J[b] = to_m(find(k, 'TransformLink')[0][1][0].reshape(4, 4)[3, :3])
            ix = find(k, 'Indexes')
            if ix: Wd[b] = (ix[0][1][0], find(k, 'Weights')[0][1][0])
    pose = [k for k in obj[2] if k[0] == 'Pose'][0]
    for pn in find(pose, 'PoseNode'):
        b = nm(byid[find(pn, 'Node')[0][1][0]]); J.setdefault(b, to_m(find(pn, 'Matrix')[0][1][0].reshape(4, 4)[3, :3]))
    names = sorted(Wd); Wm = np.zeros((len(V), len(names)), np.float32)
    for i, b in enumerate(names): Wm[Wd[b][0], i] = Wd[b][1]
    bi = np.argsort(-Wm, 1)[:, :4]; bw = np.take_along_axis(Wm, bi, 1); bw /= np.maximum(bw.sum(1, keepdims=True), 1e-9)
    jn = sorted(J)
    return dict(V=V.astype(np.float32), Q=Q.astype(np.int32), mi=mi.astype(np.uint8), bones=np.array(names), bi=bi.astype(np.uint8),
                bw=(bw * 255).round().astype(np.uint8), jn=np.array(jn), jp=np.array([J[k] for k in jn], np.float32))

if __name__ == '__main__':
    D = load_fbx(sys.argv[1]); out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data', 'basehuman.npz')
    np.savez_compressed(out, **D); print('%s: %d points, %d quads, %d bones, %d KB' % (out, len(D['V']), len(D['Q']), len(D['bones']), os.path.getsize(out) // 1024))
