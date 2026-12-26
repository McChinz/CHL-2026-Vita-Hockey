# The apartment's furniture (apt_world.gd): every piece you can buy in each of its versions, and everything else
# that stands in the rooms - the living room (here), the kitchen, bathroom and man cave (furn2.gd). Each piece sits
# exactly where apt.cpp puts it (what you walk into, what you look at to buy it) and is built again only when it
# changes: a piece's signature is what it's made from (its version, its colour, the apartment).
extends RefCounted

const Mk := preload("res://scripts/apt/mk.gd")
const F2 := preload("res://scripts/apt/furn2.gd")
const SLOT := 100
const HS_COUCH := 0
const HS_TV := 1
const HS_ENT := 2
const HS_RECL := 3
const HS_ISLE := 4
const HS_BED := 17
const HS_BAR := 18
const HS_GAME := 19
const HS_CAVE := 20
const HS_CONSOLE := 23
const HS_TABLE := 24
const APT_DOOR := 10
const APT_SHELF := 11
const APT_JUNK := 20
const APT_COUNTER := 40
const APT_PC := 41
const APT_RADIO := 42
const APT_CONSOLE := 43

static func part(mk: Mk, room: int, ids: Array = [], shadow := 1) -> Dictionary: return {"mk": mk, "room": room, "ids": ids, "shadow": shadow}
# a light of the piece's own (a lamp, the TV's glow): game position, colour, brightness, reach, the rooms it lights, its switch (-1 none)
static func omni(p: Vector3, col: Color, e: float, rng: float, rooms: Array, g := -1) -> Dictionary: return {"omni": [p, col, e, rng, rooms, g]}

static func pieces(w: Object, want: Dictionary) -> void:
	var b := JSON.stringify([w.lvl, w.dm])
	var L: Dictionary = w.L
	var S := func(a: Array) -> String: return b + JSON.stringify(a)
	want["couch"] = [S.call([L.sel[HS_COUCH], L.col[HS_COUCH]]), func() -> Array: return couch(w)]
	want["table"] = [S.call([L.sel[HS_TABLE], L.col[HS_TABLE]]), func() -> Array: return table(w)]
	want["ent"] = [S.call([L.sel[HS_ENT], L.col[HS_ENT]]), func() -> Array: return ent(w)]
	want["tv"] = [S.call([L.sel[HS_TV], L.col[HS_TV]]), func() -> Array: return tv(w)]
	want["console"] = [S.call([L.sel[HS_CONSOLE]]), func() -> Array: return console(w)]
	want["recl"] = [S.call([L.sel[HS_RECL], L.col[HS_RECL]]), func() -> Array: return recliner(w)]
	want["radio"] = [S.call([]), func() -> Array: return radio(w)]
	want["shelf"] = [S.call([L.titles, L.calder]), func() -> Array: return shelf(w)]
	want["rug"] = [S.call([]), func() -> Array: return rug(w)]
	want["laundry"] = [S.call([w.junk(8)]), func() -> Array: return laundry(w)]
	want["trash"] = [S.call([w.junk(2)]), func() -> Array: return trash(w)]
	want["boxes"] = [S.call([w.junk(1), w.junk(4)]), func() -> Array: return boxes(w)]
	want["bed"] = [S.call([L.sel[HS_BED], L.col[HS_BED]]), func() -> Array: return bed(w)]
	want["bedroom"] = [S.call([L.team]), func() -> Array: return bedroom(w)]
	want["office"] = [S.call([]), func() -> Array: return office(w)]
	want["decor"] = [S.call([L.team]), func() -> Array: return decor(w)]
	F2.pieces(w, want, S)

# the home stores' look (apt_world.preview): the parts for one slot (or a counter appliance), and which way it faces
static func preview_parts(w: Object, slot: int, opt: int, ctr: bool) -> Array:
	if ctr:
		var mk := Mk.new(); var cc: String = w.L.ctrCol[opt] if opt >= 0 and opt < (w.L.ctrCol as Array).size() else ""
		F2._appliance(mk, opt, 0.0, 0.0, 0.0, Color(cc) if cc != "" else Color.TRANSPARENT)
		return [[part(mk, -1)], Vector2(-1, -0.25)]
	match slot:
		HS_COUCH: return [couch(w), Vector2(-1, 0.15)]
		HS_TV: return [tv(w), Vector2(1, 0.1)]
		HS_ENT: return [ent(w), Vector2(1, 0.1)]
		HS_RECL: return [recliner(w), Vector2(-1, 0.2)]
		HS_ISLE: return [F2.island(w), Vector2(0.25, 1)]
		HS_BED: return [bed(w), Vector2(0.25, -1)]
		HS_BAR: return [F2.bar(w), Vector2(-1, -0.2)]
		HS_GAME: return [F2.game_table(w), Vector2(-1, -0.4)]
		HS_CAVE: return [F2.cave_seats(w), Vector2(0.45, 1)]
		HS_CONSOLE: return [console(w), Vector2(1, 0.3)]
		HS_TABLE: return [table(w), Vector2(-0.6, -1)]
	if slot >= 5 and slot <= 8: return [_floor_sample(w, slot - 5, opt), Vector2(0.4, -1)]
	if (slot >= 9 and slot <= 12) or slot == 21 or slot == 22: return [_paint_sample(w, slot, opt), Vector2(0.7, -1)]
	if slot >= 13 and slot <= 16: return [_wall_sample(w, slot - 13, opt), Vector2(0.4, -1)]
	return [[], Vector2(-1, 0)]

static func _floor_sample(w: Object, room: int, opt: int) -> Array:
	var mk := Mk.new(); var c: String = w.L.col[5 + room]
	var m := (("lino" if room == 1 else "carpet") if opt == 0 else (["", "vinyl", "oak", "marble"][opt] as String))
	var dflt := {"carpet": "#7b7060", "lino": "#ffffff", "vinyl": "#b9aa90", "oak": "#9b6b40", "marble": "#ebe8e1"}
	mk.rbox(m, 0, 0, 0, 6, 6, 0.12, 0.03, Color(c) if c != "" else Color(dflt[m]), 1)
	return [part(mk, -1)]

static func _paint_sample(w: Object, slot: int, opt: int) -> Array:
	var c: String = w.L.col[slot]; var col: Color
	if c != "": col = Color(c)
	elif slot == 21: col = Color("#ecebe6") if opt > 0 else Color(["#c9c7b2", "#dfe6e4", "#e9e4da"][w.lvl])
	elif slot == 22: col = Color("#45484d") if opt > 0 else Color("#34373d")
	else: col = Color(["", "#e9e5db", "#a3b79e", "#3a4966"][opt]) if opt > 0 else Color(["#a29a86", "#b2a98d", "#8e8e99", "#9b9a88"][slot - 9])
	var mk := Mk.new(); mk.floor_ao = 1.0
	mk.quad("wall", Vector3(0, 5.6, 0), Vector3(6, 5.6, 0), Vector3(6, 5.6, 5.5), Vector3(0, 5.6, 5.5), col)
	mk.quad("wall", Vector3(0.25, 0, 0), Vector3(0.25, 5.6, 0), Vector3(0.25, 5.6, 5.5), Vector3(0.25, 0, 5.5), col.darkened(0.06))
	mk.rbox("trim", 0.25, 5.53, 0, 6, 5.6, 0.45, 0.02, Color("#ecebe6"), 1); mk.rbox("trim", 0.25, 0, 0, 0.32, 5.6, 0.45, 0.02, Color("#ecebe6"), 1)
	mk.rbox("oak", 0.25, 0, -0.1, 6, 5.6, 0.0, 0.02, Color("#9b6b40"), 1)
	return [part(mk, -1)]

static func _wall_sample(w: Object, room: int, opt: int) -> Array:
	var mk := Mk.new(); mk.floor_ao = 1.0; var col := Color(w.L.paint[room])
	mk.quad("wall", Vector3(0, 0.3, 0), Vector3(6, 0.3, 0), Vector3(6, 0.3, 5.5), Vector3(0, 0.3, 5.5), col)
	mk.box("wall", 0, 0.3, 0, 6, 0.55, 5.5, col.darkened(0.2), 1 | 4)
	mk.rbox("trim", 0, 0.24, 0, 6, 0.3, 0.45, 0.02, Color("#ecebe6"), 1)
	if opt == 0:
		mk.decal("d_crack", Vector3(2.4, 0.3, 3.0), Vector3(0, -1, 0), 1.25, 1.25, Color(1, 1, 1), 0.6)
		mk.decal("d_hole", Vector3(2.4, 0.3, 2.95), Vector3(0, -1, 0), 0.62, 0.55, Color(1, 1, 1), 0.2)
		mk.decal("d_hole", Vector3(4.6, 0.3, 1.4), Vector3(0, -1, 0), 0.45, 0.4, Color(1, 1, 1), -0.4)
	return [part(mk, -1)]

# what stands on the floor (apt_world's soft shadows): [x0, y0, x1, y1, how dark under it]
static func footprints(w: Object) -> Array:
	var o := []; var d: Dictionary = w.dm; var lv: int = w.lvl; var DY: float = d.DY
	var cv: int = w.sel(HS_COUCH)
	o.append([[10.4, 3.6, 13.3, 10.4], [10.5, 3.4, 13.2, 10.6], [10.6, 2.5, 13.4, 11.0], [10.2, 2.2, 13.6, 11.8]][cv])
	if cv == 2: o.append([8.0, 9.0, 10.6, 11.0])
	o.append([6.7, 5.7, 8.7, 8.3, 0.55])
	var ev: int = w.sel(HS_ENT)
	if ev < 3: o.append([[0.25, 5.0, 1.6, 9.0], [0.25, 4.5, 1.8, 9.5], [0.25, 3.8, 1.9, 10.2]][ev])
	if lv >= 1 and w.sel(HS_RECL) > 0: o.append([10.8 - (1.3 if w.sel(HS_RECL) == 3 else 0.0), 12.9, 13.6, 16.2])
	o.append([0.4, 1.0, 1.5, 2.2])
	if w.junk(2): o.append([16.4, 0.5, 17.9, 2.9, 0.35])
	if w.junk(1): o.append([14.5, float(d.LY) - 2.5, 16.3, float(d.LY) - 0.6])
	if w.junk(4): o.append([22.0, 24.0 + DY, 24.2, 25.7 + DY])
	var bv: int = w.sel(HS_BED); var by0 := 19.0 + DY; var by1: float = float(d.AY) - float(d.WT) - 0.05
	if bv == 0: o.append([1.0, by0, 6.5, by0 + 6.7])
	else: o.append([0.3 if bv == 3 else 0.8, by0 - 0.2, 7.1 if bv == 3 else 6.7, by1])
	o.append([9.5, 24.4 + DY, 13.5, 25.75 + DY]); o.append([7.3, 24.4 + DY, 8.4, 25.6 + DY])
	o.append([float(d.OX), float(d.OY), float(d.OX) + 5.0, float(d.OY) + 2.2, 0.6]); o.append([22.0, float(d.KY) + 0.25, 26.0, float(d.KY) + 1.15])
	o.append_array(F2.footprints(w))
	return o

# ---------------------------------------------------------------- shared bits
# turned about a point: the shapes made inside fn lean (radians about y, about x) round pivot p
static func lean(mk: Mk, p: Vector3, ay: float, ax: float, fn: Callable) -> void:
	var keep := mk.M
	mk.M = keep * Transform3D(Basis(), p) * Transform3D(Basis(Vector3(0, 1, 0), ay) * Basis(Vector3(1, 0, 0), ax), Vector3.ZERO) * Transform3D(Basis(), -p)
	fn.call(); mk.M = keep

static func leg(mk: Mk, m: String, x: float, y: float, z0: float, z1: float, r0: float, r1: float, col: Color) -> void:
	mk.cyl(m, x, y, z0, z1, r0, r1, col, 10, 1)

# a cushion: soft edges, a swell on top, a crease round its middle (slightly darker)
static func cushion(mk: Mk, m: String, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float, col: Color, r := 0.14, puff := 0.05) -> void:
	mk.rbox(m, x0, y0, z0, x1, y1, z1, r, col, 1, puff, 2)

# a throw pillow, standing: centre, half sizes, leaning back (radians, toward +x)
static func pillow(mk: Mk, m: String, c: Vector3, hx: float, hy: float, hz: float, col: Color, tilt := 0.25, yaw := 0.0) -> void:
	var keep := mk.M
	mk.M = keep * Transform3D(Basis(Vector3(0, 0, 1), yaw) * Basis(Vector3(0, 1, 0), tilt), c)
	mk.rbox(m, -hx, -hy, -hz, hx, hy, hz, minf(hx, minf(hy, hz)) * 0.9, col, 0, 0.0, 2)
	mk.M = keep

# ---------------------------------------------------------------- the couch (facing west, the TV)
static func couch(w: Object) -> Array:
	var mk := Mk.new(); var v: int = w.sel(HS_COUCH)
	if v == 0:   # a futon: a pine frame, a sagging mustard mattress folded up for the back
		var fr := Color("#6a5640"); var m: Color = w.K(HS_COUCH, "#a8914f")
		for x: float in [10.42, 13.08]:
			for y: float in [3.62, 10.18]: mk.rbox("wood", x, y, 0, x + 0.2, y + 0.2, 1.75 if x < 12 else 3.2, 0.02, fr, 1)
		for y: float in [3.62, 10.2]:
			mk.rbox("wood", 10.42, y, 0.5, 13.28, y + 0.18, 0.8, 0.02, fr, 0)
			mk.rbox("wood", 10.42, y - 0.02, 1.55, 13.2, y + 0.2, 1.72, 0.03, fr, 0)
		mk.rbox("wood", 10.42, 3.8, 0.55, 10.62, 10.2, 0.8, 0.02, fr, 0)
		for i in 7: mk.box("wood", 10.6, 3.85 + i * 0.9, 0.72, 13.0, 4.25 + i * 0.9, 0.8, fr.darkened(0.15), 0)
		cushion(mk, "fabric", 10.55, 3.82, 0.8, 12.95, 10.18, 1.42, m, 0.2, -0.08)
		lean(mk, Vector3(12.9, 7.0, 1.3), 0.2, 0.0, func() -> void: cushion(mk, "fabric", 12.6, 3.82, 1.25, 13.18, 10.18, 3.05, m, 0.2, 0.0))
		for i in 3:
			for j in 6: mk.decal("d_shadow", Vector3(11.0 + i * 0.75, 4.4 + j * 1.1, 1.42 - 0.08 * (1.0 - pow((i - 1) / 1.6, 2.0))), Vector3(0, 0, 1), 0.07, 0.07, Color(1, 1, 1, 0.55))
		mk.decal("d_stain", Vector3(11.2, 8.6, 1.39), Vector3(0, 0, 1), 0.45, 0.32, Color(0.6, 0.5, 0.3, 0.8), 0.4)
	elif v == 1:   # the thrift store sofa: rolled arms, three seat cushions, three back cushions, little wooden legs
		var c: Color = w.K(HS_COUCH, "#6b4a2f"); var lg := Color("#3a2618")
		for x: float in [10.65, 13.0]:
			for y: float in [3.55, 10.45]: leg(mk, "wood_l", x, y, 0, 0.38, 0.06, 0.08, lg)
		mk.rbox("fabric", 10.5, 3.9, 0.36, 13.2, 10.1, 1.32, 0.1, c, 1)
		for y in [[3.4, 3.95], [10.05, 10.6]]:
			mk.rbox("fabric", 10.55, y[0], 0.36, 13.2, y[1], 1.95, 0.12, c, 1)
			mk.rbox("fabric", 10.42, float(y[0]) - 0.06, 1.68, 13.2, float(y[1]) + 0.06, 2.28, 0.26, c, 0, 0.0, 2)
		mk.rbox("fabric", 12.42, 3.9, 1.3, 13.2, 10.1, 3.0, 0.22, c, 1, 0.0, 2)
		for i in 3:
			var cc := c.lightened(0.06 + 0.03 * (i - 1))
			cushion(mk, "fabric", 10.6, 4.0 + i * 2.05, 1.3, 12.5, 5.95 + i * 2.05, 1.86, cc, 0.15, 0.06)
			lean(mk, Vector3(12.4, 5.0 + i * 2.05, 1.85), 0.18, 0.0, func() -> void: cushion(mk, "fabric", 11.95, 4.02 + i * 2.05, 1.85, 12.5, 5.93 + i * 2.05, 2.98, cc, 0.2, 0.0))
	elif v == 2:   # the leather sectional: low, a chaise toward the TV, block feet
		var c: Color = w.K(HS_COUCH, "#2e2522"); var s := c.lightened(0.1); var ft := Color("#1a1a1c")
		for p in [[10.7, 2.6], [13.2, 2.6], [10.7, 10.8], [13.2, 10.8], [8.1, 9.1], [8.1, 10.8]]: mk.box("metal", p[0], p[1], 0, float(p[0]) + 0.16, float(p[1]) + 0.16, 0.3, ft)
		mk.rbox("leather", 10.6, 3.0, 0.28, 13.4, 11.0, 1.22, 0.07, c, 1)
		mk.rbox("leather", 8.0, 9.0, 0.28, 10.65, 11.0, 1.22, 0.07, c, 1)
		mk.rbox("leather", 10.6, 2.5, 0.28, 13.4, 3.02, 2.1, 0.1, c, 1, 0.0, 2)
		mk.rbox("leather", 12.72, 3.0, 1.2, 13.4, 10.45, 2.9, 0.1, c, 1, 0.0, 2)
		mk.rbox("leather", 8.0, 10.42, 1.2, 13.4, 11.0, 2.9, 0.1, c, 1, 0.0, 2)
		for i in 3: cushion(mk, "leather", 10.7, 3.08 + i * 2.0, 1.2, 12.72, 4.98 + i * 2.0, 1.74, s, 0.1, 0.04)
		cushion(mk, "leather", 10.7, 9.08, 1.2, 12.72, 10.42, 1.74, s, 0.1, 0.04)
		cushion(mk, "leather", 8.08, 9.08, 1.2, 10.62, 10.42, 1.74, s, 0.1, 0.04)
		for i in 4:
			var y0 := 3.1 + i * 1.83
			lean(mk, Vector3(12.7, y0, 1.72), 0.16, 0.0, func() -> void: cushion(mk, "leather", 12.12, y0, 1.72, 12.72, y0 + 1.78, 2.78, s, 0.18, 0.0))
		for i in 2:
			var x0 := 8.1 + i * 2.3
			lean(mk, Vector3(x0, 10.4, 1.72), 0.0, 0.16, func() -> void: cushion(mk, "leather", x0, 9.85, 1.72, x0 + 2.25, 10.42, 2.78, s, 0.18, 0.0))
	else:   # the designer modular: deep, pale boucle modules on a recessed plinth, bright pillows
		var c: Color = w.K(HS_COUCH, "#c9c8c4")
		mk.box("wood", 10.4, 2.4, 0, 13.45, 11.6, 0.2, Color("#3b2b22"))
		mk.rbox("boucle", 10.2, 2.6, 0.18, 13.6, 11.4, 1.18, 0.2, c, 1, 0.0, 2)
		for y in [[2.2, 2.62], [11.38, 11.8]]: mk.rbox("boucle", 10.2, y[0], 0.18, 13.6, y[1], 1.92, 0.2, c, 1, 0.0, 2)
		mk.rbox("boucle", 12.75, 2.62, 1.15, 13.6, 11.38, 2.62, 0.3, c, 1, 0.04, 2)
		for i in 3: cushion(mk, "boucle", 10.28, 2.66 + i * 2.9, 1.14, 12.85, 5.5 + i * 2.9, 1.62, c.lightened(0.04), 0.22, 0.06)
		var pc := ["#e0703a", "#2b6f8f", "#e9c14b", "#2b6f8f", "#e0703a"]
		for i in 5: pillow(mk, "fabric", Vector3(12.55, 3.75 + i * 1.65, 2.12), 0.18, 0.55, 0.5, Color(pc[i]), 0.32, 0.12 * (i - 2))
	return [part(mk, 0, [SLOT + HS_COUCH])]

# ---------------------------------------------------------------- the coffee table
static func table(w: Object) -> Array:
	var mk := Mk.new(); var v: int = w.sel(HS_TABLE)
	const x0 := 6.6; const y0 := 5.6; const x1 := 8.8; const y1 := 8.4
	if v == 0:   # particle board: ring stains, a chipped corner, one short leg
		var tb: Color = w.K(HS_TABLE, "#5c4a36")
		mk.rbox("wood", x0, y0, 1.25, x1, y1, 1.4, 0.015, tb, 0)
		mk.box("wood", x1 - 0.18, y1 - 0.16, 1.32, x1 + 0.002, y1 + 0.002, 1.401, tb.darkened(0.35), 1)
		for x: float in [6.7, 8.55]:
			for y: float in [5.7, 8.15]: mk.box("wood", x, y, 0.04 if x > 8 and y > 8 else 0.0, x + 0.15, y + 0.15, 1.25, tb.darkened(0.1))
		mk.box("wood", x0 + 0.1, y0 + 0.12, 1.05, x1 - 0.1, y0 + 0.16, 1.25, tb.darkened(0.15)); mk.box("wood", x0 + 0.1, y1 - 0.16, 1.05, x1 - 0.1, y1 - 0.12, 1.25, tb.darkened(0.15))
		mk.decal("d_stain", Vector3(7.9, 6.3, 1.4), Vector3(0, 0, 1), 0.3, 0.3, Color(0.3, 0.22, 0.15, 0.9), 0.3)
		mk.decal("d_stain", Vector3(7.25, 7.6, 1.4), Vector3(0, 0, 1), 0.24, 0.24, Color(0.3, 0.22, 0.15, 0.6), 1.3)
	elif v == 1:   # reclaimed barn planks with gaps, a chunky frame, square legs
		var wc: Color = w.K(HS_TABLE, "#8a6a48"); var dk := wc.darkened(0.2)
		for i in 3:
			mk.uvo = Vector2(i * 1.7, i * 0.6)
			mk.rbox("wood", x0 - 0.1, y0 + i * 0.95, 1.3, x1 + 0.1, y0 + i * 0.95 + 0.9, 1.52, 0.03, wc.lightened(0.06) if i == 1 else wc.darkened(0.03 * i), 0)
			for k: float in [x0 + 0.1, x1 - 0.1]: mk.cyl("metal", k, y0 + i * 0.95 + 0.45, 1.52, 1.525, 0.025, 0.025, Color("#2a2622"), 6)
		mk.uvo = Vector2.ZERO
		mk.box("wood", x0, y0 + 0.1, 1.1, x1, y1 - 0.1, 1.3, dk, 0)
		for x: float in [x0 + 0.05, x1 - 0.3]:
			for y: float in [y0 + 0.15, y1 - 0.4]: mk.rbox("wood", x, y, 0, x + 0.25, y + 0.25, 1.1, 0.02, dk, 1)
		mk.box("wood", x0 + 0.1, y0 + 0.3, 0.35, x1 - 0.1, y1 - 0.3, 0.42, dk, 0)
	elif v == 2:   # brushed steel, smoked glass, the playbook on the shelf below
		var st: Color = w.K(HS_TABLE, "#b9bcc0")
		for x: float in [x0, x1 - 0.08]:
			for y: float in [y0, y1 - 0.08]: mk.box("metal", x, y, 0, x + 0.08, y + 0.08, 1.3, st)
		for y: float in [y0, y1 - 0.08]: mk.box("metal", x0, y, 1.22, x1, y + 0.08, 1.3, st)
		for x: float in [x0, x1 - 0.08]: mk.box("metal", x, y0, 1.22, x + 0.08, y1, 1.3, st)
		for y: float in [y0, y1 - 0.08]: mk.box("metal", x0, y, 0.3, x1, y + 0.08, 0.35, st)
		mk.box("smoke", x0 + 0.04, y0 + 0.04, 0.35, x1 - 0.04, y1 - 0.04, 0.39, Color(1, 1, 1), 0)
		mk.box("smoke", x0 - 0.05, y0 - 0.05, 1.3, x1 + 0.05, y1 + 0.05, 1.36, Color(1, 1, 1), 0)
		mk.rbox("paper", 7.0, 6.0, 0.39, 7.9, 7.2, 0.47, 0.01, Color("#1f2a44"), 1)
		mk.box("paper", 7.02, 6.02, 0.47, 7.88, 7.18, 0.472, Color("#e9e4d6"), 1)
	else:   # the live-edge walnut slab: thick, its bark edge on, a blue resin river down it, black hairpin legs
		var wd: Color = w.K(HS_TABLE, "#5a3a24"); var bark := Color("#3a2a1e")
		const NS := 18
		for i in NS:
			var xa := x0 - 0.2 + i * (x1 - x0 + 0.4) / NS; var xb := xa + (x1 - x0 + 0.4) / NS + 0.002
			var wv := 0.06 * sin(i * 0.75) + 0.025 * sin(i * 1.9)
			var rc := 6.7 + 0.2 * sin(i * 0.45 + 0.6)
			mk.box("wood_l", xa, y0 - 0.05 + wv, 1.3, xb, rc, 1.62, wd, 1 | (16 if i > 0 else 0) | (32 if i < NS - 1 else 0))
			mk.box("wood_l", xa, rc + 0.42, 1.3, xb, y1 + 0.05 - wv * 0.7, 1.62, wd, 1 | (16 if i > 0 else 0) | (32 if i < NS - 1 else 0))
			mk.box("gloss", xa, rc, 1.3, xb, rc + 0.42, 1.615, Color("#2f8fb8"), 1 | (16 if i > 0 else 0) | (32 if i < NS - 1 else 0) | 4 | 8)
			mk.box("wood", xa, y0 - 0.1 + wv, 1.32, xb, y0 - 0.04 + wv, 1.6, bark, 1 | 2 | 8 | (16 if i > 0 else 0) | (32 if i < NS - 1 else 0))
			mk.box("wood", xa, y1 + 0.04 - wv * 0.7, 1.32, xb, y1 + 0.1 - wv * 0.7, 1.6, bark, 1 | 2 | 4 | (16 if i > 0 else 0) | (32 if i < NS - 1 else 0))
		for x: float in [x0 + 0.25, x1 - 0.25]:
			for y: float in [y0 + 0.3, y1 - 0.3]:
				var dx := 0.3 * (1.0 if x < 7.7 else -1.0)
				mk.tube("metal", [Vector3(x, y, 1.3), Vector3(x + dx * 0.15, y, 0.02), Vector3(x + dx * 0.55, y, 0.02), Vector3(x + dx, y, 1.3)], 0.025, Color("#151517"), 6)
	return [part(mk, 0, [SLOT + HS_TABLE])]

# ---------------------------------------------------------------- the entertainment center (the west wall, centred on y 7)
static func ent(w: Object) -> Array:
	var mk := Mk.new(); var v: int = w.sel(HS_ENT); var top: float = w.dm.entTop
	if v == 0:   # two milk crates on their sides, a plank across them
		_crate(mk, 5.2, Color("#b0302c")); _crate(mk, 7.7, Color("#2f5a9a"))
		var cs := [Color("#1d4ed8"), Color("#e11d48"), Color("#111"), Color("#16a34a"), Color("#f59e0b")]
		for i in 5: mk.rbox("plastic", 0.55, 5.36 + i * 0.15, 0.1, 1.25, 5.48 + i * 0.15, 1.0, 0.01, cs[i], 1)
		mk.rbox("plastic", 0.6, 7.95, 0.1, 1.3, 8.6, 0.32, 0.03, Color("#3a3a3e"), 1)
		mk.uvo = Vector2(1.3, 0.2); mk.rbox("wood", 0.35, 5.0, 1.12, 1.6, 9.0, 1.25, 0.02, w.K(HS_ENT, "#8a7352"), 0); mk.uvo = Vector2.ZERO
	elif v == 1:   # black particle board: open shelves, a cable box, a wobble
		var k: Color = w.K(HS_ENT, "#1c1c1f")
		mk.box("wood", 0.3, 4.5, 0.08, 1.8, 4.58, 1.8, k); mk.box("wood", 0.3, 9.42, 0.08, 1.8, 9.5, 1.8, k)
		mk.box("wood", 0.3, 4.5, 1.72, 1.82, 9.5, 1.8, k, 0); mk.box("wood", 0.3, 4.58, 0.08, 1.78, 9.42, 0.16, k, 0)
		mk.box("wood", 0.3, 4.58, 0.95, 1.78, 9.42, 1.02, k, 0); mk.box("wood", 0.3, 4.58, 0.16, 0.36, 9.42, 1.72, k)
		mk.box("wood", 0.3, 6.96, 0.16, 1.78, 7.04, 0.95, k)
		mk.box("wood", 0.32, 4.52, 0.0, 1.76, 9.48, 0.08, k.darkened(0.3))
		mk.rbox("plastic", 0.8, 5.0, 1.02, 1.6, 6.3, 1.26, 0.02, Color("#111214"), 1)
		mk.box("emit", 1.6, 5.2, 1.18, 1.605, 5.3, 1.2, Color("#38f070"), 0)
		for i in 6: mk.rbox("plastic", 0.6, 7.3 + i * 0.16, 0.16, 1.35, 7.42 + i * 0.16, 0.85, 0.01, Color.from_hsv(i * 0.17, 0.6, 0.7), 1)
	elif v == 2:   # the oak media console: three drawers, brass pulls, a recessed plinth
		var o: Color = w.K(HS_ENT, "#9a6a3c")
		mk.box("wood", 0.45, 3.95, 0, 1.75, 10.05, 0.2, o.darkened(0.45))
		mk.rbox("wood_l", 0.3, 3.8, 0.2, 1.9, 10.2, 2.0, 0.03, o, 1)
		for i in 3:
			var y := 4.05 + i * 2.05
			mk.uvo = Vector2(i * 2.3, 0.7 * i)
			mk.rbox("wood_l", 1.86, y, 0.32, 1.95, y + 1.9, 1.88, 0.02, o.darkened(0.04 * i), 1)
			mk.tube("brass", [Vector3(1.95, y + 0.6, 1.62), Vector3(2.03, y + 0.65, 1.62), Vector3(2.03, y + 1.25, 1.62), Vector3(1.95, y + 1.3, 1.62)], 0.02, Color("#d0b070"), 6)
		mk.uvo = Vector2.ZERO
	else:   # the floating walnut unit: on the wall, fluted doors, a glowing strip underneath
		var wd: Color = w.K(HS_ENT, "#5a3a24")
		mk.rbox("wood_l", 0.28, 2.8, 1.2, 1.7, 11.2, 2.3, 0.025, wd, 0)
		mk.box("emit", 0.4, 2.95, 1.18, 1.55, 11.05, 1.2, Color("#7fd6ff"), 0)
		for i in 4:
			var y0 := 3.0 + i * 2.02
			for k in 13:
				var y := y0 + k * 0.15
				mk.rbox("wood_l", 1.68, y, 1.3, 1.74, y + 0.13, 2.2, 0.03, wd.lightened(0.05), 1)
	var out := [part(mk, 0, [SLOT + HS_ENT])]
	if v == 3: out.append(omni(Vector3(1.1, 7.0, 0.7), Color(0.5, 0.82, 1.0), 0.5, 6.0, [0]))
	return out

static func _crate(mk: Mk, y0: float, c: Color) -> void:
	var x0 := 0.4; var x1 := 1.5; var y1 := y0 + 1.1; const h := 1.1; const t := 0.06
	mk.box("plastic", x0, y0, 0, x1, y1, 0.06, c, 0)
	mk.box("plastic", x0, y0, h - 0.06, x1, y1, h, c, 0)
	mk.box("plastic", x0, y0, 0, x0 + 0.06, y1, h, c)   # (the back, against the wall)
	for e in [[y0, y0 + t], [y1 - t, y1]]:
		for z: float in [0.0, 0.5, h - 0.08]: mk.box("plastic", x0, e[0], z, x1, e[1], z + 0.08, c, 0)
		for x: float in [x0, (x0 + x1) * 0.5 - 0.04, x1 - 0.08]: mk.box("plastic", x, e[0], 0, x + 0.08, e[1], h, c, 0)
	for z: float in [0.0, h - 0.06]:
		for y: float in [y0 + 0.35, y0 + 0.7]: mk.box("plastic", x1 - 0.06, y, z, x1, y + 0.06, z + 0.06, c.darkened(0.1), 0)
	for x: float in [x0 + 0.35, x0 + 0.7]: mk.box("plastic", x, y0, h - 0.06, x + 0.06, y1, h, c, 0)

# ---------------------------------------------------------------- the TV (a rink on it, of course)
static func tv(w: Object) -> Array:
	var mk := Mk.new(); var v: int = w.sel(HS_TV); var z: float = w.dm.entTop; const cy := 7.0
	var col: Color = w.K(HS_TV, "#4a4a46" if v == 0 else "#111214")
	var light := []
	if v == 0:   # the old tube: a deep box, a bulging glass front, rabbit ears
		mk.rbox("plastic", 1.2, 5.9, z, 1.62, 8.1, z + 1.55, 0.08, col, 1)
		mk.rbox("plastic", 0.45, 6.15, z + 0.12, 1.25, 7.85, z + 1.4, 0.18, col.darkened(0.1), 1)
		var sx := 1.63
		for i in 4:
			for j in 4:
				var ya := lerpf(7.82, 6.18, i / 4.0); var yb := lerpf(7.82, 6.18, (i + 1) / 4.0); var za := lerpf(z + 0.22, z + 1.3, j / 4.0); var zb := lerpf(z + 0.22, z + 1.3, (j + 1) / 4.0)
				var bul := func(y: float, zz: float) -> float: return sx + 0.05 * (1.0 - pow((y - 7.0) / 0.84, 2.0)) * (1.0 - pow((zz - z - 0.76) / 0.56, 2.0))
				mk.quv("crt", Vector3(bul.call(yb, za), yb, za), Vector3(bul.call(ya, za), ya, za), Vector3(bul.call(ya, zb), ya, zb), Vector3(bul.call(yb, zb), yb, zb), Color(1, 1, 1),
					Vector2(1.0 - (i + 1) / 4.0, 1.0 - (j + 1) / 4.0), Vector2(1.0 - i / 4.0, 1.0 - j / 4.0))
		for k in 2:
			mk.M = Transform3D(Basis(Vector3(0, 1, 0), PI * 0.5), Vector3(1.62, 7.9 - k * 0.14, z + 0.12))
			mk.cyl("plastic", 0, 0, 0, 0.04, 0.035, 0.035, Color("#222"), 8, 2); mk.M = Transform3D.IDENTITY
		mk.ball("plastic", Vector3(0.9, 7.0, z + 1.43), 0.15, 0.12, 0.07, Color("#222"), 10)
		mk.tube("chrome", [Vector3(0.9, 6.95, z + 1.48), Vector3(0.6, 6.4, z + 2.6)], 0.012, Color("#ccc"), 4)
		mk.tube("chrome", [Vector3(0.9, 7.05, z + 1.48), Vector3(0.7, 7.7, z + 2.55)], 0.012, Color("#ccc"), 4)
		light = [omni(Vector3(2.6, 7.0, z + 0.8), Color(0.75, 0.9, 0.85), 0.35, 7.0, [0])]
	else:   # a flat panel: thin, a slim bezel; the biggest on the wall
		var wd := 3.0 if v == 1 else (4.7 if v == 2 else 6.2); var h := wd * 0.5625
		var z0 := 3.6 if v == 3 else z + 0.5; var x := 0.3 if v == 3 else 0.7; var d := 0.1 if v == 3 else 0.16
		mk.rbox("plastic", x, cy - wd / 2 - 0.05, z0 - 0.05, x + d, cy + wd / 2 + 0.05, z0 + h + 0.05, 0.02, col, 0)
		mk.rbox("plastic", x - 0.12, cy - wd * 0.3, z0 + h * 0.2, x, cy + wd * 0.3, z0 + h * 0.8, 0.04, col.darkened(0.2), 0)
		if v < 3:
			mk.rbox("metal", x - 0.15, cy - 0.65, z, x + 0.55, cy + 0.65, z + 0.05, 0.02, col.lerp(Color("#333"), 0.5), 1)
			mk.rbox("metal", x + 0.0, cy - 0.12, z + 0.04, x + 0.1, cy + 0.12, z0 + 0.3, 0.02, col.lerp(Color("#333"), 0.5), 1)
		if v >= 2:   # (a soundbar)
			var sz := z if v == 2 else 1.95
			mk.rbox("fabric", 0.75 if v == 2 else 0.5, cy - 1.6, sz + 0.0, 1.1 if v == 2 else 0.8, cy + 1.6, sz + 0.24, 0.08, Color("#1e1f22"), 1)
			mk.box("emit", 1.1 if v == 2 else 0.8, cy + 1.3, sz + 0.06, 1.102 if v == 2 else 0.802, cy + 1.36, sz + 0.08, Color("#ffffff"), 0)
		var sx := x + d + 0.004
		mk.quv("screen", Vector3(sx, cy - wd / 2, z0), Vector3(sx, cy + wd / 2, z0), Vector3(sx, cy + wd / 2, z0 + h), Vector3(sx, cy - wd / 2, z0 + h), Color(1, 1, 1))
		light = [omni(Vector3(sx + 1.6, cy, z0 + h * 0.5), Color(0.8, 0.88, 1.0), 0.3 + 0.12 * v, 8.0 + v * 2.0, [0])]
	return [part(mk, 0, [SLOT + HS_TV])] + light

# the game console (CHL STATION) on the stand, right of the TV, and its controller
static func console(w: Object) -> Array:
	if w.sel(HS_CONSOLE) == 0: return []
	var mk := Mk.new(); var z: float = w.dm.entTop
	mk.rbox("plastic", 0.6, 8.25, z, 1.36, 8.95, z + 0.18, 0.04, Color("#16181d"), 1)
	mk.rbox("gloss", 0.64, 8.29, z + 0.17, 1.32, 8.91, z + 0.2, 0.02, Color("#2a2e36"), 1)
	mk.box("emit", 1.36, 8.4, z + 0.08, 1.362, 8.8, z + 0.1, Color("#38bdf8"), 0)
	# the controller: two grips and a body
	for s: float in [-1.0, 1.0]: mk.ball("plastic", Vector3(1.56, 8.12 + s * 0.11, z + 0.045), 0.06, 0.07, 0.045, Color("#22252b"), 10)
	mk.rbox("plastic", 1.48, 7.98, z, 1.66, 8.26, z + 0.06, 0.025, Color("#22252b"), 1)
	mk.box("emit", 1.55, 8.1, z + 0.06, 1.58, 8.14, z + 0.062, Color("#ef4444"), 0)
	return [part(mk, 0, [APT_CONSOLE, SLOT + HS_CONSOLE])]

# ---------------------------------------------------------------- the recliner (the corner by the couch; the bigger places)
static func recliner(w: Object) -> Array:
	if w.lvl < 1 or w.sel(HS_RECL) == 0: return []
	var mk := Mk.new(); var v: int = w.sel(HS_RECL)
	var c: Color = w.K(HS_RECL, "#7a5c3e" if v == 1 else ("#3a2a22" if v == 2 else "#2b2f36"))
	var m := "corduroy" if v == 1 else ("leather" if v == 2 else "leather")
	const x0 := 10.8; const y0 := 13.2; const x1 := 13.6; const y1 := 15.9
	if v < 3:
		mk.rbox(m, x0, y0, 0.12, x1, y1, 1.5, 0.12, c, 1)
		mk.box("rubber", x0 + 0.1, y0 + 0.1, 0, x1 - 0.1, y1 - 0.1, 0.12, Color("#111"))
		for y in [[y0 - 0.38, y0], [y1, y1 + 0.38]]:
			mk.rbox(m, x0, y[0], 0.12, x1 - 0.2, y[1], 2.05, 0.15, c, 1, 0.0, 2)
			mk.rbox(m, x0 - 0.05, float(y[0]) - 0.03, 1.9, x1 - 0.2, float(y[1]) + 0.03, 2.38, 0.22, c, 0, 0.0, 2)
		lean(mk, Vector3(x1 - 0.4, 14.5, 1.5), 0.14, 0.0, func() -> void:
			mk.rbox(m, x1 - 0.75, y0, 1.45, x1, y1, 3.65, 0.25, c, 1, 0.0, 2)
			for k in 3: cushion(mk, m, x1 - 1.1, y0 + 0.08, 1.75 + k * 0.62, x1 - 0.7, y1 - 0.08, 2.4 + k * 0.62, c.lightened(0.07), 0.2, 0.0))
		cushion(mk, m, x0 + 0.08, y0 + 0.06, 1.45, x1 - 0.85, y1 - 0.06, 1.85, c.lightened(0.08), 0.16, 0.05)
		mk.rbox("wood_l" if v == 1 else "chrome", x0 + 1.2, y1 + 0.38, 1.0, x0 + 1.5, y1 + 0.44, 1.45, 0.02, Color("#5a4028") if v == 1 else Color("#bbb"), 0)
	else:   # the zero-gravity massage chair: a sleek shell, the leg rest out in front, glowing panels
		var sh := Color("#d9dadc")
		mk.rbox("gloss", x0 + 0.2, y0 + 0.3, 0, x1 - 0.2, y1 - 0.3, 0.35, 0.12, Color("#1a1b1e"), 1)
		lean(mk, Vector3(12.3, 14.55, 0.6), 0.42, 0.0, func() -> void:
			for s: float in [-1.0, 1.0]:
				var ya := 14.55 + s * 1.15
				mk.rbox("gloss", 10.8, minf(ya, ya + s * 0.38), 0.45, 13.6, maxf(ya, ya + s * 0.38), 2.4, 0.18, sh, 0, 0.0, 2)
			mk.rbox("leather", 10.9, 13.42, 0.55, 13.0, 15.68, 1.5, 0.2, c, 0, 0.04, 2)
			mk.rbox("leather", 12.6, 13.42, 1.0, 13.55, 15.68, 3.95, 0.3, c, 0, 0.0, 2)
			mk.rbox("gloss", 13.2, 13.38, 0.9, 13.75, 15.72, 4.2, 0.25, sh, 0, 0.0, 2)
			for i in 3: mk.box("emit", 13.0, 13.9 + i * 0.35, 2.2 + i * 0.5, 13.03, 14.0 + i * 0.35, 2.6 + i * 0.5, Color("#5ad1ff"), 0))
		lean(mk, Vector3(10.8, 14.55, 1.0), 0.75, 0.0, func() -> void:
			mk.rbox("leather", 9.5, 13.55, 0.55, 10.85, 15.55, 1.15, 0.18, c, 0, 0.0, 2)
			mk.rbox("gloss", 9.45, 13.5, 0.45, 10.85, 15.6, 0.62, 0.08, sh, 0))
	return [part(mk, 0, [SLOT + HS_RECL])]

# ---------------------------------------------------------------- the radio on its stand (X: the next song)
static func radio(w: Object) -> Array:
	var mk := Mk.new()
	mk.rbox("wood", 0.4, 1.0, 0, 1.5, 2.2, 2.2, 0.03, Color("#6a5236"), 1)
	mk.box("wood", 1.5, 1.1, 0.3, 1.52, 2.1, 1.9, Color("#5a4428"))
	mk.ball("brass", Vector3(1.54, 1.6, 1.55), 0.035, 0.035, 0.035, Color("#c8a640"), 8)
	# the boombox: a rounded body, two speakers, its display, a handle, the antenna
	mk.rbox("plastic", 0.5, 1.12, 2.2, 1.35, 2.08, 2.85, 0.07, Color("#2b2d31"), 1)
	for y: float in [1.36, 1.84]:
		mk.M = Transform3D(Basis(Vector3(0, 1, 0), PI * 0.5), Vector3(1.35, y, 2.5))
		mk.lathe("rubber", 0, 0, PackedVector2Array([Vector2(0.2, 0.0), Vector2(0.19, 0.012), Vector2(0.15, -0.03), Vector2(0.06, -0.06), Vector2(0.045, -0.045), Vector2(0.0, -0.04)]), Color("#16171a"), 16, 0)
		mk.M = Transform3D.IDENTITY
	mk.patch("emit", Vector3(1.353, 1.6, 2.74), Vector3(0, 0.09, 0), Vector3(0, 0, 0.04), Color("#7cfc9a"))
	for k in 4: mk.box("plastic", 1.35, 1.48 + k * 0.07, 2.27, 1.37, 1.52 + k * 0.07, 2.31, Color("#55575e"), 0)
	mk.tube("plastic", [Vector3(0.9, 1.25, 2.85), Vector3(0.9, 1.28, 3.05), Vector3(0.9, 1.92, 3.05), Vector3(0.9, 1.95, 2.85)], 0.035, Color("#1d1e22"), 6)
	mk.tube("chrome", [Vector3(0.56, 1.19, 2.85), Vector3(0.5, 1.0, 4.05)], 0.01, Color("#aaa"), 4)
	return [part(mk, 0, [APT_RADIO])]

# ---------------------------------------------------------------- the trophy shelf (every title, every career)
static func shelf(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm
	var y1: float = float(d.LY) - float(d.WT); var y0 := y1 - 0.85; const x0 := 3.0; const x1 := 9.4
	var wd := Color("#6a5236") if w.lvl == 0 else (Color("#8a6038") if w.lvl == 1 else Color("#2e2723"))
	var zs := [3.4, 4.7, 6.0]
	for z: float in zs:
		mk.rbox("wood_l", x0, y0, float(z) - 0.12, x1, y1, z, 0.015, wd, 0)
		for bx: float in [x0 + 0.4, x1 - 0.55]:
			mk.box("metal", bx, y1 - 0.08, float(z) - 0.55, bx + 0.12, y1, float(z) - 0.12, Color("#2a2a2a"))
			mk.box("metal", bx, y0 + 0.2, float(z) - 0.2, bx + 0.12, y1, float(z) - 0.12, Color("#2a2a2a"))
	var nc: int = mini(int(w.L.titles), 20); var nk: int = mini(int(w.L.calder), 30 - nc)
	var i := 0
	for k in nc + nk:
		var row := i / 10; var col := i % 10
		if row > 2: break
		_cup(mk, x0 + 0.35 + col * 0.62, (y0 + y1) * 0.5, zs[2 - row], k >= nc)
		i += 1
	if nc + nk == 0:   # a sticky note: win something
		mk.patch("paper", Vector3((x0 + x1) * 0.5, y0 - 0.005, float(zs[1]) - 0.45), Vector3(0.3, 0, 0), Vector3(0, 0, 0.3), Color("#f2e27a"))
	return [part(mk, 0, [APT_SHELF])]

static func _cup(mk: Mk, x: float, y: float, z: float, calder: bool) -> void:
	if not calder:   # the Stanley Cup: its black base, the tiered barrel, the collar, the bowl
		mk.lathe("rubber", x, y, PackedVector2Array([Vector2(0.21, z), Vector2(0.21, z + 0.1), Vector2(0.2, z + 0.11)]), Color("#1d1d1f"), 16, 2)
		mk.lathe("chrome", x, y, PackedVector2Array([Vector2(0.2, z + 0.11), Vector2(0.2, z + 0.19), Vector2(0.185, z + 0.2), Vector2(0.185, z + 0.28), Vector2(0.17, z + 0.29),
			Vector2(0.17, z + 0.37), Vector2(0.155, z + 0.38), Vector2(0.15, z + 0.44), Vector2(0.11, z + 0.48), Vector2(0.065, z + 0.52), Vector2(0.055, z + 0.6), Vector2(0.065, z + 0.65),
			Vector2(0.13, z + 0.7), Vector2(0.16, z + 0.76), Vector2(0.155, z + 0.79), Vector2(0.12, z + 0.79), Vector2(0.11, z + 0.77)]), Color("#dfe4ea"), 18, 0)
	else:   # the Calder Cup: a gold urn, two handles
		var g := Color("#d8b04a")
		mk.cyl("wood_l", x, y, z, z + 0.08, 0.15, 0.14, Color("#3a2a1a"), 12)
		mk.lathe("brass", x, y, PackedVector2Array([Vector2(0.06, z + 0.08), Vector2(0.045, z + 0.12), Vector2(0.045, z + 0.24), Vector2(0.08, z + 0.28), Vector2(0.13, z + 0.36), Vector2(0.16, z + 0.46), Vector2(0.15, z + 0.52), Vector2(0.17, z + 0.56), Vector2(0.13, z + 0.56)]), g, 16, 0)
		for s: float in [-1.0, 1.0]: mk.tube("brass", [Vector3(x + s * 0.14, y, z + 0.5), Vector3(x + s * 0.22, y, z + 0.47), Vector3(x + s * 0.22, y, z + 0.38), Vector3(x + s * 0.12, y, z + 0.33)], 0.012, g, 5)

# ---------------------------------------------------------------- a rug under the coffee table (the bigger places)
static func rug(w: Object) -> Array:
	if w.lvl == 0: return []
	var mk := Mk.new()
	if w.lvl == 1:
		mk.rbox("fabric", 4.6, 3.2, 0, 10.2, 10.8, 0.035, 0.015, Color("#8a4b3a"), 1)
		mk.box("fabric", 4.9, 3.5, 0.035, 9.9, 10.5, 0.037, Color("#c9a27a"), 1)
		mk.box("fabric", 5.1, 3.7, 0.037, 9.7, 10.3, 0.039, Color("#7a3f32"), 1)
		for i in 5: mk.box("fabric", 5.6 + i * 0.85, 4.3, 0.039, 5.9 + i * 0.85, 9.7, 0.041, Color("#a8604a"), 1)
	else:
		mk.rbox("boucle", 4.2, 2.4, 0, 10.4, 11.6, 0.06, 0.03, Color("#e4ddd0"), 1)
	return [part(mk, 0, [], 0)]

# ---------------------------------------------------------------- the mess: laundry, pizza, bottles; trash bags; moving boxes
static func laundry(w: Object) -> Array:
	if not w.junk(8): return []
	var mk := Mk.new(); var tT: float = w.dm.tableTop; var bm := Mk.new(); var LY: float = w.dm.LY
	# a pizza box on the table (one corner open), two bottles, one rolled under the couch
	mk.rbox("card", 6.9, 6.0, tT, 8.1, 7.2, tT + 0.13, 0.01, Color("#b39a74"), 1)
	mk.decal("d_stain", Vector3(7.4, 6.7, tT + 0.13), Vector3(0, 0, 1), 0.3, 0.25, Color(0.55, 0.3, 0.1, 0.8), 0.8)
	mk.patch("paper", Vector3(7.5, 6.6, tT + 0.131), Vector3(-0.3, 0, 0), Vector3(0, -0.12, 0), Color("#b8292f"))
	for b in [[8.4, 7.9, Color("#2f5a2a")], [7.2, 8.0, Color("#5a3a1a")]]:
		mk.lathe("bottle", b[0], b[1], PackedVector2Array([Vector2(0.0, tT), Vector2(0.09, tT), Vector2(0.1, tT + 0.02), Vector2(0.1, tT + 0.38), Vector2(0.08, tT + 0.45), Vector2(0.035, tT + 0.55), Vector2(0.03, tT + 0.68), Vector2(0.035, tT + 0.7), Vector2(0.0, tT + 0.7)]), b[2], 12, 0)
	mk.M = Transform3D(Basis(Vector3(0, 1, 0), PI * 0.5) * Basis(Vector3(0, 0, 1), 0.4), Vector3(16.0, 9.5, 0.1))
	mk.lathe("bottle", 0, 0, PackedVector2Array([Vector2(0.0, -0.35), Vector2(0.1, -0.35), Vector2(0.1, 0.05), Vector2(0.035, 0.18), Vector2(0.03, 0.3), Vector2(0.0, 0.3)]), Color("#2f5a2a"), 12, 0)
	mk.M = Transform3D.IDENTITY
	# laundry heaped by the couch
	for h in [[14.6, 6.2, 0.9, 0.32, "#4d566b"], [15.2, 7.4, 0.7, 0.26, "#6b5d50"], [14.2, 8.5, 0.62, 0.22, "#3e4a5c"]]:
		var c := Color(h[4])
		mk.ball("cloth", Vector3(h[0], h[1], 0.0), h[2], float(h[2]) * 0.85, h[3], c, 12, 0.18, int(h[0] * 10), 0.0)
		mk.ball("cloth", Vector3(float(h[0]) + 0.25, float(h[1]) - 0.2, 0.05), float(h[2]) * 0.5, float(h[2]) * 0.4, float(h[3]) * 0.9, c.lightened(0.15), 10, 0.2, int(h[1] * 10), 0.0)
		mk.decal("d_shadow", Vector3(h[0], h[1], 0.005), Vector3(0, 0, 1), float(h[2]) * 1.4, float(h[2]) * 1.2, Color(1, 1, 1, 0.6))
	# and clothes on the bedroom floor
	for i in 4:
		var x := 4.0 + i * 1.9; var y := LY + 2.0 + (i & 1) * 0.9; var r := 0.55 + 0.08 * i
		bm.ball("cloth", Vector3(x, y, 0.0), r, r * 0.75, 0.16, Color("#6b5a62").lightened(0.05 * i), 12, 0.22, i * 7, 0.0)
		bm.decal("d_shadow", Vector3(x, y, 0.005), Vector3(0, 0, 1), r * 1.4, r * 1.1, Color(1, 1, 1, 0.5))
	return [part(mk, 0, [APT_JUNK + 3]), part(bm, 2, [APT_JUNK + 3])]

static func trash(w: Object) -> Array:
	if not w.junk(2): return []
	var mk := Mk.new()
	for b in [[17.0, 1.05, 0.62, 0.58, 0.75, 1], [17.45, 2.35, 0.48, 0.5, 0.65, 2]]:
		mk.ball("bag", Vector3(b[0], b[1], b[4]), b[2], b[3], b[4], Color("#1e2622"), 14, 0.08, b[5], 0.0)
		mk.lathe("bag", b[0], b[1], PackedVector2Array([Vector2(0.12, float(b[4]) * 1.9), Vector2(0.04, float(b[4]) * 2.0 + 0.05), Vector2(0.09, float(b[4]) * 2.0 + 0.16), Vector2(0.0, float(b[4]) * 2.0 + 0.2)]), Color("#1e2622"), 8, 0)
		mk.decal("d_shadow", Vector3(b[0], b[1], 0.005), Vector3(0, 0, 1), float(b[2]) * 1.5, float(b[3]) * 1.5, Color(1, 1, 1, 0.7))
	return [part(mk, 0, [APT_JUNK + 1])]

static func boxes(w: Object) -> Array:
	var out := []; var LY: float = w.dm.LY; var DY: float = w.dm.DY
	if w.junk(1):
		var mk := Mk.new()
		_cbox(mk, 14.5, LY - 2.5, 0, 16.3, LY - 0.6, 1.6, Color("#a8804e"))
		_cbox(mk, 14.8, LY - 2.2, 1.6, 15.9, LY - 0.9, 2.6, Color("#9a7442"))
		out.append(part(mk, 0, [APT_JUNK + 0]))
	if w.junk(4):
		var mk := Mk.new()
		_cbox(mk, 22.0, 24.0 + DY, 0, 24.2, 25.7 + DY, 1.8, Color("#a8804e"))
		_cbox(mk, 22.3, 24.3 + DY, 1.8, 23.8, 25.5 + DY, 3.0, Color("#9a7442"))
		out.append(part(mk, 3, [APT_JUNK + 2]))
	return out

# a cardboard box: taped down the middle of its top and over the edges, a flap a little open
static func _cbox(mk: Mk, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float, c: Color) -> void:
	mk.rbox("card", x0, y0, z0, x1, y1, z1, 0.02, c, 1)
	var t := Color("#c9b38a"); var my := (y0 + y1) * 0.5
	mk.box("paper", x0 - 0.005, my - 0.12, z1, x1 + 0.005, my + 0.12, z1 + 0.006, t, 1)
	for x: float in [x0 - 0.006, x1]: mk.box("paper", x, my - 0.12, z1 - 0.4, x + 0.006, my + 0.12, z1, t, 1 | 2)
	mk.patch("paper", Vector3((x0 + x1) * 0.5, y0 - 0.004, (z0 + z1) * 0.5 + 0.1), Vector3(-0.25, 0, 0), Vector3(0, 0, 0.12), Color("#efe9da"))

# ---------------------------------------------------------------- the bed (the north end of the bedroom)
static func bed(w: Object) -> Array:
	var mk := Mk.new(); var v: int = w.sel(HS_BED); var d: Dictionary = w.dm
	var DY: float = d.DY; var by0 := 19.0 + DY; var by1: float = float(d.AY) - float(d.WT) - 0.05
	var bl: Color = w.K(HS_BED, "#4a5a73" if v == 0 else ("#5a6f8c" if v == 1 else ("#a8483a" if v == 2 else "#2c3a52")))
	if v == 0:   # a mattress on the carpet, a lumpy pillow, a blanket kicked half off
		cushion(mk, "fabric", 1.0, by0, 0, 6.5, by0 + 6.7, 0.9, Color("#c9c2ac"), 0.2, 0.03)
		mk.decal("d_stain", Vector3(4.6, by0 + 2.4, 0.93), Vector3(0, 0, 1), 0.5, 0.4, Color(0.6, 0.5, 0.25, 0.7), 0.5)
		pillow(mk, "cloth", Vector3(2.7, by0 + 5.8, 1.02), 1.25, 0.5, 0.18, Color("#e1ddd0"), 0.0, 0.08)
		_blanket(mk, 1.05, by0 + 0.15, 6.15, by0 + 3.9, 0.92, bl, 0.75)
	else:
		var fr := Color("#3a3a3e") if v == 1 else (Color("#8a5e36") if v == 2 else Color("#5c5f6a"))
		var sh := Color("#f2efe8") if v == 3 else Color("#e6e2d6")
		var x0 := 0.5 if v == 3 else 1.0; var x1 := 6.9 if v == 3 else 6.5; var zb := 1.2 if v == 1 else 1.0
		if v == 1:   # a metal frame: tube legs, rails, a headboard of bars
			for x: float in [x0 + 0.1, x1 - 0.1]:
				for y: float in [by0 + 0.1, by1 - 0.1]: mk.tube("metal", [Vector3(x, y, 0), Vector3(x, y, zb if y < by1 - 1 else 4.0)], 0.06, fr, 8)
			mk.box("metal", x0, by0, zb - 0.18, x1, by0 + 0.1, zb - 0.05, fr); mk.box("metal", x0, by1 - 0.1, zb - 0.18, x1, by1, zb - 0.05, fr)
			mk.box("metal", x0, by0, zb - 0.18, x0 + 0.1, by1, zb - 0.05, fr); mk.box("metal", x1 - 0.1, by0, zb - 0.18, x1, by1, zb - 0.05, fr)
			mk.tube("metal", [Vector3(x0 + 0.1, by1 - 0.1, 3.9), Vector3(x1 - 0.1, by1 - 0.1, 3.9)], 0.05, fr, 8)
			mk.tube("metal", [Vector3(x0 + 0.1, by1 - 0.1, 2.0), Vector3(x1 - 0.1, by1 - 0.1, 2.0)], 0.04, fr, 8)
			for i in 9: mk.tube("metal", [Vector3(x0 + 0.6 + i * 0.6, by1 - 0.1, 2.0), Vector3(x0 + 0.6 + i * 0.6, by1 - 0.1, 3.9)], 0.025, fr, 6)
		elif v == 2:   # the oak platform: a low plinth, a panelled headboard, a nightstand each side
			mk.rbox("wood_l", x0 - 0.2, by0 - 0.2, 0.15, x1 + 0.2, by1, zb, 0.04, fr, 1)
			mk.box("wood", x0, by0, 0, x1, by1 - 0.3, 0.15, fr.darkened(0.5))
			mk.rbox("wood_l", x0 - 0.25, by1 - 0.4, 0, x1 + 0.25, by1, 4.3, 0.05, fr, 1)
			for i in 4: mk.rbox("wood_l", x0 + 0.05 + i * 1.4, by1 - 0.45, 1.9, x0 + 1.3 + i * 1.4, by1 - 0.38, 4.0, 0.03, fr.lightened(0.05), 1)
		else:   # the king upholstered: a tall tufted headboard, a deep frame, hotel sheets
			mk.rbox("fabric", x0 - 0.2, by0 - 0.2, 0.2, x1 + 0.2, by1, zb + 0.15, 0.12, bl.darkened(0.3), 1)
			mk.box("wood", x0, by0, 0, x1, by1 - 0.3, 0.2, Color("#222"))
			mk.rbox("fabric", x0 - 0.35, by1 - 0.5, 0.1, x1 + 0.35, by1, 6.4, 0.2, bl.darkened(0.25), 1, 0.0, 2)
			for i in 6:
				for k in 4: mk.decal("d_shadow", Vector3(x0 + 0.45 + i * 1.1, by1 - 0.505, 3.1 + k * 0.85), Vector3(0, -1, 0), 0.1, 0.1, Color(1, 1, 1, 0.8))
		cushion(mk, "cloth", x0 + 0.1, by0 + 0.1, zb, x1 - 0.1, by1 - 0.42, zb + 0.85, sh, 0.18, 0.02)
		_blanket(mk, x0 + 0.02, by0 + 0.02, x1 - 0.02, by0 + 4.3, zb + 0.82, bl, 0.0)
		var np := 4 if v == 3 else 2
		for i in np:
			var pw := (x1 - x0 - 0.5) / np
			pillow(mk, "cloth", Vector3(x0 + 0.25 + pw * (i + 0.5), by1 - 1.05, zb + 1.15), pw * 0.47, 0.45, 0.28, Color("#f7f5ef"), 0.0, 0.0)
			if v == 3 and i % 2 == 0: pillow(mk, "fabric", Vector3(x0 + 0.25 + pw * (i + 1.0), by1 - 1.6, zb + 1.1), 0.5, 0.18, 0.4, bl.lightened(0.25), 0.0, 0.0)
		if v >= 2:
			for nx: float in [x0 - 1.6, x1 + 0.2]:
				if nx < 0.3 or nx + 1.3 > 7.2: continue
				mk.rbox("wood_l", nx, by1 - 1.5, 0, nx + 1.3, by1 - 0.05, 1.7, 0.03, fr, 1)
	return [part(mk, 2, [SLOT + HS_BED])]

# a blanket over a bed: its top, rounded over the edges, hanging down the sides; rumple: how kicked off
static func _blanket(mk: Mk, x0: float, y0: float, x1: float, y1: float, z: float, c: Color, rumple: float) -> void:
	var n := 8; var drop := 0.45
	for i in n:
		for j in n:
			var xa := lerpf(x0, x1, float(i) / n); var xb := lerpf(x0, x1, float(i + 1) / n); var ya := lerpf(y0, y1, float(j) / n); var yb := lerpf(y0, y1, float(j + 1) / n)
			var hz := func(x: float, y: float) -> float: return z + 0.04 + rumple * 0.12 * sin(x * 2.3 + y * 1.7) * sin(y * 2.9 - x)
			mk.oquad("cloth", Vector3(xa, ya, hz.call(xa, ya)), Vector3(xb, ya, hz.call(xb, ya)), Vector3(xb, yb, hz.call(xb, yb)), Vector3(xa, yb, hz.call(xa, yb)), c, Vector3(0, 0, 1))
	for s in [[x0, -1.0], [x1, 1.0]]:   # (down the sides)
		var x: float = s[0]; var dx: float = s[1]
		for j in n:
			var ya := lerpf(y0, y1, float(j) / n); var yb := lerpf(y0, y1, float(j + 1) / n)
			mk.oquad("cloth", Vector3(x, ya, z + 0.04), Vector3(x, yb, z + 0.04), Vector3(x + dx * 0.06, yb, z - drop), Vector3(x + dx * 0.06, ya, z - drop), c.darkened(0.08), Vector3(dx, 0, 0))
	for j in n:   # (and over the foot)
		var xa := lerpf(x0, x1, float(j) / n); var xb := lerpf(x0, x1, float(j + 1) / n)
		mk.oquad("cloth", Vector3(xa, y0, z + 0.04), Vector3(xb, y0, z + 0.04), Vector3(xb, y0 - 0.06, z - drop), Vector3(xa, y0 - 0.06, z - drop), c.darkened(0.08), Vector3(0, -1, 0))

# ---------------------------------------------------------------- the rest of the bedroom: dresser, nightstand and lamp, your team's poster
static func bedroom(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var DY: float = d.DY; var LY: float = d.LY; var WT: float = d.WT
	var dc := Color("#6e5a44") if w.lvl == 0 else (Color("#8a6a48") if w.lvl == 1 else Color("#3a2e28"))
	mk.rbox("wood_l", 9.5, 24.4 + DY, 0.2, 13.5, 25.75 + DY, 3.2, 0.03, dc, 1)
	mk.box("wood", 9.6, 24.5 + DY, 0, 13.4, 25.7 + DY, 0.2, dc.darkened(0.4))
	for r in 3:
		for c in 2:
			var xa := 9.62 + c * 1.95; var za := 0.32 + r * 0.95
			mk.rbox("wood_l", xa, 24.34 + DY, za, xa + 1.86, 24.42 + DY, za + 0.86, 0.02, dc.lightened(0.04), 1)
			mk.ball("brass", Vector3(xa + 0.93, 24.31 + DY, za + 0.43), 0.045, 0.045, 0.045, Color("#c8a650"), 8)
	mk.rbox("paper", 10.2, 24.8 + DY, 3.2, 11.0, 25.4 + DY, 3.45, 0.02, Color("#2a2a2e"), 1)   # (a speaker)
	mk.rbox("wood_l", 7.3, 24.4 + DY, 0, 8.4, 25.6 + DY, 1.1, 0.03, Color("#2f5a9a") if w.lvl == 0 else dc, 1)
	mk.lathe("gloss", 7.85, 25.0 + DY, PackedVector2Array([Vector2(0.0, 1.1), Vector2(0.15, 1.1), Vector2(0.17, 1.2), Vector2(0.12, 1.4), Vector2(0.04, 1.5), Vector2(0.03, 1.62)]), Color("#d8d2c0"), 12, 0)
	mk.lathe("bulb2", 7.85, 25.0 + DY, PackedVector2Array([Vector2(0.32, 1.6), Vector2(0.2, 2.1), Vector2(0.0, 2.1)]), Color("#f3e8c8"), 16, 0)
	var out := [part(mk, 2, []), omni(Vector3(7.85, 25.0 + DY, 1.9), Color(1.0, 0.82, 0.6), 0.6, 9.0, [2], 2)]
	# the poster on the wall by the door: your team
	var t: Dictionary = w.L.get("team", {})
	if not t.is_empty():
		var pm := Mk.new(); var y := LY + WT
		var pc: Color = w.team("c0", "#2f5a9a"); var sc: Color = w.team("c1", "#e5e7eb")
		pm.rbox("matte", 2.4, y, 4.0, 5.3, y + 0.06, 7.6, 0.01, Color("#18181a"), 0)
		pm.quad("paper", Vector3(5.2, y + 0.062, 4.1), Vector3(2.5, y + 0.062, 4.1), Vector3(2.5, y + 0.062, 7.5), Vector3(5.2, y + 0.062, 7.5), pc)
		pm.quad("paper", Vector3(5.2, y + 0.064, 4.4), Vector3(2.5, y + 0.064, 4.4), Vector3(2.5, y + 0.064, 4.75), Vector3(5.2, y + 0.064, 4.75), sc)
		pm.patch("crest", Vector3(3.85, y + 0.066, 6.05), Vector3(-1.0, 0, 0), Vector3(0, 0, 1.0), Color(1, 1, 1))
		pm.quad("glass", Vector3(5.2, y + 0.07, 4.1), Vector3(2.5, y + 0.07, 4.1), Vector3(2.5, y + 0.07, 7.5), Vector3(5.2, y + 0.07, 7.5), Color(1, 1, 1))
		out.append(part(pm, 2, [], 0))
	return out

# ---------------------------------------------------------------- the office: a desk and the computer, its chair, a sagging bookshelf
static func office(w: Object) -> Array:
	var mk := Mk.new(); var d: Dictionary = w.dm; var OX: float = d.OX; var OY: float = d.OY; var KY: float = d.KY; var lv: int = w.lvl
	if lv == 0:   # a folding table, the old beige computer
		mk.rbox("plastic", OX, OY, 2.4, OX + 5, OY + 2.2, 2.5, 0.02, Color("#8a8a84"), 0)
		for x: float in [OX + 0.1, OX + 4.82]:
			for y: float in [OY + 0.1, OY + 2.02]: mk.tube("metal", [Vector3(x, y, 0), Vector3(x, y, 2.4)], 0.04, Color("#444"), 6)
		mk.rbox("plastic", OX + 1.8, OY + 0.9, 2.5, OX + 3.4, OY + 2.1, 3.85, 0.08, Color("#c9c3b0"), 1)
		mk.rbox("plastic", OX + 2.0, OY + 1.4, 2.6, OX + 3.2, OY + 2.15, 3.65, 0.2, Color("#bdb7a3"), 1)
		mk.quv("emit", Vector3(OX + 1.97, OY + 0.895, 2.78), Vector3(OX + 3.23, OY + 0.895, 2.78), Vector3(OX + 3.23, OY + 0.895, 3.62), Vector3(OX + 1.97, OY + 0.895, 3.62), Color("#2b5d8a"))
		mk.rbox("plastic", OX + 3.6, OY + 0.6, 2.5, OX + 4.4, OY + 2.0, 3.9, 0.04, Color("#c9c3b0"), 1)
		mk.box("emit", OX + 3.9, OY + 0.598, 3.5, OX + 3.96, OY + 0.6, 3.54, Color("#38f070"), 0)
	else:   # a wooden desk (or, at the top, a standing desk), flat screens
		var dc := Color("#7a5a3a") if lv == 1 else Color("#e8e4dc")
		mk.rbox("wood_l" if lv == 1 else "gloss", OX, OY, 2.38, OX + 5, OY + 2.2, 2.52, 0.03, dc, 0)
		if lv == 1:
			mk.rbox("wood_l", OX + 3.4, OY + 0.05, 0, OX + 4.95, OY + 2.15, 2.38, 0.03, dc.darkened(0.05), 1)
			for k in 3: mk.box("metal", OX + 3.95, OY + 0.03, 0.4 + k * 0.7, OX + 4.4, OY + 0.05, 0.46 + k * 0.7, Color("#c8b070"))
			mk.rbox("wood_l", OX + 0.05, OY + 0.05, 0, OX + 0.2, OY + 2.15, 2.38, 0.02, dc.darkened(0.05), 1)
		else:
			for x: float in [OX + 0.3, OX + 4.5]:
				mk.box("metal", x, OY + 0.3, 0.6, x + 0.2, OY + 1.9, 2.38, Color("#1d1d1f"))
				mk.box("metal", x - 0.1, OY + 0.1, 0, x + 0.3, OY + 2.1, 0.08, Color("#1d1d1f"))
		var nm := 1 if lv == 1 else 2
		for i in nm:
			var cx := OX + 2.6 + (i - (nm - 1) * 0.5) * 1.75
			mk.rbox("plastic", cx - 0.82, OY + 0.95, 2.95, cx + 0.82, OY + 1.03, 3.95, 0.02, Color("#16171a"), 0)
			mk.quv("emit", Vector3(cx - 0.78, OY + 0.948, 2.99), Vector3(cx + 0.78, OY + 0.948, 2.99), Vector3(cx + 0.78, OY + 0.948, 3.91), Vector3(cx - 0.78, OY + 0.948, 3.91), Color("#3a6ea8") if i == 0 else Color("#2c7a5a"))
			mk.box("metal", cx - 0.05, OY + 1.03, 2.52, cx + 0.05, OY + 1.1, 3.1, Color("#222"))
			mk.rbox("metal", cx - 0.3, OY + 0.95, 2.52, cx + 0.3, OY + 1.4, 2.56, 0.02, Color("#222"), 1)
	mk.rbox("plastic", OX + 2.0, OY + 0.3, 2.52 if lv > 0 else 2.5, OX + 3.2, OY + 0.7, 2.58, 0.015, Color("#d6d0bf") if lv == 0 else Color("#2a2b2e"), 1)
	for i in 12:
		for j in 3: mk.box("plastic", OX + 2.06 + i * 0.095, OY + 0.36 + j * 0.11, 2.58, OX + 2.13 + i * 0.095, OY + 0.44 + j * 0.11, 2.6, Color("#ebe6d8") if lv == 0 else Color("#3a3b3f"), 1)
	mk.ball("plastic", Vector3(OX + 3.6, OY + 0.5, 2.55), 0.08, 0.12, 0.05, Color("#d6d0bf") if lv == 0 else Color("#1d1e22"), 10)
	# the chair, its back to the south
	var ch := Color("#55555a") if lv < 2 else Color("#1f2022")
	mk.cyl("metal", OX + 2.2, OY - 1.15, 0.1, 1.45, 0.05, 0.05, Color("#333"), 8)
	for k in 5:
		var a := k * TAU / 5.0
		mk.tube("metal", [Vector3(OX + 2.2, OY - 1.15, 0.15), Vector3(OX + 2.2 + cos(a) * 0.75, OY - 1.15 + sin(a) * 0.75, 0.1)], 0.035, Color("#333"), 5)
		mk.ball("rubber", Vector3(OX + 2.2 + cos(a) * 0.75, OY - 1.15 + sin(a) * 0.75, 0.06), 0.06, 0.06, 0.06, Color("#111"), 6)
	cushion(mk, "fabric", OX + 1.5, OY - 1.8, 1.45, OX + 2.9, OY - 0.5, 1.75, ch, 0.12, 0.03)
	lean(mk, Vector3(OX + 2.2, OY - 1.75, 1.7), 0.0, -0.12, func() -> void: cushion(mk, "fabric", OX + 1.55, OY - 1.9, 1.85, OX + 2.85, OY - 1.68, 3.5, ch, 0.12, 0.0))
	mk.box("metal", OX + 2.15, OY - 1.85, 1.6, OX + 2.25, OY - 1.75, 2.0, Color("#333"))
	# the bookshelf (backs of the books toward the room)
	var bc := Color("#6a5236")
	mk.box("wood", 22.0, KY + 0.25, 0, 26.0, KY + 0.33, 6.0, bc.darkened(0.3), 1)
	for x: float in [22.0, 25.92]: mk.rbox("wood", x, KY + 0.25, 0, x + 0.08, KY + 1.15, 6.0, 0.01, bc, 1)
	mk.rbox("wood", 22.0, KY + 0.25, 5.92, 26.0, KY + 1.15, 6.0, 0.01, bc, 0)
	mk.box("wood", 22.08, KY + 0.33, 0, 25.92, KY + 1.15, 0.2, bc.darkened(0.1), 1)
	var rng := RandomNumberGenerator.new(); rng.seed = 91
	for s in 4:
		var z := 0.4 + s * 1.45
		if s > 0: mk.box("wood", 22.08, KY + 0.33, z - 0.06, 25.92, KY + 1.15, z, bc.darkened(0.1), 0)
		var sag := 0.06 if s == 2 else 0.0
		var x := 22.15
		while x < 25.75:
			var bw := rng.randf_range(0.1, 0.22); var bh := rng.randf_range(0.7, 1.05)
			if rng.randf() < 0.85:
				var c := Color.from_hsv(rng.randf(), rng.randf_range(0.25, 0.6), rng.randf_range(0.3, 0.75))
				var zz := z - sag * sin((x - 22.1) / 3.8 * PI)
				mk.rbox("paper", x, KY + 0.4, zz, x + bw - 0.01, KY + 1.12, zz + bh, 0.01, c, 1)
				if rng.randf() < 0.6: mk.box("paper", x + 0.005, KY + 1.121, zz + bh * 0.7, x + bw - 0.015, KY + 1.123, zz + bh * 0.78, c.lightened(0.5), 1)
			x += bw
	return [part(mk, 3, [APT_PC])]

# ---------------------------------------------------------------- what makes it a home: plants, things on the walls
static func decor(w: Object) -> Array:
	var d: Dictionary = w.dm; var lv: int = w.lvl; var LY: float = d.LY; var WT: float = d.WT; var AY: float = d.AY
	var OX: float = d.OX; var out := []
	var pc: Color = w.team("c0", "#2f5a9a"); var sc: Color = w.team("c1", "#e5e7eb")
	# the office: over the desk, a pennant in your colours (later a framed print, then a big canvas)
	var om := Mk.new(); var y := AY - WT
	if lv == 0:
		om.oquad("canvas", Vector3(OX + 1.2, y - 0.01, 6.6), Vector3(OX + 3.9, y - 0.01, 6.05), Vector3(OX + 3.9, y - 0.01, 6.05), Vector3(OX + 1.2, y - 0.01, 5.5), pc, Vector3(0, -1, 0))
		om.rbox("matte", OX + 1.05, y - 0.04, 5.45, OX + 1.2, y, 6.65, 0.02, sc, 0)
		om.decal("crest", Vector3(OX + 1.8, y - 0.012, 6.05), Vector3(0, -1, 0), 0.32, 0.32, Color(1, 1, 1))
	else:
		_art(om, Vector3(OX + 2.5, y, 5.9), Vector3(0, -1, 0), 1.6 if lv == 1 else 2.2, 1.1 if lv == 1 else 1.5, lv, 3)
	out.append(part(om, 3, [], 0))
	if lv >= 1:   # the living room: art over the corner by the shelf, a plant in the corner by the TV
		var lm := Mk.new()
		_art(lm, Vector3(11.8, LY - WT, 5.4), Vector3(0, -1, 0), 1.6 if lv == 1 else 1.9, 1.15 if lv == 1 else 1.4, lv, 7)
		_plant(lm, Vector3(1.05, LY - 1.05, 0.0), lv)
		out.append(part(lm, 0))
		if lv == 2:
			var bm := Mk.new(); _plant(bm, Vector3(13.0, LY + 1.1, 0.0), 1); out.append(part(bm, 2))
	return out

# a framed picture on a wall: centre p (on the wall's face), facing n, half sizes; colour blocks in a calm palette
static func _art(mk: Mk, p: Vector3, n: Vector3, hw: float, hh: float, lv: int, seed: int) -> void:
	var u := Vector3(0, 0, 1).cross(n).normalized(); var rng := RandomNumberGenerator.new(); rng.seed = seed
	var fr := Color("#2a2522") if lv == 2 else Color("#c9b89a")
	var c0 := p + n * 0.02
	var lo := c0 - u * (hw + 0.12) - Vector3(0, 0, hh + 0.12); var hi := c0 + u * (hw + 0.12) + Vector3(0, 0, hh + 0.12) + n * 0.08
	mk.rbox("wood_l", minf(lo.x, hi.x), minf(lo.y, hi.y), lo.z, maxf(lo.x, hi.x), maxf(lo.y, hi.y), hi.z, 0.02, fr, 0)
	var f := c0 + n * 0.085
	mk.patch("canvas", f, u * hw, Vector3(0, 0, hh), Color("#efe9dd"))
	var pal := [Color("#d9825b"), Color("#2f4a5a"), Color("#e2c27a"), Color("#8aa39b"), Color("#c45a4a"), Color("#3b3b46")]
	for k in 5:
		var cx := rng.randf_range(-0.6, 0.6) * hw; var cz := rng.randf_range(-0.55, 0.55) * hh
		var sx := rng.randf_range(0.15, 0.45) * hw; var sz := rng.randf_range(0.15, 0.45) * hh
		mk.patch("canvas", f + n * (0.002 + k * 0.001) + u * cx + Vector3(0, 0, cz), u * sx, Vector3(0, 0, sz), pal[rng.randi() % pal.size()])
	if lv == 2: mk.quad("glass", c0 + n * 0.09 - u * hw - Vector3(0, 0, hh), c0 + n * 0.09 + u * hw - Vector3(0, 0, hh), c0 + n * 0.09 + u * hw + Vector3(0, 0, hh), c0 + n * 0.09 - u * hw + Vector3(0, 0, hh), Color(1, 1, 1))

# a potted plant: a snake plant (its tall blades), or (the penthouse) a fiddle-leaf fig
static func _plant(mk: Mk, p: Vector3, lv: int) -> void:
	var rng := RandomNumberGenerator.new(); rng.seed = int(p.x * 13 + p.y * 7)
	var pot := Color("#b5653d") if lv == 1 else Color("#e9e6df")
	var ph := 1.1 if lv == 1 else 1.4; var pr := 0.42 if lv == 1 else 0.55
	mk.lathe("gloss" if lv == 2 else "matte", p.x, p.y, PackedVector2Array([Vector2(0.0, 0.0), Vector2(pr * 0.78, 0.0), Vector2(pr * 0.8, 0.04), Vector2(pr, ph - 0.1), Vector2(pr * 1.05, ph - 0.08), Vector2(pr * 1.05, ph), Vector2(pr * 0.92, ph), Vector2(pr * 0.92, ph - 0.08)]), pot, 18, 0)
	mk.cyl("matte", p.x, p.y, ph - 0.14, ph - 0.13, pr * 0.92, pr * 0.92, Color("#3a2a1e"), 18)
	if lv == 1:
		for k in 11:
			var a := k * 2.4 + rng.randf_range(-0.3, 0.3); var r := rng.randf_range(0.0, pr * 0.6)
			var b := Vector3(p.x + cos(a) * r, p.y + sin(a) * r, ph - 0.13); var h := rng.randf_range(1.4, 2.6)
			var lean := Vector3(cos(a), sin(a), 0) * rng.randf_range(0.1, 0.35)
			var side := Vector3(-sin(a + 0.8), cos(a + 0.8), 0) * 0.09
			var c := Color("#2f5a2e").lerp(Color("#5d7f3a"), rng.randf())
			var tip := b + lean + Vector3(0, 0, h)
			for s: float in [1.0, -1.0]:
				mk.oquad("leaf", b - side, b + side, b + side * 0.8 + lean * 0.5 + Vector3(0, 0, h * 0.5), b - side * 0.8 + lean * 0.5 + Vector3(0, 0, h * 0.5), c, side.cross(Vector3(0, 0, 1)) * s)
				mk.oquad("leaf", b - side * 0.8 + lean * 0.5 + Vector3(0, 0, h * 0.5), b + side * 0.8 + lean * 0.5 + Vector3(0, 0, h * 0.5), tip, tip, c, side.cross(Vector3(0, 0, 1)) * s)
	else:   # the fig: a trunk, branches, big round leaves
		var trunk := [Vector3(p.x, p.y, ph - 0.13), Vector3(p.x + 0.05, p.y, ph + 1.2), Vector3(p.x - 0.04, p.y + 0.05, ph + 2.6), Vector3(p.x, p.y, ph + 4.2)]
		mk.tube("wood", trunk, 0.05, Color("#6b5240"), 6)
		for k in 34:
			var t := rng.randf_range(0.25, 1.0); var a := k * 2.39996
			var at: Vector3 = (trunk[1] as Vector3).lerp(trunk[3], t)
			var out := Vector3(cos(a), sin(a), 0); var len := rng.randf_range(0.35, 0.85) * (1.2 - t * 0.5)
			var c := at + out * len + Vector3(0, 0, rng.randf_range(-0.1, 0.3))
			mk.tube("wood", [at, c], 0.012, Color("#5d6b3a"), 3)
			var lw := rng.randf_range(0.22, 0.32); var ll := rng.randf_range(0.5, 0.75)
			var up := (out * 0.6 + Vector3(0, 0, 0.8)).normalized(); var sd := out.cross(Vector3(0, 0, 1)).normalized()
			var nrm := sd.cross(up); var col := Color("#2c5a2a").lerp(Color("#4e7f36"), rng.randf())
			for s: float in [1.0, -1.0]:
				mk.oquad("leaf", c, c + up * ll * 0.45 + sd * lw, c + up * ll, c + up * ll * 0.45 - sd * lw, col, nrm * s)
