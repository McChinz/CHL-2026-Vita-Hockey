# The apartment's shell (apt_world.gd): walls - each face painted for the room it faces, the bathroom tiled to
# shoulder height - floors, ceilings, baseboards and (in the nicer places) crown moulding, casings round the
# doorways, the windows (frames, glass, blinds or curtains by the apartment, the city out past them), the front
# door with your jersey on it, the hall doors (apt_world swings them), the light switches and the ceiling lights,
# and the holes, cracks and stains in rooms you haven't fixed up. Everything where apt.cpp put it.
extends RefCounted

const Mk := preload("res://scripts/apt/mk.gd")
const SLOT := 100
const HS_FLOOR := 5
const HS_PAINT := 9
const HS_WALL := 13
const HS_BPAINT := 21
const HS_CPAINT := 22

static func pieces(w: Object, want: Dictionary) -> void:
	var base := JSON.stringify([w.dm, w.lvl])
	var L: Dictionary = w.L
	want["walls"] = [base + JSON.stringify([L.walls, L.paint, L.fixed]), func() -> Array: return walls(w)]
	want["floors"] = [base + JSON.stringify(L.floors), func() -> Array: return floors(w)]
	want["ceils"] = [base + JSON.stringify(L.ceils), func() -> Array: return ceils(w)]
	want["trim"] = [base + JSON.stringify([L.walls, L.paint]), func() -> Array: return trim(w)]
	want["windows"] = [base + JSON.stringify(L.wins), func() -> Array: return windows(w)]
	want["marks"] = [base + JSON.stringify([L.holes, L.fixed]), func() -> Array: return marks(w)]
	want["fixtures"] = [base + JSON.stringify(L.bulbs), func() -> Array: return fixtures(w)]
	want["switches"] = [base + JSON.stringify(L.switches), func() -> Array: return switches(w)]
	want["hdoors"] = [base + JSON.stringify([L.doors, L.doorSize]), func() -> Array: return hdoors(w)]
	want["frontdoor"] = [base + JSON.stringify(L.team), func() -> Array: return front_door(w)]
	want["sky"] = [JSON.stringify([w.dm.AX, w.dm.AY, w.lvl]), func() -> Array: return sky(w)]

# one Mk per room, handed back as parts (apt_world._commit)
static func _rm(mks: Dictionary, r: int) -> Mk:
	if not mks.has(r): var k := Mk.new(); k.floor_ao = 1.0; k.under_ao = 1.0; mks[r] = k
	return mks[r]
static func _parts(mks: Dictionary, ids: Callable, shadow := 1) -> Array:
	var out := []
	for r in mks: out.append({"mk": mks[r], "room": r, "shadow": shadow, "ids": ids.call(r)})
	return out
static func _no_ids(_r: int) -> Array: return []
static func _wall_ids(r: int) -> Array:
	if r < 4: return [SLOT + HS_PAINT + r, SLOT + HS_WALL + r]
	return [SLOT + (HS_BPAINT if r == 4 else HS_CPAINT)]

static func _trim_col(lv: int) -> Color: return Color("#d6cfb9") if lv == 0 else (Color("#e9e5dc") if lv == 1 else Color("#f3f1ec"))

# ---------------------------------------------------------------- walls
static func walls(w: Object) -> Array:
	var mks := {}
	var CEIL: float = w.dm.CEIL
	for wl in w.L.walls:
		var gaps: Array = (wl.g as Array).duplicate(); gaps.sort_custom(func(p, q): return p[0] < q[0])
		var cur: float = wl.a
		for g in gaps:
			var door := float(g[2]) <= 0.0
			_wpiece(w, mks, wl.x, wl.f, cur, g[0], 0.0, CEIL, 0)
			if not door: _wpiece(w, mks, wl.x, wl.f, g[0], g[1], 0.0, g[2], 1)   # (under a window)
			_wpiece(w, mks, wl.x, wl.f, g[0], g[1], g[3], CEIL, 2 if door else 1)   # (over it)
			cur = g[1]
		_wpiece(w, mks, wl.x, wl.f, cur, wl.b, 0.0, CEIL, 0)
	return _parts(mks, _wall_ids, 2)

# a run of wall from a to b along x (or y) at f, z0 to z1; kind 0 full height, 1 round a window (its sill and head
# are the window's), 2 over a doorway (its underside shows)
static func _wpiece(w: Object, mks: Dictionary, ax: bool, f: float, a: float, b: float, z0: float, z1: float, kind: int) -> void:
	if b - a < 0.01 or z1 - z0 < 0.01: return
	var WT: float = w.dm.WT
	for s: float in [-1.0, 1.0]:
		var fv := f + s * WT
		var cuts := [a]
		for k in ([14.0, 18.0, 20.0, float(w.dm.KX)] if ax else [float(w.dm.KY), float(w.dm.LY), float(w.dm.BY)]):
			if k > a + 0.02 and k < b - 0.02: cuts.append(k)
		cuts.append(b); cuts.sort()
		for i in cuts.size() - 1:
			var u0: float = cuts[i]; var u1: float = cuts[i + 1]; var um := (u0 + u1) * 0.5
			var q := Vector2(um, fv + s * 0.6) if ax else Vector2(fv + s * 0.6, um)
			if not w.inside(q.x, q.y): continue
			var r: int = w.room_at(q.x, q.y); var mk := _rm(mks, r); var col := Color(w.L.paint[r])
			var n := Vector3(0, s, 0) if ax else Vector3(s, 0, 0)
			var zs := [z0, z1]
			if r == 4 and z0 < 4.2 and z1 > 4.2: zs = [z0, 4.2, z1]
			for j in zs.size() - 1:
				var za: float = zs[j]; var zb: float = zs[j + 1]
				var m := "wtile" if r == 4 and zb <= 4.21 else "wall"
				var A := _wp(ax, fv, u0, za); var B := _wp(ax, fv, u1, za); var C := _wp(ax, fv, u1, zb); var D := _wp(ax, fv, u0, zb)
				mk.oquad(m, A, B, C, D, col, n)
	if kind == 2:   # (the underside over a doorway: painted for the room on its first side)
		var mid := (a + b) * 0.5; var q := Vector2(mid, f + 0.6) if ax else Vector2(f + 0.6, mid)
		if not w.inside(q.x, q.y): q = Vector2(mid, f - 0.6) if ax else Vector2(f - 0.6, mid)
		var r: int = w.room_at(q.x, q.y); var mk := _rm(mks, r)
		if ax: mk.quad("wall", Vector3(a, f - WT, z0), Vector3(a, f + WT, z0), Vector3(b, f + WT, z0), Vector3(b, f - WT, z0), Color(w.L.paint[r]))
		else: mk.quad("wall", Vector3(f - WT, a, z0), Vector3(f - WT, b, z0), Vector3(f + WT, b, z0), Vector3(f + WT, a, z0), Color(w.L.paint[r]))
static func _wp(ax: bool, fv: float, u: float, z: float) -> Vector3: return Vector3(u, fv, z) if ax else Vector3(fv, u, z)

# ---------------------------------------------------------------- floors and ceilings
static func floors(w: Object) -> Array:
	var mks := {}
	var DEF := {"carpet": "#7b7060", "lino": "#ffffff", "vinyl": "#b9aa90", "oak": "#9b6b40", "marble": "#ebe8e1", "btile": "#ffffff"}
	for f in w.L.floors:
		var t := int(f.t); var m := ("lino" if f.k else "carpet") if t == 0 else (["", "vinyl", "oak", "marble"][t] as String)
		var c: String = f.c if str(f.c) != "" else DEF[m]
		var r: Array = f.r; var mk := _rm(mks, int(f.room))
		mk.uvo = Vector2(0.37 * int(f.room), 0.11 * int(f.room)) if m != "marble" else Vector2.ZERO
		mk.quad(m, Vector3(r[0], r[1], 0), Vector3(r[2], r[1], 0), Vector3(r[2], r[3], 0), Vector3(r[0], r[3], 0), Color(c))
		mk.uvo = Vector2.ZERO
	if w.lvl < 2:   # (the bathroom's little tiles: yellowed in the starter)
		var mk := _rm(mks, 4); var BY: float = w.dm.BY; var AY: float = w.dm.AY
		mk.quad("btile", Vector3(14, BY, 0), Vector3(20, BY, 0), Vector3(20, AY, 0), Vector3(14, AY, 0), Color("#e2dcc4") if w.lvl == 0 else Color("#eef0f0"))
	return _parts(mks, func(r: int) -> Array: return [SLOT + HS_FLOOR + r] if r < 4 else [], 2)

static func ceils(w: Object) -> Array:
	var mks := {}; var CEIL: float = w.dm.CEIL
	var col := Color("#ddd6c6") if w.lvl == 0 else (Color("#ebe7de") if w.lvl == 1 else Color("#f2f0eb"))
	for c in w.L.ceils:
		var r: Array = c.r; var mk := _rm(mks, int(c.g))
		mk.quad("ceil", Vector3(r[0], r[3], CEIL), Vector3(r[2], r[3], CEIL), Vector3(r[2], r[1], CEIL), Vector3(r[0], r[1], CEIL), col)
	# (a roof over it all: the sun comes in by the windows only)
	var roof := _rm(mks, -1)
	roof.box("matte", -1, -1, CEIL + 0.02, float(w.dm.AX) + 1, float(w.dm.AY) + 1, CEIL + 0.6, Color(0.2, 0.2, 0.2), 0)
	return _parts(mks, _no_ids, 2)

# ---------------------------------------------------------------- baseboards, crown, casings, the bathroom's tile cap
static func trim(w: Object) -> Array:
	var mks := {}; var lv: int = w.lvl; var WT: float = w.dm.WT; var CEIL: float = w.dm.CEIL
	var tc := _trim_col(lv)
	var bh: float = [0.32, 0.45, 0.58][lv]; var bt: float = [0.045, 0.055, 0.07][lv]; var ch: float = [0.0, 0.3, 0.42][lv]
	var cw: float = [0.28, 0.32, 0.38][lv]; var ct := 0.06
	for wl in w.L.walls:
		var ax: bool = wl.x; var f: float = wl.f
		var gaps: Array = (wl.g as Array).duplicate(); gaps.sort_custom(func(p, q): return p[0] < q[0])
		# baseboards: along both faces, broken by the doorways
		var runs := []; var cur: float = wl.a
		for g in gaps:
			if float(g[2]) <= 0.0: runs.append([cur, float(g[0]) - cw]); cur = float(g[1]) + cw
		runs.append([cur, float(wl.b)])
		for s: float in [-1.0, 1.0]:
			var fv := f + s * WT
			var bb := func(mk: Mk, u0: float, u1: float, r: int) -> void:
				var col := tc if r != 5 else Color("#2a2b2e")
				if r == 4:   # (the bathroom: a tile cap where the tile stops, a tile base)
					col = Color(w.L.paint[4]).darkened(0.08)
					_strip(mk, "gloss", ax, fv, s, u0, u1, 4.15, 4.27, 0.04, Color(w.L.paint[4]).darkened(0.12))
				_strip(mk, "trim", ax, fv, s, u0, u1, 0.0, bh, bt, col)
				if ch > 0.0: _crown(mk, ax, fv, s, u0, u1, CEIL, ch, tc if r != 5 else Color("#2a2b2e"))
				if r != 1 and r != 4 and u1 - u0 > 4.0:   # (outlets along the wall, a foot up)
					var oc := Color("#efeadf") if lv == 0 else (Color("#f6f5f1") if lv == 1 else Color("#2a2b2e"))
					var u := u0 + 2.2
					while u < u1 - 1.0:
						_strip(mk, "plastic", ax, fv, s, u - 0.12, u + 0.12, 0.95, 1.35, 0.02, oc)
						for oz: float in [1.04, 1.2]: _strip(mk, "matte", ax, fv, s, u - 0.05, u + 0.05, oz, oz + 0.08, 0.025, oc.darkened(0.55))
						u += 8.5
			for rn in runs: _along(w, mks, ax, fv, s, rn[0], rn[1], bb)
		# casings and jamb linings round each doorway (and the archway)
		for g in gaps:
			if float(g[2]) > 0.0: continue
			var ga: float = g[0]; var gb: float = g[1]; var gz: float = g[3]
			for s: float in [-1.0, 1.0]:
				var fv := f + s * WT; var mid := (ga + gb) * 0.5
				var q := Vector2(mid, fv + s * 0.6) if ax else Vector2(fv + s * 0.6, mid)
				if not w.inside(q.x, q.y): continue
				var r: int = w.room_at(q.x, q.y); var mk := _rm(mks, r); var col := tc if r != 5 else Color("#2a2b2e")
				_strip(mk, "trim", ax, fv, s, ga - cw, ga, 0.0, gz + cw, ct, col)
				_strip(mk, "trim", ax, fv, s, gb, gb + cw, 0.0, gz + cw, ct, col)
				_strip(mk, "trim", ax, fv, s, ga - cw, gb + cw, gz, gz + cw, ct + 0.01, col)
			var lm := _rm(mks, w.room_at(((ga + gb) * 0.5) if ax else f + 0.6, (f + 0.6) if ax else ((ga + gb) * 0.5)))
			var e := 0.04
			if ax:
				lm.box("trim", ga, f - WT - 0.01, 0, ga + e, f + WT + 0.01, gz, tc, 1 | 2)
				lm.box("trim", gb - e, f - WT - 0.01, 0, gb, f + WT + 0.01, gz, tc, 1 | 2)
				lm.box("trim", ga, f - WT - 0.01, gz - e, gb, f + WT + 0.01, gz, tc, 2)
			else:
				lm.box("trim", f - WT - 0.01, ga, 0, f + WT + 0.01, ga + e, gz, tc, 1 | 2)
				lm.box("trim", f - WT - 0.01, gb - e, 0, f + WT + 0.01, gb, gz, tc, 1 | 2)
				lm.box("trim", f - WT - 0.01, ga, gz - e, f + WT + 0.01, gb, gz, tc, 2)
	return _parts(mks, _no_ids, 1)

# a run along a wall face (fv, facing s), cut where the rooms change: fn(mk, u0, u1, room)
static func _along(w: Object, mks: Dictionary, ax: bool, fv: float, s: float, a: float, b: float, fn: Callable) -> void:
	if b - a < 0.05: return
	var cuts := [a]
	for k in ([14.0, 18.0, 20.0, float(w.dm.KX)] if ax else [float(w.dm.KY), float(w.dm.LY), float(w.dm.BY)]):
		if k > a + 0.02 and k < b - 0.02: cuts.append(k)
	cuts.append(b); cuts.sort()
	for i in cuts.size() - 1:
		var um := (float(cuts[i]) + float(cuts[i + 1])) * 0.5
		var q := Vector2(um, fv + s * 0.6) if ax else Vector2(fv + s * 0.6, um)
		if not w.inside(q.x, q.y): continue
		var r: int = w.room_at(q.x, q.y)
		fn.call(_rm(mks, r), cuts[i], cuts[i + 1], r)

# a strip standing proud of a wall face (baseboards, casings): u0..u1 along it, z0..z1, t out from the face
static func _strip(mk: Mk, m: String, ax: bool, fv: float, s: float, u0: float, u1: float, z0: float, z1: float, t: float, col: Color) -> void:
	var o := fv + s * t; var rr := minf(0.02, t * 0.45)
	if ax: mk.rbox(m, u0, minf(fv, o), z0, u1, maxf(fv, o), z1, rr, col, 1 | (4 if s > 0 else 8))
	else: mk.rbox(m, minf(fv, o), u0, z0, maxf(fv, o), u1, z1, rr, col, 1 | (16 if s > 0 else 32))

# crown moulding: a cove from the wall up onto the ceiling
static func _crown(mk: Mk, ax: bool, fv: float, s: float, u0: float, u1: float, CEIL: float, h: float, col: Color) -> void:
	var n := Vector3(0, s, -1) if ax else Vector3(s, 0, -1)
	var pts := []   # (the profile: a small step on the wall, a cove, a step on the ceiling)
	for k in 6:
		var t := k / 5.0; var ang := t * PI * 0.5
		pts.append(Vector2(0.02 + h * (1.0 - cos(ang)) * 0.85, CEIL - h + h * sin(ang) * 0.85 + 0.02))
	pts.push_front(Vector2(0.02, CEIL - h - 0.04)); pts.push_front(Vector2(0.0, CEIL - h - 0.04))
	pts.append(Vector2(h * 0.85 + 0.06, CEIL));
	for i in pts.size() - 1:
		var p0: Vector2 = pts[i]; var p1: Vector2 = pts[i + 1]
		var A := _wp(ax, fv + s * p0.x, u0, p0.y); var B := _wp(ax, fv + s * p0.x, u1, p0.y); var C := _wp(ax, fv + s * p1.x, u1, p1.y); var D := _wp(ax, fv + s * p1.x, u0, p1.y)
		mk.oquad("trim", A, B, C, D, col, n)

# ---------------------------------------------------------------- windows
static func windows(w: Object) -> Array:
	var mks := {}; var lv: int = w.lvl; var WT: float = w.dm.WT
	var fr := Color("#e9e3d2") if lv == 0 else (Color("#f4f2ec") if lv == 1 else Color("#2a2c30"))
	var tc := _trim_col(lv)
	var rng := RandomNumberGenerator.new(); rng.seed = 4242
	for wi in w.L.wins:
		var ax: bool = wi.x; var f: float = wi.f; var a: float = wi.a; var b: float = wi.b; var z0: float = wi.z0; var z1: float = wi.z1
		var inn := -float(wi.o); var r := int(wi.r); var mk := _rm(mks, r)
		var P := func(u: float, d: float, z: float) -> Vector3: return Vector3(u, f + inn * d, z) if ax else Vector3(f + inn * d, u, z)
		# the opening's lining (the wall's thickness), the stool and apron under it, casing round it
		_pb(mk, "trim", P, a, -WT - 0.01, z0, a + 0.05, WT + 0.01, z1, tc); _pb(mk, "trim", P, b - 0.05, -WT - 0.01, z0, b, WT + 0.01, z1, tc)
		_pb(mk, "trim", P, a, -WT - 0.01, z1 - 0.05, b, WT + 0.01, z1, tc)
		_pb(mk, "trim", P, a - 0.18, -WT - 0.05, z0 - 0.08, b + 0.18, WT + 0.28, z0 + 0.04, tc, 0.025)
		_pb(mk, "trim", P, a - 0.05, WT, z0 - 0.42, b + 0.05, WT + 0.05, z0 - 0.08, tc, 0.015)
		for side in [[a - 0.3, a], [b, b + 0.3]]: _pb(mk, "trim", P, side[0], WT, z0 + 0.04, side[1], WT + 0.06, z1 + 0.3, tc, 0.015)
		_pb(mk, "trim", P, a - 0.3, WT, z1, b + 0.3, WT + 0.07, z1 + 0.3, tc, 0.015)
		# the frame and sashes, in the middle of the wall; the glass
		var t := 0.11 if lv < 2 else 0.07
		_pb(mk, "plastic" if lv < 2 else "metal", P, a + 0.05, -0.07, z0 + 0.04, a + 0.05 + t, 0.07, z1 - 0.05, fr)
		_pb(mk, "plastic" if lv < 2 else "metal", P, b - 0.05 - t, -0.07, z0 + 0.04, b - 0.05, 0.07, z1 - 0.05, fr)
		_pb(mk, "plastic" if lv < 2 else "metal", P, a + 0.05, -0.07, z1 - 0.05 - t, b - 0.05, 0.07, z1 - 0.05, fr)
		_pb(mk, "plastic" if lv < 2 else "metal", P, a + 0.05, -0.07, z0 + 0.04, b - 0.05, 0.07, z0 + 0.04 + t, fr)
		var zm := (z0 + z1) * 0.5
		if lv < 2:
			_pb(mk, "plastic", P, a + 0.1, -0.02, zm - 0.06, b - 0.1, 0.09, zm + 0.06, fr)   # (the meeting rail: two sashes)
			_pb(mk, "plastic", P, (a + b) * 0.5 - 0.05, -0.05, z0 + 0.1, (a + b) * 0.5 + 0.05, 0.05, z1 - 0.1, fr)
			_pb(mk, "brass" if lv == 1 else "metal", P, (a + b) * 0.5 - 0.12, 0.09, zm + 0.06, (a + b) * 0.5 + 0.12, 0.13, zm + 0.1, Color("#b8a76a") if lv == 1 else Color("#9a9a96"))   # (the latch)
		else:
			_pb(mk, "metal", P, (a + b) * 0.5 - 0.035, -0.04, z0 + 0.1, (a + b) * 0.5 + 0.035, 0.04, z1 - 0.1, fr)
		var g0: Vector3 = P.call(a + 0.1, 0.0, z0 + 0.1); var g1: Vector3 = P.call(b - 0.1, 0.0, z0 + 0.1); var g2: Vector3 = P.call(b - 0.1, 0.0, z1 - 0.1); var g3: Vector3 = P.call(a + 0.1, 0.0, z1 - 0.1)
		mk.oquad("glass", g0, g1, g2, g3, Color(1, 1, 1), Vector3(0, inn, 0) if ax else Vector3(inn, 0, 0))
		# the sun coming in by it (a soft column of light, where it faces the sun)
		var sd := Vector3(0.42, 0.86, -0.36).normalized(); var inv := Vector3(0, inn, 0) if ax else Vector3(inn, 0, 0)
		if sd.dot(inv) > 0.25:
			var c0: Vector3 = P.call(a + 0.12, WT + 0.02, z0 + 0.06); var c1: Vector3 = P.call(b - 0.12, WT + 0.02, z0 + 0.06)
			var c2: Vector3 = P.call(b - 0.12, WT + 0.02, z1 - 0.06); var c3: Vector3 = P.call(a + 0.12, WT + 0.02, z1 - 0.06)
			var ln := 16.0 / maxf(0.5, sd.dot(inv)); var e := sd * ln
			var corners := [c0, c1, c2, c3]
			for i in 4:
				var p0: Vector3 = corners[i]; var p1: Vector3 = corners[(i + 1) % 4]
				mk.quv("shaft", p0, p1, p1 + e, p0 + e, Color(1, 1, 1), Vector2(0, 1), Vector2(1, 0))
		# what hangs in it
		if lv == 0: _blinds(mk, P, a, b, z0, z1, rng)
		else: _curtains(mk, P, a, b, z0, z1, lv, rng, inn, ax)
		if lv < 2 and z0 >= 2.9:   # (an old radiator under it)
			_radiator(mk, P, (a + b) * 0.5, minf(b - a - 1.0, 4.0), WT, lv)
	return _parts(mks, _no_ids, 1)

# a box in a window's own frame (P: along it, in from the wall's middle, up)
static func _pb(mk: Mk, m: String, P: Callable, u0: float, d0: float, za: float, u1: float, d1: float, zb: float, col: Color, rr := 0.0) -> void:
	var p0: Vector3 = P.call(u0, d0, za); var p1: Vector3 = P.call(u1, d1, zb)
	if rr > 0.0: mk.rbox(m, minf(p0.x, p1.x), minf(p0.y, p1.y), minf(p0.z, p1.z), maxf(p0.x, p1.x), maxf(p0.y, p1.y), maxf(p0.z, p1.z), rr, col, 0)
	else: mk.box(m, minf(p0.x, p1.x), minf(p0.y, p1.y), minf(p0.z, p1.z), maxf(p0.x, p1.x), maxf(p0.y, p1.y), maxf(p0.z, p1.z), col, 0)

static func _blinds(mk: Mk, P: Callable, a: float, b: float, z0: float, z1: float, rng: RandomNumberGenerator) -> void:
	var col := Color("#e6e1d3"); var d := 0.36
	_pb(mk, "plastic", P, a + 0.12, d - 0.06, z1 - 0.32, b - 0.12, d + 0.08, z1 - 0.12, col, 0.02)
	var low := z1 - 0.32 - (z1 - z0) * rng.randf_range(0.35, 0.6)
	var z := z1 - 0.42; var k := 0
	while z > low:
		var u0 := a + 0.14; var u1 := b - 0.14; var tilt := 0.03
		var dz0 := 0.0; var dz1 := 0.0
		if k == 7: dz1 = -0.35   # (one slat hanging off its cord)
		var p0: Vector3 = P.call(u0, d - 0.05, z + dz0 - tilt); var p1: Vector3 = P.call(u1, d - 0.05, z + dz1 - tilt)
		var p2: Vector3 = P.call(u1, d + 0.05, z + dz1 + tilt); var p3: Vector3 = P.call(u0, d + 0.05, z + dz0 + tilt)
		mk.oquad("plastic", p0, p1, p2, p3, col.darkened(rng.randf_range(0.0, 0.08)), Vector3(0, 0, 1))
		mk.oquad("plastic", p0, p3, p2, p1, col.darkened(0.25), Vector3(0, 0, -1))
		z -= 0.115; k += 1
	_pb(mk, "plastic", P, a + 0.12, d - 0.06, low - 0.06, b - 0.12, d + 0.06, low, col, 0.015)
	for u: float in [a + 0.6, b - 0.6]:   # (the cords)
		mk.tube("plastic", [P.call(u, d + 0.07, z1 - 0.12), P.call(u, d + 0.07, low - 0.6)], 0.008, Color("#ddd6c4"), 4)

static func _curtains(mk: Mk, P: Callable, a: float, b: float, z0: float, z1: float, lv: int, rng: RandomNumberGenerator, inn: float, ax: bool) -> void:
	var col := Color("#d9d1bf") if lv == 1 else Color("#5b6573")
	var rz := z1 + (0.45 if lv == 1 else 0.7); var d := 0.62
	var bot := z0 - 0.5 if lv == 1 else 0.05
	var r0: Vector3 = P.call(a - 0.9, d, rz); var r1: Vector3 = P.call(b + 0.9, d, rz)
	mk.tube("metal" if lv == 2 else "brass", [r0, r1], 0.035, Color("#26272a") if lv == 2 else Color("#b8a06a"), 8)
	for e: float in [a - 0.95, b + 0.95]: mk.ball("metal" if lv == 2 else "brass", P.call(e, d, rz), 0.07, 0.07, 0.07, Color("#26272a") if lv == 2 else Color("#b8a06a"), 8)
	for e: float in [a - 0.5, b + 0.5]: _pb(mk, "metal", P, e - 0.03, 0.26, rz - 0.04, e + 0.03, d, rz + 0.02, Color("#333"), 0.0)   # (brackets)
	var wd := 1.25 if lv == 1 else 1.55; var nf := 5 if lv == 1 else 6; var amp := 0.07 if lv == 1 else 0.1
	var nrm := Vector3(0, inn, 0) if ax else Vector3(inn, 0, 0)
	for side in [[a - 0.85, a - 0.85 + wd], [b + 0.85 - wd, b + 0.85]]:
		var p0: Vector3 = P.call(side[0], d - 0.06, 0.0); var p1: Vector3 = P.call(side[1], d - 0.06, 0.0)
		mk.pleats("cloth", p0, (p1 - p0).normalized(), p0.distance_to(p1), bot, rz - 0.05, nrm, amp, nf, col)

static func _radiator(mk: Mk, P: Callable, um: float, wd: float, WT: float, lv: int) -> void:
	var col := Color("#d8d0bb") if lv == 0 else Color("#ecebe6")
	var n := int(wd / 0.22)
	for i in n:
		var u := um - wd * 0.5 + (i + 0.5) * wd / n
		_pb(mk, "gloss", P, u - 0.075, WT + 0.12, 0.3, u + 0.075, WT + 0.62, 2.2, col, 0.06)
	_pb(mk, "gloss", P, um - wd * 0.5, WT + 0.2, 0.45, um + wd * 0.5, WT + 0.54, 0.62, col.darkened(0.1), 0.0)
	for e: float in [um - wd * 0.5 + 0.1, um + wd * 0.5 - 0.1]: _pb(mk, "metal", P, e - 0.04, WT + 0.3, 0.0, e + 0.04, WT + 0.44, 0.3, Color("#77736a"), 0.0)

# ---------------------------------------------------------------- the city out past the windows
static func sky(w: Object) -> Array:
	var mk := Mk.new(); var cx: float = w.dm.AX * 0.5; var cy: float = w.dm.AY * 0.5
	var lift: float = [0.0, -22.0, -48.0][w.lvl]   # (the higher the apartment, the more of the sky you see)
	var R := 120.0; var zb := -80.0 + lift; var zt := 110.0 + lift; var n := 48; var rep := 1.0   # (assets/apt/skyline.png: 190 ft tall, once round)
	for i in n:
		var t0 := i * TAU / n; var t1 := (i + 1) * TAU / n
		var c0 := Vector3(cx + cos(t0) * R, cy + sin(t0) * R, 0); var c1 := Vector3(cx + cos(t1) * R, cy + sin(t1) * R, 0)
		mk.quv("sky", c1 + Vector3(0, 0, zb), c0 + Vector3(0, 0, zb), c0 + Vector3(0, 0, zt), c1 + Vector3(0, 0, zt), Color(1, 1, 1), Vector2(-t1 / TAU * rep, 0.0), Vector2(-t0 / TAU * rep, 1.0))
	return [{"mk": mk, "room": -1, "shadow": 0}]

# ---------------------------------------------------------------- marks: holes, cracks, scuffs, water stains
static func marks(w: Object) -> Array:
	var mks := {}; var rng := RandomNumberGenerator.new(); rng.seed = 777
	for h in w.L.holes:
		var p := Vector3(h.p[0], h.p[1], h.p[2]); var n := Vector3(h.n[0], h.n[1], h.n[2]); var mk := _rm(mks, int(h.room))
		p -= n * 0.02   # (the wall's face itself)
		mk.decal("d_crack", p + Vector3(0, 0, 0.05), n, 1.25, 1.25, Color(1, 1, 1), rng.randf_range(-PI, PI))
		mk.decal("d_hole", p, n, 0.62, 0.55, Color(1, 1, 1), rng.randf_range(-0.6, 0.6))
	# scuffs low on the south wall, a water stain under a window or two (only where it isn't fixed)
	for i in 10:
		var x := rng.randf_range(1.5, float(w.dm.KX) - 1.5); var z := rng.randf_range(0.6, 2.6)
		if x > 1.8 and x < 5.4: continue
		var r: int = w.room_at(x, 1.0)
		if r > 3 or w.L.fixed[r]: continue
		_rm(mks, r).decal("d_scuff", Vector3(x, float(w.dm.WT) + 0.002, z), Vector3(0, 1, 0), rng.randf_range(0.4, 0.8), rng.randf_range(0.15, 0.3), Color(1, 1, 1), rng.randf_range(-0.2, 0.2))
	for wi in w.L.wins:
		var r := int(wi.r)
		if r > 3 or w.L.fixed[r] or rng.randf() < 0.4: continue
		var u: float = rng.randf_range(float(wi.a) + 0.5, float(wi.b) - 0.5); var inn := -float(wi.o)
		var p := Vector3(u, float(wi.f) + inn * (float(w.dm.WT) + 0.002), float(wi.z0) - 1.3) if wi.x else Vector3(float(wi.f) + inn * (float(w.dm.WT) + 0.002), u, float(wi.z0) - 1.3)
		_rm(mks, r).decal("d_stain", p, Vector3(0, inn, 0) if wi.x else Vector3(inn, 0, 0), 0.7, 1.1, Color(1, 1, 1), rng.randf_range(-0.2, 0.2))
	var ns: int = [7, 3, 0][w.lvl]
	for i in ns:
		var x := rng.randf_range(2.0, float(w.dm.KX) - 2.0); var y := rng.randf_range(2.0, float(w.dm.AY) - 2.0)
		var r: int = w.room_at(x, y); var s := rng.randf_range(0.7, 1.6)
		_rm(mks, r).decal("d_stain", Vector3(x, y, float(w.dm.CEIL) - 0.003), Vector3(0, 0, -1), s, s * rng.randf_range(0.7, 1.1), Color(1, 1, 1), rng.randf_range(-PI, PI))
	return _parts(mks, _no_ids, 0)

# ---------------------------------------------------------------- the ceiling lights: bare bulbs, glass domes, drum pendants
static func fixtures(w: Object) -> Array:
	var mks := {}; var lv: int = w.lvl; var CEIL: float = w.dm.CEIL
	for b in w.L.bulbs:
		var x: float = b[0]; var y: float = b[1]; var z: float = b[2]; var g := int(b[4]); var mk := _rm(mks, w.room_at(x, y))
		var bm := "bulb%d" % g
		if lv == 0:
			mk.cyl("plastic", x, y, CEIL - 0.06, CEIL, 0.24, 0.22, Color("#e8e2d2"), 14, 1)
			mk.cyl("plastic", x, y, z + 0.28, CEIL - 0.06, 0.018, 0.018, Color("#2b2b2b"), 6, 0)
			mk.lathe("plastic", x, y, PackedVector2Array([Vector2(0.05, z + 0.12), Vector2(0.075, z + 0.14), Vector2(0.075, z + 0.27), Vector2(0.04, z + 0.3)]), Color("#3a3833"), 10, 0)
			mk.lathe(bm, x, y, PackedVector2Array([Vector2(0.0, z - 0.2), Vector2(0.08, z - 0.18), Vector2(0.135, z - 0.1), Vector2(0.14, z - 0.02), Vector2(0.1, z + 0.07), Vector2(0.055, z + 0.12)]), Color(1.0, 0.93, 0.78), 12, 0)
			mk.tube("brass", [Vector3(x + 0.07, y, z + 0.2), Vector3(x + 0.07, y, z - 0.6)], 0.006, Color("#b49c64"), 4)
			mk.ball("brass", Vector3(x + 0.07, y, z - 0.62), 0.02, 0.02, 0.03, Color("#b49c64"), 6)
		elif lv == 1:
			mk.cyl("brass", x, y, CEIL - 0.08, CEIL, 0.5, 0.48, Color("#c3ab72"), 20, 1)
			mk.lathe(bm, x, y, PackedVector2Array([Vector2(0.0, CEIL - 0.55), Vector2(0.18, CEIL - 0.53), Vector2(0.33, CEIL - 0.45), Vector2(0.43, CEIL - 0.3), Vector2(0.46, CEIL - 0.08)]), Color(1.0, 0.95, 0.86), 20, 0)
			mk.cyl("brass", x, y, CEIL - 0.6, CEIL - 0.54, 0.035, 0.035, Color("#c3ab72"), 8, 1)
		else:
			mk.cyl("metal", x, y, CEIL - 0.05, CEIL, 0.22, 0.22, Color("#1c1c1e"), 16, 1)
			mk.cyl("metal", x, y, z - 0.1, CEIL - 0.05, 0.015, 0.015, Color("#1c1c1e"), 6, 0)
			mk.lathe("cloth", x, y, PackedVector2Array([Vector2(0.72, z - 0.75), Vector2(0.72, z - 0.1), Vector2(0.06, z - 0.1)]), Color("#2b2d31"), 28, 0)
			mk.lathe("cloth", x, y, PackedVector2Array([Vector2(0.06, z - 0.12), Vector2(0.7, z - 0.12), Vector2(0.7, z - 0.74)]), Color("#e8e2d6"), 28, 0)
			mk.cyl(bm, x, y, z - 0.6, z - 0.58, 0.69, 0.69, Color(1.0, 0.95, 0.88), 28, 1)
	return _parts(mks, _no_ids, 0)

# ---------------------------------------------------------------- the light switches (the toggles move: apt_world)
static func switches(w: Object) -> Array:
	var out := []; var lv: int = w.lvl
	var pc := Color("#efeadf") if lv == 0 else (Color("#f6f5f1") if lv == 1 else Color("#2a2b2e"))
	for s in w.L.switches:
		var p := Vector3(s.p[0], s.p[1], s.p[2]); var n := Vector3(s.n[0], s.n[1], s.n[2]); var g := int(s.g)
		var q := p + n * 0.6; var r: int = w.room_at(q.x, q.y)
		var mk := Mk.new(); mk.floor_ao = 1.0
		var u := Vector3(0, 1, 0) if absf(n.x) > 0.5 else Vector3(1, 0, 0)
		var c := p + n * 0.03; var e := u * 0.15 + Vector3(0, 0, 0.23) + n * 0.03
		var lo := c - e; var hi := c + e
		mk.rbox("plastic" if lv < 2 else "matte", minf(lo.x, hi.x), minf(lo.y, hi.y), minf(lo.z, hi.z), maxf(lo.x, hi.x), maxf(lo.y, hi.y), maxf(lo.z, hi.z), 0.02, pc, 0)
		out.append({"mk": mk, "room": r, "shadow": 0, "ids": [50 + g]})
		# the toggle: its own node, moved up (on) and down (off)
		var tn := Node3D.new(); var tk := Mk.new(); tk.floor_ao = 1.0
		var te := u * 0.035 + Vector3(0, 0, 0.065) + n * 0.035
		tk.rbox("plastic" if lv < 2 else "matte", minf(-te.x, te.x), minf(-te.y, te.y), -te.z, maxf(-te.x, te.x), maxf(-te.y, te.y), te.z, 0.02, pc.lightened(0.05) if lv < 2 else Color("#3a3b3f"), 0)
		var base := G(c + n * 0.05)
		w.add_toggle(tn, g, base)
		out.append({"mk": tk, "room": r, "shadow": 0, "ids": [50 + g], "node": tn})
	return out
static func G(p: Vector3) -> Vector3: return Vector3(p.x, p.z, -p.y)

# ---------------------------------------------------------------- the hall doors (bedroom, office, bathroom): built shut, at the hinge
static func hdoors(w: Object) -> Array:
	var out := []; var ds: Array = w.L.doorSize; var DW: float = ds[0]; var DH: float = ds[1]; var DT: float = ds[2]; var lv: int = w.lvl
	var col := Color("#e8e1d1") if lv == 0 else (Color("#f3f1ea") if lv == 1 else Color("#3b3430"))
	var hw := Color("#b8b8b2") if lv == 0 else (Color("#c2a564") if lv == 1 else Color("#1d1d1f"))
	var rooms := [[0, 2], [0, 3], [0, 4]]
	for i in (w.L.doors as Array).size():
		var dd: Array = w.L.doors[i]
		var node := Node3D.new(); node.position = G(Vector3(dd[0], dd[1], 0))
		w.add_door(node, atan2(float(dd[4]), float(dd[3])), -float(dd[2]))
		var mk := Mk.new()
		mk.rbox("gloss" if lv < 2 else "wood_l", 0.02, -DT * 0.5, 0.0, DW, DT * 0.5, DH, 0.025, col, 0)
		for s: float in [-1.0, 1.0]:   # (two recessed panels each side: a shaker door)
			for pz in [[0.55, 3.0], [3.55, DH - 0.5]]:
				var y0: float = s * DT * 0.5; var y1: float = y0 + s * 0.012
				mk.box("gloss" if lv < 2 else "wood_l", 0.38, minf(y0, y1), pz[0], DW - 0.36, maxf(y0, y1), pz[0] + 0.05, col.darkened(0.05), 0)
				mk.box("gloss" if lv < 2 else "wood_l", 0.38, minf(y0, y1), pz[1] - 0.05, DW - 0.36, maxf(y0, y1), pz[1], col.darkened(0.05), 0)
				mk.box("gloss" if lv < 2 else "wood_l", 0.38, minf(y0, y1), pz[0], 0.43, maxf(y0, y1), pz[1], col.darkened(0.05), 0)
				mk.box("gloss" if lv < 2 else "wood_l", DW - 0.41, minf(y0, y1), pz[0], DW - 0.36, maxf(y0, y1), pz[1], col.darkened(0.05), 0)
			# the knob (a lever up top)
			var ky := s * (DT * 0.5)
			mk.M = Transform3D(Basis(Vector3(1, 0, 0), -s * PI * 0.5), Vector3(DW - 0.42, ky, 3.3))
			if lv < 2: mk.lathe("chrome" if lv == 0 else "brass", 0, 0, PackedVector2Array([Vector2(0.11, 0.0), Vector2(0.11, 0.03), Vector2(0.03, 0.05), Vector2(0.03, 0.12), Vector2(0.09, 0.15), Vector2(0.1, 0.2), Vector2(0.07, 0.24), Vector2(0.0, 0.25)]), hw, 14, 0)
			else: mk.lathe("matte", 0, 0, PackedVector2Array([Vector2(0.1, 0.0), Vector2(0.1, 0.03), Vector2(0.03, 0.04), Vector2(0.03, 0.16), Vector2(0.0, 0.16)]), hw, 14, 0)
			mk.M = Transform3D.IDENTITY
			if lv == 2: mk.rbox("matte", DW - 0.45, minf(ky, ky + s * 0.16), 3.27, DW - 0.02, maxf(ky + s * 0.13, ky + s * 0.17), 3.33, 0.02, hw, 0)
		for hz: float in [0.7, 3.4, DH - 0.8]: mk.box("brass" if lv == 1 else "metal", 0.0, -DT * 0.5 - 0.005, hz, 0.06, DT * 0.5 + 0.005, hz + 0.32, hw)
		var rr: Array = rooms[mini(i, 2)]
		out.append({"mk": mk, "rooms": rr, "room": rr[1], "shadow": 1, "ids": [12 + i], "node": node})
	return out

# ---------------------------------------------------------------- the front door, and your jersey hanging on it
static func front_door(w: Object) -> Array:
	var mk := Mk.new(); var lv: int = w.lvl
	var col := Color("#6b4a33") if lv == 0 else (Color("#f1eee6") if lv == 1 else Color("#3e2c21"))
	var m := "wood" if lv != 1 else "gloss"
	var hw := Color("#b9a35a") if lv < 2 else Color("#1c1c1e"); var hm := "brass" if lv < 2 else "matte"
	mk.rbox(m, 2.05, -0.12, 0.0, 4.95, 0.12, 7.15, 0.03, col, 0)
	# six raised panels on the inside
	for pr in [[0.55, 2.55], [2.9, 5.25], [5.6, 6.75]]:
		for px in [[2.38, 3.4], [3.6, 4.62]]:
			mk.rbox(m, px[0], 0.11, pr[0], px[1], 0.155, pr[1], 0.04, col.lightened(0.03), 1)
	# the lever, the deadbolt, the peephole, the hinges; a chain in the starter
	mk.M = Transform3D(Basis(Vector3(1, 0, 0), -PI * 0.5), Vector3(4.55, 0.12, 3.35))
	mk.lathe(hm, 0, 0, PackedVector2Array([Vector2(0.12, 0.0), Vector2(0.12, 0.03), Vector2(0.04, 0.05), Vector2(0.04, 0.17)]), hw, 14, 0)
	mk.M = Transform3D.IDENTITY
	mk.rbox(hm, 4.1, 0.25, 3.31, 4.6, 0.31, 3.39, 0.03, hw, 0)
	mk.M = Transform3D(Basis(Vector3(1, 0, 0), -PI * 0.5), Vector3(4.55, 0.12, 4.15))
	mk.lathe(hm, 0, 0, PackedVector2Array([Vector2(0.11, 0.0), Vector2(0.11, 0.05), Vector2(0.0, 0.06)]), hw, 14, 0)
	mk.M = Transform3D.IDENTITY
	mk.box(hm, 4.53, 0.17, 4.07, 4.57, 0.24, 4.23, hw)
	mk.M = Transform3D(Basis(Vector3(1, 0, 0), -PI * 0.5), Vector3(3.5, 0.12, 5.25))
	mk.lathe(hm, 0, 0, PackedVector2Array([Vector2(0.045, 0.0), Vector2(0.045, 0.03), Vector2(0.025, 0.035)]), hw, 10, 2)
	mk.M = Transform3D.IDENTITY
	for hz: float in [0.8, 3.5, 6.2]: mk.box(hm, 2.04, 0.08, hz, 2.12, 0.14, hz + 0.35, hw)
	if lv == 0:
		mk.box("metal", 4.1, 0.12, 4.6, 4.45, 0.15, 4.72, Color("#a8a8a4"))
		var pts := []
		for k in 9:
			var t := k / 8.0; pts.append(Vector3(4.2 + t * 0.45, 0.16, 4.66 - sin(t * PI) * 0.35))
		mk.tube("metal", pts, 0.012, Color("#a8a8a4"), 4)
	# the jersey on its hanger: your team's colours, its crest on the chest
	var t: Dictionary = w.L.get("team", {})
	if not t.is_empty():
		var pc: Color = w.team("c0", "#2f5a9a"); var sc: Color = w.team("c1", "#e5e7eb")
		var y := 0.2
		mk.tube("metal", [Vector3(2.9, y, 5.55), Vector3(3.5, y, 5.92), Vector3(4.1, y, 5.55)], 0.012, Color("#9a9a9a"), 4)
		mk.tube("metal", [Vector3(3.5, y, 5.92), Vector3(3.5, y, 6.08), Vector3(3.5, 0.13, 6.12)], 0.012, Color("#9a9a9a"), 4)
		mk.box("metal", 3.42, 0.12, 5.98, 3.58, 0.17, 6.2, Color("#8a8a86"))
		_jersey(mk, y, pc, sc)
		mk.patch("crest", Vector3(3.5, y + 0.075, 4.55), Vector3(-0.44, 0, 0), Vector3(0, 0, 0.44), Color(1, 1, 1))
	# the doormat (inside)
	mk.rbox("carpet", 2.3, 0.6, 0.0, 4.7, 2.0, 0.05, 0.03, Color("#5a4a3c"), 1)
	return [{"mk": mk, "room": 0, "shadow": 1, "ids": [10]}]

# the jersey: a body, two sleeves out to the sides, stripes at the hem and on the sleeves, the collar - a little
# rounded (it hangs on a hanger), facing +y off the door
static func _jo(y: float, x: float, z: float, k: float) -> Vector3:
	var b := 0.06 * (1.0 - pow((x - 3.5) / 1.4, 2.0)) * (1.0 - pow((z - 4.4) / 1.6, 2.0))
	return Vector3(x, y + maxf(b, 0.0) + k, z)
static func _jgrid(mk: Mk, y: float, x0: float, z0: float, x1: float, z1: float, col: Color, k: float, nx: int, nz: int) -> void:
	for i in nx:
		for j in nz:
			var xa := lerpf(x0, x1, float(i) / nx); var xb := lerpf(x0, x1, float(i + 1) / nx); var za := lerpf(z0, z1, float(j) / nz); var zb := lerpf(z0, z1, float(j + 1) / nz)
			mk.oquad("cloth", _jo(y, xa, za, k), _jo(y, xb, za, k), _jo(y, xb, zb, k), _jo(y, xa, zb, k), col, Vector3(0, 1, 0))
static func _jersey(mk: Mk, y: float, pc: Color, sc: Color) -> void:
	_jgrid(mk, y, 2.8, 3.1, 4.2, 5.75, pc, 0.0, 6, 6)
	_jgrid(mk, y, 2.8, 3.42, 4.2, 3.62, sc, 0.006, 6, 1); _jgrid(mk, y, 2.8, 3.72, 4.2, 3.82, sc, 0.006, 6, 1)
	for s: float in [-1.0, 1.0]:   # (the sleeves: down and out from the shoulders)
		var sx := 3.5 + s * 0.7; var ex := 3.5 + s * 1.35
		var A := _jo(y, sx, 4.95, 0.0); var B := _jo(y, ex - s * 0.1, 4.55, 0.0); var C := _jo(y, ex, 5.35, 0.0); var D := _jo(y, sx, 5.75, 0.0)
		mk.oquad("cloth", A, B, C, D, pc, Vector3(0, 1, 0))
		var o := Vector3(0, 0.006, 0)
		mk.oquad("cloth", A.lerp(B, 0.62) + o, A.lerp(B, 0.75) + o, D.lerp(C, 0.75) + o, D.lerp(C, 0.62) + o, sc, Vector3(0, 1, 0))
	mk.oquad("cloth", _jo(y, 3.22, 5.76, 0.008), _jo(y, 3.78, 5.76, 0.008), _jo(y, 3.62, 5.45, 0.008), _jo(y, 3.38, 5.45, 0.008), pc.darkened(0.45), Vector3(0, 1, 0))
