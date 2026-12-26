# The apartment's furniture, part two (furn.gd has the rest): the kitchen - cabinets, counters, the range, the
# fridge, the sink, the table, your counter appliances, the island - the bathroom, and the penthouse's man cave.
extends RefCounted

const Mk := preload("res://scripts/apt/mk.gd")
const SLOT := 100
const HS_ISLE := 4
const HS_BAR := 18
const HS_GAME := 19
const HS_CAVE := 20
const HS_CPAINT := 22
const APT_JUNK := 20
const APT_COUNTER := 40

static func part(mk: Mk, room: int, ids: Array = [], shadow := 1) -> Dictionary: return {"mk": mk, "room": room, "ids": ids, "shadow": shadow}
static func omni(p: Vector3, col: Color, e: float, rng: float, rooms: Array, g := -1) -> Dictionary: return {"omni": [p, col, e, rng, rooms, g]}

static func pieces(w: Object, want: Dictionary, S: Callable) -> void:
	var L: Dictionary = w.L
	want["kitchen"] = [S.call([]), func() -> Array: return kitchen(w)]
	want["dishes"] = [S.call([w.junk(16)]), func() -> Array: return dishes(w)]
	want["ctr"] = [S.call([L.ctr, L.ctrCol]), func() -> Array: return counter_items(w)]
	want["isle"] = [S.call([L.sel[HS_ISLE], L.col[HS_ISLE]]), func() -> Array: return island(w)]
	want["bath"] = [S.call([L.team]), func() -> Array: return bath(w)]
	if w.lvl == 2:
		want["cave"] = [S.call([L.team]), func() -> Array: return cave_walls(w)]
		want["bar"] = [S.call([L.sel[HS_BAR], L.col[HS_BAR], L.team]), func() -> Array: return bar(w)]
		want["game"] = [S.call([L.sel[HS_GAME], L.col[HS_GAME]]), func() -> Array: return game_table(w)]
		want["seats"] = [S.call([L.sel[HS_CAVE], L.col[HS_CAVE]]), func() -> Array: return cave_seats(w)]

static func footprints(w: Object) -> Array:
	var o := []; var d: Dictionary = w.dm; var EX: float = d.EX; var KX: float = d.KX; var KY: float = d.KY; var KB: float = d.KB
	o.append([EX, 1.0, KX, KY]); o.append([22.6, KB - 2.25, EX, KY]); o.append([20.3, KB - 2.45, 22.4, KY])
	o.append([23.1, 3.1, 26.4, 5.9, 0.55])
	if w.lvl >= 1 and w.sel(HS_ISLE) > 0:
		var big: bool = w.lvl >= 2; var x0 := 29.0 if big else 29.5; var x1 := 38.5 if big else 34.5; var y1 := 8.8 if big else 7.8
		if w.sel(HS_ISLE) == 1: o.append([x0 + 1, 5.6, x1 - 1, y1 - 0.4, 0.5])
		else: o.append([x0, 5.2, x1, y1])
	var x0: float = 14.0 + float(d.WT); var y0: float = float(d.BY) + float(d.WT); var y1: float = float(d.AY) - float(d.WT)
	if w.lvl < 2: o.append([x0, y1 - 2.4, 20.0 - float(d.WT), y1])
	o.append([x0, y0 + 0.4, x0 + 1.7, y0 + 2.5]); o.append([x0, y0 + 2.85, x0 + 1.6, y0 + 3.95, 0.45])
	if w.lvl == 2:
		var cx0: float = KX + float(d.WT); var cx1: float = float(d.AX) - float(d.WT); var gx := (cx0 + cx1) * 0.5
		if w.sel(HS_BAR) >= 2: o.append([cx1 - 1.1, 1.0, cx1, 9.0]); o.append([cx1 - 4.4, 1.0, cx1 - 3.0, 8.5])
		if w.sel(HS_GAME) >= 2: o.append([gx - 3.5, 13.2, gx + 3.5, 16.8, 0.5])
		if w.sel(HS_CAVE) >= 2: o.append([gx - 4.5, y1 - 9.0, gx + 4.5, y1 - 6.6])
	return o

static func lean(mk: Mk, p: Vector3, ay: float, ax: float, fn: Callable) -> void:
	var keep := mk.M
	mk.M = keep * Transform3D(Basis(), p) * Transform3D(Basis(Vector3(0, 1, 0), ay) * Basis(Vector3(1, 0, 0), ax), Vector3.ZERO) * Transform3D(Basis(), -p)
	fn.call(); mk.M = keep

# ---------------------------------------------------------------- the kitchen
# a cabinet door (or drawer front) on a face: facing -x at x (y0..y1) or -y at y (x0..x1); style 0 a flat slab and a
# knob, 1 shaker and a knob, 2 a slab and a long black pull
static func _door(mk: Mk, alongy: bool, f: float, a: float, b: float, z0: float, z1: float, col: Color, style: int, pull := 0) -> void:
	var P := func(u: float, d: float, z: float) -> Vector3: return Vector3(f - d, u, z) if alongy else Vector3(u, f - d, z)
	var bx := func(m: String, u0: float, d0: float, za: float, u1: float, d1: float, zb: float, c: Color, rr: float) -> void:
		var p0: Vector3 = P.call(u0, d0, za); var p1: Vector3 = P.call(u1, d1, zb)
		mk.rbox(m, minf(p0.x, p1.x), minf(p0.y, p1.y), minf(p0.z, p1.z), maxf(p0.x, p1.x), maxf(p0.y, p1.y), maxf(p0.z, p1.z), rr, c, 0)
	var m := "wood_l" if style != 2 else "gloss"
	if style == 1:
		bx.call(m, a, 0.0, z0, b, 0.03, z1, col.darkened(0.06), 0.01)
		for e in [[a, a + 0.22, z0, z1], [b - 0.22, b, z0, z1], [a + 0.22, b - 0.22, z0, z0 + 0.22], [a + 0.22, b - 0.22, z1 - 0.22, z1]]:
			bx.call(m, e[0], 0.03, e[2], e[1], 0.075, e[3], col, 0.012)
	else:
		bx.call(m, a, 0.0, z0, b, 0.07, z1, col, 0.015)
	var hu := b - 0.18 if pull == 0 else (a + b) * 0.5; var hz := z1 - 0.3 if pull == 0 else (z1 - 0.18 if pull == 2 else z0 + 0.25)
	if pull == 3: hz = (z0 + z1) * 0.5
	if style == 2:
		var p0: Vector3 = P.call(hu - 0.35 if pull > 0 else hu, 0.09, hz); var p1: Vector3 = P.call(hu + 0.35 if pull > 0 else hu, 0.12, hz)
		if pull > 0: mk.tube("metal", [P.call(hu - 0.35, 0.07, hz), P.call(hu - 0.35, 0.14, hz), P.call(hu + 0.35, 0.14, hz), P.call(hu + 0.35, 0.07, hz)], 0.018, Color("#1d1d1f"), 6)
		else: mk.tube("metal", [P.call(hu, 0.07, hz - 0.3), P.call(hu, 0.14, hz - 0.3), P.call(hu, 0.14, hz + 0.1), P.call(hu, 0.07, hz + 0.1)], 0.018, Color("#1d1d1f"), 6)
		var _u := p0.distance_to(p1)
	else:
		mk.ball("brass" if style == 1 else "chrome", P.call(hu, 0.12, hz), 0.045, 0.045, 0.045, Color("#c8a650") if style == 1 else Color("#bdbdb8"), 8)

static func kitchen(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var lv: int = w.lvl
	var EX: float = d.EX; var KX: float = d.KX; var KY: float = d.KY; var KB: float = d.KB; var WT: float = d.WT
	var cab := Color("#3d4a5a") if lv == 2 else (Color("#8d7a5a") if lv == 0 else Color("#e6e2d8"))
	var dc := Color("#4a5868") if lv == 2 else (Color("#9a8664") if lv == 0 else Color("#efece4"))
	var ct := Color("#e9e6df") if lv == 2 else (Color("#8a8478") if lv == 0 else Color("#4a4744"))
	var style: int = [0, 1, 2][lv]
	var out := []
	# the base cabinets: a dark toe kick, the box, the counter (with the sink's hole in it)
	mk.box("matte", EX + 0.2, 1.0, 0, KX - WT, KB, 0.32, Color("#1d1b19")); mk.box("wood", EX, 1.0, 0.32, KX - WT, KB, 3.0, cab, 1)
	mk.box("matte", 22.6, KB - 2.05, 0, EX + 0.2, KB, 0.32, Color("#1d1b19")); mk.box("wood", 22.6, KB - 2.25, 0.32, EX, KB, 3.0, cab, 1)
	mk.rbox("stone", EX - 0.15, 0.9, 3.0, KX - WT, KB, 3.15, 0.02, ct, 1)
	for r in [[22.5, KB - 2.4, 26.0, KB], [28.4, KB - 2.4, EX, KB], [26.0, KB - 2.4, 28.4, KB - 1.95], [26.0, KB - 0.55, 28.4, KB]]:
		mk.rbox("stone", r[0], r[1], 3.0, r[2], r[3], 3.15, 0.015, ct, 1)
	# the east run's fronts: doors, the oven, doors; the north run's: doors, the sink's, the dishwasher, doors
	var yd := 1.05
	while yd + 1.5 <= 4.15:
		_door(mk, true, EX, yd, yd + 1.5, 0.38, 2.15 if lv > 0 else 2.75, dc, style);
		if lv > 0: _door(mk, true, EX, yd, yd + 1.5, 2.22, 2.88, dc, style, 1)
		yd += 1.55
	yd = 6.65
	while yd + 1.4 <= KB - 2.3:
		_door(mk, true, EX, yd, yd + 1.4, 0.38, 2.15 if lv > 0 else 2.75, dc, style)
		if lv > 0: _door(mk, true, EX, yd, yd + 1.4, 2.22, 2.88, dc, style, 1)
		yd += 1.45
	var xd := 22.7
	while xd + 1.55 <= 25.95:
		_door(mk, false, KB - 2.25, xd, xd + 1.55, 0.38, 2.15 if lv > 0 else 2.75, dc, style)
		if lv > 0: _door(mk, false, KB - 2.25, xd, xd + 1.55, 2.22, 2.88, dc, style, 1)
		xd += 1.6
	_door(mk, false, KB - 2.25, 26.05, 27.2, 0.38, 2.2, dc, style); _door(mk, false, KB - 2.25, 27.25, 28.35, 0.38, 2.2, dc, style)
	_door(mk, false, KB - 2.25, 26.05, 28.35, 2.3, 2.88, dc, style, 3)
	xd = 28.45
	if lv > 0:   # (a dishwasher)
		mk.rbox("metal", 28.45, KB - 2.32, 0.35, 30.4, KB - 2.24, 2.92, 0.02, Color("#c4c7cb") if lv == 2 else Color("#ecebe6"), 0)
		mk.tube("metal", [Vector3(28.7, KB - 2.3, 2.7), Vector3(28.7, KB - 2.4, 2.7), Vector3(30.15, KB - 2.4, 2.7), Vector3(30.15, KB - 2.3, 2.7)], 0.02, Color("#bbb"), 6)
		xd = 30.45
	while xd + 0.9 <= EX - 0.02:
		var xe := minf(EX - 0.05, xd + 1.5)
		_door(mk, false, KB - 2.25, xd, xe, 0.38, 2.15 if lv > 0 else 2.75, dc, style)
		if lv > 0: _door(mk, false, KB - 2.25, xd, xe, 2.22, 2.88, dc, style, 1)
		xd = xe + 0.05
	# the range: its oven door and window, the top (coils, gas grates, or black glass), knobs
	var steel := Color("#c4c7cb"); var rc := Color("#efebe2") if lv == 0 else steel
	mk.rbox("metal" if lv > 0 else "gloss", EX - 0.06, 4.2, 0.38, EX + 0.02, 6.6, 2.65, 0.03, rc, 0)
	mk.box("smoke", EX - 0.065, 4.55, 1.0, EX - 0.06, 6.25, 2.1, Color(1, 1, 1), 0)
	mk.box("matte", EX - 0.05, 4.55, 1.0, EX - 0.04, 6.25, 2.1, Color("#0c0c0d"), 0)
	mk.tube("chrome", [Vector3(EX - 0.06, 4.45, 2.4), Vector3(EX - 0.16, 4.45, 2.4), Vector3(EX - 0.16, 6.35, 2.4), Vector3(EX - 0.06, 6.35, 2.4)], 0.025, Color("#d0d0cc"), 6)
	mk.rbox("metal" if lv > 0 else "gloss", EX - 0.1, 4.2, 2.65, EX + 0.02, 6.6, 3.0, 0.02, rc.darkened(0.08), 0)
	for k in 5:
		mk.M = Transform3D(Basis(Vector3(0, 0, 1), PI) * Basis(Vector3(0, 1, 0), -PI * 0.5), Vector3(EX - 0.1, 4.5 + k * 0.45, 2.82))
		mk.lathe("plastic", 0, 0, PackedVector2Array([Vector2(0.09, 0.0), Vector2(0.09, 0.06), Vector2(0.07, 0.1), Vector2(0.0, 0.1)]), Color("#222") if lv > 0 else Color("#ddd"), 10, 0)
		mk.M = Transform3D.IDENTITY
	mk.box("gloss" if lv != 1 else "metal", EX, 4.2, 3.0, EX + 2.1, 6.6, 3.17, Color("#111214") if lv == 2 else (Color("#f2efe8") if lv == 0 else steel), 1)
	for i in 4:
		var bx := EX + 0.55 + (i % 2) * 0.95; var by := 4.8 + (i / 2) * 1.2
		if lv == 0:
			mk.cyl("chrome", bx, by, 3.17, 3.19, 0.36, 0.36, Color("#b5b5b0"), 16)
			for k in 3: mk.tube("metal", _ring(bx, by, 3.205, 0.12 + k * 0.08, 14), 0.012, Color("#2a2a2a"), 4)
		elif lv == 1:
			mk.cyl("metal", bx, by, 3.17, 3.22, 0.16, 0.14, Color("#1a1a1a"), 12)
			for k in 4:
				var a := k * PI * 0.5 + PI * 0.25
				mk.tube("metal", [Vector3(bx + cos(a) * 0.1, by + sin(a) * 0.1, 3.25), Vector3(bx + cos(a) * 0.42, by + sin(a) * 0.42, 3.25), Vector3(bx + cos(a) * 0.42, by + sin(a) * 0.42, 3.17)], 0.02, Color("#161616"), 4)
		else:
			mk.decal("d_shadow", Vector3(bx, by, 3.172), Vector3(0, 0, 1), 0.36, 0.36, Color(0.4, 0.4, 0.45, 0.25))
			for k in 2: mk.tube("emit", _ring(bx, by, 3.173, 0.3 - k * 0.12, 18), 0.006, Color("#3a3d44"), 3)
	if lv == 0: mk.rbox("gloss", EX + 1.9, 4.2, 3.17, EX + 2.1, 6.6, 3.85, 0.02, Color("#efebe2"), 1)
	# the uppers (split round a hood in the nicer kitchens)
	var uz0 := 5.0; var uz1 := 7.6
	var east := [[1.0, 4.1], [6.7, KB]] if lv > 0 else [[1.0, KB]]
	for r in east:
		mk.box("wood", EX + 1.0, r[0], uz0, KX - WT, r[1], uz1, cab, 0)
		var yy: float = r[0] + 0.05
		while yy + 1.0 <= float(r[1]) - 0.04:
			var ye := minf(float(r[1]) - 0.05, yy + 1.5)
			if not (lv < 2 and yy < 1.2): _door(mk, true, EX + 1.0, yy, ye, uz0 + 0.06, uz1 - 0.06, dc, style, 2)
			yy = ye + 0.05
	mk.box("wood", 22.6, KB - 0.95, uz0, EX + 1.0, KB, uz1, cab, 0)
	xd = 22.65
	while xd + 1.0 <= EX + 0.95:
		var xe := minf(EX + 0.95, xd + 1.5)
		_door(mk, false, KB - 0.95, xd, xe, uz0 + 0.06, uz1 - 0.06, dc, style, 2)
		xd = xe + 0.05
	if lv < 2:   # (one door hanging open)
		var hp := Vector3(EX + 1.0, 1.05, 0)
		lean(mk, hp, 0.0, 0.0, func() -> void:
			mk.M = Transform3D(Basis(Vector3(0, 0, 1), -0.75), hp) * Transform3D(Basis(), -hp)
			_door(mk, true, EX + 1.0, 1.05, 2.5, uz0 + 0.06, uz1 - 0.06, dc, style, 2))
	if lv == 1:   # an under-cabinet hood, a short cabinet over it
		mk.rbox("metal", EX + 1.05, 4.15, 6.15, KX - WT, 6.65, 6.65, 0.03, steel, 0)
		mk.box("wood", EX + 1.0, 4.1, 6.65, KX - WT, 6.7, uz1, cab, 0)
		_door(mk, true, EX + 1.0, 4.15, 6.65, 6.7, uz1 - 0.06, dc, style, 2)
	elif lv == 2:   # a chimney hood
		mk.cyl("metal", (EX + 1.05 + KX - WT) * 0.5, 5.4, 6.0, 6.8, 1.35, 0.45, steel, 4, 0, PI * 0.25)
		mk.box("metal", EX + 1.6, 4.95, 6.8, KX - WT, 5.85, 9.0, steel, 0)
		mk.box("emit", EX + 1.1, 1.1, uz0 - 0.02, EX + 1.25, 4.0, uz0, Color("#fff1d6"), 0)
		mk.box("emit", EX + 1.1, 6.8, uz0 - 0.02, EX + 1.25, KB - 0.1, uz0, Color("#fff1d6"), 0)
		mk.box("emit", 22.7, KB - 0.9, uz0 - 0.02, EX + 0.9, KB - 0.75, uz0, Color("#fff1d6"), 0)
		out.append(omni(Vector3(26.5, KB - 1.2, 4.6), Color(1.0, 0.92, 0.8), 0.7, 7.0, [1], 1))
		out.append(omni(Vector3(EX + 0.6, 8.0, 4.6), Color(1.0, 0.92, 0.8), 0.6, 7.0, [1], 1))
	# the backsplash (the nicer kitchens: tile between the counter and the uppers)
	if lv > 0:
		var tcol := Color("#f1efe9") if lv == 1 else Color("#d9dde0")
		mk.quad("splash", Vector3(KX - WT - 0.005, KB, 3.15), Vector3(KX - WT - 0.005, 1.0, 3.15), Vector3(KX - WT - 0.005, 1.0, uz0), Vector3(KX - WT - 0.005, KB, uz0), tcol)
		mk.quad("splash", Vector3(22.6, KY - WT - 0.005, 3.15), Vector3(EX + 1.0, KY - WT - 0.005, 3.15), Vector3(EX + 1.0, KY - WT - 0.005, uz0), Vector3(22.6, KY - WT - 0.005, uz0), tcol)
	# the sink: a basin under the counter's hole, the tap
	var sk := Color("#b9bcbf")
	mk.box("metal", 26.05, KB - 1.92, 2.45, 28.35, KB - 0.58, 2.47, sk.darkened(0.25), 0)
	mk.oquad("metal", Vector3(26.05, KB - 1.92, 2.47), Vector3(28.35, KB - 1.92, 2.47), Vector3(28.35, KB - 1.92, 3.15), Vector3(26.05, KB - 1.92, 3.15), sk, Vector3(0, 1, 0))
	mk.oquad("metal", Vector3(26.05, KB - 0.58, 2.47), Vector3(28.35, KB - 0.58, 2.47), Vector3(28.35, KB - 0.58, 3.15), Vector3(26.05, KB - 0.58, 3.15), sk, Vector3(0, -1, 0))
	mk.oquad("metal", Vector3(26.05, KB - 1.92, 2.47), Vector3(26.05, KB - 0.58, 2.47), Vector3(26.05, KB - 0.58, 3.15), Vector3(26.05, KB - 1.92, 3.15), sk, Vector3(1, 0, 0))
	mk.oquad("metal", Vector3(28.35, KB - 1.92, 2.47), Vector3(28.35, KB - 0.58, 2.47), Vector3(28.35, KB - 0.58, 3.15), Vector3(28.35, KB - 1.92, 3.15), sk, Vector3(-1, 0, 0))
	mk.cyl("metal", 27.2, KB - 1.25, 2.47, 2.48, 0.1, 0.1, Color("#333"), 10)
	var fc := Color("#1d1d1f") if lv == 2 else Color("#d4d4d0")
	mk.cyl("chrome" if lv < 2 else "matte", 27.2, KB - 0.35, 3.15, 4.1, 0.06, 0.045, fc, 10)
	var arc := []
	for k in 9:
		var a := k / 8.0 * PI; arc.append(Vector3(27.2, KB - 0.35 - (1.0 - cos(a)) * 0.35, 4.1 + sin(a) * 0.35))
	mk.tube("chrome" if lv < 2 else "matte", arc, 0.035, fc, 8)
	if lv == 0:
		for s: float in [-1.0, 1.0]: mk.cyl("chrome", 27.2 + s * 0.45, KB - 0.3, 3.15, 3.35, 0.06, 0.08, fc, 8)
	# the fridge
	var fcol := Color("#d9d4c4") if lv == 0 else (Color("#efeeea") if lv == 1 else Color("#c9ccd0"))
	var fm := "gloss" if lv < 2 else "metal"
	mk.rbox(fm, 20.3, KB - 2.35, 0, 22.4, KB, 6.2, 0.06, fcol, 1)
	if lv < 2:
		mk.rbox(fm, 20.32, KB - 2.45, 0.15, 22.38, KB - 2.32, 4.3, 0.04, fcol, 0); mk.rbox(fm, 20.32, KB - 2.45, 4.38, 22.38, KB - 2.32, 6.15, 0.04, fcol, 0)
		mk.tube("chrome", [Vector3(20.55, KB - 2.45, 3.4), Vector3(20.55, KB - 2.55, 3.4), Vector3(20.55, KB - 2.55, 4.1), Vector3(20.55, KB - 2.45, 4.1)], 0.03, Color("#cfcfcb"), 6)
		mk.tube("chrome", [Vector3(20.55, KB - 2.45, 4.6), Vector3(20.55, KB - 2.55, 4.6), Vector3(20.55, KB - 2.55, 5.3), Vector3(20.55, KB - 2.45, 5.3)], 0.03, Color("#cfcfcb"), 6)
		var mag := [Color("#e11d48"), Color("#2563eb"), Color("#f59e0b")]
		for k in 3: mk.patch("paper", Vector3(21.2 + k * 0.32, KB - 2.452, 5.3 - k * 0.25), Vector3(-0.12, 0, 0), Vector3(0, 0, 0.16), Color("#f3efe4") if k == 1 else mag[k])
	else:
		for s: int in [0, 1]: mk.rbox(fm, 20.32 + s * 1.04, KB - 2.45, 2.2, 21.34 + s * 1.04, KB - 2.32, 6.15, 0.04, fcol, 0)
		mk.rbox(fm, 20.32, KB - 2.45, 0.15, 22.38, KB - 2.32, 2.12, 0.04, fcol, 0)
		for s: float in [-1.0, 1.0]: mk.tube("metal", [Vector3(21.35 + s * 0.1, KB - 2.45, 3.2), Vector3(21.35 + s * 0.1, KB - 2.58, 3.2), Vector3(21.35 + s * 0.1, KB - 2.58, 5.4), Vector3(21.35 + s * 0.1, KB - 2.45, 5.4)], 0.03, Color("#d6d8da"), 8)
		mk.tube("metal", [Vector3(20.7, KB - 2.45, 1.8), Vector3(20.7, KB - 2.58, 1.8), Vector3(22.0, KB - 2.58, 1.8), Vector3(22.0, KB - 2.45, 1.8)], 0.03, Color("#d6d8da"), 8)
		mk.box("emit", 21.6, KB - 2.452, 4.2, 22.1, KB - 2.45, 4.8, Color("#9fd8ff"), 0)
	# the table and its chairs
	var tc := Color("#7a6a52") if lv == 0 else (Color("#8a6a48") if lv == 1 else Color("#efece6"))
	mk.rbox("wood_l" if lv < 2 else "stone", 23.0, 3.0, 2.4, 26.5, 6.0, 2.55, 0.03, tc, 0)
	for x: float in [23.15, 26.35]:
		for y: float in [3.15, 5.85]:
			if lv == 0: mk.tube("chrome", [Vector3(x, y, 0), Vector3(x, y, 2.4)], 0.04, Color("#c8c8c4"), 8)
			else: mk.cyl("wood_l", x, y, 0, 2.4, 0.05, 0.08, Color("#5a4028") if lv == 1 else Color("#b98a52"), 10)
	for y: float in [2.2, 6.2]: _chair(mk, 24.8, y + 0.45, y < 4.0, lv)
	out.append(part(mk, 1, []))
	return out

static func _ring(cx: float, cy: float, z: float, r: float, n: int) -> Array:
	var o := []
	for k in n + 1: o.append(Vector3(cx + cos(k * TAU / n) * r, cy + sin(k * TAU / n) * r, z))
	return o

# a dining chair at (x, y): its back to the south (south) or the north
static func _chair(mk: Mk, x: float, y: float, south: bool, lv: int) -> void:
	var s := -1.0 if south else 1.0; var c := Color("#8a3a32") if lv == 0 else (Color("#6a4a30") if lv == 1 else Color("#c9c5bc"))
	for lx: float in [x - 0.52, x + 0.52]:
		for ly: float in [y - 0.38, y + 0.38]:
			var top := 3.35 if (ly - y) * s > 0 else 1.5
			if lv == 0: mk.tube("chrome", [Vector3(lx, ly, 0), Vector3(lx, ly, top)], 0.035, Color("#c8c8c4"), 6)
			else: mk.cyl("wood_l", lx, ly, 0, top, 0.045, 0.045, Color("#5a4028") if lv == 1 else Color("#b98a52"), 8)
	if lv == 1: mk.rbox("wood_l", x - 0.6, y - 0.46, 1.45, x + 0.6, y + 0.46, 1.58, 0.03, c, 0)
	else: mk.rbox("leather" if lv == 0 else "fabric", x - 0.6, y - 0.46, 1.45, x + 0.6, y + 0.46, 1.7, 0.08, c, 0, 0.03, 2)
	var by := y + s * 0.4
	if lv == 1:
		for k in 3: mk.rbox("wood_l", x - 0.55, minf(by, by + s * 0.06), 2.2 + k * 0.4, x + 0.55, maxf(by, by + s * 0.06), 2.4 + k * 0.4, 0.02, c, 0)
	else: mk.rbox("leather" if lv == 0 else "fabric", x - 0.56, minf(by - s * 0.05, by + s * 0.08), 2.1, x + 0.56, maxf(by - s * 0.05, by + s * 0.08), 3.35, 0.08, c, 0, 0.0, 2)

# the dirty dishes, piled in the sink and beside it
static func dishes(w: Object) -> Array:
	if not w.junk(16): return []
	var mk := Mk.new(); var KB: float = w.dm.KB
	for i in 4:
		var x := 26.55 + i * 0.4; var y := KB - 1.3 + (0.15 if i % 2 else -0.1); var z := 2.48
		for k in 3 + i % 2:
			mk.lathe("gloss", x, y, PackedVector2Array([Vector2(0.0, z), Vector2(0.18, z), Vector2(0.26, z + 0.04), Vector2(0.27, z + 0.06)]), Color("#e8e6dc").darkened(0.04 * k), 14, 1)
			z += 0.07
	mk.lathe("metal", 29.4, KB - 1.2, PackedVector2Array([Vector2(0.0, 3.15), Vector2(0.38, 3.15), Vector2(0.4, 3.18), Vector2(0.4, 3.55), Vector2(0.37, 3.55), Vector2(0.37, 3.19)]), Color("#2a2a2c"), 16, 0)
	mk.tube("metal", [Vector3(29.8, KB - 1.2, 3.5), Vector3(30.5, KB - 1.2, 3.55)], 0.03, Color("#111"), 6)
	for k in 2: mk.lathe("gloss", 25.3 + k * 0.4, KB - 1.4, PackedVector2Array([Vector2(0.0, 3.15), Vector2(0.12, 3.15), Vector2(0.14, 3.5), Vector2(0.12, 3.5), Vector2(0.11, 3.17)]), Color("#d8d4c8") if k == 0 else Color("#2f64d6"), 12, 0)
	return [part(mk, 1, [APT_JUNK + 4])]

# ---------------------------------------------------------------- the counter: up to four small appliances (in your colours)
static func counter_items(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var EX: float = d.EX; var KB: float = d.KB
	var ys := [1.8, 3.3, 7.6, 9.3]
	for k in 4:
		var id := int(w.L.ctr[k])
		if id < 0 or float(ys[k]) + 0.8 >= KB: continue
		var cc: String = w.L.ctrCol[id] if id < 16 else ""
		_appliance(mk, id, EX + 1.0, ys[k], 3.15, Color(cc) if cc != "" else Color.TRANSPARENT)
	return [part(mk, 1, [APT_COUNTER])]

# a small appliance facing west (toward -x): body its colour (or its own)
static func _appliance(mk: Mk, id: int, cx: float, cy: float, z: float, mine: Color) -> void:
	var B := func(orig: String) -> Color: return mine if mine.a > 0.0 else Color(orig)
	var blk := Color("#1d1d1f")
	match id:
		0:   # toaster: two slots, a lever, a crumb tray
			mk.rbox("metal", cx - 0.35, cy - 0.5, z, cx + 0.35, cy + 0.5, z + 0.65, 0.12, B.call("#c9cdd2"), 1)
			for s: float in [-0.2, 0.2]: mk.box("matte", cx - 0.2, cy + s - 0.07, z + 0.64, cx + 0.2, cy + s + 0.07, z + 0.66, blk, 1)
			mk.rbox("plastic", cx - 0.42, cy + 0.3, z + 0.42, cx - 0.34, cy + 0.38, z + 0.5, 0.02, blk, 0)
		1:   # knife block: walnut, six handles
			lean(mk, Vector3(cx, cy, z), 0.0, 0.35, func() -> void:
				mk.rbox("wood_l", cx - 0.22, cy - 0.32, z, cx + 0.22, cy + 0.32, z + 0.8, 0.04, B.call("#5a3a24"), 1)
				for i in 6: mk.rbox("plastic", cx - 0.15 + (i % 3) * 0.15, cy - 0.15 + (i / 3) * 0.2, z + 0.8, cx - 0.08 + (i % 3) * 0.15, cy - 0.05 + (i / 3) * 0.2, z + 1.18, 0.025, blk, 0))
		2:   # coffee maker: the tower, the carafe, its hot plate
			var c: Color = B.call("#1d1d1f")
			mk.rbox("plastic", cx - 0.45, cy - 0.4, z, cx + 0.35, cy + 0.4, z + 0.16, 0.04, c, 1)
			mk.rbox("plastic", cx + 0.02, cy - 0.4, z + 0.12, cx + 0.38, cy + 0.4, z + 1.3, 0.05, c, 1)
			mk.rbox("plastic", cx - 0.42, cy - 0.4, z + 1.0, cx + 0.38, cy + 0.4, z + 1.32, 0.06, c, 0)
			mk.lathe("bottle", cx - 0.18, cy, PackedVector2Array([Vector2(0.0, z + 0.17), Vector2(0.24, z + 0.18), Vector2(0.27, z + 0.35), Vector2(0.22, z + 0.62), Vector2(0.2, z + 0.75), Vector2(0.0, z + 0.75)]), Color("#cfe0ea"), 14, 0)
			mk.lathe("plastic", cx - 0.18, cy, PackedVector2Array([Vector2(0.0, z + 0.17), Vector2(0.235, z + 0.18), Vector2(0.25, z + 0.3), Vector2(0.0, z + 0.3)]), Color("#3b2418"), 14, 0)
			mk.box("emit", cx - 0.42, cy + 0.15, z + 0.06, cx - 0.41, cy + 0.25, z + 0.1, Color("#ff3b2f"), 0)
		3:   # blender: the base, a glass jar, its lid
			mk.rbox("plastic", cx - 0.3, cy - 0.3, z, cx + 0.3, cy + 0.3, z + 0.45, 0.08, B.call("#d9d9d9"), 1)
			mk.lathe("bottle", cx, cy, PackedVector2Array([Vector2(0.0, z + 0.45), Vector2(0.2, z + 0.46), Vector2(0.3, z + 1.38), Vector2(0.0, z + 1.38)]), Color("#d6eaf2"), 4, 0)
			mk.cyl("plastic", cx, cy, z + 1.38, z + 1.5, 0.31, 0.29, blk, 4, 2, PI * 0.25)
		4:   # air fryer: a rounded tub, its drawer and handle
			var c: Color = B.call("#2a2a2a")
			mk.rbox("plastic", cx - 0.4, cy - 0.45, z, cx + 0.42, cy + 0.45, z + 0.98, 0.2, c, 1, 0.0, 2)
			mk.rbox("plastic", cx - 0.46, cy - 0.38, z + 0.08, cx - 0.36, cy + 0.38, z + 0.55, 0.06, c.darkened(0.2), 0)
			mk.rbox("plastic", cx - 0.6, cy - 0.12, z + 0.28, cx - 0.44, cy + 0.12, z + 0.42, 0.04, blk, 0)
			mk.box("emit", cx - 0.405, cy - 0.15, z + 0.75, cx - 0.4, cy + 0.15, z + 0.85, Color("#38bdf8"), 0)
		5:   # microwave: its door window, the keypad
			var c: Color = B.call("#e8e8e4")
			mk.rbox("plastic", cx - 0.8, cy - 0.7, z, cx + 0.5, cy + 0.7, z + 0.95, 0.04, c, 1)
			mk.box("smoke", cx - 0.81, cy - 0.6, z + 0.15, cx - 0.8, cy + 0.25, z + 0.8, Color(1, 1, 1), 0)
			mk.box("matte", cx - 0.79, cy - 0.6, z + 0.15, cx - 0.78, cy + 0.25, z + 0.8, Color("#101214"), 0)
			mk.box("emit", cx - 0.805, cy + 0.38, z + 0.7, cx - 0.8, cy + 0.6, z + 0.8, Color("#5aff8a"), 0)
			for i in 9: mk.box("plastic", cx - 0.81, cy + 0.36 + (i % 3) * 0.08, z + 0.25 + (i / 3) * 0.1, cx - 0.8, cy + 0.42 + (i % 3) * 0.08, z + 0.31 + (i / 3) * 0.1, Color("#9a9a96"), 0)
		6:   # stand mixer: base, column, head, the steel bowl
			var c: Color = B.call("#c8102e")
			mk.rbox("gloss", cx - 0.42, cy - 0.3, z, cx + 0.42, cy + 0.3, z + 0.14, 0.06, c, 1)
			mk.rbox("gloss", cx + 0.08, cy - 0.2, z + 0.12, cx + 0.38, cy + 0.2, z + 0.95, 0.12, c, 1)
			mk.rbox("gloss", cx - 0.48, cy - 0.26, z + 0.82, cx + 0.38, cy + 0.26, z + 1.18, 0.15, c, 0, 0.0, 2)
			mk.lathe("chrome", cx - 0.2, cy, PackedVector2Array([Vector2(0.0, z + 0.14), Vector2(0.14, z + 0.15), Vector2(0.27, z + 0.3), Vector2(0.3, z + 0.55), Vector2(0.31, z + 0.57)]), Color("#dadad6"), 16, 0)
			mk.cyl("chrome", cx - 0.2, cy, z + 0.55, z + 0.82, 0.03, 0.03, Color("#ccc"), 6, 0)
		7:   # espresso machine: steel box, the group head and portafilter, the wand, cups up top
			var c: Color = B.call("#b9bcc0")
			mk.rbox("metal", cx - 0.5, cy - 0.6, z, cx + 0.45, cy + 0.6, z + 1.15, 0.04, c, 1)
			mk.rbox("metal", cx - 0.6, cy - 0.45, z + 0.08, cx - 0.48, cy + 0.45, z + 0.12, 0.01, Color("#333"), 0)
			mk.cyl("chrome", cx - 0.62, cy - 0.1, z + 0.55, z + 0.75, 0.13, 0.13, Color("#d6d6d2"), 12)
			mk.tube("plastic", [Vector3(cx - 0.62, cy - 0.1, z + 0.5), Vector3(cx - 0.95, cy - 0.1, z + 0.5)], 0.03, blk, 6)
			mk.tube("chrome", [Vector3(cx - 0.52, cy + 0.35, z + 0.85), Vector3(cx - 0.7, cy + 0.4, z + 0.85), Vector3(cx - 0.72, cy + 0.42, z + 0.3)], 0.015, Color("#ddd"), 6)
			for i in 2: mk.lathe("gloss", cx - 0.1 + i * 0.25, cy - 0.3, PackedVector2Array([Vector2(0.0, z + 1.15), Vector2(0.08, z + 1.15), Vector2(0.11, z + 1.32), Vector2(0.09, z + 1.32), Vector2(0.07, z + 1.17)]), Color("#f2efe6"), 10, 0)
			mk.patch("emit", Vector3(cx - 0.505, cy + 0.3, z + 0.95), Vector3(0, 0.12, 0), Vector3(0, 0, 0.05), Color("#ffb347"))

# ---------------------------------------------------------------- the kitchen island (the bigger kitchens)
static func island(w: Object) -> Array:
	if w.lvl < 1: return []
	var mk := Mk.new(); var v: int = w.sel(HS_ISLE); var big: bool = w.lvl >= 2; var CEIL: float = w.dm.CEIL
	var x0 := 29.0 if big else 29.5; var x1 := 38.5 if big else 34.5; var y0 := 5.2; var y1 := 8.8 if big else 7.8; var my := (y0 + y1) * 0.5
	var out := []
	if v == 0: return []
	if v == 1:   # the butcher block cart: on casters, a shelf under it
		var c: Color = w.K(HS_ISLE, "#a8743f")
		mk.rbox("butcher", x0 + 1, y0 + 0.4, 2.85, x1 - 1, y1 - 0.4, 3.2, 0.03, c, 0)
		mk.rbox("wood", x0 + 1.1, y0 + 0.5, 0.45, x1 - 1.1, y1 - 0.5, 0.58, 0.02, c.darkened(0.1), 0)
		for x: float in [x0 + 1.15, x1 - 1.15]:
			for y: float in [y0 + 0.55, y1 - 0.55]:
				mk.tube("metal", [Vector3(x, y, 0.18), Vector3(x, y, 2.85)], 0.05, Color("#444"), 8)
				mk.ball("rubber", Vector3(x, y, 0.09), 0.09, 0.06, 0.09, Color("#151515"), 8)
		mk.tube("chrome", [Vector3(x1 - 1.0, y0 + 0.6, 2.7), Vector3(x1 - 0.8, y0 + 0.6, 2.7), Vector3(x1 - 0.8, y1 - 0.6, 2.7), Vector3(x1 - 1.0, y1 - 0.6, 2.7)], 0.025, Color("#ccc"), 6)
	else:   # quartz (stools on one side) or the waterfall marble (the stone down both ends)
		var top := Color("#eceae6") if v == 2 else Color("#f3f1ee"); var base: Color = w.K(HS_ISLE, "#3c4a5c" if v == 2 else "#e7e4de")
		mk.box("matte", x0 + 0.35, y0 + 0.3, 0, x1 - 0.35, y1 - 0.3, 0.3, Color("#1d1b19"))
		mk.rbox("wood", x0 + 0.1, y0 + 0.1, 0.3, x1 - 0.1, y1 - 0.1, 2.95, 0.02, base, 1)
		var n := int((x1 - x0 - 0.4) / 1.55)
		for i in n:
			var xa := x0 + 0.2 + i * (x1 - x0 - 0.4) / n; var xb := xa + (x1 - x0 - 0.4) / n - 0.05
			_door(mk, false, y0 + 0.1, xa, xb, 0.4, 2.85, base.lightened(0.04), 2, 0 if i % 2 else 2)
		mk.rbox("stone" if v == 2 else "marble", x0 - 0.1, y0 - 0.1, 2.95, x1 + 0.1, y1 + 0.4, 3.15, 0.02, top, 0)
		if v == 3:
			mk.rbox("marble", x0 - 0.1, y0 - 0.1, 0, x0 + 0.12, y1 + 0.4, 2.96, 0.02, top, 1)
			mk.rbox("marble", x1 - 0.12, y0 - 0.1, 0, x1 + 0.1, y1 + 0.4, 2.96, 0.02, top, 1)
		var ns := 5 if big else 3
		for i in ns:
			var x := x0 + 0.8 + i * 1.6 * (1.2 if big else 1.0); var sy := y1 + 1.0
			mk.cyl("metal", x, sy, 0, 0.06, 0.32, 0.3, Color("#2b2b2b"), 14)
			mk.cyl("metal", x, sy, 0.06, 2.2, 0.05, 0.05, Color("#333"), 8, 0)
			mk.tube("metal", _ring(x, sy, 0.8, 0.28, 12), 0.018, Color("#333"), 4)
			mk.lathe("leather" if v == 2 else "fabric", x, sy, PackedVector2Array([Vector2(0.0, 2.2), Vector2(0.4, 2.22), Vector2(0.46, 2.3), Vector2(0.44, 2.38), Vector2(0.0, 2.4)]), Color("#8a6a4a") if v == 2 else Color("#2b2b2b"), 16, 0)
		if big:   # a prep sink and its tap; three pendants over it
			mk.box("metal", (x0 + x1) * 0.5 - 1.2, y0 + 0.5, 3.15, (x0 + x1) * 0.5 + 0.2, y0 + 1.6, 3.17, Color("#5d6166"), 1)
			var tx := (x0 + x1) * 0.5 - 0.5
			mk.cyl("brass", tx, y0 + 0.3, 3.15, 4.0, 0.06, 0.05, Color("#c9a54a"), 10)
			var arc := []
			for k in 9:
				var a := k / 8.0 * PI; arc.append(Vector3(tx, y0 + 0.3 + (1.0 - cos(a)) * 0.3, 4.0 + sin(a) * 0.3))
			mk.tube("brass", arc, 0.03, Color("#c9a54a"), 8)
			for i in 3:
				var x := x0 + 1.5 + i * (x1 - x0 - 3) / 2
				mk.cyl("metal", x, my, 6.6, CEIL, 0.012, 0.012, Color("#333"), 4, 0)
				mk.lathe("brass" if v == 3 else "metal", x, my, PackedVector2Array([Vector2(0.48, 5.85), Vector2(0.45, 5.95), Vector2(0.3, 6.3), Vector2(0.12, 6.55), Vector2(0.05, 6.62), Vector2(0.0, 6.62)]), Color("#c9a54a") if v == 3 else Color("#2b2b2b"), 18, 0)
				mk.lathe("bulb1", x, my, PackedVector2Array([Vector2(0.44, 5.9), Vector2(0.28, 6.25), Vector2(0.0, 6.4)]), Color("#fff2c2"), 18, 0)
				out.append(omni(Vector3(x, my, 5.6), Color(1.0, 0.88, 0.7), 0.55, 9.0, [1], 1))
	out.push_front(part(mk, 1, [SLOT + HS_ISLE]))
	return out

# ---------------------------------------------------------------- the bathroom (the end of the hall)
static func bath(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var lv: int = w.lvl; var WT: float = d.WT; var CEIL: float = d.CEIL
	var x0 := 14.0 + WT; var x1 := 20.0 - WT; var y0: float = float(d.BY) + WT; var y1: float = float(d.AY) - WT
	var wh := Color("#e9e2cb") if lv == 0 else Color("#f6f6f3"); var chrome := Color("#c9a54a") if lv == 2 else Color("#c0c3c6"); var cm := "brass" if lv == 2 else "chrome"
	if lv < 2:   # a tub along the back wall, its curtain
		var ty0 := y1 - 2.4
		mk.rbox("gloss", x0, ty0, 0, x1, y1, 1.9, 0.08, wh, 1)
		mk.box("gloss", x0 + 0.3, ty0 + 0.3, 0.55, x1 - 0.3, y1 - 0.3, 0.56, wh.darkened(0.06), 0)
		for f in [[Vector3(x0 + 0.3, ty0 + 0.3, 0.55), Vector3(x1 - 0.3, ty0 + 0.3, 0.55), Vector3(x1 - 0.3, ty0 + 0.3, 1.92), Vector3(x0 + 0.3, ty0 + 0.3, 1.92), Vector3(0, 1, 0)],
				[Vector3(x0 + 0.3, y1 - 0.3, 0.55), Vector3(x1 - 0.3, y1 - 0.3, 0.55), Vector3(x1 - 0.3, y1 - 0.3, 1.92), Vector3(x0 + 0.3, y1 - 0.3, 1.92), Vector3(0, -1, 0)],
				[Vector3(x0 + 0.3, ty0 + 0.3, 0.55), Vector3(x0 + 0.3, y1 - 0.3, 0.55), Vector3(x0 + 0.3, y1 - 0.3, 1.92), Vector3(x0 + 0.3, ty0 + 0.3, 1.92), Vector3(1, 0, 0)],
				[Vector3(x1 - 0.3, ty0 + 0.3, 0.55), Vector3(x1 - 0.3, y1 - 0.3, 0.55), Vector3(x1 - 0.3, y1 - 0.3, 1.92), Vector3(x1 - 0.3, ty0 + 0.3, 1.92), Vector3(-1, 0, 0)]]:
			mk.oquad("gloss", f[0], f[1], f[2], f[3], wh.darkened(0.03), f[4])
		mk.box("gloss", x0, ty0, 1.9, x1, ty0 + 0.3, 1.95, wh, 1); mk.box("gloss", x0, y1 - 0.3, 1.9, x1, y1, 1.95, wh, 1)
		mk.box("gloss", x0, ty0 + 0.3, 1.9, x0 + 0.3, y1 - 0.3, 1.95, wh, 1); mk.box("gloss", x1 - 0.3, ty0 + 0.3, 1.9, x1, y1 - 0.3, 1.95, wh, 1)
		if lv == 0: mk.decal("d_stain", Vector3(x1 - 0.6, y1 - 1.2, 0.565), Vector3(0, 0, 1), 0.3, 0.45, Color(0.65, 0.42, 0.2, 0.9))
		mk.tube(cm, [Vector3(x1, y1 - 1.2, 2.35), Vector3(x1 - 0.35, y1 - 1.2, 2.35), Vector3(x1 - 0.42, y1 - 1.2, 2.25)], 0.04, chrome, 8)
		mk.tube(cm, [Vector3(16.5, y1, 6.2), Vector3(16.5, y1 - 0.35, 6.15)], 0.03, chrome, 6)
		mk.M = Transform3D(Basis(Vector3(1, 0, 0), PI * 0.62), Vector3(16.5, y1 - 0.35, 6.15))
		mk.lathe(cm, 0, 0, PackedVector2Array([Vector2(0.04, 0.0), Vector2(0.14, 0.12), Vector2(0.15, 0.16), Vector2(0.0, 0.17)]), chrome, 12, 0)
		mk.M = Transform3D.IDENTITY
		mk.tube(cm, [Vector3(x0, y1 - 2.45, 7.3), Vector3(x1, y1 - 2.45, 7.3)], 0.025, chrome, 8)
		var cu := Color("#a9bcc0") if lv == 0 else Color("#f2f2ef")
		for k in 22:
			var xa := lerpf(x0 + 0.05, x0 + 3.3, k / 22.0); var xb := lerpf(x0 + 0.05, x0 + 3.3, (k + 1) / 22.0)
			var ya := y1 - 2.45 + 0.06 * sin(k * PI * 0.5); var yb := y1 - 2.45 + 0.06 * sin((k + 1) * PI * 0.5); var sh := 0.88 + 0.12 * cos((k + 0.5) * PI * 0.5)
			mk.oquad("cloth", Vector3(xa, ya, 2.05), Vector3(xb, yb, 2.05), Vector3(xb, yb, 7.25), Vector3(xa, ya, 7.25), cu * Color(sh, sh, sh), Vector3(0, -1, 0))
			mk.oquad("cloth", Vector3(xa, ya, 2.05), Vector3(xa, ya, 7.25), Vector3(xb, yb, 7.25), Vector3(xb, yb, 2.05), cu.darkened(0.15), Vector3(0, 1, 0))
			if k % 3 == 0: mk.tube(cm, _ring(xa, y1 - 2.45, 7.26, 0.05, 8), 0.008, chrome, 3)
	else:   # the penthouse: a walk-in shower behind frosted glass, a rain head
		mk.rbox("stone", x0, y1 - 2.6, 0, x1, y1, 0.12, 0.02, Color("#4a4f55"), 1)
		mk.box("frost", x0 + 0.02, y1 - 2.64, 0.12, x0 + 3.6, y1 - 2.58, 7.0, Color(1, 1, 1), 0)
		mk.box(cm, x0 + 3.6, y1 - 2.66, 0.0, x0 + 3.68, y1 - 2.56, 7.0, chrome)
		mk.box(cm, x0, y1 - 2.66, 7.0, x0 + 3.68, y1 - 2.56, 7.05, chrome)
		mk.cyl(cm, 17.2, y1 - 1.3, 7.6, 7.66, 0.55, 0.55, chrome, 20)
		mk.box(cm, 17.15, y1 - 1.35, 7.66, 17.25, y1, 7.72, chrome)
		mk.box("matte", x0 + 0.5, y1 - 1.0, 0.12, x0 + 1.0, y1 - 0.9, 0.13, Color("#222"), 1)
	# the vanity (west wall), its basin and tap, the mirror over it
	var vc := Color("#8b7a5c") if lv == 0 else (Color("#e8e6e0") if lv == 1 else Color("#3b2e26"))
	var vt := Color("#a39d88") if lv == 0 else (Color("#cfd3d6") if lv == 1 else Color("#efece6"))
	mk.box("matte", x0, y0 + 0.5, 0, x0 + 1.55, y0 + 2.4, 0.3, Color("#1d1b19"))
	mk.rbox("wood_l", x0, y0 + 0.4, 0.3, x0 + 1.7, y0 + 2.5, 2.8, 0.02, vc, 1)
	for k in 2: _door(mk, true, x0 + 1.7 + 0.07, y0 + 0.45 + k * 1.02, y0 + 1.42 + k * 1.02, 0.4, 2.7, vc.lightened(0.04), [0, 1, 2][lv], 2 if k == 0 else 0)
	mk.rbox("stone", x0, y0 + 0.3, 2.8, x0 + 1.85, y0 + 2.6, 2.95, 0.02, vt, 1)
	mk.lathe("gloss", x0 + 0.95, y0 + 1.45, PackedVector2Array([Vector2(0.42, 2.952), Vector2(0.4, 2.85), Vector2(0.3, 2.68), Vector2(0.06, 2.62), Vector2(0.0, 2.62)]), Color("#f4f4f1"), 18, 0)
	mk.cyl(cm, x0 + 0.95, y0 + 1.45, 2.625, 2.63, 0.05, 0.05, Color("#444"), 8)
	mk.cyl(cm, x0 + 0.2, y0 + 1.45, 2.95, 3.55, 0.05, 0.04, chrome, 10)
	mk.tube(cm, [Vector3(x0 + 0.2, y0 + 1.45, 3.5), Vector3(x0 + 0.55, y0 + 1.45, 3.45)], 0.03, chrome, 6)
	for s: float in [-1.0, 1.0]: mk.cyl(cm, x0 + 0.2, y0 + 1.45 + s * 0.32, 2.95, 3.15, 0.04, 0.05, chrome, 8)
	mk.rbox("matte" if lv < 2 else "brass", x0, y0 + 0.5, 3.65, x0 + 0.05, y0 + 2.4, 6.35, 0.01, Color("#6a6458") if lv < 2 else chrome, 0)
	_mirror(mk, x0 + 0.055, y0 + 0.55, y0 + 2.35, 3.7, 6.3, lv)
	if lv == 0: mk.decal("d_crack", Vector3(x0 + 0.06, y0 + 1.7, 5.4), Vector3(1, 0, 0), 0.6, 0.6, Color(0.2, 0.22, 0.22, 1.0), 0.7)
	if lv == 2:
		for y: float in [y0 + 0.45, y0 + 2.45]: mk.box("bulb4", x0 + 0.03, y - 0.05, 3.8, x0 + 0.16, y + 0.05, 6.2, Color("#ffe7b0"), 0)
	# the toilet: its tank, bowl, seat and lid; the roll
	var ty := y0 + 3.4
	mk.rbox("gloss", x0, ty - 0.55, 1.4, x0 + 0.6, ty + 0.55, 2.85, 0.07, wh, 1)
	mk.rbox("gloss", x0 - 0.02, ty - 0.58, 2.85, x0 + 0.64, ty + 0.58, 2.95, 0.04, wh, 0)
	mk.box(cm, x0 + 0.6, ty + 0.3, 2.6, x0 + 0.64, ty + 0.45, 2.66, chrome)
	mk.M = Transform3D(Basis().scaled(Vector3(1.18, 0.86, 1.0)), Vector3(x0 + 1.05, ty, 0))
	mk.lathe("gloss", 0, 0, PackedVector2Array([Vector2(0.28, 0.0), Vector2(0.27, 0.35), Vector2(0.34, 0.8), Vector2(0.44, 1.18), Vector2(0.46, 1.28), Vector2(0.36, 1.3), Vector2(0.3, 1.0), Vector2(0.0, 0.9)]), wh, 18, 0)
	mk.lathe("gloss", 0, 0, PackedVector2Array([Vector2(0.48, 1.3), Vector2(0.48, 1.36), Vector2(0.0, 1.38)]), wh.darkened(0.02) if lv > 0 else Color("#cfc6a8"), 18, 0)
	mk.M = Transform3D.IDENTITY
	mk.box(cm, x0 + 0.02, ty + 0.95, 2.4, x0 + 0.12, ty + 1.05, 2.48, chrome)
	mk.M = Transform3D(Basis(Vector3(0, 0, 1), PI * 0.5) * Basis(Vector3(0, 1, 0), PI * 0.5), Vector3(x0 + 0.3, ty + 1.0, 2.36))
	mk.cyl("paper", 0, 0, -0.18, 0.18, 0.17, 0.17, Color("#f7f5ef"), 14, 3)
	mk.M = Transform3D.IDENTITY
	# a towel in your team's colour (the east wall), the bath mat, mould up top in the starter
	var tw: Color = w.team("c0", "#2f5a9a")
	mk.tube(cm, [Vector3(x1, y0 + 2.9, 4.3), Vector3(x1 - 0.15, y0 + 2.9, 4.3), Vector3(x1 - 0.15, y0 + 4.7, 4.3), Vector3(x1, y0 + 4.7, 4.3)], 0.025, chrome, 6)
	for k in 10:
		var ya := lerpf(y0 + 3.05, y0 + 4.55, k / 10.0); var yb := lerpf(y0 + 3.05, y0 + 4.55, (k + 1) / 10.0)
		for side: float in [-1.0, 1.0]:
			var xo: float = x1 - 0.15 + side * 0.04
			mk.oquad("cloth", Vector3(xo, ya, 2.4), Vector3(xo, yb, 2.4), Vector3(xo, yb, 4.33), Vector3(xo, ya, 4.33), tw.darkened(0.04 * (k % 3)), Vector3(-side, 0, 0))
	mk.box("cloth", x1 - 0.2, y0 + 3.05, 2.6, x1 - 0.1, y0 + 4.55, 2.7, w.team("c1", "#e5e7eb"), 0)
	mk.rbox("fabric", 15.9, y0 + 1.35, 0, 17.7, y0 + 2.65, 0.06, 0.03, Color("#e9e2d2") if lv == 2 else Color("#6c7f8f"), 1)
	if lv == 0:
		for i in 3: mk.decal("d_stain", Vector3(x0 + 0.8 + i * 0.9, y1 - 0.5, CEIL - 0.004), Vector3(0, 0, -1), 0.6, 0.45, Color(0.3, 0.38, 0.25, 0.9), i * 1.3)
	return [part(mk, 4, [])]

# the mirror: no reflections here, so a soft picture of a lit room - lighter up top, a glint across it
static func _mirror(mk: Mk, x: float, ya: float, yb: float, za: float, zb: float, lv: int) -> void:
	var n := 6; var top := Color("#c9d3d6") if lv > 0 else Color("#a9b2ae"); var bot := Color("#7d8a8e") if lv > 0 else Color("#6c7470")
	for j in n:
		var z0 := lerpf(za, zb, float(j) / n); var z1 := lerpf(za, zb, float(j + 1) / n)
		var c0 := bot.lerp(top, float(j) / n); var c1 := bot.lerp(top, float(j + 1) / n)
		var k: Mk = mk
		k._q4("mirror", Vector3(x, yb, z0), Vector3(x, ya, z0), Vector3(x, ya, z1), Vector3(x, yb, z1), Vector3(1, 0, 0), Vector3(1, 0, 0), Vector3(1, 0, 0), Vector3(1, 0, 0),
			Vector2(0, 1), Vector2(1, 1), Vector2(1, 0), Vector2(0, 0), c0, Vector4.ONE, Vector3(0, -1, 0), Vector3(0, 0, 1))
		var _c := c1
	mk.oquad("mirror", Vector3(x + 0.002, ya + 0.3, za + 0.4), Vector3(x + 0.002, ya + 0.55, za + 0.4), Vector3(x + 0.002, yb - 0.2, zb - 0.6), Vector3(x + 0.002, yb - 0.45, zb - 0.6), Color("#e6eef0"), Vector3(1, 0, 0))

# ---------------------------------------------------------------- the man cave (the penthouse, east of the kitchen and office)
# a jersey laid out flat: centred on (0, 0) in x and z, facing +y (mk.M puts it where it goes)
static func jersey_flat(mk: Mk, pc: Color, sc: Color, s: float) -> void:
	var q := func(xa: float, za: float, xb: float, zb: float, xc: float, zc: float, xd: float, zd: float, c: Color, y: float) -> void:
		mk.oquad("cloth", Vector3(xa * s, y, za * s), Vector3(xb * s, y, zb * s), Vector3(xc * s, y, zc * s), Vector3(xd * s, y, zd * s), c, Vector3(0, 1, 0))
	q.call(-0.7, -1.3, 0.7, -1.3, 0.7, 1.35, -0.7, 1.35, pc, 0.0)
	q.call(-0.7, 0.55, -1.35, 0.15, -1.25, 0.95, -0.7, 1.35, pc, 0.0); q.call(0.7, 0.55, 0.7, 1.35, 1.25, 0.95, 1.35, 0.15, pc, 0.0)
	q.call(-0.7, -0.98, 0.7, -0.98, 0.7, -0.78, -0.7, -0.78, sc, 0.006); q.call(-0.7, -0.68, 0.7, -0.68, 0.7, -0.58, -0.7, -0.58, sc, 0.006)
	q.call(-1.14, 0.26, -1.22, 0.4, -1.12, 0.84, -1.04, 0.72, sc, 0.006); q.call(1.14, 0.26, 1.04, 0.72, 1.12, 0.84, 1.22, 0.4, sc, 0.006)
	q.call(-0.28, 1.36, 0.28, 1.36, 0.12, 1.05, -0.12, 1.05, pc.darkened(0.45), 0.008)

static func cave_walls(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var x0: float = float(d.KX) + float(d.WT); var x1: float = float(d.AX) - float(d.WT)
	var tc: Color = w.team("c0", "#2f5a9a"); var ts: Color = w.team("c1", "#e5e7eb")
	for y: float in [6.0, 11.5]:   # two framed jerseys on the wall by the archway, facing east
		mk.rbox("wood_l", x0, y - 1.5, 3.6, x0 + 0.14, y + 1.5, 7.0, 0.02, Color("#1b1b1d"), 0)
		mk.quad("paper", Vector3(x0 + 0.142, y + 1.32, 3.78), Vector3(x0 + 0.142, y - 1.32, 3.78), Vector3(x0 + 0.142, y - 1.32, 6.82), Vector3(x0 + 0.142, y + 1.32, 6.82), Color("#d9d6cf"))
		mk.M = Transform3D(Basis(Vector3(0, 0, 1), -PI * 0.5), Vector3(x0 + 0.146, y, 5.25))
		jersey_flat(mk, tc, ts, 0.85)
		mk.patch("crest", Vector3(0, 0.012, 0.2), Vector3(-0.3, 0, 0), Vector3(0, 0, 0.3), Color(1, 1, 1))
		mk.M = Transform3D.IDENTITY
		mk.quad("glass", Vector3(x0 + 0.16, y + 1.45, 3.65), Vector3(x0 + 0.16, y - 1.45, 3.65), Vector3(x0 + 0.16, y - 1.45, 6.95), Vector3(x0 + 0.16, y + 1.45, 6.95), Color(1, 1, 1))
	# your number, retired, hanging from the ceiling in your team's colours
	var bx := (x0 + x1) * 0.5; var by := 10.2; var bw := 2.2; var CEIL: float = d.CEIL
	mk.rbox("cloth", bx - bw, by - 0.06, 5.2, bx + bw, by + 0.06, 8.6, 0.02, tc, 0)
	for z in [[5.5, 5.75], [8.1, 8.3]]: mk.box("cloth", bx - bw, by - 0.065, z[0], bx + bw, by + 0.065, z[1], ts, 0)
	for x: float in [bx - bw + 0.3, bx + bw - 0.3]: mk.cyl("metal", x, by, 8.6, CEIL, 0.01, 0.01, Color("#555"), 4, 0)
	mk.tube("metal", [Vector3(bx - bw, by, 8.62), Vector3(bx + bw, by, 8.62)], 0.025, Color("#2a2a2a"), 6)
	var num := str(int(w.L.team.get("num", 19))) if w.L.has("team") and w.L.team.has("num") else "19"
	var abbr: String = str(w.L.team.get("ab", "")) if w.L.has("team") else ""
	var out := [part(mk, 5, [])]
	for s: float in [-1.0, 1.0]:
		out.append({"text": num, "pos": Vector3(bx, by + s * 0.07, 6.9), "face": Vector3(0, s, 0), "size": 1.9, "col": ts, "room": 5})
		if abbr != "": out.append({"text": abbr, "pos": Vector3(bx, by + s * 0.07, 7.75), "face": Vector3(0, s, 0), "size": 0.5, "col": ts, "room": 5})
	return out

static func bar(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var x1: float = float(d.AX) - float(d.WT); var b: int = w.sel(HS_BAR); var out := []
	var tc: Color = w.team("c0", "#2f5a9a"); var rng := RandomNumberGenerator.new(); rng.seed = 55
	if b == 1:   # a brass bar cart and a few bottles
		var br: Color = w.K(HS_BAR, "#c9a54a")
		for z: float in [0.3, 1.45, 2.75]: mk.rbox("smoke" if z > 0.5 else "brass", x1 - 2.2, 2.0, z, x1 - 0.4, 3.4, float(z) + 0.05, 0.01, br, 0)
		for x: float in [x1 - 2.15, x1 - 0.45]:
			for y: float in [2.05, 3.35]: mk.tube("brass", [Vector3(x, y, 0.15), Vector3(x, y, 2.8)], 0.025, br, 6)
		for x: float in [x1 - 2.15, x1 - 0.45]: mk.cyl("rubber", x, 2.05, 0.0, 0.15, 0.12, 0.12, Color("#111"), 10)
		for i in 5: _bottle(mk, x1 - 1.9 + i * 0.32, 2.7, 2.8, Color.from_hsv(rng.randf_range(0.05, 0.35), 0.6, 0.45), rng.randf_range(0.7, 1.0))
		for i in 3: mk.lathe("bottle", x1 - 1.8 + i * 0.4, 2.4, PackedVector2Array([Vector2(0.0, 1.5), Vector2(0.1, 1.5), Vector2(0.12, 1.75), Vector2(0.0, 1.75)]), Color("#e8f2f6"), 10, 0)
	elif b >= 2:   # an oak bar and stools, a back bar; lit: glowing shelves, taps, the beer fridge, neon
		var lit := b == 3; var wd: Color = w.K(HS_BAR, "#2a1f1a" if lit else "#7a4e2c"); var top := Color("#1d1d20") if lit else Color("#a8743f")
		mk.rbox("wood_l", x1 - 1.1, 1.0, 0, x1, 9.0, 3.0, 0.02, wd, 1)
		mk.rbox("stone" if lit else "wood_l", x1 - 1.2, 0.95, 3.0, x1, 9.05, 3.12, 0.02, top, 0)
		for z: float in [3.9, 5.1, 6.3]:
			mk.rbox("wood_l", x1 - 0.9, 1.2, z - 0.08, x1, 8.8, z, 0.01, wd, 0)
			if lit: mk.box("emit", x1 - 0.85, 1.25, z - 0.085, x1 - 0.75, 8.75, z - 0.08, Color("#ffb347"), 0)
			var y := 1.4
			while y < 8.5:
				_bottle(mk, x1 - 0.5, y, z, Color.from_hsv(rng.randf_range(0.0, 0.4) if not lit else rng.randf_range(0.5, 0.7), 0.65, 0.5), rng.randf_range(0.7, 1.05))
				y += rng.randf_range(0.36, 0.55)
		if lit:
			mk.box("emit", x1 - 0.02, 1.2, 3.12, x1, 8.8, 7.0, Color("#2a1a10"), 0)
			out.append(omni(Vector3(x1 - 1.0, 5.0, 5.2), Color(1.0, 0.7, 0.35), 0.8, 8.0, [5], 5))
		var cx0 := x1 - 4.4; var cx1 := x1 - 3.0
		mk.rbox("wood_l", cx0, 1.0, 0, cx1, 8.5, 3.4, 0.03, wd, 1)
		mk.rbox("stone" if lit else "wood_l", cx0 - 0.35, 0.9, 3.4, cx1 + 0.1, 8.6, 3.6, 0.03, top, 0)
		mk.tube("brass", [Vector3(cx0 - 0.15, 0.95, 0.6), Vector3(cx0 - 0.15, 8.55, 0.6)], 0.04, Color("#c9a54a"), 8)
		if lit:
			mk.box("emit", cx0 - 0.03, 1.0, 0.3, cx0, 8.5, 0.4, Color("#38bdf8"), 0)
			for i in 3:
				var y := 3.2 + i * 0.7
				mk.rbox("chrome", cx1 - 0.5, y - 0.1, 3.6, cx1 - 0.3, y + 0.1, 4.6, 0.04, Color("#c0c4c8"), 0)
				mk.tube("chrome", [Vector3(cx1 - 0.4, y, 4.45), Vector3(cx1 - 0.7, y, 4.45), Vector3(cx1 - 0.72, y, 4.3)], 0.03, Color("#c0c4c8"), 6)
				mk.rbox("plastic", cx1 - 0.45, y - 0.05, 4.6, cx1 - 0.35, y + 0.05, 5.0, 0.03, [tc, Color("#e5c040"), Color("#d23b3b")][i], 0)
			mk.rbox("metal", x1 - 1.1, 9.3, 0, x1, 10.8, 2.9, 0.03, Color("#1d1d20"), 1)
			mk.quad("emit", Vector3(x1 - 1.12, 10.6, 0.4), Vector3(x1 - 1.12, 9.5, 0.4), Vector3(x1 - 1.12, 9.5, 2.6), Vector3(x1 - 1.12, 10.6, 2.6), Color("#9fe0ff"))
			for k in 4:
				for j in 3: mk.lathe("bottle", x1 - 1.0, 9.65 + j * 0.35, PackedVector2Array([Vector2(0.0, 0.5 + k * 0.52), Vector2(0.07, 0.5 + k * 0.52), Vector2(0.07, 0.78 + k * 0.52), Vector2(0.03, 0.88 + k * 0.52), Vector2(0.0, 0.88 + k * 0.52)]), Color("#7a4a18"), 8, 0)
			for i in 5: mk.box("emit", x1 - 0.04, 2.0 + i * 1.3, 7.2, x1, 2.9 + i * 1.3, 7.4, tc if i & 1 else Color("#ff4fa3"), 0)
			out.append(omni(Vector3(x1 - 1.6, 5.0, 7.6), Color(1.0, 0.5, 0.75), 0.5, 9.0, [5]))
		for i in 4:
			var y := 1.8 + i * 1.9; var x := cx0 - 1.2
			mk.cyl("metal", x, y, 0, 0.06, 0.34, 0.32, Color("#2b2b2b"), 14)
			mk.cyl("metal", x, y, 0.06, 2.3, 0.05, 0.05, Color("#333"), 8, 0)
			mk.tube("metal", _ring(x, y, 0.85, 0.3, 12), 0.02, Color("#333"), 4)
			mk.lathe("leather", x, y, PackedVector2Array([Vector2(0.0, 2.3), Vector2(0.42, 2.32), Vector2(0.47, 2.42), Vector2(0.44, 2.5), Vector2(0.0, 2.52)]), Color("#8b1d1d") if lit else Color("#3b2a1e"), 16, 0)
	out.push_front(part(mk, 5, [SLOT + HS_BAR]))
	return out

static func _bottle(mk: Mk, x: float, y: float, z: float, c: Color, h: float) -> void:
	mk.lathe("bottle", x, y, PackedVector2Array([Vector2(0.0, z), Vector2(0.1, z), Vector2(0.11, z + 0.02), Vector2(0.11, z + 0.5 * h), Vector2(0.09, z + 0.58 * h), Vector2(0.04, z + 0.68 * h), Vector2(0.035, z + 0.9 * h), Vector2(0.0, z + 0.9 * h)]), c, 10, 0)
	mk.cyl("metal", x, y, z + 0.9 * h, z + 0.95 * h, 0.04, 0.04, Color("#222"), 6)

static func game_table(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var x0: float = float(d.KX) + float(d.WT); var x1: float = float(d.AX) - float(d.WT); var g: int = w.sel(HS_GAME)
	var gx := (x0 + x1) * 0.5; var gy := 15.0; var out := []
	if g == 1:   # a dartboard and a chalkboard on the east wall
		var y := 14.0
		mk.M = Transform3D(Basis(Vector3(0, 1, 0), -PI * 0.5), Vector3(x1, y, 5.4))
		mk.cyl("matte", 0, 0, 0.0, 0.12, 0.95, 0.95, Color("#1a1a1a"), 24, 2)
		for r in 4:
			var rr := 0.85 - r * 0.21
			for k in 20:
				var c := (Color("#e9dcb4") if k % 2 else Color("#1d1d1d")) if r % 2 == 0 else (Color("#1f7a3a") if k % 2 else Color("#c8102e"))
				var a0 := k * TAU / 20.0; var a1 := (k + 1) * TAU / 20.0
				mk.quad("matte", Vector3(0, 0, 0.125 + r * 0.001), Vector3(cos(a0) * rr, sin(a0) * rr, 0.125 + r * 0.001), Vector3(cos(a1) * rr, sin(a1) * rr, 0.125 + r * 0.001), Vector3(0, 0, 0.125 + r * 0.001), c)
		mk.cyl("matte", 0, 0, 0.12, 0.13, 0.06, 0.06, Color("#c8102e"), 10)
		mk.M = Transform3D.IDENTITY
		mk.rbox("wood_l", x1 - 0.06, y + 1.5, 4.3, x1, y + 3.7, 6.5, 0.01, Color("#5a3a24"), 0)
		mk.quad("matte", Vector3(x1 - 0.062, y + 3.6, 4.4), Vector3(x1 - 0.062, y + 1.6, 4.4), Vector3(x1 - 0.062, y + 1.6, 6.4), Vector3(x1 - 0.062, y + 3.6, 6.4), Color("#22302a"))
		for k in 5: mk.quad("paper", Vector3(x1 - 0.064, y + 3.3 - k * 0.12, 6.0 - k * 0.25), Vector3(x1 - 0.064, y + 2.6 - k * 0.05, 6.0 - k * 0.25), Vector3(x1 - 0.064, y + 2.6 - k * 0.05, 6.04 - k * 0.25), Vector3(x1 - 0.064, y + 3.3 - k * 0.12, 6.04 - k * 0.25), Color("#cfd6cf"))
	elif g == 2:   # the air hockey table: a gloss white top, the red line, two mallets, the puck
		var c: Color = w.K(HS_GAME, "#1d3b6b")
		for x: float in [gx - 2.7, gx + 2.7]:
			for y: float in [gy - 1.3, gy + 1.3]: mk.rbox("metal", x - 0.12, y - 0.12, 0, x + 0.12, y + 0.12, 2.0, 0.03, Color("#222"), 1)
		mk.rbox("plastic", gx - 3, gy - 1.6, 2.0, gx + 3, gy + 1.6, 2.6, 0.06, c, 1)
		mk.box("gloss", gx - 2.85, gy - 1.45, 2.6, gx + 2.85, gy + 1.45, 2.61, Color("#eef3f7"), 1)
		mk.box("emit", gx - 0.02, gy - 1.45, 2.61, gx + 0.02, gy + 1.45, 2.612, Color("#d23b3b"), 0)
		for x: float in [gx - 2.85, gx + 2.75]: mk.box("plastic", x, gy - 0.5, 2.6, x + 0.1, gy + 0.5, 2.75, Color("#111"), 1)
		for s: float in [-1.0, 1.0]:
			mk.box("plastic", gx - 3, gy + s * 1.6 - (0.1 if s > 0 else 0.0), 2.6, gx + 3, gy + s * 1.6 + (0.0 if s > 0 else 0.1), 2.78, c, 1)
			mk.lathe("plastic", gx + s * 2.2, gy, PackedVector2Array([Vector2(0.0, 2.61), Vector2(0.22, 2.61), Vector2(0.22, 2.68), Vector2(0.08, 2.72), Vector2(0.07, 2.85), Vector2(0.1, 2.9), Vector2(0.0, 2.92)]), Color("#d23b3b") if s < 0 else Color("#2f64d6"), 16, 0)
		mk.cyl("plastic", gx + 0.6, gy - 0.3, 2.61, 2.65, 0.14, 0.14, Color("#ff8a00"), 14)
	elif g == 3:   # the tournament pool table: slate, felt, rails, pockets, the balls racked, a light over it
		var rail := Color("#4a2a18"); var fe: Color = w.K(HS_GAME, "#1f6b3a")
		for x: float in [gx - 3.6, gx + 3.6]:
			for y: float in [gy - 1.8, gy + 1.8]: mk.lathe("wood_l", x, y, PackedVector2Array([Vector2(0.3, 0.0), Vector2(0.28, 0.1), Vector2(0.18, 0.3), Vector2(0.2, 1.2), Vector2(0.28, 1.6), Vector2(0.3, 1.8)]), rail, 12, 0)
		mk.rbox("wood_l", gx - 4.2, gy - 2.4, 1.8, gx + 4.2, gy + 2.4, 2.5, 0.04, rail, 1)
		mk.box("felt", gx - 3.7, gy - 1.9, 2.5, gx + 3.7, gy + 1.9, 2.52, fe, 1)
		for x: float in [gx - 4.2, gx + 3.85]: mk.rbox("wood_l", x, gy - 2.4, 2.5, x + 0.35, gy + 2.4, 2.76, 0.05, rail, 1)
		for y: float in [gy - 2.4, gy + 2.05]: mk.rbox("wood_l", gx - 4.2, y, 2.5, gx + 4.2, y + 0.35, 2.76, 0.05, rail, 1)
		for x: float in [gx - 3.7, gx + 3.7]: mk.box("felt", x - (0.0 if x < gx else 0.15), gy - 1.9, 2.52, x + (0.15 if x < gx else 0.0), gy + 1.9, 2.66, fe.darkened(0.1), 1)
		for y: float in [gy - 1.9, gy + 1.9]: mk.box("felt", gx - 3.7, y - (0.0 if y < gy else 0.15), 2.52, gx + 3.7, y + (0.15 if y < gy else 0.0), 2.66, fe.darkened(0.1), 1)
		for x: float in [gx - 3.7, gx, gx + 3.7]:
			for y: float in [gy - 1.9, gy + 1.9]: mk.cyl("matte", x, y, 2.521, 2.77, 0.2, 0.2, Color("#0d0d0d"), 10)
		var bc := [Color("#e5c040"), Color("#2f64d6"), Color("#d23b3b"), Color("#6b2fa0"), Color("#e07a2a"), Color("#1f7a3a"), Color("#7a1f24"), Color("#111"), Color("#e5c040"), Color("#2f64d6")]
		var k := 0
		for row in 4:
			for i in row + 1:
				mk.ball("gloss", Vector3(gx + 1.6 + row * 0.2, gy + (i - row * 0.5) * 0.23, 2.635), 0.115, 0.115, 0.115, bc[k % bc.size()], 12); k += 1
		mk.ball("gloss", Vector3(gx - 2.0, gy, 2.635), 0.115, 0.115, 0.115, Color("#f4f1e8"), 12)
		mk.tube("wood_l", [Vector3(gx - 2.6, gy + 0.3, 2.7), Vector3(gx - 6.5, gy + 1.3, 2.95)], 0.03, Color("#c8a070"), 6)
		mk.rbox("metal", gx - 2.5, gy - 0.3, 7.2, gx + 2.5, gy + 0.3, 7.6, 0.04, Color("#1f3b2a"), 0)
		mk.box("bulb5", gx - 2.4, gy - 0.25, 7.18, gx + 2.4, gy + 0.25, 7.2, Color("#fff2c2"), 0)
		for x: float in [gx - 2.0, gx + 2.0]: mk.cyl("metal", x, gy, 7.6, float(d.CEIL), 0.01, 0.01, Color("#333"), 4, 0)
		out.append(omni(Vector3(gx, gy, 6.9), Color(1.0, 0.92, 0.78), 0.9, 8.0, [5], 5))
	out.push_front(part(mk, 5, [SLOT + HS_GAME]))
	return out

static func cave_seats(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var x0: float = float(d.KX) + float(d.WT); var x1: float = float(d.AX) - float(d.WT); var y1: float = float(d.AY) - float(d.WT)
	var gx := (x0 + x1) * 0.5; var sv: int = w.sel(HS_CAVE); var out := []
	if sv == 0:   # three folding chairs, facing a bare wall
		var c: Color = w.K(HS_CAVE, "#6b6e73")
		for i in 3:
			var x := gx - 2.4 + i * 2.4; var y := 26.0
			mk.rbox("plastic", x - 0.6, y, 1.5, x + 0.6, y + 1.1, 1.6, 0.03, c, 0)
			lean(mk, Vector3(x, y, 1.6), 0.0, -0.1, func() -> void: mk.rbox("plastic", x - 0.6, y - 0.05, 2.2, x + 0.6, y + 0.05, 3.2, 0.03, c, 0))
			for s: float in [-1.0, 1.0]:
				mk.tube("metal", [Vector3(x + s * 0.55, y + 1.05, 0), Vector3(x + s * 0.55, y - 0.05, 3.2)], 0.03, Color("#3d3d40"), 5)
				mk.tube("metal", [Vector3(x + s * 0.55, y - 0.05, 0), Vector3(x + s * 0.55, y + 0.9, 1.5)], 0.03, Color("#3d3d40"), 5)
	elif sv == 1:   # a gaming setup: a desk, three glowing monitors, a racing chair
		mk.rbox("matte", gx - 3, y1 - 2.4, 2.6, gx + 3, y1 - 0.1, 2.75, 0.02, Color("#1b1b1f"), 0)
		for x: float in [gx - 2.8, gx + 2.7]: mk.box("metal", x, y1 - 2.3, 0, x + 0.1, y1 - 0.2, 2.6, Color("#1b1b1f"))
		mk.box("emit", gx - 2.95, y1 - 2.42, 2.55, gx + 2.95, y1 - 2.4, 2.6, Color("#ff4fa3"), 0)
		for i: int in [-1, 0, 1]:
			var x := gx + i * 1.9; var yy := y1 - 1.0 + absf(i) * 0.25
			lean(mk, Vector3(x, yy, 3.7), 0.0, 0.0, func() -> void:
				mk.M = Transform3D(Basis(Vector3(0, 0, 1), -i * 0.35), Vector3(x, yy, 0)) * Transform3D(Basis(), Vector3(-x, -yy, 0))
				mk.rbox("plastic", x - 0.88, yy - 0.05, 3.2, x + 0.88, yy + 0.05, 4.3, 0.02, Color("#111"), 0)
				mk.quv("emit", Vector3(x - 0.82, yy - 0.055, 3.26), Vector3(x + 0.82, yy - 0.055, 3.26), Vector3(x + 0.82, yy - 0.055, 4.24), Vector3(x - 0.82, yy - 0.055, 4.24), Color("#3b82f6") if i else Color("#22c55e")))
			mk.box("metal", x - 0.05, yy, 2.75, x + 0.05, yy + 0.1, 3.3, Color("#222"))
		var cc: Color = w.K(HS_CAVE, "#151518")
		mk.cyl("metal", gx, y1 - 3.7, 0.1, 1.2, 0.06, 0.06, Color("#333"), 8)
		for k in 5:
			var a := k * TAU / 5.0
			mk.tube("metal", [Vector3(gx, y1 - 3.7, 0.15), Vector3(gx + cos(a) * 0.8, y1 - 3.7 + sin(a) * 0.8, 0.1)], 0.04, Color("#222"), 5)
		mk.rbox("leather", gx - 0.9, y1 - 4.4, 1.2, gx + 0.9, y1 - 3.0, 1.7, 0.15, cc, 0, 0.04, 2)
		lean(mk, Vector3(gx, y1 - 4.35, 1.7), 0.0, -0.15, func() -> void:
			mk.rbox("leather", gx - 0.85, y1 - 4.55, 1.65, gx + 0.85, y1 - 4.2, 5.0, 0.2, cc, 0, 0.0, 2)
			mk.rbox("leather", gx - 0.6, y1 - 4.58, 3.6, gx + 0.6, y1 - 4.5, 4.6, 0.05, Color("#d23b3b"), 0))
		out.append(omni(Vector3(gx, y1 - 2.0, 3.6), Color(0.45, 0.7, 1.0), 0.5, 8.0, [5]))
	else:   # theater recliners and the big screen (and in the stadium suite, a second tier and the popcorn machine)
		var sw := 8.5; var sz := 2.6
		mk.rbox("matte", gx - sw / 2 - 0.12, y1 - 0.2, sz - 0.12, gx + sw / 2 + 0.12, y1, sz + sw * 0.5625 + 0.12, 0.02, Color("#0b0b0d"), 0)
		mk.quv("screen", Vector3(gx + sw / 2, y1 - 0.205, sz), Vector3(gx - sw / 2, y1 - 0.205, sz), Vector3(gx - sw / 2, y1 - 0.205, sz + sw * 0.5625), Vector3(gx + sw / 2, y1 - 0.205, sz + sw * 0.5625), Color(1, 1, 1))
		out.append(omni(Vector3(gx, y1 - 3.0, sz + 2.4), Color(0.8, 0.88, 1.0), 0.6, 14.0, [5]))
		var c: Color = w.K(HS_CAVE, "#2b1d17")
		var recl := func(x: float, y: float, z: float) -> void:
			mk.rbox("leather", x - 1.3, y, z + 0.1, x + 1.3, y + 2.4, z + 1.55, 0.15, c, 1)
			mk.rbox("leather", x - 1.25, y + 0.05, z + 1.5, x + 1.25, y + 1.9, z + 1.85, 0.15, c.lightened(0.08), 0, 0.04, 2)
			mk.rbox("leather", x - 1.3, y - 0.1, z + 1.5, x + 1.3, y + 0.6, z + 3.6, 0.25, c, 0, 0.0, 2)
			for k in 2: mk.rbox("leather", x - 1.1, y + 0.45, z + 1.95 + k * 0.75, x + 1.1, y + 0.7, z + 2.6 + k * 0.75, 0.12, c.lightened(0.06), 0)
			for s: float in [-1.0, 1.0]: mk.rbox("leather", x + s * 1.3 - 0.15, y, z + 0.1, x + s * 1.3 + 0.15, y + 2.4, z + 2.3, 0.12, c, 1)
			mk.cyl("chrome", x + 1.3, y + 0.3, z + 2.3, z + 2.36, 0.15, 0.15, Color("#9a9a9a"), 12)
			mk.box("emit", x - 1.2, y + 2.38, z + 0.15, x + 1.2, y + 2.4, z + 0.2, Color("#38bdf8"), 0)
		for i: int in [-1, 0, 1]: recl.call(gx + i * 2.9, y1 - 9.0, 0.0)
		if sv == 3:
			mk.rbox("carpet", gx - 4.8, y1 - 13.2, 0, gx + 4.8, y1 - 9.6, 1.0, 0.03, Color("#3a2a22"), 1)
			for i: int in [-1, 0, 1]: recl.call(gx + i * 2.9, y1 - 12.6, 1.0)
			var px := x1 - 1.0; var py := y1 - 15.0
			mk.rbox("gloss", px - 0.7, py - 0.7, 0, px + 0.7, py + 0.7, 2.6, 0.04, Color("#b91c1c"), 1)
			mk.box("frost", px - 0.6, py - 0.6, 2.6, px + 0.6, py + 0.6, 4.2, Color(1, 1, 1), 0)
			mk.box("emit", px - 0.55, py - 0.55, 2.62, px + 0.55, py + 0.55, 3.2, Color("#fff2c2"), 2)
			mk.rbox("gloss", px - 0.72, py - 0.72, 4.2, px + 0.72, py + 0.72, 4.6, 0.06, Color("#b91c1c"), 0)
			out.append(omni(Vector3(px, py, 3.4), Color(1.0, 0.85, 0.5), 0.4, 5.0, [5]))
		else: mk.rbox("matte", x1 - 1.0, y1 - 9.5, 0, x1 - 0.1, y1 - 8.0, 1.8, 0.03, Color("#1d1d20"), 1)
	out.push_front(part(mk, 5, [SLOT + HS_CAVE]))
	return out
