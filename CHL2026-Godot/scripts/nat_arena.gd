# The arena in a game, drawn by Godot for the C++ game (the full game: game.gd, natives.gd): the ice and its paint,
# the boards with their kick plate, rail and ads, the glass on its stanchions, the two nets, the stands - two bowls of
# stepped rows with aisles, a seat for everyone and a crowd of 3D fans in them (a few thousand, each with their own
# looks, who they cheer for and how keen they are), the ribbon board between the bowls, the suites, the roof with its
# lights and the scoreboard over centre ice - and under the polished ice, all of it that stands on the ice mirrored.
#
# It is the game's own rink (game.h's Rink, sk_draw3d.cpp: 200 x 85 ft, 28 ft corners, the same outline, boards,
# glass and bowls the game drew), built once in the game's space (feet, x along the rink, y across, z up) and drawn
# with the game's camera (chl.gdshaderinc), so the game's own drawing on and round it (the centre-ice logo, rings,
# shadows, the benches, the goal lamps, the camera flashes in the stands) lands where it always did.
#
# Each frame (update): the camera's eye, the puck, the teams' colours and the crowd's mood from the game
# (natworld.h NatArena); the fans follow the puck and go up for a goal (fan_nat.gdshader); the stands are drawn in
# pieces, and only the pieces the camera sees, the near ones with the finer fans.
extends Node3D

const L := 200.0
const WD := 85.0
const CR := 28.0
const CY := 42.5
const GL := 11.0
const BH := 3.6             # the boards (game.h SK_BH)
const GH := 5.5             # the glass over them
const POST := 4.1
const NETD := 2.6
const PZ := 2.92
const VZ := 1.7
const ZUP := Vector3(0, 0, 1)   # (up, in the game's space - not Godot's Vector3.UP)
const BIG := AABB(Vector3(-5e3, -5e3, -5e3), Vector3(1e4, 1e4, 1e4))

const ARENA_SH := preload("res://shaders/arena_nat.gdshader")
const ALPHA_SH := preload("res://shaders/arena_alpha.gdshader")
const ICE_SH := preload("res://shaders/ice_nat.gdshader")
const FAN_SH := preload("res://shaders/fan_nat.gdshader")
const NET_SH := preload("res://shaders/net_nat.gdshader")
const NETR_SH := preload("res://shaders/net_refl.gdshader")
const LED_SH := preload("res://shaders/led_nat.gdshader")
const NatFx := preload("res://scripts/nat_fx.gd")

# the arena atlas's pictures (tex_uv.h: u0 v0 u1 v1)
const TA_ADS := Vector4(0.007812, 0.404297, 0.5, 0.486328)
const TA_RIBBON := Vector4(0.007812, 0.367188, 0.507812, 0.390625)
const TA_LOGO := Vector4(0.527344, 0.322266, 0.777344, 0.572266)
const TA_SCRATCH := Vector4(0.527344, 0.058594, 0.777344, 0.308594)

# the bowls: from (d0 out from the boards, z0 up) to (d1, z1), in rows - the lower bowl up to a walkway, the upper
# deck over it with the ribbon board along its front (sk_draw3d.cpp drawCrowdFlashes uses the same numbers)
const LOWER := {"d0": 1.3, "d1": 25.0, "z0": 4.0, "z1": 20.2, "rows": 8, "fill": 0.93}
const WALK := 28.0          # the walkway behind the lower bowl, to the upper deck's front
const RIB := [26.0, 28.6]   # the ribbon board (under the upper deck's front)
const UPPER := {"d0": 28.0, "d1": 54.0, "z0": 28.6, "z1": 45.5, "rows": 8, "fill": 0.88}
const ROOF := 78.0
const LIGHTS := 74.0        # the roof's lights (the ice mirrors them: ice_nat.gdshader)
const SEAT_W := 2.15        # a seat's width (the fans are drawn bigger than life, like the players)
const FAN_S := 1.22         # how much bigger
const AISLES := 16          # aisles round the bowl
const CHUNK := 2            # outline pieces to a chunk of the stands (and each bowl's front rows and back rows apart)

var data_dir := ""          # (where the data pack's arena.png is)
var O := PackedVector2Array()     # the rink's outline (sk_draw3d.cpp rinkOutline), counter-clockwise
var EN := PackedVector2Array()    # each piece's way out
var VN := PackedVector2Array()    # each corner's way out (mitred, so the stands meet with no gaps)
var CUM := PackedFloat32Array()   # how far round the outline each corner is
var per := 0.0
var atlas: Texture2D
var scratch: Texture2D
var fan_mat: ShaderMaterial
var seat_mat: ShaderMaterial
var lit_mats := []          # (the materials with the home colour in them)
var bench_mats := []        # (each bench's padding: the game's team 0's, team 1's)
var lamp_mats := []         # (each goal lamp's dome: lit by nat_fx.gd)
var fx: Node3D              # what's painted on the ice for you, the puck, the lamps' light, the flashes, the snow (nat_fx.gd)
var _crest_tex: Texture2D
var chunks := []
var ice_mat: ShaderMaterial
var nets := []              # (each net: its materials, its bottle, how high its last goal went in)
var led_mats := []          # (the boards' LED ads, and their reflection)
var led := {"on": false, "k": -1, "until": 0.0, "goal": -2, "wipe": 1e4, "names": ["HOME", "AWAY"], "cols": []}
var mood := Vector4.ZERO
var tm := 0.0
var built := false
var _cols := PackedFloat32Array()
var _empty := -1
var pose := -1.0            # (tests: every fan in one pose)

# ---------------------------------------------------------------- geometry
class Geo:
	var v := PackedVector3Array(); var n := PackedVector3Array(); var c := PackedColorArray(); var uv := PackedVector2Array(); var uv2 := PackedVector2Array()
	var e2 := Vector2(0, 1)    # (UV2 for what's added next: glow, shade - or a fan's part and look)
	var ao := 1.0
	var tag := 0.0             # (UV.y of what tube/ell add: a fan's optional parts - fan_nat.gdshader)
	func tri(a: Vector3, b: Vector3, d: Vector3, nn: Vector3, col: Color, ua := Vector2.ZERO, ub := Vector2.ZERO, ud := Vector2.ZERO) -> void:
		v.append(a); v.append(b); v.append(d)
		for k in 3: n.append(nn); c.append(col); uv2.append(e2)
		uv.append(ua); uv.append(ub); uv.append(ud)
	func quad(a: Vector3, b: Vector3, d: Vector3, e: Vector3, nn: Vector3, col: Color, u := PackedVector2Array()) -> void:
		if u.size() < 4: u = PackedVector2Array([Vector2(ao, tag), Vector2(ao, tag), Vector2(ao, tag), Vector2(ao, tag)])
		tri(a, b, d, nn, col, u[0], u[1], u[2]); tri(a, d, e, nn, col, u[0], u[2], u[3])
	func vtx(p: Vector3, nn: Vector3, col: Color, u: Vector2) -> void:
		v.append(p); n.append(nn); c.append(col); uv.append(u); uv2.append(e2)
	# a box: m its frame, h half its size
	func box(m: Transform3D, h: Vector3, col: Color) -> void:
		var B := m.basis
		for ax in 3:
			for sg in [-1.0, 1.0]:
				var f := Vector3.ZERO; f[ax] = sg
				var a1 := Vector3.ZERO; a1[(ax + 1) % 3] = 1.0; var a2 := Vector3.ZERO; a2[(ax + 2) % 3] = 1.0
				var cen: Vector3 = f * h[ax]; var u1: Vector3 = a1 * h[(ax + 1) % 3]; var u2: Vector3 = a2 * h[(ax + 2) % 3]
				var p := [cen - u1 - u2, cen + u1 - u2, cen + u1 + u2, cen - u1 + u2]
				var nn := (B * f).normalized()
				quad(m * (p[0] as Vector3), m * (p[1] as Vector3), m * (p[2] as Vector3), m * (p[3] as Vector3), nn, col)
	# a tube from a to b (radii ra, rb), sides round
	func tube(a: Vector3, b: Vector3, ra: float, rb: float, sides: int, col: Color) -> void:
		var d := (b - a).normalized(); var hint := Vector3(0, 0, 1) if absf(d.z) < 0.9 else Vector3(1, 0, 0)
		var u := d.cross(hint).normalized(); var w := d.cross(u)
		for k in sides:
			var a0 := TAU * k / sides; var a1 := TAU * (k + 1) / sides
			var n0 := u * cos(a0) + w * sin(a0); var n1 := u * cos(a1) + w * sin(a1)
			vtx(a + n0 * ra, n0, col, Vector2(ao, tag)); vtx(b + n0 * rb, n0, col, Vector2(ao, tag)); vtx(b + n1 * rb, n1, col, Vector2(ao, tag))
			vtx(a + n0 * ra, n0, col, Vector2(ao, tag)); vtx(b + n1 * rb, n1, col, Vector2(ao, tag)); vtx(a + n1 * ra, n1, col, Vector2(ao, tag))
	# an ellipsoid: c its middle, r its radii (along the frame's axes), st rings, sl round
	func ell(c0: Vector3, r: Vector3, st: int, sl: int, col: Color, B := Basis.IDENTITY) -> void:
		var P := []
		for i in st + 1:
			var th := PI * i / st; var row := []
			for j in sl + 1:
				var ph := TAU * j / sl
				var nl := Vector3(sin(th) * cos(ph), sin(th) * sin(ph), cos(th))
				row.append([c0 + B * (nl * r), (B * Vector3(nl.x / r.x, nl.y / r.y, nl.z / r.z)).normalized()])
			P.append(row)
		for i in st:
			for j in sl:
				var q := [P[i][j], P[i + 1][j], P[i + 1][j + 1], P[i][j + 1]]
				for k in [0, 1, 2, 0, 2, 3]: vtx(q[k][0], q[k][1], col, Vector2(ao, tag))
	# a tube along a path (rings at every point; UV: x how far along, y round it - y = 0.25 faces ref's way)
	func sweep(pts: Array, r: float, sides: int, col: Color, ref: Vector3) -> void:
		var rings := []; var s := 0.0
		for i in pts.size():
			var p: Vector3 = pts[i]
			if i > 0: s += p.distance_to(pts[i - 1])
			var t: Vector3 = ((pts[mini(i + 1, pts.size() - 1)] as Vector3) - (pts[maxi(i - 1, 0)] as Vector3)).normalized()
			var b := (ref - t * ref.dot(t)); if b.length() < 1e-4: b = t.cross(Vector3(1, 0, 0) if absf(t.x) < 0.9 else Vector3(0, 1, 0))
			b = b.normalized(); var nn := b.cross(t).normalized()
			var ring := []
			for k in sides + 1:
				var th := TAU * k / sides; var o := nn * cos(th) + b * sin(th)
				ring.append([p + o * r, o, Vector2(s, float(k) / sides)])
			rings.append(ring)
		for i in pts.size() - 1:
			for k in sides:
				var q := [rings[i][k], rings[i + 1][k], rings[i + 1][k + 1], rings[i][k + 1]]
				for j in [0, 1, 2, 0, 2, 3]: vtx(q[j][0], q[j][1], col, q[j][2])
	func mesh() -> ArrayMesh:
		var a := []; a.resize(Mesh.ARRAY_MAX)
		a[Mesh.ARRAY_VERTEX] = v; a[Mesh.ARRAY_NORMAL] = n; a[Mesh.ARRAY_COLOR] = c; a[Mesh.ARRAY_TEX_UV] = uv; a[Mesh.ARRAY_TEX_UV2] = uv2
		var m := ArrayMesh.new(); if v.size() > 0: m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a)
		return m

static func hexc(h: String, lit := 1.0) -> Color: var c := Color(h); c.a = lit; return c

func _mat(sh: Shader, params := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new(); m.shader = sh
	for k in params: m.set_shader_parameter(k, params[k])
	if atlas: m.set_shader_parameter("atlas", atlas)
	return m

func _put(g: Geo, m: ShaderMaterial, mirrored := false, prio := 0) -> MeshInstance3D:
	var mi := MeshInstance3D.new(); mi.mesh = g.mesh(); mi.material_override = m; mi.custom_aabb = BIG
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(mi)
	if prio != 0: m.render_priority = prio
	if mirrored:   # (its reflection under the ice: the same mesh, drawn upside down below it)
		var r := MeshInstance3D.new(); r.mesh = mi.mesh; var rm: ShaderMaterial = m.duplicate(); rm.set_shader_parameter("mirror", 1.0)
		r.material_override = rm; r.custom_aabb = BIG; r.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(r)
		m.set_meta("mirror_mat", rm)
	return mi

# ---------------------------------------------------------------- the rink's outline (sk_draw3d.cpp rinkOutline)
func _outline() -> void:
	var o := PackedVector2Array(); var n := 8
	for c in [[L - CR, CR, -PI / 2], [L - CR, WD - CR, 0.0], [CR, WD - CR, PI / 2], [CR, CR, PI]]:
		for i in n + 1:
			var a: float = c[2] + i * (PI / 2) / n
			o.append(Vector2(c[0] + cos(a) * CR, c[1] + sin(a) * CR))
	O = PackedVector2Array()
	for i in o.size():
		var a := o[i]; var b := o[(i + 1) % o.size()]; var k := maxi(1, ceili(a.distance_to(b) / 10.0))
		for j in k: O.append(a + (b - a) * (float(j) / k))
	var m := O.size(); var cen := Vector2(L / 2, CY); EN.resize(m); VN.resize(m); CUM.resize(m + 1); per = 0.0
	for i in m:
		var a := O[i]; var b := O[(i + 1) % m]; var e := Vector2(b.y - a.y, -(b.x - a.x)).normalized()
		if e.dot((a + b) / 2 - cen) < 0: e = -e
		EN[i] = e; CUM[i] = per; per += a.distance_to(b)
	CUM[m] = per
	for i in m:
		var p := EN[(i + m - 1) % m]; var q := EN[i]; var mm := p + q
		if mm.length() < 1e-6: mm = q
		mm = mm.normalized(); VN[i] = mm / maxf(0.5, mm.dot(q))

func P(i: int, d: float, z: float) -> Vector3:
	var k := i % O.size(); return Vector3(O[k].x + VN[k].x * d, O[k].y + VN[k].y * d, z)

func _bench(i: int) -> bool:
	var m := O.size(); var mx := (O[i % m].x + O[(i + 1) % m].x) / 2
	return EN[i % m].y > 0.9 and mx > L / 2 - 43 and mx < L / 2 + 43

# ---------------------------------------------------------------- building it
func build() -> void:
	if built: return
	built = true
	_outline()
	var img := Image.new()
	if data_dir != "" and img.load(data_dir + "pack/arena.png") == OK:
		var w := img.get_width(); var h := img.get_height()
		var sc := img.get_region(Rect2i(int(TA_SCRATCH.x * w + 0.5), int(TA_SCRATCH.y * h + 0.5), int((TA_SCRATCH.z - TA_SCRATCH.x) * w + 0.5), int((TA_SCRATCH.w - TA_SCRATCH.y) * h + 0.5)))
		sc.generate_mipmaps(); scratch = ImageTexture.create_from_image(sc)
		img.generate_mipmaps(); atlas = ImageTexture.create_from_image(img)
	var t0 := Time.get_ticks_msec()
	_ice(); _boards(); _net(0); _net(1); _stands(); _benches(); _lamps(); _roof(); var t1 := Time.get_ticks_msec(); _crowd(); _shadows()
	fx = NatFx.new(); fx.arena = self; add_child(fx)
	print("CHL arena: built in ", Time.get_ticks_msec() - t0, " ms (the crowd ", Time.get_ticks_msec() - t1, ")")

# the home team's crest at centre ice (natives.gd: the picture its sweaters wear), painted under the ice
func ice_crest(tex: Texture2D) -> void:
	if tex == _crest_tex: return
	_crest_tex = tex
	if ice_mat: ice_mat.set_shader_parameter("crest", tex); ice_mat.set_shader_parameter("has_crest", 1.0 if tex else 0.0)

func _ice() -> void:
	var g := Geo.new(); var c := Vector3(L / 2, CY, 0)
	for i in O.size():
		var a := O[i]; var b := O[(i + 1) % O.size()]
		g.tri(c, Vector3(a.x, a.y, 0), Vector3(b.x, b.y, 0), ZUP, Color.WHITE)
	ice_mat = _mat(ICE_SH, {"use_tex": 1.0 if atlas else 0.0, "scratch": scratch}); _put(g, ice_mat, false, -128)
	# under it, the floor the reflections stand on (sk_draw3d.cpp: a light grey-blue, well down)
	var f := Geo.new(); f.quad(Vector3(-1500, -1500, -16), Vector3(L + 1500, -1500, -16), Vector3(L + 1500, WD + 1500, -16), Vector3(-1500, WD + 1500, -16), ZUP, hexc("#bccbdb", 0.0))   # (wide: a low camera looks a long way under the ice)
	_put(f, _mat(ARENA_SH))

func _boards() -> void:
	var g := Geo.new(); var ads := Geo.new(); var gl := Geo.new(); var st := Geo.new(); var m := O.size()
	var white := hexc("#f8fafc"); var kick := hexc("#f2c230"); var rail := hexc("#d43a3a")
	for i in m:
		var a := O[i]; var b := O[(i + 1) % m]; var e := Vector3(EN[i].x, EN[i].y, 0); var inn := -e
		var A := func(z: float, d: float) -> Vector3: return Vector3(a.x, a.y, z) + e * d
		var B := func(z: float, d: float) -> Vector3: return Vector3(b.x, b.y, z) + e * d
		g.quad(A.call(0.0, 0.0), B.call(0.0, 0.0), B.call(BH, 0.0), A.call(BH, 0.0), inn, white)                          # the boards
		g.quad(A.call(0.0, -0.06), B.call(0.0, -0.06), B.call(0.9, -0.06), A.call(0.9, -0.06), inn, kick)   # the kick plate
		g.quad(A.call(BH - 0.16, -0.03), B.call(BH - 0.16, -0.03), B.call(BH, -0.03), A.call(BH, -0.03), inn, rail)   # the cap's lip
		g.quad(A.call(BH, -0.03), B.call(BH, -0.03), B.call(BH, 0.5), A.call(BH, 0.5), ZUP, rail)    # the top rail
		g.quad(A.call(BH, 0.5), B.call(BH, 0.5), B.call(BH - 0.3, 0.5), A.call(BH - 0.3, 0.5), e, rail)
		# the LED band, all the way round (UV: how far round, how far up)
		ads.quad(A.call(1.0, -0.07), B.call(1.0, -0.07), B.call(BH - 0.2, -0.07), A.call(BH - 0.2, -0.07), inn, hexc("#ffffff", 0.0),
			PackedVector2Array([Vector2(CUM[i], 0), Vector2(CUM[i + 1], 0), Vector2(CUM[i + 1], 1), Vector2(CUM[i], 1)]))
		var gu := PackedVector2Array([Vector2(CUM[i], 0), Vector2(CUM[i + 1], 0), Vector2(CUM[i + 1], GH), Vector2(CUM[i], GH)])   # (how far round, how high up it)
		gl.quad(A.call(BH, 0.12), B.call(BH, 0.12), B.call(BH + GH, 0.12), A.call(BH + GH, 0.12), inn, Color(200 / 255.0, 225 / 255.0, 245 / 255.0, 0.16), gu)   # the glass
		gl.quad(A.call(BH + GH - 0.12, 0.11), B.call(BH + GH - 0.12, 0.11), B.call(BH + GH + 0.05, 0.11), A.call(BH + GH + 0.05, 0.11), inn, Color(236 / 255.0, 244 / 255.0, 252 / 255.0, 0.5),
			PackedVector2Array([Vector2(CUM[i], -9), Vector2(CUM[i + 1], -9), Vector2(CUM[i + 1], -9), Vector2(CUM[i], -9)]))   # (its top edge: no panes' marks)
	# the stanchions: the glass is in panels, each held in a post about every 8 ft round the rink
	var ns := maxi(8, int(per / 8.0)); var step := per / ns; var acc := 0.0; var nxt := step * 0.5
	for i in m:
		var a := O[i]; var b := O[(i + 1) % m]; var sl := a.distance_to(b)
		var dir := Vector3(b.x - a.x, b.y - a.y, 0) / sl; var inn := -Vector3(EN[i].x, EN[i].y, 0)
		while nxt <= acc + sl:
			var p := Vector3(a.x, a.y, 0) + dir * (nxt - acc) + inn * -0.12
			var fr := Transform3D(Basis(dir, inn, ZUP), p + Vector3(0, 0, BH + GH * 0.5 - 0.02))
			st.box(fr, Vector3(0.12, 0.09, GH * 0.5), Color(226 / 255.0, 234 / 255.0, 242 / 255.0, 0.62))
			nxt += step
		acc += sl
	_put(g, _mat(ARENA_SH, {"kind": 1.0, "gloss": 0.35}), true)
	var lm := _mat(LED_SH, {"per": per}); _put(ads, lm, true); led_mats = [lm, lm.get_meta("mirror_mat")]
	for mi in get_children():   # (the boards and their reflection glow: broadcast.gd's glow camera sees layer 3)
		if mi is MeshInstance3D and (mi as MeshInstance3D).material_override in led_mats: (mi as MeshInstance3D).layers = 1 | 4
	_put(gl, _mat(ALPHA_SH, {"kind": 0.0}), false, -126)
	_put(st, _mat(ALPHA_SH, {"kind": 2.0}), false, -126)

# a net, the way an NHL one is built (the game's own size and shape: sk_draw3d.cpp drawNetGeo): the posts and crossbar
# one bent steel tube painted red, with the mesh laced round them; a white steel base frame and, inside it, the
# white pad; the top shelf's white frame and a padded centre post down the back; the mesh - white knotted cord,
# hanging (net_nat.gdshader) - from the pad up to the top shelf and across the roof; a white skirt inside along the
# bottom; flexible pegs under the posts; a water bottle on top (it flies off when a goal goes in). The mesh gives where
# a goal hits it and the net jiggles on its pegs (update: the game's NetBulge); all but the mesh mirrored in the ice.
const CELL := 0.33          # the mesh's cells (ft: real ones are 2.5 in; this rink is a third bigger than life)

func _net(side: int) -> void:
	var gx := GL if side == 0 else L - GL; var d := -1.0 if side == 0 else 1.0
	var hw := POST; var h := (PZ + 0.2) * VZ; var dp := NETD * 1.25; var r := 0.2
	var red := hexc("#d21f26"); var white := hexc("#eef1f5"); var padc := hexc("#e9edf2")
	var g := Geo.new(); var steel := Geo.new(); var lacing := Geo.new(); var skirt := Geo.new(); var mesh := Geo.new(); const N := 28
	var se := func(x: float) -> float: return signf(x) * pow(absf(x), 2.0 / 3.2)
	var base := []; var top := []; var bn := []
	for i in N + 1:
		var a := -PI / 2 + PI * i / N
		var cx: float = 0.0 if (i == 0 or i == N) else se.call(cos(a))
		var sy: float = -1.0 if i == 0 else (1.0 if i == N else se.call(sin(a)))
		base.append(Vector3(gx + d * dp * cx, CY + sy * hw, 0.3)); top.append(Vector3(gx + d * dp * 0.46 * cx, CY + sy * hw, h - 0.05))
	for i in N + 1:
		var tg: Vector3 = base[mini(N, i + 1)] - base[maxi(0, i - 1)]; var o := tg.cross(ZUP).normalized()
		if o.dot(Vector3(d, 0, 0) + Vector3(0, base[i].y - CY, 0) * 0.2) < 0: o = -o
		bn.append(o)
	var into := Vector3(d, 0, 0)
	# the posts and crossbar: one tube, bent round at the top corners, the mesh laced round its back
	var R := 0.38; var fp := [Vector3(gx, CY - hw, -0.05), Vector3(gx, CY - hw, h - R)]
	for k in range(1, 7):
		var a := PI - PI / 2 * k / 6.0; fp.append(Vector3(gx, CY - hw + R + R * cos(a), h - R + R * sin(a)))
	fp.append(Vector3(gx, CY + hw - R, h))
	for k in range(1, 7):
		var a := PI / 2 - PI / 2 * k / 6.0; fp.append(Vector3(gx, CY + hw - R + R * cos(a), h - R + R * sin(a)))
	fp.append(Vector3(gx, CY + hw, -0.05))
	lacing.sweep(fp, r, 12, red, into)
	# the base frame (white steel, round the back on the ice) with the white pad inside it
	var bp := []
	for i in N + 1: bp.append((base[i] as Vector3) + (bn[i] as Vector3) * 0.22 + Vector3(0, 0, -0.17))
	steel.sweep(bp, 0.13, 8, white, ZUP)
	var rings := []
	for i in N + 1:
		var c0: Vector3 = base[i] + (bn[i] as Vector3) * -0.06 + Vector3(0, 0, -0.03); var ring := []
		for k in 9:
			var th := TAU * k / 8.0; var cs := cos(th); var sn := sin(th)
			var sx := signf(cs) * pow(absf(cs), 0.7); var sz := signf(sn) * pow(absf(sn), 0.7)
			ring.append([c0 + (bn[i] as Vector3) * (0.34 * sx) + Vector3(0, 0, 0.32 * sz), ((bn[i] as Vector3) * cs + Vector3(0, 0, sn)).normalized()])
		rings.append(ring)
	for i in N:
		for k in 8:
			var q := [rings[i][k], rings[i + 1][k], rings[i + 1][k + 1], rings[i][k + 1]]
			for j in [0, 1, 2, 0, 2, 3]: g.vtx(q[j][0], q[j][1], padc, Vector2(1, 0))
	# the top shelf's frame, and the centre post down the back (padded low down)
	var tp := []
	for i in N + 1: tp.append((top[i] as Vector3) + Vector3(0, 0, 0.02))
	steel.sweep(tp, 0.12, 8, white, ZUP)
	var tc: Vector3 = top[N / 2]; var bc: Vector3 = base[N / 2] + Vector3(-d * 0.25, 0, -0.1)
	steel.sweep([tc, bc], 0.13, 8, white, ZUP)
	g.tube(bc + (tc - bc) * 0.04, bc + (tc - bc) * 0.42, 0.25, 0.23, 10, padc); g.ell(bc + (tc - bc) * 0.42, Vector3(0.23, 0.23, 0.12), 3, 10, padc)
	# the pegs under the posts
	for p in [Vector3(gx, CY - hw, 0), Vector3(gx, CY + hw, 0)]:
		g.tube(p + Vector3(0, 0, 0.0), p + Vector3(0, 0, 0.42), 0.24, 0.23, 10, white); g.ell(p + Vector3(0, 0, 0.42), Vector3(0.23, 0.23, 0.05), 2, 10, white)
	# the skirt: white fabric inside along the bottom of the back and sides
	for i in range(1, N - 1):
		var vt := (1.45 - 0.3) / (h - 0.35)
		var a0: Vector3 = (base[i] as Vector3).lerp(top[i], vt) - (bn[i] as Vector3) * 0.12; var a1: Vector3 = (base[i + 1] as Vector3).lerp(top[i + 1], vt) - (bn[i + 1] as Vector3) * 0.12
		var b0: Vector3 = (base[i] as Vector3) - (bn[i] as Vector3) * 0.3 + Vector3(0, 0, 0.02); var b1: Vector3 = (base[i + 1] as Vector3) - (bn[i + 1] as Vector3) * 0.3 + Vector3(0, 0, 0.02)
		skirt.quad(b0, b1, a1, a0, -(bn[i] as Vector3), hexc("#f1f3f6"))
	# THE MESH: from the pad up to the top shelf (bowing out, hanging a little) and across the roof (sagging); UV: its
	# cells, UV2: where it's tied to the frame; COLOR.a: how much light gets in
	const V := 8
	var arcb := [0.0]; var arct := [0.0]
	for i in N:
		arcb.append(arcb[i] + (base[i + 1] as Vector3).distance_to(base[i])); arct.append(arct[i] + (top[i + 1] as Vector3).distance_to(top[i]))
	var wall := []   # [i][v] = [position, uv]
	for i in N + 1:
		var col := []; var u := float(i) / N
		for v in V + 1:
			var t := float(v) / V
			var p: Vector3 = ((base[i] as Vector3) + Vector3(0, 0, 0.3)).lerp(top[i], t)
			var hold := smoothstep(0.0, 0.2, u) * smoothstep(1.0, 0.8, u)
			p += (bn[i] as Vector3) * (0.13 * sin(PI * t) * hold) + Vector3(0, 0, -0.05 * sin(PI * t) * hold)
			var su: float = lerpf(arcb[i], arct[i], t) / CELL; var sv := t * ((base[i] as Vector3) + Vector3(0, 0, 0.3)).distance_to(top[i]) / CELL
			col.append([p, Vector2(su, sv), Vector2(t, u), lerpf(0.55, 1.0, t)])
		wall.append(col)
	for i in N:
		for v in V:
			var q := [wall[i][v], wall[i + 1][v], wall[i + 1][v + 1], wall[i][v + 1]]
			var nn: Vector3 = ((bn[i] as Vector3) + (bn[i + 1] as Vector3)).normalized()
			for j in [0, 1, 2, 0, 2, 3]:
				mesh.e2 = q[j][2]; mesh.vtx(q[j][0], nn, Color(1, 1, 1, q[j][3]), q[j][1])
	const RV := 4
	var roof := []
	for i in N + 1:
		var col := []; var u := float(i) / N
		for v in RV + 1:
			var t := float(v) / RV
			var c0 := Vector3(gx, (top[i] as Vector3).y, h); var p: Vector3 = c0.lerp(top[i], t)
			p.z -= 0.15 * sin(PI * t) * pow(sin(PI * u), 0.6)
			col.append([p, Vector2(p.y / CELL, absf(p.x - gx) / CELL), Vector2(t, u), 0.95])
		roof.append(col)
	for i in N:
		for v in RV:
			var q := [roof[i][v], roof[i + 1][v], roof[i + 1][v + 1], roof[i][v + 1]]
			for j in [0, 1, 2, 0, 2, 3]:
				mesh.e2 = q[j][2]; mesh.vtx(q[j][0], ZUP, Color(1, 1, 1, q[j][3]), q[j][1])
	var ms := {"cord": 0.075}
	var fr := []; var nm := []
	var m0 := _mat(ARENA_SH, {"gloss": 0.35}); fr.append(m0); _put(g, m0, true)
	var m1 := _mat(ARENA_SH, {"kind": 4.0, "gloss": 0.4}); fr.append(m1); _put(steel, m1, true)
	var m2 := _mat(ARENA_SH, {"kind": 4.0, "gloss": 0.5, "lace": CELL}); fr.append(m2); _put(lacing, m2, true)
	var m3 := _mat(ARENA_SH, {"kind": 5.0, "gloss": 0.05}); fr.append(m3); _put(skirt, m3, true)
	var m4 := _mat(NET_SH, ms); nm.append(m4); var mmi := _put(mesh, m4, false, -126)
	var m5 := _mat(NETR_SH, ms); nm.append(m5); var rmi := MeshInstance3D.new(); rmi.mesh = mmi.mesh   # (the mesh in the ice)
	rmi.material_override = m5; rmi.custom_aabb = BIG; rmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(rmi)
	var mirrors := []   # (the frame in the ice: it jiggles too)
	for m in fr: mirrors.append(m.get_meta("mirror_mat"))
	# the water bottle, on the top shelf
	var bg := Geo.new(); bottle_geo(bg)
	var bmi := MeshInstance3D.new(); bmi.mesh = bg.mesh(); bmi.material_override = _mat(ARENA_SH, {"gloss": 0.8}); bmi.custom_aabb = BIG
	bmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(bmi)
	var shelf := Transform3D(Basis(ZUP, PI / 2 + 0.3), (top[N / 2 - 6] as Vector3) + Vector3(-d * 0.4, 0, 0.22))
	bmi.transform = shelf
	nets.append({"d": d, "h": h, "frame": fr + mirrors, "mesh": nm, "bottle": bmi, "shelf": shelf, "hz": 1.6, "t": 0.0})

# a squeeze bottle lying on its side (along x): see-through blue plastic, a white cap and its spout
static func bottle_geo(g: Geo) -> void:
	var plastic := hexc("#bcd5f2"); var cap := hexc("#f4f6f8")
	g.tube(Vector3(-0.42, 0, 0), Vector3(0.3, 0, 0), 0.17, 0.17, 10, plastic)
	g.ell(Vector3(-0.42, 0, 0), Vector3(0.04, 0.17, 0.17), 2, 10, plastic)
	g.tube(Vector3(0.3, 0, 0), Vector3(0.42, 0, 0), 0.17, 0.12, 10, cap)
	g.tube(Vector3(0.42, 0, 0), Vector3(0.52, 0, 0), 0.12, 0.11, 10, cap)
	g.tube(Vector3(0.52, 0, 0), Vector3(0.63, 0, 0), 0.04, 0.03, 6, cap)
	g.tube(Vector3(-0.2, 0, 0), Vector3(0.05, 0, 0), 0.172, 0.172, 10, hexc("#1e3a8a"))   # (a label)

# the stands: two bowls of stepped rows (a tread and a riser each), aisles with their steps, the ledge behind the
# glass, the wall behind the benches, the ribbon board and the upper deck's front, the suites, the walls to the roof
func _stands() -> void:
	var g := Geo.new(); var rib := Geo.new(); var suites := Geo.new(); var m := O.size()
	var conc := hexc("#111723"); var ledge := hexc("#1a2130"); var wall := hexc("#0c111c"); var tread := hexc("#262d39"); var riser := hexc("#191e28")
	var step_c := hexc("#3a4250"); var nose := hexc("#c9a227")
	for i in m:
		var e := Vector3(EN[i].x, EN[i].y, 0); var inn := -e; var bench := _bench(i)
		# the front: behind the boards, then the ledge behind the glass (or, behind the benches, the bench floor and a wall)
		var lo_r := 2 if bench else 0
		var dr0: float = LOWER.d0 + (LOWER.d1 - LOWER.d0) * lo_r / LOWER.rows; var zr0: float = LOWER.z0 + (LOWER.z1 - LOWER.z0) * lo_r / LOWER.rows
		if bench:
			g.quad(P(i, 0.45, 0.0), P(i + 1, 0.45, 0.0), P(i + 1, dr0, 0.0), P(i, dr0, 0.0), ZUP, hexc("#111827"))
			g.quad(P(i, dr0, -0.5), P(i + 1, dr0, -0.5), P(i + 1, dr0, zr0), P(i, dr0, zr0), inn, wall)
		else:
			g.quad(P(i, 0.45, -0.5), P(i + 1, 0.45, -0.5), P(i + 1, 0.45, BH - 0.2), P(i, 0.45, BH - 0.2), inn, conc)
			g.quad(P(i, 0.45, BH - 0.2), P(i + 1, 0.45, BH - 0.2), P(i + 1, dr0, BH - 0.2), P(i, dr0, BH - 0.2), ZUP, ledge)
			g.quad(P(i, dr0, BH - 0.2), P(i + 1, dr0, BH - 0.2), P(i + 1, dr0, zr0), P(i, dr0, zr0), inn, riser)
		for T in [LOWER, UPPER]:
			var n: int = T.rows; var r0 := lo_r if T == LOWER else 0
			for r in range(r0, n):
				var d0: float = T.d0 + (T.d1 - T.d0) * r / n; var d1: float = T.d0 + (T.d1 - T.d0) * (r + 1) / n
				var z0: float = T.z0 + (T.z1 - T.z0) * r / n; var z1: float = T.z0 + (T.z1 - T.z0) * (r + 1) / n
				var tc := tread.lerp(hexc("#2c3340"), 0.5 * (r % 2))
				g.quad(P(i, d0, z0), P(i + 1, d0, z0), P(i + 1, d1, z0), P(i, d1, z0), ZUP, tc)
				g.quad(P(i, d1, z0), P(i + 1, d1, z0), P(i + 1, d1, z1), P(i, d1, z1), inn, riser)
		# the walkway behind the lower bowl, its rail, and the upper deck's front over it: dark, then the ribbon board
		g.quad(P(i, LOWER.d1, LOWER.z1), P(i + 1, LOWER.d1, LOWER.z1), P(i + 1, WALK, LOWER.z1), P(i, WALK, LOWER.z1), ZUP, hexc("#2a303c"))
		g.quad(P(i, LOWER.d1 + 0.2, LOWER.z1), P(i + 1, LOWER.d1 + 0.2, LOWER.z1), P(i + 1, LOWER.d1 + 0.2, LOWER.z1 + 1.1), P(i, LOWER.d1 + 0.2, LOWER.z1 + 1.1), inn, hexc("#1b212c"))
		g.quad(P(i, LOWER.d1 + 0.2, LOWER.z1 + 1.1), P(i + 1, LOWER.d1 + 0.2, LOWER.z1 + 1.1), P(i + 1, LOWER.d1 + 0.45, LOWER.z1 + 1.1), P(i, LOWER.d1 + 0.45, LOWER.z1 + 1.1), ZUP, hexc("#5b6474"))
		g.quad(P(i, WALK, LOWER.z1), P(i + 1, WALK, LOWER.z1), P(i + 1, WALK, RIB[0]), P(i, WALK, RIB[0]), inn, hexc("#10141c"))
		g.quad(P(i, WALK, RIB[0]), P(i + 1, WALK, RIB[0]), P(i + 1, WALK - 0.6, RIB[0]), P(i, WALK - 0.6, RIB[0]), Vector3(0, 0, -1), hexc("#0c1016"))
		# (the picture runs on round the arena, 57 ft a time: a piece where it starts over is drawn in two)
		var u0 := fmod(CUM[i] / 57.0, 1.0); var u1 := u0 + (CUM[i + 1] - CUM[i]) / 57.0
		var cuts := [[0.0, u0, minf(u1, 1.0)]]
		if u1 > 1.0: cuts = [[0.0, u0, 1.0], [(1.0 - u0) / (u1 - u0), 0.0, u1 - 1.0]]
		rib.e2 = Vector2(1.0, 0.0)
		for k in cuts.size():
			var t0: float = cuts[k][0]; var t1: float = cuts[k + 1][0] if k + 1 < cuts.size() else 1.0
			var ua := 0.005; var ub := 0.935   # (the picture's whole words: its ends are cut-off halves)
			var ru0: float = TA_RIBBON.x + (TA_RIBBON.z - TA_RIBBON.x) * (ua + (ub - ua) * (cuts[k][1] as float)); var ru1: float = TA_RIBBON.x + (TA_RIBBON.z - TA_RIBBON.x) * (ua + (ub - ua) * (cuts[k][2] as float))
			var pa := P(i, WALK - 0.6, 0).lerp(P(i + 1, WALK - 0.6, 0), t0); var pb := P(i, WALK - 0.6, 0).lerp(P(i + 1, WALK - 0.6, 0), t1)
			rib.quad(pa + ZUP * RIB[0], pb + ZUP * RIB[0], pb + ZUP * RIB[1], pa + ZUP * RIB[1], inn, hexc("#ffffff", 0.0),
				PackedVector2Array([Vector2(ru0, TA_RIBBON.w), Vector2(ru1, TA_RIBBON.w), Vector2(ru1, TA_RIBBON.y), Vector2(ru0, TA_RIBBON.y)]))
		g.quad(P(i, WALK - 0.6, RIB[1]), P(i + 1, WALK - 0.6, RIB[1]), P(i + 1, WALK - 0.6, UPPER.z0 + 1.3), P(i, WALK - 0.6, UPPER.z0 + 1.3), inn, hexc("#141a24"))
		g.quad(P(i, WALK - 0.6, UPPER.z0 + 1.3), P(i + 1, WALK - 0.6, UPPER.z0 + 1.3), P(i + 1, UPPER.d0 + 0.5, UPPER.z0 + 1.3), P(i, UPPER.d0 + 0.5, UPPER.z0 + 1.3), ZUP, hexc("#202836"))
		# the walls up to the roof, with the suites' windows in a band
		g.quad(P(i, UPPER.d1, UPPER.z1), P(i + 1, UPPER.d1, UPPER.z1), P(i + 1, UPPER.d1, ROOF), P(i, UPPER.d1, ROOF), inn, wall)
		var s0 := CUM[i] / 3.2; var s1 := CUM[i + 1] / 3.2
		suites.quad(P(i, UPPER.d1 - 0.1, UPPER.z1 + 1.5), P(i + 1, UPPER.d1 - 0.1, UPPER.z1 + 1.5), P(i + 1, UPPER.d1 - 0.1, UPPER.z1 + 7.5), P(i, UPPER.d1 - 0.1, UPPER.z1 + 7.5), inn, hexc("#ffffff", 0.3),
			PackedVector2Array([Vector2(s0, 0), Vector2(s1, 0), Vector2(s1, 1), Vector2(s0, 1)]))
	# the aisles' steps: half a row high, with a yellow edge
	for k in AISLES:
		var s := (k + 0.5) * per / AISLES; var i := _seg_at(s); var t := (s - CUM[i]) / (CUM[i + 1] - CUM[i])
		if _bench(i): continue
		for T in [LOWER, UPPER]:
			var n: int = T.rows
			for r in n:
				var d0: float = T.d0 + (T.d1 - T.d0) * r / n; var d1: float = T.d0 + (T.d1 - T.d0) * (r + 1) / n
				var z0: float = T.z0 + (T.z1 - T.z0) * r / n; var z1: float = T.z0 + (T.z1 - T.z0) * (r + 1) / n
				var dm := (d0 + d1) * 0.5; var zm := (z0 + z1) * 0.5
				var c0 := P(i, dm, 0).lerp(P(i + 1, dm, 0), t); var c1 := P(i, d1, 0).lerp(P(i + 1, d1, 0), t)
				var tg := (P(i + 1, dm, 0) - P(i, dm, 0)).normalized() * 1.35
				var ou := Vector3(VN[i].x, VN[i].y, 0).lerp(Vector3(VN[(i + 1) % m].x, VN[(i + 1) % m].y, 0), t).normalized()
				g.quad(c0 - tg + Vector3(0, 0, zm), c0 + tg + Vector3(0, 0, zm), c1 + tg + Vector3(0, 0, zm), c1 - tg + Vector3(0, 0, zm), ZUP, step_c)
				g.quad(c0 - tg + Vector3(0, 0, z0), c0 + tg + Vector3(0, 0, z0), c0 + tg + Vector3(0, 0, zm), c0 - tg + Vector3(0, 0, zm), -ou, step_c.darkened(0.25))
				g.quad(c0 - tg + Vector3(0, 0, zm - 0.12) - ou * 0.01, c0 + tg + Vector3(0, 0, zm - 0.12) - ou * 0.01, c0 + tg + Vector3(0, 0, zm) - ou * 0.01, c0 - tg + Vector3(0, 0, zm) - ou * 0.01, -ou, nose)
				var d2 := d0 + 0.05; var c2 := P(i, d2, 0).lerp(P(i + 1, d2, 0), t)
				g.quad(c2 - tg + Vector3(0, 0, z0 + 0.005), c2 + tg + Vector3(0, 0, z0 + 0.005), c2 + tg + Vector3(0, 0, z0 + 0.005) + ou * 0.25, c2 - tg + Vector3(0, 0, z0 + 0.005) + ou * 0.25, ZUP, nose)
	_put(g, _mat(ARENA_SH, {"kind": 3.0, "gloss": 0.1}))
	if atlas: _put(rib, _mat(ARENA_SH, {"use_tex": 1.0}))
	_put(suites, _mat(ARENA_SH, {"kind": 2.0}))

func _seg_at(s: float) -> int:
	var lo := 0; var hi := O.size() - 1
	while lo < hi:
		var mid := (lo + hi + 1) / 2
		if CUM[mid] <= s: lo = mid
		else: hi = mid - 1
	return lo

# the benches (the far side, behind the boards: the home team's to the left of centre, the visitors' to the right - the
# game's own places, sk_draw3d.cpp natBench): a long seat on a dark frame, its padded top and a low padded back in the
# team's colour, the rubber floor, a shelf along the boards with the water bottles and towels, a door at each end; the
# players on them are the game's (natives.gd: kind 1)
func _benches() -> void:
	for ti in 2:
		var g := Geo.new(); var pad := Geo.new(); var x0 := L / 2 + (-40.0 if ti == 0 else 10.0); var x1 := x0 + 30.0; var yb := WD
		var dark := hexc("#1b1f27"); var rub := hexc("#0d1016"); var steel := hexc("#5b6472")
		g.quad(Vector3(x0, yb + 0.46, 0.04), Vector3(x1, yb + 0.46, 0.04), Vector3(x1, yb + 6.9, 0.04), Vector3(x0, yb + 6.9, 0.04), ZUP, rub)
		g.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 4.15, 0.8)), Vector3(15.0, 0.85, 0.8), dark)                         # the seat's frame
		pad.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 4.15, 1.68)), Vector3(15.0, 0.95, 0.09), Color(1, 1, 1))        # its padded top
		pad.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 5.18, 2.6)), Vector3(15.0, 0.12, 0.85), Color(1, 1, 1))         # the low back
		g.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 5.32, 1.7)), Vector3(15.0, 0.06, 1.7), dark)
		pad.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 6.86, 6.6)), Vector3(15.0, 0.04, 0.35), Color(0.85, 0.85, 0.85))   # a band of colour on the wall behind
		# the shelf along the boards, and on it the water bottles (a few white, a few clear blue) and folded towels
		g.box(Transform3D(Basis(), Vector3((x0 + x1) * 0.5, yb + 0.85, 2.95)), Vector3(15.0, 0.32, 0.05), steel)
		var k := 0; var x := x0 + 1.2
		while x < x1 - 1.0:
			if k % 5 == 2: g.box(Transform3D(Basis(), Vector3(x, yb + 0.85, 3.12)), Vector3(0.5, 0.25, 0.12), hexc("#e8edf3"))
			else:
				var c := hexc("#eef2f6") if k % 3 else hexc("#5aa7e0")
				g.tube(Vector3(x, yb + 0.8, 3.0), Vector3(x, yb + 0.8, 3.75), 0.13, 0.12, 8, c)
				g.tube(Vector3(x, yb + 0.8, 3.75), Vector3(x, yb + 0.8, 3.95), 0.09, 0.02, 6, hexc("#e2e6ea"))
			x += 1.35 if k % 5 != 1 else 2.6; k += 1
		# the doors: their hinges and handles in the boards' back
		for dx in [x0 + 1.0, x1 - 4.0]:
			g.box(Transform3D(Basis(), Vector3(dx, yb + 0.47, BH * 0.5)), Vector3(0.04, 0.02, BH * 0.45), steel)
			g.box(Transform3D(Basis(), Vector3(dx + 3.0, yb + 0.47, BH * 0.5)), Vector3(0.04, 0.02, BH * 0.45), steel)
			g.box(Transform3D(Basis(), Vector3(dx + 2.7, yb + 0.5, BH * 0.62)), Vector3(0.16, 0.05, 0.05), steel)
		_put(g, _mat(ARENA_SH))
		var pm := _mat(ARENA_SH, {"gloss": 0.45}); _put(pad, pm); bench_mats.append(pm)

# the goal lamps: on top of the glass behind each net, a black housing and a red dome (dark until a goal: nat_fx.gd
# lights it - lamp_lit)
func _lamps() -> void:
	for e in 2:
		var x := -0.45 if e == 0 else L + 0.45; var z := BH + GH + 0.02
		var g := Geo.new(); var d := Geo.new()
		g.box(Transform3D(Basis(), Vector3(x, CY, z + 0.2)), Vector3(0.5, 0.5, 0.2), hexc("#1b2230"))
		g.box(Transform3D(Basis(), Vector3(x, CY, z + 0.43)), Vector3(0.56, 0.56, 0.03), hexc("#0d121b"))
		for k in 4:   # (its cage: four thin bars over the dome)
			var a := k * PI / 2 + PI / 4; var o := Vector3(cos(a), sin(a), 0) * 0.52
			g.tube(Vector3(x, CY, z + 0.45) + o, Vector3(x, CY, z + 1.08) + o * 0.3, 0.025, 0.025, 4, hexc("#2a3140"))
		d.ell(Vector3(x, CY, z + 0.46), Vector3(0.48, 0.48, 0.56), 10, 14, Color(1, 1, 1, 0.0))
		_put(g, _mat(ARENA_SH, {"gloss": 0.5}))
		var dm := _mat(ARENA_SH, {"gloss": 0.9, "tint": Vector3(0.36, 0.08, 0.08)}); _put(d, dm); lamp_mats.append(dm)

func lamp_lit(e: int, k: float) -> void:
	if e < lamp_mats.size(): (lamp_mats[e] as ShaderMaterial).set_shader_parameter("tint", Vector3(0.36, 0.08, 0.08).lerp(Vector3(1.0, 0.42 + 0.45 * k, 0.38 + 0.4 * k), clampf(k * 1.4, 0.0, 1.0)))

# the roof: dark, its eight banks of lights (the ones the ice mirrors), the catwalks, the scoreboard over centre ice
func _roof() -> void:
	var g := Geo.new(); var lights := Geo.new(); var screen := Geo.new()
	g.quad(Vector3(-90, -90, ROOF), Vector3(L + 90, -90, ROOF), Vector3(L + 90, WD + 90, ROOF), Vector3(-90, WD + 90, ROOF), Vector3(0, 0, -1), hexc("#07090d", 0.0))
	for fx in [0.16, 0.39, 0.61, 0.84]:
		for fy in [0.27, 0.73]:
			var c := Vector3(L * fx, WD * fy, LIGHTS + 0.5)
			g.box(Transform3D(Basis.IDENTITY, c + Vector3(0, 0, 0.9)), Vector3(6.5, 4.0, 0.9), hexc("#161b24"))
			lights.e2 = Vector2(1.0, 0.0)
			lights.quad(c + Vector3(-6, -3.5, -0.05), c + Vector3(6, -3.5, -0.05), c + Vector3(6, 3.5, -0.05), c + Vector3(-6, 3.5, -0.05), Vector3(0, 0, -1), hexc("#f4f7ff", 0.0))
	for y in [WD * 0.27, WD * 0.73]: g.box(Transform3D(Basis.IDENTITY, Vector3(L / 2, y, LIGHTS + 2.6)), Vector3(L / 2 + 20, 1.2, 0.5), hexc("#1d232e"))
	for x in [L * 0.27, L * 0.5, L * 0.73]: g.box(Transform3D(Basis.IDENTITY, Vector3(x, CY, LIGHTS + 2.9)), Vector3(1.2, WD / 2 + 20, 0.5), hexc("#1d232e"))
	# the steel trusses the catwalks run along: a top and a bottom chord with the web zigzagging between them
	var tr := Geo.new(); var steel := hexc("#1e2531")
	var truss := func(a: Vector3, b: Vector3, zt: float, zb: float) -> void:
		var n := maxi(2, int(a.distance_to(b) / 7.0)); var top0 := a + ZUP * (zt - a.z); var top1 := b + ZUP * (zt - b.z)
		var bot0 := a + ZUP * (zb - a.z); var bot1 := b + ZUP * (zb - b.z)
		tr.tube(top0, top1, 0.28, 0.28, 5, steel); tr.tube(bot0, bot1, 0.24, 0.24, 5, steel)
		for k in n:
			var p0 := bot0.lerp(bot1, float(k) / n); var p1 := top0.lerp(top1, (k + 0.5) / n); var p2 := bot0.lerp(bot1, float(k + 1) / n)
			tr.tube(p0, p1, 0.13, 0.13, 4, steel); tr.tube(p1, p2, 0.13, 0.13, 4, steel)
	for x in [L * 0.27, L * 0.5, L * 0.73]: truss.call(Vector3(x, -60, 0), Vector3(x, WD + 60, 0), ROOF - 0.4, LIGHTS - 3.5)
	for y in [WD * 0.27 - 5.5, WD * 0.73 + 5.5]: truss.call(Vector3(-60, y, 0), Vector3(L + 60, y, 0), ROOF - 1.0, LIGHTS - 2.0)   # (beside the banks of lights, not under them)
	_put(tr, _mat(ARENA_SH, {"gloss": 0.15}))
	_put(g, _mat(ARENA_SH, {"gloss": 0.05}))
	_put(lights, _mat(ARENA_SH))
	_scoreboard()
	_banners()

# the scoreboard over centre ice, a modern centre-hung: four big screens leaning out over the ice in a dark bezel, an
# LED ring over them and another under them, a lower tier of smaller screens tipped down toward the ice, a lit ring
# round its foot, the housing on top with its speakers, the four cables it hangs from (its pictures: nat_board.gd)
const SB_B := 13.0          # (the screens' half width at their foot)
const SB_Z := [49.0, 59.2]  # (their foot and top)
const SB_LEAN := 1.1        # (how far their tops lean out)
var board: Node             # (nat_board.gd: what the screens show)
var board_mat: ShaderMaterial

func _scoreboard() -> void:
	board = preload("res://scripts/nat_board.gd").new(); add_child(board)
	var dark := Geo.new(); var scr := Geo.new(); scr.e2 = Vector2(1.0, 0.0)
	var cen := Vector3(L / 2, CY, 0); var z0: float = SB_Z[0]; var z1: float = SB_Z[1]
	var faces := [[Vector3(1, 0, 0), Vector3(0, 1, 0)], [Vector3(0, -1, 0), Vector3(1, 0, 0)], [Vector3(-1, 0, 0), Vector3(0, -1, 0)], [Vector3(0, 1, 0), Vector3(-1, 0, 0)]]
	var bez := hexc("#0a0d13"); var trim := hexc("#1b2230"); var vm := 400.0 / 512.0
	# a band of quads round a frustum: half widths b0 at z0 and b1 at z1 (each face a quad; uv: [u0, u1, v0, v1] for a picture)
	var band := func(gg: Geo, b0: float, za: float, b1: float, zb: float, col: Color, uv: Array, inset: float) -> void:
		for f in faces:
			var nrm: Vector3 = f[0]; var rt: Vector3 = f[1]
			var bl := cen + nrm * b0 - rt * b0 + ZUP * za; var br := cen + nrm * b0 + rt * b0 + ZUP * za
			var tl := cen + nrm * b1 - rt * b1 + ZUP * zb; var tr := cen + nrm * b1 + rt * b1 + ZUP * zb
			var nn := (nrm * (zb - za) - ZUP * (b1 - b0)).normalized()
			if inset > 0.0:   # (a screen inside its bezel, a hair proud of it)
				var q := func(u: float, v: float) -> Vector3: return bl.lerp(br, u).lerp(tl.lerp(tr, u), v) + nn * 0.04
				bl = q.call(inset * 0.5, inset); br = q.call(1.0 - inset * 0.5, inset); tl = q.call(inset * 0.5, 1.0 - inset); tr = q.call(1.0 - inset * 0.5, 1.0 - inset)
			if uv.is_empty(): gg.quad(bl, br, tr, tl, nn, col)
			else:   # (turned: the game's camera shows the world mirrored)
				gg.quad(bl, br, tr, tl, nn, col, PackedVector2Array([Vector2(uv[1], uv[3]), Vector2(uv[0], uv[3]), Vector2(uv[0], uv[2]), Vector2(uv[1], uv[2])]))
	var B := SB_B; var Bt := SB_B + SB_LEAN
	band.call(dark, B, z0, Bt, z1, bez, [], 0.0)                                               # the bezel
	band.call(scr, B, z0, Bt, z1, Color.WHITE, [0.0, 1.0, 0.0, vm], 0.035)                      # the screens
	dark.quad(cen + Vector3(-Bt, -Bt, z1), cen + Vector3(Bt, -Bt, z1), cen + Vector3(Bt, Bt, z1), cen + Vector3(-Bt, Bt, z1), ZUP, trim)
	band.call(dark, Bt, z1, Bt, z1 + 0.35, trim, [], 0.0)
	band.call(dark, Bt - 0.5, z1 + 0.35, Bt - 0.5, z1 + 2.75, bez, [], 0.0)
	band.call(scr, Bt - 0.5, z1 + 0.5, Bt - 0.5, z1 + 2.6, Color.WHITE, [0.0, 1.0, vm, 456.0 / 512.0], 0.0)   # the ring over them
	band.call(dark, Bt - 0.5, z1 + 2.75, Bt - 0.8, z1 + 3.1, trim, [], 0.0)
	band.call(dark, B - 0.5, z0 - 2.6, B - 0.5, z0, bez, [], 0.0)
	band.call(scr, B - 0.5, z0 - 2.45, B - 0.5, z0 - 0.15, Color.WHITE, [0.0, 1.0, 456.0 / 512.0, 1.0], 0.0)  # the ring under them
	dark.quad(cen + Vector3(-B, -B, z0), cen + Vector3(-B, B, z0), cen + Vector3(B, B, z0), cen + Vector3(B, -B, z0), -ZUP, bez)
	# the lower tier: a dark collar, then smaller screens tipped down at the ice, and its foot with a lit ring
	var zl := z0 - 2.6
	band.call(dark, 9.2, zl - 1.6, 9.2, zl, bez, [], 0.0)
	band.call(dark, 6.6, zl - 7.6, 9.2, zl - 1.6, bez, [], 0.0)
	band.call(scr, 6.6, zl - 7.6, 9.2, zl - 1.6, Color.WHITE, [0.0, 1.0, 0.0, vm], 0.05)
	var glow := Geo.new(); glow.e2 = Vector2(1.0, 0.0)
	band.call(dark, 6.0, zl - 8.4, 6.6, zl - 7.6, trim, [], 0.0)
	band.call(glow, 6.0, zl - 8.25, 6.0, zl - 7.95, Color(0.85, 0.9, 1.0), [], 0.0)
	dark.quad(cen + Vector3(-6, -6, zl - 8.4), cen + Vector3(-6, 6, zl - 8.4), cen + Vector3(6, 6, zl - 8.4), cen + Vector3(6, -6, zl - 8.4), -ZUP, bez)
	# the housing on top, its speakers, the cables up to the roof
	var zh := z1 + 3.1
	dark.box(Transform3D(Basis.IDENTITY, cen + Vector3(0, 0, zh + 1.6)), Vector3(Bt - 1.4, Bt - 1.4, 1.6), hexc("#11161f"))
	for k in 4:
		var dd := Vector3(1, 0, 0).rotated(ZUP, k * PI / 2 + PI / 4) * (Bt - 3.2)
		var sp := Transform3D(Basis(ZUP, k * PI / 2 + PI / 4) * Basis(Vector3(0, 1, 0), 0.35), cen + dd + Vector3(0, 0, zh + 4.6))
		dark.box(sp, Vector3(1.5, 1.2, 1.6), hexc("#1a1f29"))
		dark.box(sp * Transform3D(Basis.IDENTITY, Vector3(1.52, 0, 0)), Vector3(0.02, 1.05, 1.4), hexc("#2a303b"))
	for sx in [-1.0, 1.0]:
		for sy in [-1.0, 1.0]: dark.tube(cen + Vector3(sx * (Bt - 2.0), sy * (Bt - 2.0), zh + 3.2), cen + Vector3(sx * (Bt - 4.0), sy * (Bt - 4.0), ROOF), 0.16, 0.16, 5, hexc("#262c37"))
	_put(dark, _mat(ARENA_SH, {"gloss": 0.35}))
	_put(glow, _mat(ARENA_SH))
	board_mat = ShaderMaterial.new(); board_mat.shader = preload("res://shaders/board_nat.gdshader"); board_mat.set_shader_parameter("pic", board.texture())
	_put(scr, board_mat)

# the banners in the rafters over each end: the home club's championships over one, its retired numbers over the
# other (nat_board.gd draws them), each on its rod hanging from the roof
func _banners() -> void:
	var g := Geo.new(); var rods := Geo.new()
	for i in 8:
		var e := 0 if i < 4 else 1; var k := i % 4
		var nrm := Vector3(1, 0, 0) if e == 0 else Vector3(-1, 0, 0); var rt := Vector3(0, 1, 0) if e == 0 else Vector3(0, -1, 0)
		var c := Vector3(-14.0 if e == 0 else L + 14.0, CY + (k - 1.5) * 12.5 * (1 if e == 0 else -1), 0)
		var hw := 3.3; var zt := 75.0; var zb := 60.0
		var u0 := (k * 128 + 4) / 512.0; var u1 := (k * 128 + 124) / 512.0; var v0 := ((i / 4) * 256 + 4) / 512.0; var v1 := ((i / 4) * 256 + 252) / 512.0
		g.quad(c - rt * hw + ZUP * zb, c + rt * hw + ZUP * zb, c + rt * hw + ZUP * zt, c - rt * hw + ZUP * zt, nrm, hexc("#ffffff", 0.6),
			PackedVector2Array([Vector2(u1, v1), Vector2(u0, v1), Vector2(u0, v0), Vector2(u1, v0)]))
		rods.tube(c - rt * (hw + 0.4) + ZUP * (zt + 0.15), c + rt * (hw + 0.4) + ZUP * (zt + 0.15), 0.09, 0.09, 5, hexc("#8a93a3"))
		for sd in [-1.0, 1.0]: rods.tube(c + rt * (hw * 0.8 * sd) + ZUP * (zt + 0.15), c + rt * (hw * 0.8 * sd) + ZUP * ROOF, 0.03, 0.03, 3, hexc("#59606c"))
	var bm := _mat(ARENA_SH, {"use_tex": 1.0, "gloss": 0.05}); bm.set_shader_parameter("atlas", board.banners()); _put(g, bm)
	_put(rods, _mat(ARENA_SH, {"gloss": 0.4}))

# ---------------------------------------------------------------- the players' shadows
# A camera straight down over the rink sees only the players (layer 2: natives.gd) and writes how high each point of
# them is (kit_native.gdshader); a second pass turns that into their shadows from the roof's eight banks of lights
# (shadow_acc.gdshader), which the ice lays over itself (ice_nat.gdshader). Both small, both once a frame.
const SH_AREA := Vector4(-5.0, -10.0, 210.0, 105.0)
var occ_vp: SubViewport
var sh_vp: SubViewport

func _shadows() -> void:
	occ_vp = SubViewport.new(); occ_vp.size = Vector2i(1024, 512); occ_vp.world_3d = get_world_3d(); occ_vp.transparent_bg = false
	occ_vp.msaa_3d = Viewport.MSAA_DISABLED; occ_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS; add_child(occ_vp)
	var cam := Camera3D.new(); cam.projection = Camera3D.PROJECTION_ORTHOGONAL; cam.size = SH_AREA.w; cam.near = 1.0; cam.far = 160.0
	cam.cull_mask = 2; var env := Environment.new(); env.background_mode = Environment.BG_COLOR; env.background_color = Color.BLACK; cam.environment = env
	occ_vp.add_child(cam); cam.position = Vector3(SH_AREA.x + SH_AREA.z / 2, SH_AREA.y + SH_AREA.w / 2, 120.0); cam.current = true
	sh_vp = SubViewport.new(); sh_vp.size = Vector2i(512, 256); sh_vp.disable_3d = true; sh_vp.transparent_bg = false
	sh_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS; add_child(sh_vp)
	var cr := ColorRect.new(); cr.size = Vector2(512, 256); var sm := ShaderMaterial.new(); sm.shader = preload("res://shaders/shadow_acc.gdshader")
	sm.set_shader_parameter("occ", occ_vp.get_texture()); sm.set_shader_parameter("area", SH_AREA); cr.material = sm; sh_vp.add_child(cr)
	ice_mat.set_shader_parameter("shade_tex", sh_vp.get_texture()); ice_mat.set_shader_parameter("shade_area", SH_AREA); ice_mat.set_shader_parameter("use_shade", 1.0)

func shown(on: bool) -> void:   # (natives.gd: in a game or not - the shadows' cameras only run in one)
	visible = on
	for vp in [occ_vp, sh_vp]:
		if vp: (vp as SubViewport).render_target_update_mode = SubViewport.UPDATE_ALWAYS if on else SubViewport.UPDATE_DISABLED

# ---------------------------------------------------------------- the crowd
# a fan, seated (feet: x toward the ice, y to his left, z up from the seat; UV2: x the part, y the look; UV.x shade,
# UV.y a part only some fans have - fan_nat.gdshader shows it or folds it away)
# parts: 0 torso, 1 head, 2 hair, 3 cap, 4/5 left upper arm/forearm, 6/7 right, 8/9 left thigh/shin, 10/11 right
# looks: 0 shirt, 1 its trim, 2 skin, 3 hair, 4 trousers, 5 shoes, 6 cap, 7 forearm (a sleeve or bare), 8 eyes,
#        9 mouth, 10 a sweater's sleeve stripes, 11 soles, 12 a sweater's hem stripe
# optional (UV.y): 1 long hair, 2 a beard, 3 a hoodie's hood
static func fan_mesh(lv: int) -> ArrayMesh:   # (lv: 2 up close, 1 a little way off, 0 far)
	var g := Geo.new(); var W := Color.WHITE; var hi := lv == 2
	var sides: int = [6, 7, 10][lv]
	var part := func(grp: int, look: int, ao: float, tag: float) -> void: g.e2 = Vector2(grp, look); g.ao = ao; g.tag = tag
	# the torso: rings up from the seat (z, middle x, half width, half depth, look of the band above): the seat of his
	# trousers, the hem (a sweater's stripes), the waist, the chest, broad shoulders, the collar
	var R := [[0.08, -0.08, 0.38, 0.29, 4], [0.34, -0.09, 0.42, 0.31, 4], [0.44, -0.095, 0.425, 0.31, 1], [0.54, -0.10, 0.42, 0.30, 0],
		[0.62, -0.10, 0.415, 0.295, 12], [0.70, -0.105, 0.41, 0.29, 0], [1.02, -0.12, 0.47, 0.30, 0], [1.34, -0.13, 0.55, 0.305, 0],
		[1.56, -0.13, 0.585, 0.29, 0], [1.72, -0.125, 0.52, 0.25, 0], [1.84, -0.115, 0.36, 0.2, 1], [1.93, -0.10, 0.2, 0.15, 1], [1.97, -0.10, 0.15, 0.13, 0]]
	if lv == 1: R = [R[0], R[1], R[2], R[3], R[6], R[7], R[8], R[9], R[11], R[12]]
	elif lv == 0: R = [[0.10, -0.10, 0.40, 0.30, 4], [0.45, -0.10, 0.41, 0.29, 0], [1.40, -0.13, 0.56, 0.30, 0], [1.70, -0.12, 0.52, 0.25, 0], [1.94, -0.10, 0.2, 0.15, 0]]
	var ring := func(rr: Array, k: int) -> Array:
		var th := TAU * k / sides; var c := cos(th); var s := sin(th)
		var sx := signf(c) * pow(absf(c), 0.8); var sy := signf(s) * pow(absf(s), 0.8)
		return [Vector3(rr[1] + rr[3] * sx, rr[2] * sy, rr[0]), Vector3(c / rr[3], s / rr[2], 0).normalized()]
	for j in R.size() - 1:
		part.call(0, R[j][4], 0.8 if j < 2 else (0.92 if j < 5 else 1.0), 0.0)
		for k in sides:
			var a0: Array = ring.call(R[j], k); var a1: Array = ring.call(R[j], k + 1); var b0: Array = ring.call(R[j + 1], k); var b1: Array = ring.call(R[j + 1], k + 1)
			for q in [a0, b0, b1, a0, b1, a1]: g.vtx(q[0], q[1], W, Vector2(g.ao, 0))
	part.call(0, 4, 0.75, 0.0)   # (the seat of the trousers)
	var cb := Vector3(R[0][1], 0, R[0][0])
	for k in sides:
		var a0: Array = ring.call(R[0], k); var a1: Array = ring.call(R[0], k + 1)
		for q in [[cb, Vector3(0, 0, -1)], a1, a0]: g.vtx(q[0], Vector3(0, 0, -1), W, Vector2(g.ao, 0))
	if lv >= 1: part.call(0, 2, 0.9, 0.0); g.tube(Vector3(-0.10, 0, 1.84), Vector3(-0.08, 0, 2.18), 0.135, 0.12, 7 if hi else 5, W)   # the neck
	if hi: part.call(0, 0, 0.85, 3.0); g.ell(Vector3(-0.36, 0, 1.96), Vector3(0.17, 0.33, 0.2), 4, 8, W)   # a hoodie's hood, down his back
	# the head: the skull and the jaw, a nose, ears, eyes, brows and a mouth up close; the hair, a cap and its brim
	part.call(1, 2, 1.0, 0.0)
	g.ell(Vector3(-0.06, 0, 2.47), Vector3(0.27, 0.24, 0.31), [3, 5, 6][lv], [4, 7, 9][lv], W)
	if lv == 1: g.ell(Vector3(0.205, 0, 2.43), Vector3(0.06, 0.045, 0.08), 2, 4, W)
	if hi:
		g.ell(Vector3(0.03, 0, 2.31), Vector3(0.19, 0.19, 0.16), 3, 7, W)                                    # the jaw
		g.ell(Vector3(0.205, 0, 2.43), Vector3(0.06, 0.045, 0.08), 2, 5, W)                                 # the nose
		for sd in [1.0, -1.0]: g.ell(Vector3(-0.07, 0.235 * sd, 2.45), Vector3(0.05, 0.035, 0.085), 2, 4, W)   # the ears
		part.call(1, 8, 1.0, 0.0)
		for sd in [1.0, -1.0]: g.ell(Vector3(0.168, 0.088 * sd, 2.53), Vector3(0.03, 0.042, 0.03), 2, 4, W)   # the eyes
		part.call(1, 3, 1.0, 0.0)
		for sd in [1.0, -1.0]: g.ell(Vector3(0.176, 0.09 * sd, 2.6), Vector3(0.025, 0.065, 0.017), 2, 3, W)   # the brows
		part.call(1, 9, 1.0, 0.0); g.ell(Vector3(0.18, 0, 2.31), Vector3(0.03, 0.075, 0.018), 2, 3, W)   # the mouth
		part.call(1, 3, 1.0, 2.0); g.ell(Vector3(0.07, 0, 2.27), Vector3(0.175, 0.205, 0.15), 3, 7, W)   # a beard
	part.call(2, 3, 1.0, 0.0); g.ell(Vector3(-0.11, 0, 2.55), Vector3(0.29, 0.262, 0.275), [2, 3, 4][lv], [4, 7, 9][lv], W)
	if hi: part.call(2, 3, 0.9, 1.0); g.ell(Vector3(-0.2, 0, 2.28), Vector3(0.19, 0.25, 0.34), 3, 7, W)   # long hair, down the back
	part.call(3, 6, 1.0, 0.0); g.ell(Vector3(-0.08, 0, 2.62), Vector3(0.30, 0.275, 0.22), [2, 3, 3][lv], [4, 6, 8][lv], W)
	g.box(Transform3D(Basis(Vector3(0, 1, 0), 0.12), Vector3(0.28, 0, 2.6)), Vector3(0.17, 0.2, 0.025), W)
	# the arms: the shoulder, shoulder to elbow, the elbow, elbow to wrist (a sweater's stripes round it) and a hand
	# with its thumb (the right arm the left one mirrored)
	var asd: int = [3, 5, 7][lv]
	for sd in [1.0, -1.0]:
		var gu := 4 if sd > 0 else 6
		var S0 := Vector3(-0.10, 0.56 * sd, 1.68); var E0 := Vector3(0.08, 0.62 * sd, 0.95); var W0 := Vector3(0.92, 0.36 * sd, 0.64)   # (hands on the knees)
		part.call(gu, 0, 0.95, 0.0)
		if hi: g.ell(S0 + Vector3(0, -0.02 * sd, 0.02), Vector3(0.17, 0.16, 0.16), 3, 6, W)
		g.tube(S0 + Vector3(0, 0, 0.06), E0, 0.155, 0.12, asd, W)
		part.call(gu + 1, 7, 0.95, 0.0)
		if lv >= 1:
			if hi: g.ell(E0, Vector3(0.12, 0.12, 0.12), 2, 6, W)
			var f1 := E0.lerp(W0, 0.34); var f2 := E0.lerp(W0, 0.46)
			g.tube(E0 - (W0 - E0).normalized() * (0.0 if hi else 0.06), f1, 0.118, 0.106, asd, W)
			part.call(gu + 1, 10, 0.95, 0.0); g.tube(f1, f2, 0.108, 0.103, asd, W)
			part.call(gu + 1, 7, 0.95, 0.0); g.tube(f2, W0, 0.103, 0.08, asd, W)
			part.call(gu + 1, 2, 1.0, 0.0); g.ell(W0 + Vector3(0.11, -0.02 * sd, -0.03), Vector3(0.13, 0.075, 0.085), 2 if lv == 1 else 3, 4 if lv == 1 else 6, W)
			if hi: g.ell(W0 + Vector3(0.1, 0.075 * sd, 0.01), Vector3(0.07, 0.035, 0.035), 2, 4, W)   # (the thumb, along the top)
		else: g.tube(E0 - (W0 - E0).normalized() * 0.06, W0, 0.115, 0.085, asd, W)
	# the legs: hip to knee, the knee, knee to ankle, a shoe and its sole
	for sd in [1.0, -1.0]:
		var gt := 8 if sd > 0 else 10
		var H0 := Vector3(0.02, 0.24 * sd, 0.30); var K0 := Vector3(1.30, 0.27 * sd, 0.36); var A0 := Vector3(1.40, 0.28 * sd, -1.20)
		part.call(gt, 4, 0.8, 0.0); g.tube(H0, K0 + Vector3(0.08, 0, 0), 0.235, 0.18, asd, W)
		part.call(gt + 1, 4, 0.62, 0.0)
		if hi: g.ell(K0 + Vector3(0.04, 0, 0.02), Vector3(0.18, 0.17, 0.18), 2, 6, W)
		g.tube(K0 + Vector3(0, 0, 0.12), A0, 0.168, 0.125, asd, W)
		if hi:
			part.call(gt + 1, 5, 0.6, 0.0); g.ell(Vector3(1.5, 0.28 * sd, -1.28), Vector3(0.27, 0.13, 0.1), 2, 6, W)
			part.call(gt + 1, 11, 0.55, 0.0); g.box(Transform3D(Basis.IDENTITY, Vector3(1.5, 0.28 * sd, -1.37)), Vector3(0.26, 0.12, 0.025), W)
		elif lv == 1: part.call(gt + 1, 5, 0.6, 0.0); g.box(Transform3D(Basis.IDENTITY, Vector3(1.52, 0.28 * sd, -1.31)), Vector3(0.24, 0.11, 0.09), W)
	return indexed(g.mesh())

# a mesh with its shared corners merged (Geo builds every triangle on its own): many thousands of instances of it
# (the fans, the seats) then cost the GPU's vertex work a third or less
static func indexed(m: ArrayMesh) -> ArrayMesh:
	var st := SurfaceTool.new(); st.create_from(m, 0); st.index(); return st.commit()

# a seat: a padded cushion with a rolled front, the curved back, the arm between it and the next, its stand
static func seat_mesh() -> ArrayMesh:
	var g := Geo.new(); var W := Color.WHITE; var D := Color(0.42, 0.43, 0.46); var S := Color(0.55, 0.57, 0.6)
	g.box(Transform3D(Basis(Vector3(0, 1, 0), -0.06), Vector3(-0.08, 0, -0.08)), Vector3(0.44, 0.84, 0.075), W)          # the cushion
	g.tube(Vector3(0.36, -0.84, -0.05), Vector3(0.36, 0.84, -0.05), 0.085, 0.085, 6, W)                                    # its rolled front
	g.box(Transform3D(Basis(Vector3(0, 1, 0), 0.16), Vector3(-0.6, 0, 0.62)), Vector3(0.07, 0.82, 0.62), W)               # the back
	g.box(Transform3D(Basis(Vector3(0, 1, 0), 0.16), Vector3(-0.68, 0, 0.62)), Vector3(0.03, 0.8, 0.6), D)                # (its shell)
	g.box(Transform3D(Basis(Vector3(0, 1, 0), 0.16), Vector3(-0.7, 0, 1.22)), Vector3(0.1, 0.84, 0.04), W)                # its rounded top
	g.box(Transform3D(Basis.IDENTITY, Vector3(-0.2, 1.06, 0.42)), Vector3(0.36, 0.045, 0.04), D)                           # the arm
	g.box(Transform3D(Basis.IDENTITY, Vector3(-0.42, 1.06, -0.18)), Vector3(0.05, 0.035, 0.6), S)
	g.box(Transform3D(Basis.IDENTITY, Vector3(-0.45, 0, -0.78)), Vector3(0.08, 0.1, 0.72), S)                              # the stand
	return indexed(g.mesh())

func _crowd() -> void:
	var rng := RandomNumberGenerator.new(); rng.seed = 2026
	var hi := fan_mesh(2); var mid := fan_mesh(1); var lo := fan_mesh(0); var sm := seat_mesh()
	fan_mat = _mat(FAN_SH); seat_mat = _mat(ARENA_SH, {"kind": 3.0, "gloss": 0.25})
	var m := O.size(); var per_chunk := {}   # chunk -> [fans (transform, colour, custom), seats]
	# what the rest wear: mostly dark and plain, as a hockey crowd in winter does, a bright top now and then
	var plain := [Color("#111827"), Color("#1f2937"), Color("#374151"), Color("#0f172a"), Color("#1e3a5f"), Color("#9ca3af"), Color("#e5e7eb"), Color("#f8fafc"),
		Color("#3f4a5a"), Color("#4b5563"), Color("#5b3a29"), Color("#6b7280"), Color("#7f1d1d"), Color("#334155"), Color("#c8b89a"), Color("#2b3a2e"),
		Color("#ef4444"), Color("#3b82f6"), Color("#facc15"), Color("#22c55e")]
	var tiers := [LOWER, UPPER]
	for ti in 2:
		var T: Dictionary = tiers[ti]; var n: int = T.rows
		for r in n:
			if ti == 0 and r < 0: continue
			var d0: float = T.d0 + (T.d1 - T.d0) * r / n; var d1: float = T.d0 + (T.d1 - T.d0) * (r + 1) / n
			var zr: float = T.z0 + (T.z1 - T.z0) * r / n
			var ds := d0 + (d1 - d0) * 0.64; var zs := zr + 1.5
			# this row round the bowl, and where its aisles fall
			var rc := PackedFloat32Array(); rc.resize(m + 1); var acc := 0.0
			for i in m: rc[i] = acc; acc += P(i, ds, 0).distance_to(P(i + 1, ds, 0))
			rc[m] = acc
			var aisle := PackedFloat32Array()
			for k in AISLES:
				var s := (k + 0.5) * per / AISLES; var i := _seg_at(s); var t := (s - CUM[i]) / (CUM[i + 1] - CUM[i])
				if not _bench(i): aisle.append(rc[i] + t * (rc[i + 1] - rc[i]))
			var ns := int(acc / SEAT_W); var seg := 0
			for j in ns:
				var u := (j + 0.5) * acc / ns
				var near := 1e9
				for au in aisle: near = minf(near, minf(absf(u - au), acc - absf(u - au)))
				if near < 1.5: continue
				while seg < m - 1 and rc[seg + 1] <= u: seg += 1
				var t := (u - rc[seg]) / maxf(1e-4, rc[seg + 1] - rc[seg])
				if ti == 0 and r < 2 and _bench(seg): continue
				var p := P(seg, ds, zs).lerp(P(seg + 1, ds, zs), t)
				var out := Vector2(VN[seg].x, VN[seg].y).lerp(Vector2(VN[(seg + 1) % m].x, VN[(seg + 1) % m].y), t).normalized()
				var fw := Vector3(-out.x, -out.y, 0); var lf := Vector3(-fw.y, fw.x, 0)
				var key := ti * 1000 + (r * 2 / n) * 500 + seg / CHUNK
				if not per_chunk.has(key): per_chunk[key] = [[], []]
				per_chunk[key][1].append(Transform3D(Basis(fw, lf, ZUP), p))
				if rng.randf() > T.fill: continue
				# who they are
				var s := FAN_S * rng.randf_range(0.92, 1.07)
				if rng.randf() < 0.05: s *= 0.78   # (a kid now and then)
				var wf := rng.randf_range(0.9, 1.16)
				var xf := Transform3D(Basis(fw * s, lf * s * wf, ZUP * s), p)
				var q := rng.randf(); var outfit := 0; var al := 0; var shirt: Color = plain[rng.randi() % (plain.size() if rng.randf() < 0.25 else plain.size() - 4)]
				var awayZone := ti == 1 and seg >= 4 and seg < 4 + CHUNK * 2   # (the visitors' fans: a block in a corner up top)
				if awayZone: q = q * 0.6 + (0.46 if rng.randf() < 0.5 else 0.0)
				if q < 0.26: outfit = 2
				elif q < 0.36: outfit = 6
				elif q < 0.42: outfit = 8
				elif q < 0.46: outfit = 3
				elif q < 0.5:
					outfit = 4; al = 2
				elif q < 0.55:
					outfit = 7; al = 2
				else:
					outfit = [0, 0, 1, 1, 5][rng.randi() % 5]; al = 0 if rng.randf() < 0.7 else 1
				var skin: int = [0, 0, 1, 1, 1, 2, 2, 3, 4, 5][rng.randi() % 10]
				var hair: int = 5 if rng.randf() < 0.08 else [0, 0, 1, 1, 2, 3, 4][rng.randi() % 7]
				var cap := 0; var cq := rng.randf()
				if al == 2 and cq < 0.3: cap = 3
				elif al != 2 and cq < 0.13: cap = 1
				elif cq < 0.2: cap = 2
				var energy := clampf(rng.randf() * 0.85 + (0.15 if outfit >= 2 and outfit != 5 else 0.0), 0.0, 0.99)
				var pants := float(rng.randi() % 4) / 3.0
				shirt.a = pants
				per_chunk[key][0].append([xf, shirt, Color(skin + hair * 6 + cap * 36, outfit, al + energy, rng.randf()), rng.randf()])
	# the chunks: a MultiMesh each of fine fans, plain fans and seats
	for key in per_chunk:
		var fans: Array = per_chunk[key][0]; var seats: Array = per_chunk[key][1]
		fans.sort_custom(func(x, y): return x[3] < y[3])   # (in a random order: a practice keeps only the first few)
		var mn := Vector3(1e9, 1e9, 1e9); var mx := -mn
		for x in seats:
			var so: Vector3 = (x as Transform3D).origin; mn = mn.min(so); mx = mx.max(so)
		mn -= Vector3(3, 3, 2); mx += Vector3(3, 3, 6)
		var ch := {"mn": mn, "mx": mx, "n": fans.size()}
		var buf := PackedFloat32Array(); buf.resize(fans.size() * 20)
		for i in fans.size():
			var f: Array = fans[i]; var xf: Transform3D = f[0]; var b := xf.basis; var o := xf.origin; var c: Color = f[1]; var cu: Color = f[2]; var k := i * 20
			var vals := [b.x.x, b.y.x, b.z.x, o.x, b.x.y, b.y.y, b.z.y, o.y, b.x.z, b.y.z, b.z.z, o.z, c.r, c.g, c.b, c.a, cu.r, cu.g, cu.b, cu.a]
			for j in 20: buf[k + j] = vals[j]
		for lk in [["hi", hi], ["mid", mid], ["lo", lo]]:
			var mm := MultiMesh.new(); mm.transform_format = MultiMesh.TRANSFORM_3D; mm.use_colors = true; mm.use_custom_data = true
			mm.mesh = lk[1]; mm.instance_count = fans.size()
			if fans.size() > 0: mm.buffer = buf
			var mi := MultiMeshInstance3D.new(); mi.multimesh = mm; mi.material_override = fan_mat; mi.custom_aabb = BIG; mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			add_child(mi); ch[lk[0]] = mi
		var sm2 := MultiMesh.new(); sm2.transform_format = MultiMesh.TRANSFORM_3D; sm2.mesh = sm; sm2.instance_count = seats.size()
		for i in seats.size(): sm2.set_instance_transform(i, seats[i])
		var si := MultiMeshInstance3D.new(); si.multimesh = sm2; si.material_override = seat_mat; si.custom_aabb = BIG; si.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(si); ch["seats"] = si
		chunks.append(ch)

# ---------------------------------------------------------------- the boards' LED ads
# the run of what they show (led_nat.gdshader): the sponsors' panels (a new line-up every few seconds), a ticker
# scrolling round, a message over the teams' colours; a goal takes them over (GOAL! and the scorer, in his colours)
# and the teams coming out get a welcome. Each change is a wave round the rink from where the puck is.
const FONTMAP := "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 !-.&'>"
const PLAYLIST := [[0, 0, 9.0], [0, 1, 9.0], [1, 0, 12.0], [0, 2, 9.0], [2, 0, 7.0], [0, 3, 9.0], [1, 4, 12.0], [2, 1, 7.0]]   # mode, line-up (or message), seconds

func _msg(txt: String) -> PackedInt32Array:
	var m := PackedInt32Array(); m.resize(32)
	for i in mini(32, txt.length()):
		var k := FONTMAP.find(txt[i].to_upper()); m[i] = k if k >= 0 else 36
	return m

# what to show next: [mode, line-up, scroll speed, colour, colour, message]
func _led_state(k: int) -> Array:
	var hc: Color = led.cols[0] if led.cols.size() > 0 else Color(0.15, 0.39, 0.92); var hs: Color = led.cols[1] if led.cols.size() > 1 else Color.WHITE
	var ac: Color = led.cols[2] if led.cols.size() > 2 else Color(0.86, 0.15, 0.15)
	var e: Array = PLAYLIST[k % PLAYLIST.size()]
	if e[0] == 0: return [0, e[1] * 2, 0.0, hc, hs, ""]
	if e[0] == 1: return [1, e[1], 7.0, hc, hs, ""]
	if e[1] == 0: return [2, 0, 9.0, hc, ac, "CHL 2026"]
	return [2, 0, 9.0, hc, hc.darkened(0.55), "GO " + str(led.names[0]) + " GO"]

func _led_show(st: Array, at: float) -> void:
	for m in led_mats:
		var sm := m as ShaderMaterial
		for k in [["stB", "stA"], ["b1", "a1"], ["b2", "a2"], ["msgB", "msgA"], ["lenB", "lenA"]]: sm.set_shader_parameter(k[1], sm.get_shader_parameter(k[0]))
		sm.set_shader_parameter("stB", Vector4(st[0], st[1], tm, st[2]))
		sm.set_shader_parameter("b1", Vector3((st[3] as Color).r, (st[3] as Color).g, (st[3] as Color).b)); sm.set_shader_parameter("b2", Vector3((st[4] as Color).r, (st[4] as Color).g, (st[4] as Color).b))
		sm.set_shader_parameter("msgB", _msg(st[5])); sm.set_shader_parameter("lenB", mini(32, (st[5] as String).length()))
		sm.set_shader_parameter("wipe_at", at)
	led.wipe = 0.0

func _led(a: PackedFloat32Array, o: int, pk: Vector3, phase: int, cel: int, dt: float) -> void:
	if led_mats.is_empty(): return
	if a.size() >= o + 74:
		for t in 2:
			var nm := ""
			for k in 16:
				var c := int(a[o + 42 + t * 16 + k])
				if c == 0: break
				nm += String.chr(c)
			if nm != "": led.names[t] = nm.strip_edges()
	led.cols = [Color(_cols[0], _cols[1], _cols[2]), Color(_cols[3], _cols[4], _cols[5]), Color(_cols[6], _cols[7], _cols[8]), Color(_cols[9], _cols[10], _cols[11])] if _cols.size() >= 12 else []
	# where the change starts: the boards nearest the puck
	var at := 0.0; var best := 1e9
	for i in O.size():
		var dd := O[i].distance_squared_to(Vector2(pk.x, pk.y))
		if dd < best:
			best = dd; at = CUM[i]
	var ev := 2 if phase <= 1 else (cel if cel >= 0 else -1)   # (what's happening: the teams coming out, a goal by 0 / 1, or the game)
	if not led.on:
		led.on = true; led.k = 0; _led_show(_led_state(0), at); _led_show(_led_state(0), at); led.wipe = 1e4; led.until = tm + PLAYLIST[0][2]
		if ev == -1: led.goal = -1
	if ev != led.goal:
		if ev == 2: _led_show([2, 0, 9.0, led.cols[0] if led.cols.size() > 0 else Color.BLUE, led.cols[2] if led.cols.size() > 2 else Color.RED, "WELCOME TO CHL 2026"], at)
		elif ev >= 0:
			# (in the scorer's colour; the letters white, or on a pale colour his other colour or navy)
			var c1: Color = led.cols[ev * 2] if led.cols.size() > 3 else Color.BLUE; var st: Color = led.cols[ev * 2 + 1] if led.cols.size() > 3 else Color.WHITE
			var ink := Color.WHITE
			if c1.get_luminance() > 0.6: ink = st if absf(st.get_luminance() - c1.get_luminance()) > 0.35 else Color("#0b1d3a")
			_led_show([3, 0, 22.0, c1, ink, "GOAL! " + str(led.names[ev])], at)
		else:
			led.k += 1; _led_show(_led_state(led.k), at)
		led.goal = ev; led.until = tm + (PLAYLIST[led.k % PLAYLIST.size()][2] as float)
	elif ev == -1 and tm > led.until:
		led.k += 1; _led_show(_led_state(led.k), at); led.until = tm + (PLAYLIST[led.k % PLAYLIST.size()][2] as float)
	if led.wipe < per: led.wipe += 140.0 * dt
	for m in led_mats:
		(m as ShaderMaterial).set_shader_parameter("t", tm); (m as ShaderMaterial).set_shader_parameter("wipe", led.wipe)

# ---------------------------------------------------------------- each frame
static func _ease(x: float, to: float, up: float, down: float, dt: float) -> float:
	return minf(to, x + up * dt) if to > x else maxf(to, x - down * dt)

# a: the game's world (natives.gd), o: where the arena's part starts; M: the camera
func update(a: PackedFloat32Array, o: int, M: Projection, dt: float) -> void:
	if not built: build()
	if not visible: shown(true)
	var eye := Vector3(a[o], a[o + 1], a[o + 2]); var pk := Vector3(a[o + 3], a[o + 4], a[o + 5])
	RenderingServer.global_shader_parameter_set("chl_e", eye)
	var cols := a.slice(o + 6, o + 18)
	if cols != _cols:
		_cols = cols
		var hc := Color(cols[0], cols[1], cols[2]); var hs := Color(cols[3], cols[4], cols[5]); var ac := Color(cols[6], cols[7], cols[8]); var as_ := Color(cols[9], cols[10], cols[11])
		fan_mat.set_shader_parameter("home_col", Vector3(hc.r, hc.g, hc.b)); fan_mat.set_shader_parameter("home_str", Vector3(hs.r, hs.g, hs.b))
		fan_mat.set_shader_parameter("away_col", Vector3(ac.r, ac.g, ac.b)); fan_mat.set_shader_parameter("away_str", Vector3(as_.r, as_.g, as_.b))
		var st := hc.lerp(Color("#1b2230"), 0.7)   # (the seats: the home colour, deep)
		seat_mat.set_shader_parameter("tint", Vector3(st.r, st.g, st.b) * 1.45)
		for lm in lit_mats: (lm as ShaderMaterial).set_shader_parameter("tint", Vector3(hc.r, hc.g, hc.b))
		if bench_mats.size() == 2:   # (each bench in its team's colour, a little deeper: team 0 on the left one - sk_draw3d.cpp natBench)
			var home0 := int(a[o + 23]) == 0
			for bi in 2:
				var bc := (hc if (bi == 0) == home0 else ac).lerp(Color.BLACK, 0.18); (bench_mats[bi] as ShaderMaterial).set_shader_parameter("tint", Vector3(bc.r, bc.g, bc.b))
	var phase := int(a[o + 18]); var cel := int(a[o + 19]); var hit := a[o + 21]; var empty := 1 if a[o + 22] > 0.5 else 0
	# the mood: up fast for a goal, down slowly after; everyone up for the teams coming out; the keen ones for a hit
	mood.x = _ease(mood.x, 1.0 if cel == 0 else 0.0, 1.1, 0.3, dt)
	mood.y = _ease(mood.y, 1.0 if cel == 1 else 0.0, 1.1, 0.3, dt)
	mood.z = _ease(mood.z, 1.0 if phase <= 1 else 0.0, 0.8, 0.35, dt)
	mood.w = _ease(mood.w, clampf(hit * 1.4, 0.0, 1.0), 3.0, 0.5, dt)
	tm += dt
	fan_mat.set_shader_parameter("mood", mood); fan_mat.set_shader_parameter("t", tm); fan_mat.set_shader_parameter("puck", pk)
	fan_mat.set_shader_parameter("pose", pose)
	# the nets: a goal pushes the mesh out where it hit (as high as the puck was) and the net jiggles on its pegs; the
	# water bottle flies off and lands on the ice
	if a.size() >= o + 42 and nets.size() == 2:
		for k in 2:
			var nt: Dictionary = nets[k]; var q := o + 24 + k * 4
			var on := a[q] > 0.5; var na := a[q + 2]; var t := a[q + 3]
			if on and (not nt.get("on", false) or t < nt.t): nt.hz = clampf(pk.z, 0.8, nt.h - 0.8)
			if on or nt.get("on", false):
				var W := 0.0; var rip := 0.0; var j := 0.0
				if on:
					var kk := na * exp(-3.2 * t); W = minf(1.5, kk * (0.62 + 0.38 * cos(t * 20.0))); rip = 0.22 * na * exp(-2.2 * t); j = na * 0.18 * exp(-5.0 * t) * sin(t * 30.0)
				var bv := Vector4(W, CY + a[q + 1], nt.hz, t); var sh := Vector3(nt.d * j * 0.22, 0, 0)
				for m in nt.mesh:
					(m as ShaderMaterial).set_shader_parameter("bulge", bv); (m as ShaderMaterial).set_shader_parameter("ripple", rip); (m as ShaderMaterial).set_shader_parameter("shift", sh)
				for m in nt.frame: (m as ShaderMaterial).set_shader_parameter("shift", sh)
			nt.on = on; nt.t = t
			var b := o + 32 + k * 5; var bs := int(a[b] + 0.5); var bm: MeshInstance3D = nt.bottle; var spin := a[b + 4]
			if bs == 0: bm.transform = nt.shelf
			elif bs == 1: bm.transform = Transform3D(Basis(ZUP, spin * 0.35) * Basis(Vector3(0, 1, 0), spin), Vector3(a[b + 1], a[b + 2], a[b + 3] + 0.2))
			else: bm.transform = Transform3D(Basis(ZUP, spin), Vector3(a[b + 1], a[b + 2], 0.17))
	_led(a, o, pk, phase, cel, dt)
	if empty != _empty:
		_empty = empty
		for ch in chunks:
			var n: int = ch.n; var keep := n if empty == 0 else int(n * 0.03)
			for k in ["hi", "mid", "lo"]: (ch[k] as MultiMeshInstance3D).multimesh.visible_instance_count = keep
	# the pieces of the stands the camera sees, the near ones with the finer fans
	for ch in chunks:
		var mn: Vector3 = ch.mn; var mx: Vector3 = ch.mx
		var ox := 0; var oxn := 0; var oy := 0; var oyn := 0; var bz := 0; var wmin := 1e9
		for c in 8:
			var q := Vector4(mx.x if c & 1 else mn.x, mx.y if c & 2 else mn.y, mx.z if c & 4 else mn.z, 1.0)
			var p: Vector4 = M * q
			if p.x > p.w: ox += 1
			if p.x < -p.w: oxn += 1
			if p.y > p.w: oy += 1
			if p.y < -p.w: oyn += 1
			if p.w < 1.0: bz += 1
			wmin = minf(wmin, maxf(p.w, 1.0))
		var seen := ox < 8 and oxn < 8 and oy < 8 and oyn < 8 and bz < 8
		var wc: float = maxf(1.0, (M * Vector4((mn.x + mx.x) * 0.5, (mn.y + mx.y) * 0.5, (mn.z + mx.z) * 0.5, 1.0)).w)
		var px := 5.0 * 864.0 / minf(wc, wmin * 1.6)   # (how tall its nearest fans stand on the screen)
		var fine := seen and px > 95.0; var mid := seen and not fine and px > 30.0
		(ch.hi as Node3D).visible = fine; (ch.mid as Node3D).visible = mid; (ch.lo as Node3D).visible = seen and not fine and not mid; (ch.seats as Node3D).visible = seen
	if board: board.update(a, o, dt)
	if fx: fx.update(a, o, o + 80, dt)
