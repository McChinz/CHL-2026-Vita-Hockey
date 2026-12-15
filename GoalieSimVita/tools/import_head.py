#!/usr/bin/env python3
"""Reads a head model from a glTF (.gltf + .bin; positions and triangles) into tools/data/head.npz, for the players'
faces (human_head.py uses it before BaseHuman's head when it's there).

The head in use: "Human head" by ADAMA (https://sketchfab.com/tnshwsh),
https://sketchfab.com/3d-models/human-head-41319c63c3d34f7ea6b04bf2b8c092f1 - licensed CC-BY-4.0
(http://creativecommons.org/licenses/by/4.0/). Credit kept in tools/data/head_credit.txt.
Usage: python3 tools/import_head.py path/to/scene.gltf
"""
import os, sys, json, numpy as np

def load_gltf(path):
    g = json.load(open(path)); b = open(os.path.join(os.path.dirname(path), g['buffers'][0]['uri']), 'rb').read()
    def acc(i):
        a = g['accessors'][i]; bv = g['bufferViews'][a['bufferView']]; off = bv.get('byteOffset', 0) + a.get('byteOffset', 0)
        n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3}[a['type']]; dt = {5126: '<f4', 5125: '<u4', 5123: '<u2'}[a['componentType']]
        st = bv.get('byteStride', 0); isz = np.dtype(dt).itemsize * n
        if st and st != isz: return np.frombuffer(b, np.uint8, a['count'] * st, off).reshape(a['count'], st)[:, :isz].copy().view(dt).reshape(a['count'], n)
        return np.frombuffer(b, dt, a['count'] * n, off).reshape(a['count'], n)
    pr = g['meshes'][0]['primitives'][0]
    return acc(pr['attributes']['POSITION']).astype(np.float32), acc(pr['indices']).reshape(-1, 3).astype(np.int32)

if __name__ == '__main__':
    V, F = load_gltf(sys.argv[1]); d = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'data')
    np.savez_compressed(os.path.join(d, 'head.npz'), V=V, F=F)   # (as the file has it: y up, z toward his front)
    print('head.npz: %d points, %d triangles' % (len(V), len(F)))
