#!/usr/bin/env python3
# The Be a Pro apartment's textures (CHL2026-Godot assets/apt): made here, not drawn - each one tiles, and each
# material comes as two pictures: <name>.png (RGB its colour - most are near-white detail the game tints with the
# colour you picked - and A how rough it is) and <name>_n.png (its normal map, OpenGL style: green up).
#   python3 tools/apt_textures.py            (writes assets/apt/*.png; about a minute; or name the ones to make)
import numpy as np, os, sys
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "apt")
R = np.random.default_rng(2026)

def fbm(n, beta=2.0, lo=1.0, seed=None, aniso=(1.0, 1.0)):
	"""tileable fractal noise, n x n, 0..1: random phases with a 1/f^beta falloff (FFT: wraps at the edges)"""
	rng = np.random.default_rng(seed) if seed is not None else R
	fx = np.fft.fftfreq(n)[None, :] * n * aniso[0]; fy = np.fft.fftfreq(n)[:, None] * n * aniso[1]
	f = np.sqrt(fx * fx + fy * fy); f[0, 0] = 1
	amp = 1.0 / np.power(np.maximum(f, lo), beta / 2.0); amp[0, 0] = 0
	ph = rng.uniform(0, 2 * np.pi, (n, n))
	v = np.real(np.fft.ifft2(amp * np.exp(1j * ph)))
	v -= v.min(); v /= max(1e-9, v.max()); return v

def band(n, lo, hi, seed=None):
	"""noise between two frequencies (cycles per tile)"""
	rng = np.random.default_rng(seed) if seed is not None else R
	fx = np.fft.fftfreq(n)[None, :] * n; fy = np.fft.fftfreq(n)[:, None] * n; f = np.sqrt(fx * fx + fy * fy)
	amp = ((f >= lo) & (f <= hi)).astype(float) / np.maximum(f, 1)
	v = np.real(np.fft.ifft2(amp * np.exp(1j * rng.uniform(0, 2 * np.pi, (n, n)))))
	v -= v.min(); v /= max(1e-9, v.max()); return v

def normal_from(h, strength):
	"""a normal map from a height field (tileable: differences wrap)"""
	dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
	dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
	nx, ny, nz = -dx, dy, np.ones_like(h)   # (image rows run down; OpenGL green is up)
	l = np.sqrt(nx * nx + ny * ny + nz * nz)
	return np.stack([nx / l, ny / l, nz / l], -1) * 0.5 + 0.5

def save(name, rgb, rough, h=None, strength=2.0):
	os.makedirs(OUT, exist_ok=True)
	rgb = np.clip(rgb, 0, 1); rough = np.clip(rough, 0, 1)
	a = np.concatenate([rgb, rough[..., None]], -1)
	Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))
	if h is not None:
		Image.fromarray((normal_from(h, strength) * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, name + "_n.png"))
	print("  ", name)

def grey(v): return np.repeat(v[..., None], 3, -1)

# ---------------------------------------------------------------- walls, ceiling
def plaster():   # painted drywall: a roller's orange-peel, soft waviness (4 ft a tile)
	n = 512; peel = band(n, 60, 140); wave = fbm(n, 3.0)
	h = peel * 0.6 + wave * 0.4
	col = grey(0.94 + 0.05 * (wave - 0.5) + 0.025 * (peel - 0.5))
	save("plaster", col, 0.82 + 0.08 * peel, h, 3.0)

def ceiling():   # a knock-down ceiling: flattened splats (4 ft)
	n = 512; s = fbm(n, 1.4); k = np.clip((s - 0.52) * 6, 0, 1); k = np.minimum(k, 0.6)
	h = k + 0.25 * band(n, 80, 200)
	save("ceiling", grey(0.95 + 0.04 * k - 0.02 * band(n, 4, 12)), np.full((n, n), 0.92), h, 4.0)

# ---------------------------------------------------------------- floors
def carpet():   # worn carpet: tufts, flattened paths, old stains (3 ft)
	n = 512; tufts = band(n, 90, 240); clump = band(n, 20, 60); wear = fbm(n, 3.2)
	h = tufts * 0.7 + clump * 0.3
	v = 0.78 + 0.22 * tufts * 0.8 + 0.08 * (clump - 0.5) - 0.12 * np.clip(wear - 0.55, 0, 1) * 2
	stain = np.clip((fbm(n, 2.6) - 0.72) * 5, 0, 1) * 0.18
	save("carpet", grey(np.clip(v - stain, 0, 1)), np.full((n, n), 0.97), h, 5.0)

def lino():   # the starter kitchen's cracked checkerboard linoleum (4 ft: 4 x 4 squares)
	n = 512; px = n // 4; img = np.zeros((n, n, 3)); y, x = np.mgrid[0:n, 0:n]
	chk = ((x // px + y // px) & 1).astype(float)
	a = np.array([0.725, 0.70, 0.61]); b = np.array([0.56, 0.54, 0.486])
	img = a * chk[..., None] + b * (1 - chk[..., None])
	img *= (0.94 + 0.1 * fbm(n, 2.4))[..., None]
	grime = np.clip((fbm(n, 2.0) - 0.6) * 2, 0, 1) * 0.25; img *= (1 - grime)[..., None]
	seam = ((x % px < 2) | (y % px < 2)).astype(float); img *= (1 - 0.35 * seam)[..., None]
	crack = Image.new("L", (n, n), 0); d = ImageDraw.Draw(crack)
	for _ in range(9):
		cx, cy = R.uniform(0, n, 2); ang = R.uniform(0, 6.28)
		for _ in range(14):
			ang += R.normal(0, 0.5); nx_, ny_ = cx + np.cos(ang) * 9, cy + np.sin(ang) * 9
			d.line([(cx, cy), (nx_, ny_)], fill=255, width=1); cx, cy = nx_ % n, ny_ % n
	c = np.asarray(crack.filter(ImageFilter.GaussianBlur(0.6))) / 255.0
	img *= (1 - 0.5 * c)[..., None]
	h = -seam * 0.6 - c * 0.8 + 0.1 * fbm(n, 3.0)
	save("lino", img, 0.55 + 0.25 * grime / 0.25 * 0.5 + 0.1 * seam, h, 3.0)

def planks(name, width_ft, len_ft, tile_ft=8, n=1024, grey_tone=True, gloss=0.45):
	"""wood planks along x: each plank its own tone and grain, seams and butt joints (tile_ft a tile)"""
	ppf = n / tile_ft; pw = width_ft * ppf; rows = int(round(tile_ft / width_ft)); pw = n / rows
	tone = np.zeros((n, n)); grain = np.zeros((n, n)); h = np.zeros((n, n))
	y, x = np.mgrid[0:n, 0:n].astype(float)
	g1 = fbm(n, 2.2, aniso=(0.06, 1.0)); g2 = band(n, 40, 160); fig = fbm(n, 2.8, aniso=(0.2, 1.0))
	for r in range(rows):
		y0 = r * pw; m = (y >= y0) & (y < y0 + pw)
		xs = R.uniform(0, len_ft * ppf); edges = [xs - len_ft * ppf]
		while edges[-1] < n + len_ft * ppf: edges.append(edges[-1] + R.uniform(len_ft * 0.7, len_ft * 1.3) * ppf)
		for k in range(len(edges) - 1):
			a, b = edges[k], edges[k + 1]
			for off in (-n, 0, n):
				mm = m & (x >= a + off) & (x < b + off)
				if not mm.any(): continue
				t = R.uniform(-0.12, 0.12); sh = R.integers(0, n)
				tone[mm] = t
				grain[mm] = np.roll(g1, sh, 1)[mm] * 0.6 + np.roll(fig, sh, 0)[mm] * 0.4
				ex = np.minimum(np.abs(x[mm] - (a + off)), np.abs(x[mm] - (b + off)))
				h[mm] = -np.exp(-ex / 1.2) * 0.8
		ey = np.minimum(np.abs(y - y0), np.abs(y - (y0 + pw)))
		h[m] += -np.exp(-ey[m] / 1.2) * 0.8
	seam = np.clip(-h, 0, 1)
	v = 0.8 + tone + 0.22 * (grain - 0.5) + 0.05 * (g2 - 0.5)
	v *= 1 - 0.45 * seam
	h += 0.15 * grain + 0.05 * g2
	save(name, grey(np.clip(v, 0, 1)), np.clip(gloss + 0.25 * (1 - grain) * 0.4 + 0.3 * seam, 0, 1), h, 3.0)

def marble():   # polished 2 ft tiles, grey veins, grout (4 ft a tile)
	n = 1024; y, x = np.mgrid[0:n, 0:n].astype(float); t = n // 2
	base = np.zeros((n, n))
	for ty in range(2):
		for tx in range(2):
			f = fbm(t, 3.2); n1 = fbm(t, 3.4); n2 = fbm(t, 3.0)
			r1 = 1 - np.abs(n1 - 0.5) * 2; r2 = 1 - np.abs(n2 - 0.5) * 2   # (ridges: long wandering veins where the noise crosses its middle)
			vv = np.power(r1, 70) * 0.5 + np.power(r1, 12) * 0.08 + np.power(r2, 120) * 0.25
			base[ty * t:(ty + 1) * t, tx * t:(tx + 1) * t] = 0.96 - vv - 0.04 * f
	gr = ((x % t < 4) | (y % t < 4)).astype(float)
	v = base * (1 - gr) + 0.55 * gr
	h = -gr * 1.0 + 0.02 * fbm(n, 3)
	save("marble", np.stack([v * 0.99, v * 0.985, v * 0.975], -1), 0.12 + 0.6 * gr, h, 2.0)

def smalltile():   # the bathroom's small square tiles (3 ft: 4 x 4), each a hair different
	n = 512; px = n // 4; y, x = np.mgrid[0:n, 0:n]; v = np.ones((n, n)) * 0.92
	for j in range(4):
		for i in range(4): v[j * px:(j + 1) * px, i * px:(i + 1) * px] += R.uniform(-0.05, 0.04)
	gx = np.minimum(x % px, px - 1 - x % px); gy = np.minimum(y % px, px - 1 - y % px); g = np.minimum(gx, gy)
	gr = np.clip(1 - (g - 3) / 3.0, 0, 1)
	v = v * (1 - gr) + 0.62 * gr; v *= 0.97 + 0.04 * fbm(n, 2.5)
	h = -gr + 0.03 * fbm(n, 3)
	save("tile", grey(v), 0.2 + 0.6 * gr, h, 3.0)

# ---------------------------------------------------------------- furniture
def wood():   # furniture wood: straight grain along x with figure (2 ft)
	n = 512; y, x = np.mgrid[0:n, 0:n].astype(float)
	w = fbm(n, 2.6, aniso=(0.08, 1.0)); fine = band(n, 60, 200)
	rings = np.sin((y / n * 34 + w * 5) * 6.2832) * 0.5 + 0.5
	v = 0.82 + 0.12 * (rings - 0.5) + 0.06 * (fine - 0.5) - 0.06 * (w - 0.5)
	save("wood", grey(v), 0.45 + 0.15 * rings, rings * 0.4 + fine * 0.3, 2.0)

def fabric():   # woven upholstery (1 ft): a basket weave, slubs
	n = 512; y, x = np.mgrid[0:n, 0:n].astype(float); k = 2 * np.pi / (n / 64)
	wa = np.sin(x * k) * 0.5 + 0.5; wb = np.sin(y * k) * 0.5 + 0.5; chk = (np.sin(x * k / 2) * np.sin(y * k / 2) > 0)
	h = np.where(chk, wa, wb); slub = band(n, 10, 40)
	v = 0.86 + 0.1 * (h - 0.5) + 0.06 * (slub - 0.5)
	save("fabric", grey(v), 0.95 + 0.0 * h, h * 0.7 + slub * 0.3, 2.5)

def corduroy():   # the thrift recliner's ribs (1 ft)
	n = 512; y, x = np.mgrid[0:n, 0:n].astype(float); rib = np.power(np.sin(y / n * 2 * np.pi * 28) * 0.5 + 0.5, 0.6)
	h = rib + 0.1 * band(n, 100, 240)
	save("corduroy", grey(0.74 + 0.22 * rib), 0.95 - 0.1 * rib, h, 3.0)

def leather():   # pebbled leather (1 ft)
	n = 512; c = band(n, 40, 90); cr = np.clip(1 - np.abs(band(n, 30, 60) - 0.5) * 8, 0, 1)
	h = c * 0.7 - cr * 0.4
	save("leather", grey(0.9 + 0.08 * (c - 0.5) - 0.08 * cr), 0.5 + 0.2 * cr + 0.1 * c, h, 2.5)

def metal():   # brushed steel (1 ft): fine streaks along x
	n = 512; s = fbm(n, 2.0, aniso=(0.02, 1.0)); f = band(n, 150, 256)
	save("metal", grey(0.88 + 0.08 * (s - 0.5)), 0.32 + 0.12 * s, s * 0.5 + f * 0.1, 1.0)

def stone():   # quartz / granite counters (2 ft): fine speckle, a few flecks
	n = 512; sp = band(n, 120, 256); fl = (fbm(n, 1.2) > 0.82).astype(float); cl = fbm(n, 2.6)
	v = 0.9 + 0.06 * (sp - 0.5) - 0.15 * fl + 0.04 * (cl - 0.5)
	save("stone", grey(v), 0.22 + 0.1 * sp, sp * 0.2 + fl * 0.2, 1.0)

def felt():   # the pool table's felt (2 ft)
	n = 512; f = band(n, 120, 256) * 0.6 + fbm(n, 2.0) * 0.4
	save("felt", grey(0.9 + 0.1 * (f - 0.5)), np.full((n, n), 0.98), f, 1.5)

def butcher():   # the cart's butcher block: strips of end grain (2 ft)
	n = 512; y, x = np.mgrid[0:n, 0:n].astype(float); strip = (y // (n / 12)).astype(int); v = np.zeros((n, n))
	for k in range(12): v[strip == k] = R.uniform(-0.1, 0.1)
	g = fbm(n, 2.4, aniso=(0.05, 1.0)); sm = (np.abs((y % (n / 12)) - 0.5) < 1.2).astype(float)
	v = 0.8 + v + 0.14 * (g - 0.5) - 0.3 * sm
	save("butcher", grey(v), 0.6 + 0.1 * g, g * 0.4 - sm * 0.5, 2.0)

# ---------------------------------------------------------------- pictures
def skyline():   # through the windows: late afternoon over the city (2048 x 512, wraps sideways; 190 ft tall round a 120 ft circle)
	W, H = 2048, 512; Z0, Z1 = 110.0, -80.0
	row = lambda z: int((Z0 - z) / (Z0 - Z1) * H)
	sun_x, sun_y = 660, row(46.0)
	yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
	t = np.clip(yy / row(-5.0), 0, 1); t = np.nan_to_num(t)
	top = np.array([0.24, 0.42, 0.74]); mid = np.array([0.55, 0.66, 0.82]); hor = np.array([0.99, 0.8, 0.58])
	sky = np.where(t[..., None] < 0.6, top + (mid - top) * (t[..., None] / 0.6) ** 1.2, mid + (hor - mid) * ((t[..., None] - 0.6) / 0.4) ** 1.1)
	dx = np.minimum(np.abs(xx - sun_x), W - np.abs(xx - sun_x)); dd = np.sqrt((dx * 0.6) ** 2 + (yy - sun_y) ** 2)
	glow = np.exp(-dd / 120.0)[..., None] * np.array([0.55, 0.38, 0.18]) + np.exp(-dd / 18.0)[..., None] * np.array([0.6, 0.55, 0.4])
	n = fbm(1024, 2.2, seed=7); n = np.tile(n, (1, 2))[:H, :W]   # (clouds: soft streaks, lit from the sun's side)
	band = np.exp(-((yy - row(70.0)) / 70.0) ** 2) * 0.9 + np.exp(-((yy - row(30.0)) / 40.0) ** 2) * 0.6
	cov = np.clip((n - 0.52) * 3.2, 0, 1) * band
	lit = np.exp(-dd / 500.0)
	ccol = np.array([0.98, 0.93, 0.88])[None, None, :] * (0.75 + 0.35 * lit[..., None]) + np.array([0.1, 0.0, -0.1]) * lit[..., None]
	sky = sky * (1 - cov[..., None] * 0.75) + ccol * cov[..., None] * 0.75 + glow
	img = Image.fromarray((np.clip(sky, 0, 1) * 255).astype(np.uint8), "RGB"); d = ImageDraw.Draw(img)
	hz = np.array([0.93, 0.8, 0.66])
	def rect(x0, y0, x1, y1, col):   # (wrapping sideways)
		for o in (-W, 0, W):
			if x1 + o >= 0 and x0 + o < W: d.rectangle([x0 + o, y0, x1 + o, y1], fill=col)
	def cv(c): return tuple(int(v * 255) for v in np.clip(c, 0, 1))
	PAL = [(0.36, 0.4, 0.48), (0.46, 0.34, 0.3), (0.55, 0.5, 0.44), (0.3, 0.4, 0.52), (0.42, 0.42, 0.42)]
	for layer, (base, haze, zlo, zhi, wlo, whi) in enumerate([((0.52, 0.56, 0.64), 0.66, 0.0, 42.0, 22, 70), ((0.36, 0.4, 0.48), 0.42, -6.0, 64.0, 30, 95), ((0.2, 0.23, 0.28), 0.12, -30.0, 50.0, 40, 120)]):
		x = int(R.uniform(0, 40))
		while x < W:
			w = int(R.uniform(wlo, whi)); topz = R.uniform(zlo, zhi); top = row(topz)
			tint = (np.array(base) * 0.5 + np.array(PAL[int(R.integers(0, len(PAL)))]) * 0.5 * (0.6 if layer == 2 else 1.0)) * R.uniform(0.85, 1.12)
			col = tint * (1 - haze) + hz * haze
			rect(x, top, x + w, H, cv(col))
			side = max(3, w // 6); sl = 1 if ((x + w * 0.5 - sun_x) % W) > W / 2 else -1   # (the face toward the sun, warmer and brighter)
			lc = col * (1.12 + 0.25 * (1 - haze)) + np.array([0.06, 0.03, -0.01]) * (1 - haze)
			if sl > 0: rect(x + w - side, top, x + w, H, cv(lc))
			else: rect(x, top, x + side, H, cv(lc))
			if layer >= 1:   # windows: a grid, some lit, the rest holding the sky
				gy = 7 if layer == 1 else 9; gx = 6 if layer == 1 else 8; wy = top + 6
				while wy < H - 2:
					wx = x + 4
					while wx < x + w - 5:
						r = R.random()
						if r < 0.025: wc = np.array([1.0, 0.82, 0.5])
						elif r < 0.5: wc = col * 0.8 + np.array([0.55, 0.62, 0.78]) * 0.2
						else: wc = col * 1.25 + np.array([0.08, 0.1, 0.14]) * (1 - haze)
						wc = wc * (1 - haze * 0.6) + hz * haze * 0.6
						rect(wx, wy, wx + gx - 3, wy + gy - 3, cv(wc))
						wx += gx
					wy += gy
			if R.random() < 0.35 and layer >= 1:   # (a water tower, an antenna, the boxes on the roof)
				k = R.random()
				if k < 0.4:
					tx = x + int(w * R.uniform(0.2, 0.7)); th = 12 if layer == 2 else 8
					rect(tx, top - th, tx + th, top, cv(col * 0.8)); d.polygon([(tx - 2, top - th), (tx + th + 2, top - th), (tx + th // 2, top - th - th // 2)], fill=cv(col * 0.7))
				elif k < 0.7: rect(x + w // 2, top - int(R.uniform(15, 45)), x + w // 2 + 2, top, cv(col * 0.7))
				else:
					for j in range(3): rect(x + 4 + j * 10, top - 5, x + 11 + j * 10, top, cv(col * 0.9))
			x += w + int(R.uniform(-8, 20) if layer < 2 else R.uniform(10, 70))
	img = img.filter(ImageFilter.GaussianBlur(0.6))
	img.save(os.path.join(OUT, "skyline.png")); print("   skyline")

def broadcast():   # what's on TV: a game, from the broadcast camera (768 x 432)
	W, H = 768, 432; img = Image.new("RGB", (W, H), (230, 236, 242)); d = ImageDraw.Draw(img)
	d.rectangle([0, 0, W, 120], fill=(34, 40, 58))   # the crowd
	for _ in range(1400):
		x, y = R.uniform(0, W), R.uniform(0, 118); c = tuple(int(v) for v in R.uniform(40, 200, 3)); d.ellipse([x, y, x + 5, y + 6], fill=c)
	d.rectangle([0, 112, W, 150], fill=(245, 245, 245)); d.rectangle([0, 146, W, 152], fill=(240, 190, 60))   # the boards
	for k in range(6): d.rectangle([k * 140 + 10, 118, k * 140 + 120, 142], fill=[(200, 30, 46), (30, 80, 160), (20, 20, 20)][k % 3])
	ice = Image.new("RGB", (W, H - 152), (236, 242, 248)); di = ImageDraw.Draw(ice)
	di.polygon([(W * 0.48, 0), (W * 0.52, 0), (W * 0.6, H), (W * 0.4, H)], fill=(212, 50, 52))
	for xx in (0.22, 0.78): di.polygon([(W * (xx - 0.02), 0), (W * (xx + 0.02), 0), (W * (xx + 0.06 * (1 if xx > 0.5 else -1) + 0.03), H), (W * (xx + 0.06 * (1 if xx > 0.5 else -1) - 0.03), H)], fill=(40, 90, 200))
	di.ellipse([W * 0.42, 60, W * 0.58, 140], outline=(40, 90, 200), width=3)
	img.paste(ice, (0, 152))
	for k in range(9):   # the players
		x, y = R.uniform(60, W - 60), R.uniform(190, 400); s = 0.6 + (y - 190) / 300; c = (200, 30, 46) if k % 2 else (30, 60, 140)
		d.ellipse([x - 9 * s, y - 34 * s, x + 9 * s, y - 16 * s], fill=c); d.rectangle([x - 11 * s, y - 20 * s, x + 11 * s, y + 6 * s], fill=c)
		d.rectangle([x - 8 * s, y + 6 * s, x + 8 * s, y + 26 * s], fill=(20, 20, 24)); d.line([(x + 10 * s, y), (x + 34 * s, y + 24 * s)], fill=(30, 30, 30), width=3)
	d.ellipse([W * 0.53, 300, W * 0.53 + 9, 305], fill=(10, 10, 10))
	d.rectangle([24, 22, 290, 58], fill=(11, 18, 32)); d.rectangle([24, 22, 120, 58], fill=(200, 16, 46)); d.rectangle([150, 22, 246, 58], fill=(30, 70, 160))
	d.rectangle([246, 22, 290, 58], fill=(240, 200, 60))
	img = img.filter(ImageFilter.GaussianBlur(0.6)); img.save(os.path.join(OUT, "broadcast.png")); print("   broadcast")

def books():   # a shelf of books, spine out (1024 x 128: 4 ft of shelf)
	W, H = 1024, 128; img = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(img); x = 0
	pal = [(120, 30, 34), (30, 60, 110), (40, 90, 60), (200, 180, 140), (60, 60, 64), (170, 120, 40), (90, 40, 80), (220, 220, 210), (30, 30, 34)]
	while x < W:
		w = int(R.uniform(12, 30)); h = int(R.uniform(80, 126)); c = pal[R.integers(0, len(pal))]
		d.rectangle([x, H - h, x + w - 2, H], fill=c + (255,))
		for k in range(R.integers(1, 3)): yy = H - h + int(R.uniform(8, h - 12)); d.rectangle([x + 2, yy, x + w - 4, yy + 3], fill=(230, 200, 120, 255))
		x += w
	img.save(os.path.join(OUT, "books.png")); print("   books")

def decals():   # the mess on the walls and floors, with alpha: a hole, a crack, a stain, a scuff
	n = 256; y, x = np.mgrid[0:n, 0:n].astype(float) / n - 0.5; r = np.sqrt(x * x + y * y); a = np.arctan2(y, x)
	jag = 0.25 + 0.035 * np.sin(a * 5 + 1) + 0.022 * np.sin(a * 11) + 0.012 * np.sin(a * 23 + 2)
	hole = r < jag * 0.55; paper = (r < jag * 0.85) & ~hole; flake = (r < jag * 1.25 + 0.015 * np.sin(a * 17)) & ~hole & ~paper
	rgb = np.zeros((n, n, 3)); al = np.zeros((n, n))
	rgb[flake] = [0.86, 0.84, 0.8]; al[flake] = 0.55
	rgb[paper] = [0.84, 0.8, 0.7]; al[paper] = 1.0
	depth = np.clip(1 - r / (jag * 0.55), 0, 1)
	rgb[hole] = (np.array([0.16, 0.14, 0.12])[None, :] * (1 - 0.6 * depth[hole][:, None])); al[hole] = 1.0
	Image.fromarray((np.concatenate([rgb, al[..., None]], -1) * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "d_hole.png"))
	img = Image.new("RGBA", (512, 512), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
	for k in range(3):
		cx, cy, ang = 256, 256, R.uniform(0, 6.28)
		for s in range(16): ang += R.normal(0, 0.45); nx_, ny_ = cx + np.cos(ang) * 18, cy + np.sin(ang) * 18; d.line([(cx, cy), (nx_, ny_)], fill=(52, 44, 36, 230), width=max(1, 4 - s // 4)); cx, cy = nx_, ny_
	img.filter(ImageFilter.GaussianBlur(0.7)).save(os.path.join(OUT, "d_crack.png"))
	st = np.clip((fbm(n, 2.4) * 0.6 + (0.5 - r) * 1.6 - 0.45) * 3, 0, 1); ring = np.clip(1 - np.abs(st - 0.15) * 10, 0, 1)
	Image.fromarray((np.stack([np.full((n, n), 0.42), np.full((n, n), 0.36), np.full((n, n), 0.26), np.clip(st * 0.55 + ring * 0.4, 0, 1)], -1) * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "d_stain.png"))
	sc = np.clip((band(n, 3, 10) - 0.45) * 3, 0, 1) * np.clip(1 - r * 2.2, 0, 1)
	Image.fromarray((np.stack([np.full((n, n), 0.2), np.full((n, n), 0.19), np.full((n, n), 0.17), sc * 0.5], -1) * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "d_scuff.png"))
	sh = np.clip(1 - r * 2, 0, 1) ** 1.6   # (a soft round shadow, under things)
	Image.fromarray((np.stack([np.zeros((n, n))] * 3 + [sh], -1) * 255).astype(np.uint8), "RGBA").save(os.path.join(OUT, "d_shadow.png"))
	print("   decals")

if __name__ == "__main__":
	print("apartment textures ->", os.path.normpath(OUT))
	if len(sys.argv) > 1:   # (just these: python3 tools/apt_textures.py skyline decals)
		for k in sys.argv[1:]: globals()[k]()
		sys.exit(0)
	plaster(); ceiling(); carpet(); lino()
	planks("vinyl", 0.62, 4.5, gloss=0.55); planks("oak", 0.38, 3.5, gloss=0.42)
	marble(); smalltile(); wood(); fabric(); corduroy(); leather(); metal(); stone(); felt(); butcher()
	skyline(); broadcast(); books(); decals()
