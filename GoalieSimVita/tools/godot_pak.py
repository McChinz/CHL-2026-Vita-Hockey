#!/usr/bin/env python3
"""The Godot app's copy of the game's files: CHL2026-Godot/chl/game.pak

    python3 tools/godot_pak.py ASSETS_DIR PACK_DIR OUT.pak

ASSETS_DIR  GoalieSimVita/assets (the soundtrack, logos, looks, sound) - unpacked into the app's assets folder
PACK_DIR    the data pack (tools/make_pack.py out/pack) - unpacked into the data folder's pack/
The app (scripts/game.gd) unpacks it the first time it starts and again whenever the stamp changes. Layout:
"CHLPAK1\\n", u32 + the stamp, then per file: u32 + its name, u64 + its bytes.
"""
import hashlib, os, struct, sys

def files(root, prefix):
    out = []
    for d, _, fs in os.walk(root):
        for f in sorted(fs):
            if f in ('README.md', '.gitkeep', '.DS_Store') or f.startswith('.'): continue
            p = os.path.join(d, f); out.append((prefix + os.path.relpath(p, root).replace(os.sep, '/'), p))
    return sorted(out)

def main(assets, pack, out):
    items = files(assets, '') + (files(pack, 'pack/') if pack and os.path.isdir(pack) else [])
    h = hashlib.sha1()
    for n, p in items: h.update(n.encode()); h.update(open(p, 'rb').read())
    stamp = h.hexdigest().encode()
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, 'wb') as o:
        o.write(b'CHLPAK1\n'); o.write(struct.pack('<I', len(stamp))); o.write(stamp)
        for n, p in items:
            b = open(p, 'rb').read(); nb = n.encode(); o.write(struct.pack('<I', len(nb))); o.write(nb); o.write(struct.pack('<Q', len(b))); o.write(b)
    print('  %s: %d files, %.1f MB' % (out, len(items), os.path.getsize(out) / 1e6))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else '', sys.argv[3] if len(sys.argv) > 3 else 'game.pak')
