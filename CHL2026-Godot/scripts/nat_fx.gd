# What's painted on the ice for you, and the light and life over a game, drawn by Godot (nat_arena.gd makes it; each
# frame it hands over its part of ChlGame.world() - chl_game.cpp, natworld.h NatFx): the puck (a real one: knurled
# rubber, the league's mark), its shadow; the rings under the players (stamina, you, the man with the puck, the
# open bench door), the faceoff timing rings, the shot target in the net mouth, the aim cone; the goal lamps lit -
# their glow, their sweeping beams, the red they throw on the ice, the glass and the boards (chl_lamp: ice_nat,
# arena_nat, the broadcast's vignette); the camera flashes in the stands (picked here, as the game did: a few all game,
# a storm for a goal); the snow off the skates (the game's own spray: where each bit is).
# All in the game's space (feet, z up), placed with its camera (chl.gdshaderinc).
extends Node3D

const FX_SH := preload("res://shaders/fx_nat.gdshader")
const ADD_SH := preload("res://shaders/fx_add.gdshader")
const SNOW_SH := preload("res://shaders/snow_nat.gdshader")
const PUCK_SH := preload("res://shaders/puck_nat.gdshader")
const FXH := 40             # (natworld.h NatFx, as chl_game.cpp writes it: the header, then the rings, then the snow)
const RGF := 14
const BIG := AABB(Vector3(-5e3, -5e3, -5e3), Vector3(1e4, 1e4, 1e4))
const L := 200.0
const CY := 42.5
const GL := 11.0
const PUCK_R := 0.3         # (the game's: bigger than life, as the players are - sk_draw3d.cpp drawPuck3)
const PUCK_H := 0.17
const LAMP_Z := 9.55        # the goal lamps: on top of the glass behind each net (nat_arena.gd BH + GH, a little over)
const MAXFL := 140

var arena: Node3D
var ring_mat: ShaderMaterial
var fo_mat: ShaderMaterial
var t := 0.0
var _rings := []
var _fo: MeshInstance3D
var _tgt: MeshInstance3D
var _tgt_glow: MeshInstance3D
var _cone: MeshInstance3D
var _cone_mesh := ImmediateMesh.new()
var _cone_mat: ShaderMaterial
var _puck: MeshInstance3D
var _puck_r: MeshInstance3D
var _puck_sh: MeshInstance3D
var _snow := MultiMesh.new()
var _flash := MultiMesh.new()
var _lamps := []
var _spots := PackedVector3Array()
var _fl := []               # each flash: [where, age, how long, size]
var _acc := 0.0
var _pk := Vector3(100, 42.5, 0)
var _pv := Vector3.ZERO
var _spin := 0.0
var _rot := 0.0
var _tilt := Vector2.ZERO
var _seed := 12345

# (each its own material: Godot's Compatibility renderer has no per-instance uniforms)
static func _sp(mi: MeshInstance3D, k: String, v: Variant) -> void: (mi.material_override as ShaderMaterial).set_shader_parameter(k, v)

func _quad(mat: Material, layers := 1) -> MeshInstance3D:
	var mi := MeshInstance3D.new(); var q := QuadMesh.new(); q.size = Vector2(2, 2); mi.mesh = q; mi.material_override = mat.duplicate()
	mi.custom_aabb = BIG; mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; mi.layers = layers; add_child(mi); mi.visible = false
	return mi

static func _m(sh: Shader, params := {}, prio := 0) -> ShaderMaterial:
	var m := ShaderMaterial.new(); m.shader = sh
	for k in params: m.set_shader_parameter(k, params[k])
	m.render_priority = prio
	return m

func _rnd() -> float:
	_seed = (_seed * 1664525 + 1013904223) & 0xffffffff; return float(_seed >> 8) / 16777216.0

func _ready() -> void:
	ring_mat = _m(FX_SH, {"kind": 0.0}, -127)
	_fo = _quad(_m(FX_SH, {"kind": 1.0}, -127)); fo_mat = _fo.material_override
	_tgt = _quad(_m(FX_SH, {"kind": 2.0}))
	_tgt_glow = _quad(_m(ADD_SH, {"kind": 0.0}), 1 | 4)
	_cone_mat = _m(FX_SH, {"kind": 3.0}, -127)
	_cone = MeshInstance3D.new(); _cone.mesh = _cone_mesh; _cone.custom_aabb = BIG; _cone.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(_cone)
	_puck_sh = _quad(_m(FX_SH, {"kind": 4.0}, -127))
	# the puck, and its reflection under the ice
	var pm := _puck_mesh()
	_puck = MeshInstance3D.new(); _puck.mesh = pm; _puck.material_override = _m(PUCK_SH); _puck.custom_aabb = BIG; _puck.layers = 7; add_child(_puck)
	_puck_r = MeshInstance3D.new(); _puck_r.mesh = pm; _puck_r.material_override = _m(PUCK_SH, {"mirror": 1.0}); _puck_r.custom_aabb = BIG; _puck_r.layers = 1; add_child(_puck_r)
	for mi in [_puck, _puck_r]: (mi as MeshInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# the snow and the flashes: a MultiMesh each, a quad facing the camera per bit
	for p in [[_snow, SNOW_SH, 400, 1, -125], [_flash, ADD_SH, MAXFL, 1 | 4, 0]]:
		var mm: MultiMesh = p[0]; mm.transform_format = MultiMesh.TRANSFORM_3D; mm.use_custom_data = true
		var q := QuadMesh.new(); q.size = Vector2(2, 2); mm.mesh = q; mm.instance_count = p[2]; mm.visible_instance_count = 0
		var mi := MultiMeshInstance3D.new(); mi.multimesh = mm; mi.custom_aabb = BIG; mi.layers = p[3]; mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		mi.material_override = _m(p[1], {"kind": 1.0}, p[4]); add_child(mi)
	# the goal lamps' light: round the dome, its beams, on the ice behind the net
	for e in 2:
		var lp := {"glow": [], "beam": [], "ice": []}
		for k in 5: lp.glow.append(_quad(_m(ADD_SH, {"kind": 0.0}), 1 | 4))
		for k in 2:
			var b := MeshInstance3D.new(); b.mesh = _beam_mesh(); b.material_override = _m(ADD_SH, {"kind": 2.0}); b.custom_aabb = BIG
			b.layers = 1 | 4; b.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(b); b.visible = false; lp.beam.append(b)
		for k in 2: lp.ice.append(_quad(_m(ADD_SH, {"kind": 3.0}, -127)))
		_lamps.append(lp)
	_pick_spots()

# a puck: 24 round, its faces and its side (puck_nat.gdshader's UV, UV2)
func _puck_mesh() -> ArrayMesh:
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES); var n := 24
	for i in n:
		var a0 := TAU * i / n; var a1 := TAU * (i + 1) / n
		var c0 := Vector3(cos(a0), sin(a0), 0); var c1 := Vector3(cos(a1), sin(a1), 0)
		var v := [[c0, 0.0, a0], [c1, 0.0, a1], [c1, 1.0, a1], [c0, 0.0, a0], [c1, 1.0, a1], [c0, 1.0, a0]]
		for q in v:
			var c: Vector3 = q[0]; st.set_normal(c); st.set_uv(Vector2(q[2] / TAU, q[1])); st.set_uv2(Vector2(0, 0))
			st.add_vertex(c * PUCK_R + Vector3(0, 0, q[1] * PUCK_H))
		for f in 2:   # (the faces: a fan each, a little bevel's worth smaller)
			var z := PUCK_H if f == 0 else 0.0; var nz := 1.0 if f == 0 else -1.0
			for q in [Vector3.ZERO, c0, c1]:
				st.set_normal(Vector3(0, 0, nz)); st.set_uv(Vector2(q.x, -q.y if f == 0 else q.y) * 0.5 + Vector2(0.5, 0.5)); st.set_uv2(Vector2(1.0 + f, 0))
				st.add_vertex(q * PUCK_R + Vector3(0, 0, z))
	return st.commit()

func _beam_mesh() -> ArrayMesh:
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for p in [Vector2(0, -1), Vector2(1, -1), Vector2(1, 1), Vector2(0, -1), Vector2(1, 1), Vector2(0, 1)]:
		st.set_uv(p); st.add_vertex(Vector3(p.x, p.y, 0))
	return st.commit()

# where the flashes go off: spots in the lower and the upper bowl (sk_draw3d.cpp drawCrowdFlashes' Godot numbers), not
# the low rows behind the benches
func _pick_spots() -> void:
	if arena == null or arena.O.size() == 0: return
	var O: PackedVector2Array = arena.O; var VN: PackedVector2Array = arena.VN; var n := O.size(); _seed = 77
	for i in 700:
		var j := int(_rnd() * n) % n; var tt := _rnd(); var f := 0.06 + _rnd() * 0.9; var up := _rnd() < 0.35
		var d := 28.0 + 26.0 * f if up else 1.3 + 23.7 * f; var z := 28.6 + 16.9 * f if up else 4.0 + 16.2 * f
		var a := O[j] + VN[j] * d; var b := O[(j + 1) % n] + VN[(j + 1) % n] * d; var p := a.lerp(b, tt)
		var e: Vector2 = arena.EN[j]; var mx := (O[j].x + O[(j + 1) % n].x) * 0.5
		if e.y > 0.9 and mx > L / 2 - 43 and mx < L / 2 + 43 and not up and f < 0.3: continue
		_spots.append(Vector3(p.x, p.y, z + 1.2))
	_seed = 12345

static func _c(a: PackedFloat32Array, o: int) -> Color: return Color(a[o], a[o + 1], a[o + 2], a[o + 3])
static func _v4(c: Color) -> Vector4: return Vector4(c.r, c.g, c.b, c.a)

# a: the game's world, ar: where the arena's part starts, o: this part (ar + 80); eye: the camera
func update(a: PackedFloat32Array, ar: int, o: int, dt: float) -> void:
	t += dt
	if _spots.size() == 0: _pick_spots()
	var has := a.size() >= o + FXH
	var nr := int(a[o]) if has else 0; var ns := int(a[o + 1]) if has else 0
	var eye := Vector3(a[ar], a[ar + 1], a[ar + 2]); var pk := Vector3(a[ar + 3], a[ar + 4], a[ar + 5])
	var phase := int(a[ar + 18]); var cel := int(a[ar + 19]); var goal_t := a[ar + 20]; var hit := a[ar + 21]; var empty := a[ar + 22] > 0.5
	_puck_at(pk, dt)
	# the rings under the players
	while _rings.size() < nr: _rings.append(_quad(ring_mat))
	for i in _rings.size():
		var mi: MeshInstance3D = _rings[i]; mi.visible = i < nr
		if i >= nr: continue
		var q := o + FXH + i * RGF; var r := a[q + 2]; var w := a[q + 3]; var s := r + w + 0.4
		mi.transform = Transform3D(Basis.from_scale(Vector3(s, s, 1)), Vector3(a[q], a[q + 1], 0.05))
		_sp(mi, "rp", Vector4(r, w, a[q + 4], a[q + 5]))
		_sp(mi, "rc", _v4(_c(a, q + 6))); _sp(mi, "rr", _v4(_c(a, q + 10)))
	# the faceoff rings
	_fo.visible = has and a[o + 2] > 0.5
	if _fo.visible:
		var R := a[o + 5]; _fo.transform = Transform3D(Basis.from_scale(Vector3(R + 0.6, R + 0.6, 1)), Vector3(a[o + 3], a[o + 4], 0.055))
		fo_mat.set_shader_parameter("fo", Vector4(R, a[o + 6], a[o + 7], a[o + 8])); fo_mat.set_shader_parameter("t", t)
	# the shot target (facing up the ice, standing in the net mouth) and its halo
	_tgt.visible = has and a[o + 9] > 0.5; _tgt_glow.visible = _tgt.visible
	if _tgt.visible:
		var k := int(a[o + 13]); var c := Color("#3b5bff") if k > 0 else (Color("#ff5c7a") if k == 0 else Color("#94a3b8"))
		var p := Vector3(a[o + 10], a[o + 11], a[o + 12]); var pul := 0.9 + 0.1 * sin(t * 9.0)
		_tgt.transform = Transform3D(Basis(Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)).scaled(Vector3(1.25, 1.25, 1)), p)
		_sp(_tgt, "rc", Vector4(c.r, c.g, c.b, 1.0))
		_tgt_glow.position = p; _sp(_tgt_glow, "rp", Vector4(2.4 * pul, 0, 0, 0)); _sp(_tgt_glow, "rc", Vector4(c.r, c.g, c.b, 0.35 if k > 0 else 0.22))
	_aim(a, o, has)
	_lamp(a, o, has, goal_t, dt)
	_flashes(eye, phase, cel, goal_t, hit, empty, dt)
	# the snow
	var n := mini(ns, _snow.instance_count); _snow.visible_instance_count = n
	var so := o + FXH + nr * RGF
	for i in n:
		var q := so + i * 5
		_snow.set_instance_transform(i, Transform3D(Basis(), Vector3(a[q], a[q + 1], a[q + 2])))
		_snow.set_instance_custom_data(i, Color(a[q + 3], a[q + 4], fmod(i * 0.618, 1.0), 0))

# the puck: where the game says, spinning as it slides (faster the harder it was sent), wobbling in the air; its shadow
func _puck_at(pk: Vector3, dt: float) -> void:
	if dt > 0.0:
		var v := (pk - _pk) / dt
		if v.length() > 400.0: v = Vector3.ZERO   # (a faceoff's drop, a reset: a jump, not a slide)
		_pv = _pv.lerp(v, 0.5)
	_pk = pk
	var shown := pk.z > -5.0   # (no puck: the menus' arena)
	_puck.visible = shown; _puck_r.visible = shown
	if not shown: _puck_sh.visible = false; return
	var sp := Vector2(_pv.x, _pv.y).length()
	_spin = lerpf(_spin, clampf(sp * 0.35, 0.0, 28.0) * (1.0 if _spin >= 0.0 else -1.0), 1.0 - exp(-dt * 3.0)); _rot += _spin * dt
	var air := clampf((pk.z - 0.15) / 1.5, 0.0, 1.0)
	_tilt = _tilt.lerp(Vector2(sin(t * 7.3), cos(t * 5.1)) * 0.35 * air, 1.0 - exp(-dt * 6.0))
	var b := Basis(Vector3(0, 0, 1), _rot)
	b = Basis(Vector3(1, 0, 0), _tilt.x) * Basis(Vector3(0, 1, 0), _tilt.y) * b
	var tr := Transform3D(b, Vector3(pk.x, pk.y, maxf(pk.z, 0.0) + 0.02))
	_puck.transform = tr; _puck_r.transform = tr
	var r := 0.42 + minf(pk.z, 6.0) * 0.06
	_puck_sh.visible = true; _puck_sh.transform = Transform3D(Basis.from_scale(Vector3(r, r, 1)), Vector3(pk.x, pk.y, 0.045))
	_sp(_puck_sh, "rp", Vector4(r, 0, 0, 0)); _sp(_puck_sh, "rc", Vector4(0, 0, 0, 0.6 * (1.0 - 0.6 * clampf(pk.z / 6.0, 0.0, 1.0))))

# the aim cone: from the puck to where the held shot's going, as wide as the shooter's accuracy, each slice blue where
# it'd find open net, pink where the goalie's body is in the way (yellow out of the zone: no verdict)
func _aim(a: PackedFloat32Array, o: int, has: bool) -> void:
	_cone_mesh.clear_surfaces()
	if not has or a[o + 15] < 0.5: return
	var P := Vector2(a[o + 16], a[o + 17]); var T := Vector2(a[o + 18], a[o + 19]); var w := a[o + 20]; var zone := a[o + 21] > 0.5
	var d := T - P; var ln := d.length()
	if ln < 2.0: return
	var nrm := Vector2(-d.y, d.x) / ln; var z := 0.06
	_cone_mesh.surface_begin(Mesh.PRIMITIVE_TRIANGLES, _cone_mat)
	for i in 14:
		var s0 := -1.0 + 2.0 * i / 14.0; var s1 := -1.0 + 2.0 * (i + 1) / 14.0; var ov := a[o + 22 + i]
		var c := Color("#facc15") if not zone else (Color("#5b6cff") if ov > 0.0 else (Color("#ff8fa3") if ov == 0.0 else Color("#94a3b8"))); c.a = 0.5
		for v in [[P, 0.0, 0.0], [T + nrm * w * s0, s0, 1.0], [T + nrm * w * s1, s1, 1.0]]:
			var p: Vector2 = v[0]; _cone_mesh.surface_set_color(c); _cone_mesh.surface_set_uv(Vector2(v[1] * v[2], v[2])); _cone_mesh.surface_add_vertex(Vector3(p.x, p.y, z))
	_cone_mesh.surface_end()

# the goal lamp over the net it went in: pulsing, its glow round it, two beams sweeping round, red on the ice behind
func _lamp(a: PackedFloat32Array, o: int, has: bool, goal_t: float, dt: float) -> void:
	var lit := int(a[o + 14]) if has else -1
	var k := 0.5 + 0.5 * sin(t * 11.1); var fade := clampf(goal_t / 0.15, 0.0, 1.0)
	var red := Color(1.0, 0.157, 0.118)
	for e in 2:
		var lp: Dictionary = _lamps[e]; var on := lit == e
		var c := Vector3(-0.45 if e == 0 else L + 0.45, CY, LAMP_Z + 0.35)
		for g in lp.glow: (g as Node3D).visible = on
		for b in lp.beam: (b as Node3D).visible = on
		for g in lp.ice: (g as Node3D).visible = on
		if arena and arena.has_method("lamp_lit"): arena.lamp_lit(e, (0.55 + 0.45 * k) * fade if on else 0.0)
		if not on: continue
		var gs := [[1.1, Color(1.0, 0.92, 0.88), (0.8 + 0.2 * k) * fade, 0.0], [2.2 + k, Color(1.0, 0.47, 0.39), (0.65 + 0.35 * k) * fade, 0.0],
			[5.5 + 2.0 * k, red, (0.3 + 0.2 * k) * fade, 0.0], [16.0, red, 0.1 * fade, 0.0], [4.0 + 2.0 * k, Color(1.0, 0.47, 0.43), 0.5 * k * fade, 1.0]]
		for i in 5:
			var g: MeshInstance3D = lp.glow[i]; var q: Array = gs[i]; var cc: Color = q[1]; g.position = c
			_sp(g, "rp", Vector4(q[0], q[3], 0, 0)); _sp(g, "rc", Vector4(cc.r, cc.g, cc.b, q[2]))
		var th := t * 3.85; var f := Vector3(a[19], a[20], a[21]).normalized()
		for i in 2:
			var an := th + i * PI; var dir := Vector3(cos(an), sin(an), 0.18).normalized()
			var side := dir.cross(f).normalized() * 1.6
			var b: MeshInstance3D = lp.beam[i]; b.transform = Transform3D(Basis(dir * 18.0, side, dir.cross(side).normalized()), c)
			_sp(b, "rc", Vector4(red.r, red.g, red.b, 0.28 * fade))
		var nx := GL if e == 0 else L - GL; var dx := -1.0 if e == 0 else 1.0
		var ig := [[Vector3(nx + dx * 3.0, CY, 0.06), Vector2(11, 16), (0.10 + 0.10 * k) * fade], [Vector3(nx - dx * 4.0, CY, 0.06), Vector2(5, 3), (0.10 + 0.14 * k) * fade]]
		for i in 2:
			var g: MeshInstance3D = lp.ice[i]; var q: Array = ig[i]; var sz: Vector2 = q[1]
			g.transform = Transform3D(Basis.from_scale(Vector3(sz.x, sz.y, 1)), q[0])
			_sp(g, "rp", Vector4(1, 1, 0, 0)); _sp(g, "rc", Vector4(1.0, 0.24, 0.16, q[2]))
	var lw := 0.0; var lx := Vector3(-0.45, CY, LAMP_Z)
	if lit >= 0: lw = (0.55 + 0.45 * k) * fade; lx.x = -0.45 if lit == 0 else L + 0.45
	RenderingServer.global_shader_parameter_set("chl_lamp", Vector4(lx.x, lx.y, lx.z, lw))

# camera flashes in the stands: a few all game, more for the teams coming out, a storm when a goal goes in (more for
# the home team's), more after a big hit; none in an empty rink
func _flashes(eye: Vector3, phase: int, cel: int, goal_t: float, hit: float, empty: bool, dt: float) -> void:
	if _spots.size() == 0: return
	var rate := 0.0 if empty else 6.0
	if not empty:
		if cel >= 0: rate += (240.0 if cel == 0 else 80.0) * clampf(1.4 - goal_t / 4.5, 0.0, 1.0)
		if hit > 0.0: rate += 40.0 * minf(1.0, hit)
		if phase <= 1: rate += 25.0
	_acc += rate * dt
	while _acc >= 1.0:
		_acc -= 1.0
		if _fl.size() < MAXFL: _fl.append([_spots[int(_rnd() * _spots.size()) % _spots.size()], 0.0, 0.08 + _rnd() * 0.1, 1.0 + _rnd() * 0.8])
	var i := 0
	while i < _fl.size():
		var f: Array = _fl[i]; f[1] += dt
		if f[1] > f[2]: _fl[i] = _fl.back(); _fl.pop_back(); continue
		i += 1
	_flash.visible_instance_count = _fl.size()
	for j in _fl.size():
		var f: Array = _fl[j]; var p: Vector3 = f[0]; var k: float = 1.0 - float(f[1]) / float(f[2])
		_flash.set_instance_transform(j, Transform3D(Basis(), p + (eye - p).normalized() * 1.5))
		_flash.set_instance_custom_data(j, Color(4.5 * f[3], k, 0, 0))
