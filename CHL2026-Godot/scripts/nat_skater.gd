# A skater in a game, drawn by Godot for the C++ game (natives.gd): the pack's body (skinned to its 12 bones), his
# gloves, skates, head, helmet and stick, every piece placed exactly where the game's own pose puts it (natworld.h,
# written by drawSkater3 / sk3Draw) - the game works out the pose, Godot draws the models.
# Frames arrive in the game's space (feet, z up); this node's parent turns the models' space (metres, Y up: the
# export's) into it, so a frame is converted here the same way the export converted the models (Skater.gv).
extends Node3D

const FT := 0.3048
const BONES := ["PELVIS", "CHEST", "CLAV_L", "CLAV_R", "UARM_L", "UARM_R", "FARM_L", "FARM_R", "THIGH_L", "THIGH_R", "SHIN_L", "SHIN_R"]
const SHADER := preload("res://shaders/kit_native.gdshader")

static var crests: Array = []         # (each team's crest texture: natives.gd)
var _skel: Skeleton3D
var _bi := []
var _par := []
var _glove := []
var _skate := []
var _head: Node3D
var _helmet: Node3D
var _box := []                     # the shaft, the knob's tape (then the blade: _blade)
var _blade: MeshInstance3D        # the blade, curved, taped heel to toe (blade_mesh)
var _visor: MeshInstance3D        # his visor (visor_mesh), on most
var _face_mi: MeshInstance3D      # his head (the pack's, its blend shapes his dials): head_nat.gdshader
var _face_m: ShaderMaterial
var _eyes := []                   # his eyeballs
var _eye_m: ShaderMaterial
var _hair_mi: MeshInstance3D      # his hair under the helmet (hair_mesh: one per style, shared)
var _hair_m: ShaderMaterial
var _face_key := PackedFloat32Array()
var _skin := Color8(242, 199, 155)
const HEAD_SH := preload("res://shaders/head_nat.gdshader")
const HEAD_OVER := preload("res://assets/textures/head_over.png")
const VISOR_SH := preload("res://shaders/visor_nat.gdshader")
var _mats := {}
var _cols := PackedFloat32Array()
var _marks := PackedFloat32Array()   # (what's on his sweater, as last set: number, team, name, colours)
var _crest: Texture2D
var kind := 0                      # 0 on the ice, 1 on his bench, 2 a linesman, 3 the menus' hero, 4 a referee (natworld.h NatSk kind)
var _hands := []                   # (an official's: bare)
var _hand_c := Vector3.ZERO        # (where a hand is in a glove's frame: the middle of the glove model, a little in from its cuff)
var _hand_s := Vector3.ONE
const GLYPHS := preload("res://assets/textures/kit_glyphs.png")
const NatArena := preload("res://scripts/nat_arena.gd")

static func gp(a: PackedFloat32Array, i: int) -> Vector3: return Vector3(a[i + 1], a[i + 2], a[i]) * FT   # (a point: the game's -> the models')
static func gd(a: PackedFloat32Array, i: int) -> Vector3: return Vector3(a[i + 1], a[i + 2], a[i])        # (a direction)
static func gfr(a: PackedFloat32Array, i: int) -> Transform3D: return Transform3D(Basis(gd(a, i + 3), gd(a, i + 6), gd(a, i + 9)), gp(a, i))
static func v3(a: PackedFloat32Array, i: int) -> Vector3: return Vector3(a[i], a[i + 1], a[i + 2])
static func g(v: Vector3) -> Vector3: return Vector3(v.y, v.z, v.x)

# kind: what it's made of (kit_native.gdshader: 0 a skater's body, 1 gloves, 2 a helmet, 3 skates, 4 skin, 5 a stick,
# 6 a goalie's body, 7 his gear, 8 his mask)
static func mat(pal: Texture2D, gloss: float, flat := Color(1, 1, 1), kind := 0) -> ShaderMaterial:
	var m := ShaderMaterial.new(); m.shader = SHADER; m.set_shader_parameter("gloss", gloss); m.set_shader_parameter("kind", kind)
	if pal: m.set_shader_parameter("pal", pal)
	else: m.set_shader_parameter("use_pal", 0.0); m.set_shader_parameter("flat_col", flat)
	var r: ShaderMaterial = m.duplicate(); r.set_shader_parameter("mirror", 1.0); m.next_pass = r   # (his reflection in the ice: drawn again, upside down under it)
	return m

static func setp(m: ShaderMaterial, k: String, v: Variant) -> void:   # (a setting, for him and his reflection)
	m.set_shader_parameter(k, v)
	if m.next_pass: (m.next_pass as ShaderMaterial).set_shader_parameter(k, v)

static func pal(cols: Array) -> ImageTexture:
	var img := Image.create(maxi(32, cols.size()), 1, false, Image.FORMAT_RGB8)
	for i in img.get_width():
		var c: Color = cols[mini(i, cols.size() - 1)]; img.set_pixel(i, 0, c)
	return ImageTexture.create_from_image(img)

static func unculled(n: Node) -> void:   # (the game's camera, not Godot's, decides what shows: nothing is culled - n itself too, the stick's pieces)
	var all: Array = n.find_children("*", "MeshInstance3D", true, false)
	if n is MeshInstance3D: all.append(n)
	for mi in all: (mi as MeshInstance3D).custom_aabb = AABB(Vector3(-5e3, -5e3, -5e3), Vector3(1e4, 1e4, 1e4))

func _add(path: String, key: String) -> Node3D:
	var n: Node3D = load(path).instantiate(); add_child(n)
	for mi in n.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = _mats[key]
	unculled(n); return n

func _ready() -> void:
	var white := [Color(1, 1, 1)]
	_mats["body"] = mat(pal(white), 0.08); setp(_mats["body"], "rest_uv", 1.0); setp(_mats["body"], "glyphs", GLYPHS)
	_mats["glove"] = mat(pal(white), 0.18, Color.WHITE, 1); _mats["helmet"] = mat(pal(white), 0.7, Color.WHITE, 2)
	_mats["skate"] = mat(pal([Color8(28, 30, 36), Color8(236, 238, 242), Color8(190, 198, 208), Color8(222, 226, 232), Color8(70, 74, 82)]), 0.55, Color.WHITE, 3)
	var body := _add("res://assets/models/skater.glb", "body")
	_skel = body.find_children("*", "Skeleton3D", true, false)[0]
	for bn in BONES:
		var i := _skel.find_bone(bn); _bi.append(i); _par.append(_skel.get_bone_parent(i))
	for k in 2: _glove.append(_add("res://assets/models/glove.glb", "glove"))
	for k in 2: _skate.append(_add("res://assets/models/skate.glb", "skate"))
	_helmet = _add("res://assets/models/helmet.glb", "helmet")
	_head = load("res://assets/models/head.glb").instantiate(); add_child(_head); unculled(_head)
	_face_setup()
	var gm: Array = (_glove[0] as Node3D).find_children("*", "MeshInstance3D", true, false)
	if gm.size() > 0:
		var gmi: MeshInstance3D = gm[0]; var bb: AABB = gmi.mesh.get_aabb(); var tr: Transform3D = (_glove[0] as Node3D).global_transform.affine_inverse() * gmi.global_transform if gmi.is_inside_tree() else gmi.transform
		_hand_c = tr * bb.get_center(); _hand_s = (tr.basis * bb.size).abs() * 0.5
	var hmesh := hand_mesh()
	for k in 2:   # (an official's bare hands: no hockey gloves)
		var hm := MeshInstance3D.new(); hm.mesh = hmesh
		hm.material_override = mat(null, 0.12, Color8(224, 168, 120), 4); add_child(hm); unculled(hm); hm.visible = false; _hands.append(hm)
	for c in [Color8(32, 37, 46), Color8(233, 237, 242)]:
		var mi := MeshInstance3D.new(); var b := BoxMesh.new(); b.size = Vector3.ONE; mi.mesh = b; mi.material_override = mat(null, 0.45, c, 5); add_child(mi); unculled(mi); _box.append(mi)
	_blade = MeshInstance3D.new(); _blade.mesh = blade_mesh(); _blade.material_override = mat(pal([Color8(20, 23, 29), Color8(233, 237, 242)]), 0.45, Color.WHITE, 5)
	add_child(_blade); unculled(_blade); _box.append(_blade)
	_visor = MeshInstance3D.new(); _visor.mesh = visor_mesh(); var vmat := ShaderMaterial.new(); vmat.shader = VISOR_SH; vmat.render_priority = 2; _visor.material_override = vmat
	_helmet.add_child(_visor); unculled(_visor)

# a stick's blade (the frame: x from the heel to the toe and y across, in his size s; z up, ft - nat_skater apply):
# a thin carbon plate, straight from the heel then curving away (to -y) toward the toe, its toe rounded and rockered,
# taped from near the heel to near the toe (UV2.x: 0 the blade, 1 the tape)
static var _bl: ArrayMesh
static func blade_mesh() -> ArrayMesh:
	if _bl: return _bl
	var g = NatArena.Geo.new(); var W := Color.WHITE; var n := 16; var x0 := -0.05; var x1 := 0.74
	var yc := func(x: float) -> float: return -0.28 * pow(maxf(0.0, x - 0.3), 2.0) / (2.0 * 0.44)
	var dy := func(x: float) -> float: return -0.28 * maxf(0.0, x - 0.3) / 0.44
	var zt := func(x: float) -> float: return 0.12 - 0.09 * pow(clampf((x - 0.58) / 0.16, 0.0, 1.0), 2.0)
	var zb := func(x: float) -> float: return -0.06 + 0.03 * pow(clampf((x - 0.5) / 0.24, 0.0, 1.0), 2.0)
	var th := func(x: float) -> float: return 0.034 - 0.012 * clampf((x - 0.1) / 0.6, 0.0, 1.0)
	var P := []
	for i in n + 1:
		var x := x0 + (x1 - x0) * i / n; var nn := Vector3(-float(dy.call(x)), 1.0, 0.0).normalized()
		var c := Vector3(x, yc.call(x), 0.0); var h: float = th.call(x)
		P.append([c + nn * h, c - nn * h, zb.call(x), zt.call(x), nn, x])
	for i in n:
		var a: Array = P[i]; var b: Array = P[i + 1]
		var xm := (float(a[5]) + float(b[5])) * 0.5; g.e2 = Vector2(1.0 if xm > 0.06 and xm < 0.7 else 0.0, 1.0)
		for f in 2:   # (the forehand face, the backhand face)
			var pa: Vector3 = a[f]; var pb: Vector3 = b[f]; var nn: Vector3 = (a[4] as Vector3) * (1.0 if f == 0 else -1.0)
			g.quad(pa + Vector3(0, 0, a[2]), pb + Vector3(0, 0, b[2]), pb + Vector3(0, 0, b[3]), pa + Vector3(0, 0, a[3]), nn, W)
		g.quad(a[0] + Vector3(0, 0, a[3]), b[0] + Vector3(0, 0, b[3]), b[1] + Vector3(0, 0, b[3]), a[1] + Vector3(0, 0, a[3]), Vector3(0, 0, 1), W)    # its top edge
		g.quad(a[0] + Vector3(0, 0, a[2]), a[1] + Vector3(0, 0, a[2]), b[1] + Vector3(0, 0, b[2]), b[0] + Vector3(0, 0, b[2]), Vector3(0, 0, -1), W)  # its bottom
	for e in [P[0], P[n]]:   # (the heel's end and the toe's)
		var q: Array = e; g.e2 = Vector2(0.0, 1.0)
		g.quad(q[0] + Vector3(0, 0, q[2]), q[1] + Vector3(0, 0, q[2]), q[1] + Vector3(0, 0, q[3]), q[0] + Vector3(0, 0, q[3]), Vector3(1, 0, 0), W)
	_bl = g.mesh(); return _bl

# a visor (in the helmet's frame, metres: x out the front, y to his left, z up): a clear shield curving round his face
# from the brow to the tip of his nose, a little higher at the sides, standing just off the helmet's front; a thin
# dark clip along its top where it bolts on
static var _vi: ArrayMesh
static func visor_mesh() -> ArrayMesh:
	if _vi: return _vi
	var g = NatArena.Geo.new(); var W := Color.WHITE; var n := 18; var A := 1.32
	for i in n:
		var t0 := -A + 2.0 * A * i / n; var t1 := -A + 2.0 * A * (i + 1) / n
		var pt := func(t: float, v: float) -> Vector3:
			var z := lerpf(0.118 + 0.026 * pow(t / A, 2.0), 0.212, v); var rx := lerpf(0.166, 0.151, v); var ry := lerpf(0.123, 0.118, v)
			return Vector3(-0.004 + rx * cos(t), ry * sin(t), z)
		for j in 3:
			var v0 := j / 3.0; var v1 := (j + 1) / 3.0
			var nn := Vector3(cos((t0 + t1) * 0.5) / 0.16, sin((t0 + t1) * 0.5) / 0.12, -0.1).normalized()
			var u0 := float(i) / n; var u1 := float(i + 1) / n
			g.quad(pt.call(t0, v0), pt.call(t1, v0), pt.call(t1, v1), pt.call(t0, v1), nn, W, PackedVector2Array([Vector2(u0, v0), Vector2(u1, v0), Vector2(u1, v1), Vector2(u0, v1)]))
	_vi = g.mesh(); return _vi

# a bare hand, relaxed (an official's), in a glove's frame (metres: x from the wrist to the fingertips, the grip at 0;
# the thumb on +z, the palm and the back of the hand +-y - the same both ways, since a frame can come mirrored): the
# wrist out of the sleeve, the palm, four fingers in two joints each, curling a little, the thumb along the front
static var _hand: ArrayMesh
static func hand_mesh() -> ArrayMesh:
	if _hand: return _hand
	var g = NatArena.Geo.new(); var W := Color.WHITE
	g.tube(Vector3(-0.175, 0, 0), Vector3(-0.128, 0, 0), 0.031, 0.027, 8, W)                               # the wrist
	g.ell(Vector3(-0.128, 0, 0), Vector3(0.012, 0.024, 0.031), 3, 8, W)
	g.ell(Vector3(-0.085, 0, -0.002), Vector3(0.05, 0.02, 0.04), 4, 10, W)                                 # the palm
	g.ell(Vector3(-0.042, 0, -0.004), Vector3(0.016, 0.018, 0.04), 3, 8, W)                                # the knuckles
	var F := [[0.026, 0.040, 0.0088], [0.009, 0.046, 0.0092], [-0.009, 0.043, 0.0088], [-0.026, 0.034, 0.0078]]
	for f in F:
		var z: float = f[0]; var ln: float = f[1]; var r: float = f[2]
		var a := Vector3(-0.044, 0, z); var b := a + Vector3(ln * 0.56, 0, -z * 0.06); var c := b + Vector3(ln * 0.46, 0, -z * 0.1)
		g.tube(a, b, r, r * 0.95, 6, W); g.ell(b, Vector3(r, r, r) * 0.95, 2, 6, W); g.tube(b, c, r * 0.93, r * 0.8, 6, W); g.ell(c, Vector3(r, r, r) * 0.8, 2, 6, W)
	var t0 := Vector3(-0.112, 0, 0.026); var t1 := Vector3(-0.072, 0, 0.05); var t2 := Vector3(-0.04, 0, 0.056)   # the thumb
	g.ell(t0, Vector3(0.024, 0.016, 0.016), 3, 6, W); g.tube(t0, t1, 0.014, 0.0115, 6, W); g.ell(t1, Vector3(0.0115, 0.0115, 0.0115), 2, 6, W); g.tube(t1, t2, 0.011, 0.009, 6, W); g.ell(t2, Vector3(0.009, 0.009, 0.009), 2, 6, W)
	_hand = g.mesh(); return _hand

# his build, from his weight for his height and his own frame (kit_native.gdshader build: how far the body is filled
# out, metres along its surface - the torso, the shoulder pads, the arms, the legs): a heavy man thicker through the
# middle and the thighs, a broad one squarer and wider at the shoulders, a light one lean all over
var _bkey := Vector3(-1, -1, -1)
func _build(wt: float, bld: float, k: float) -> void:
	var key := Vector3(wt, bld, k)
	if key == _bkey: return
	_bkey = key
	var ht := 72.6 * (1.0 + (k - 1.0) / 1.4); var heavy := clampf((wt - (192.0 + (ht - 72.6) * 6.5)) / 22.0, -1.2, 1.4); var broad := (bld - 0.5) * 2.0
	# (heavier or broader: filled out by so many centimetres; lighter or narrower: his kit a size smaller - each part taken in
	# by a share of its own thickness, the sweater and pads still standing off him, never shrink-wrapped)
	var hp := maxf(heavy, 0.0); var bp := maxf(broad, 0.0); var ln := maxf(-heavy, 0.0); var nr := maxf(-broad, 0.0)
	setp(_mats["body"], "build", Vector4(0.006 + hp * 0.036, bp * 0.03 + hp * 0.008, hp * 0.015 + bp * 0.01, hp * 0.03 + bp * 0.008))   # (the shoulder caps count as both pads and arm: kept short of balloons)
	setp(_mats["body"], "slim", Vector4(ln * 0.06 + nr * 0.02, ln * 0.07 + nr * 0.11, ln * 0.045 + nr * 0.02, ln * 0.045))

# ---------------------------------------------------------------- his face
# The pack's sculpted head (make_heads.py; export_godot.py head_glb) as the game's own headHQ draws it, his own: the
# blend shapes his dials and expression (the game's weights), his eyes opened to their shape, his skin's tone, his
# stubble or beard, his marks and brows (the overlay picture's cells), eyeballs in his irises' colour, and his hair
# where it shows under the helmet. The game sends it all (chl_game.cpp world(): NatSk fw, eyeS, face, brow, eyeC, hair).
static var FACE := {}
static func face_data() -> Dictionary:
	if FACE.is_empty():
		var f := FileAccess.open("res://data/skater_rig.json", FileAccess.READ)
		if f: var j: Variant = JSON.parse_string(f.get_as_text()); if typeof(j) == TYPE_DICTIONARY and (j as Dictionary).has("face"): FACE = j.face
	return FACE

func _face_setup() -> void:
	var F := face_data()
	for mi in _head.find_children("*", "MeshInstance3D", true, false): _face_mi = mi
	if not _face_mi or F.is_empty(): return
	var sm: Material = _face_mi.mesh.surface_get_material(0)
	var skin_tex: Texture2D = (sm as BaseMaterial3D).albedo_texture if sm is BaseMaterial3D else null
	var Hm: float = F.H; var sw: float = F.sw; var sh: float = F.sh
	var mk := func(part: int) -> ShaderMaterial:
		var m := ShaderMaterial.new(); m.shader = HEAD_SH; m.set_shader_parameter("part", part); m.set_shader_parameter("H", Hm)
		if skin_tex: m.set_shader_parameter("tex", skin_tex)
		m.set_shader_parameter("over", HEAD_OVER); m.set_shader_parameter("over_size", Vector2(F.ow, F.oh))
		m.set_shader_parameter("eye_c", Vector3(F.eye[0], F.eye[1], F.eye[2])); m.set_shader_parameter("c0", Vector3(F.c0[0], F.c0[1], F.c0[2])); m.set_shader_parameter("hr", F.hr)
		m.set_shader_parameter("grid", Vector4(0.5 / sw, 0.5 / sh, 1023.0 / sw, 1023.0 / sh))
		m.set_shader_parameter("hair_box", Vector4(F.hairBox[0], F.hairBox[1], F.hairBox[2], F.hairBox[3])); m.set_shader_parameter("brow_box", Vector4(F.browBox[0], F.browBox[1], F.browBox[2], F.browBox[3]))
		var r: ShaderMaterial = m.duplicate(); r.set_shader_parameter("mirror", 1.0); m.next_pass = r
		return m
	_face_m = mk.call(0); _face_mi.material_override = _face_m
	_eye_m = mk.call(1)
	var sp := SphereMesh.new(); sp.radius = float(F.er) * Hm; sp.height = sp.radius * 2.0; sp.radial_segments = 16; sp.rings = 10
	for k in 2:
		var e := MeshInstance3D.new(); e.mesh = sp; e.material_override = _eye_m; _head.add_child(e); unculled(e); _eyes.append(e)
	_hair_m = mk.call(2); _hair_mi = MeshInstance3D.new(); _hair_mi.material_override = _hair_m; _head.add_child(_hair_mi); unculled(_hair_mi)

# his face from this frame's record (o: NatSk fw): only when it changes
func _face(a: PackedFloat32Array, o: int) -> void:
	if not _face_m: return
	var t := a.slice(o, o + 51)   # (353-391: the offsets 0-30, the eyes, the look; 394-401: the offsets 31-38; 402-403: the eyes' fold, the lids' fullness)
	if t == _face_key: return
	_face_key = t; var F := face_data(); var Hm: float = F.H
	# (the game's weights as this head wants them - natFace: his own spread gentler, his heritage's bones as they are)
	var wk := PackedFloat32Array(); wk.resize(39)
	for k in 31: wk[k] = t[k]
	for k in 8: wk[31 + k] = t[41 + k]   # (his heritage's bones: the bridge, the nostrils, the midface, mouth and chin, the cheekbones' width, the lids, the tip)
	# (and an athlete's: leaner in the cheeks and under the jaw, the cheekbones showing)
	wk[0] -= 0.25; wk[2] -= 0.35; wk[17] += 0.25; wk[26] += 0.35; wk[28] -= 0.5; wk[4] -= 0.12
	for k in mini(39, _face_mi.get_blend_shape_count()): _face_mi.set_blend_shape_value(k, wk[k])
	var lk := int(t[37]); var fc := lk % 16; var bs := (lk / 16) % 16; var ec := (lk / 256) % 16; var st := (lk / 4096) % 16
	var hc := int(t[38]); var hcol := Color8(hc % 256, (hc / 256) % 256, (hc / 65536) % 256)
	var sw: float = F.sw; var sh: float = F.sh
	var tint := Vector3(_skin.r / (242.0 / 255.0), _skin.g / (199.0 / 255.0), _skin.b / (155.0 / 255.0))
	setp(_face_m, "tint", tint); setp(_hair_m, "tint", tint)
	setp(_face_m, "eyes", Vector4(t[31], t[32] * 0.82, t[33] * 0.85, t[34])); setp(_face_m, "hood", t[35])   # (a little less wide open than the game's own: up close, real eyes)
	setp(_face_m, "lid", Vector2(t[49], t[50]))   # (the inner corner's fold and a low crease; the lids' fullness)
	const HASB := [true, true, false, true, true, true, true, true, false]; const HASM := [false, true, false, true, true, true, true, false, true]
	var cell: Array = F.cell; var brow: Array = F.brow; fc = clampi(fc, 0, 8); bs = clampi(bs, 0, 6); ec = clampi(ec, 0, 6)
	var cv := func(c: Array) -> Vector4: return Vector4(c[0], c[1], c[2], c[3])
	setp(_face_m, "beard_cell", cv.call(cell[fc]) if HASB[fc] else Vector4.ZERO)
	setp(_face_m, "mark_cell", cv.call(cell[9 + fc]) if HASM[fc] else Vector4.ZERO)
	setp(_face_m, "brow_cell", cv.call(brow[bs]))
	# (the seven brows: thick and straight, thin, arched, low and heavy, light, bushy, a scar through one... as weights)
	const BS := [Vector4(1.0, 0.35, 0.92, 0.0), Vector4(0.7, 0.6, 0.85, 0.002), Vector4(0.9, 1.1, 0.9, 0.003), Vector4(1.2, 0.2, 0.95, -0.004),
		Vector4(0.8, 0.5, 0.6, 0.001), Vector4(1.35, 0.5, 0.95, -0.002), Vector4(1.0, 0.7, 0.9, 0.0)]
	setp(_face_m, "brow_s", BS[bs])
	var h3 := Vector3(hcol.r, hcol.g, hcol.b)
	setp(_face_m, "beard_col", h3 * 0.7); setp(_face_m, "brow_col", h3 * 0.7 + Vector3(30, 22, 16) / 255.0 * 0.3)
	setp(_eye_m, "iris_cell", Vector4((1024 + (ec % 4) * 128) / sw, (512 + (ec / 4) * 128) / sh, 128.0 / sw, 128.0 / sh))
	var E := Vector3(F.eye[0], F.eye[1], F.eye[2])
	for k in 2:
		var sg := 1.0 if k == 0 else -1.0
		(_eyes[k] as Node3D).position = Vector3(E.x, (E.y + t[36]) * sg, E.z) * Hm
	# his hair: its style's mesh, his dials on it too; a buzz cut shows his skin through it
	var hm := hair_mesh(st, _face_mi.mesh as ArrayMesh)
	_hair_mi.mesh = hm; _hair_mi.visible = hm != null
	if hm:
		for k in mini(39, hm.get_blend_shape_count()): _hair_mi.set_blend_shape_value(k, wk[k])
		var hcl := hcol.lerp(_skin, 0.4) if st == 1 else hcol
		setp(_hair_m, "hair_col", Vector3(hcl.r, hcl.g, hcl.b)); setp(_hair_m, "hair_st", st)

# where the hair starts (head units up from the chin) at th degrees round from the middle of his face, by style - the
# game's own (sk_draw3d.cpp hairLine): low at the back, over the ears at the sides; FLOW and LONG down over the collar
const H_SHORT := 0; const H_BUZZ := 1; const H_BALD := 2; const H_FLOW := 3; const H_CURLY := 4; const H_LONG := 5; const H_DREADS := 6; const H_BRAIDS := 7
static func hair_line(th: float, st: int) -> float:
	var a := absf(th); var front := 0.84 if st == H_BUZZ or st == H_BRAIDS else 0.82
	var l := front + 0.03 * cos(th / 58.0 * PI) if a < 58.0 else (front - (a - 58.0) / 24.0 * 0.25 if a < 82.0 else (front - 0.25 - (a - 82.0) / 22.0 * 0.3 if a < 104.0 else 0.26))
	if st == H_FLOW and a > 96.0: l = minf(l, 0.26 - minf(1.0, (a - 96.0) / 44.0) * 0.36)
	if st == H_LONG:
		if a > 92.0: l = minf(l, 0.2 - minf(1.0, (a - 92.0) / 40.0) * 0.55)
		elif a > 66.0: l = minf(l, 0.6 - (a - 66.0) / 26.0 * 0.45)
	if st == H_CURLY and a < 58.0: l -= 0.015
	return l

# a style's hair, as a shell over the head's own grid where it shows below the helmet (it runs out to nothing at the
# hairline, so it sits on the scalp there; under the helmet's rim it thins away), FLOW and LONG hanging on down past
# the head's foot over the collar; the head's blend shapes carried over, so it fits every player's own head
static var _hairs := {}
static func hair_mesh(st: int, head: ArrayMesh) -> ArrayMesh:
	if st == H_BALD or head == null: return null
	if _hairs.has(st): return _hairs[st]
	var F := face_data(); var Hm: float = F.H; var NT: int = F.NT; var NP: int = F.NP; var sw: float = F.sw; var sh: float = F.sh
	var A := head.surface_get_arrays(0); var V: PackedVector3Array = A[Mesh.ARRAY_VERTEX]; var N: PackedVector3Array = A[Mesh.ARRAY_NORMAL]; var U: PackedVector2Array = A[Mesh.ARRAY_TEX_UV]
	var BS := head.surface_get_blend_shape_arrays(0)
	var T: float = {H_BUZZ: 0.012, H_BRAIDS: 0.014, H_SHORT: 0.032, H_FLOW: 0.045, H_CURLY: 0.07, H_DREADS: 0.04, H_LONG: 0.05}.get(st, 0.035)
	var zcap := 0.47
	# the grid: each point's row and column from its picture coordinates
	var at := {}; var rows := 0; var cols := 0
	for vi in V.size():
		var gu := (U[vi].x - 0.5 / sw) / (1023.0 / sw); var gv := (U[vi].y - 0.5 / sh) / (1023.0 / sh)
		var j := int(round(gu * NT)); var i := int(round(gv * (NP - 1)))
		at[Vector2i(i, j)] = vi; rows = maxi(rows, i); cols = maxi(cols, j)
	var ri := []; var cj := []
	for k in at.keys(): if not ri.has(k.x): ri.append(k.x)
	for k in at.keys(): if not cj.has(k.y): cj.append(k.y)
	ri.sort(); cj.sort()
	var pv := PackedVector3Array(); var pn := PackedVector3Array(); var pu := PackedVector2Array(); var src := PackedInt32Array(); var off := PackedVector3Array()
	var idx := {}   # (row index in ri, col index in cj) -> new vertex
	var add := func(key: Vector2i, vi: int, p: Vector3, n: Vector3) -> void:
		idx[key] = pv.size(); pv.append(p); pn.append(n); pu.append(U[vi]); src.append(vi); off.append(p - V[vi])
	for a in ri.size():
		for b in cj.size():
			var key := Vector2i(ri[a], cj[b]); if not at.has(key): continue
			var vi: int = at[key]; var z := V[vi].z / Hm; var th := rad_to_deg(atan2(V[vi].y, V[vi].x))   # (the true angle round: the grid's columns are closer over the face)
			var l := hair_line(th, st)
			if z < l - 0.04 or z > zcap + 0.02: continue   # (a row past the line: the shader cuts the hairline itself, cleanly)
			var k := clampf((z - l) / 0.09, 0.0, 1.0); k = k * k * (3.0 - 2.0 * k)
			var thick := (0.004 + (T - 0.004) * k) * (1.0 - smoothstep(zcap - 0.1, zcap, z))
			add.call(Vector2i(a, b), vi, V[vi] + N[vi] * (thick * Hm), N[vi])
	# FLOW and LONG: on down from the head's foot at the back, over the collar
	var hang := 0
	for b in cj.size():
		var key := Vector2i(ri[0], cj[b])
		if not at.has(key): continue
		var th := rad_to_deg(atan2(V[at[key]].y, V[at[key]].x)); var l := hair_line(th, st)
		if l >= -0.02 or not idx.has(Vector2i(0, b)): continue
		var vi: int = at[key]; var n0 := Vector3(N[vi].x, N[vi].y, 0.0).normalized(); var depth := -0.02 - l + 0.03
		var nr := clampi(int(ceil(depth / 0.06)), 1, 5); hang = maxi(hang, nr)
		for r in nr:
			var dz := depth * float(r + 1) / nr
			var p := V[vi] + n0 * ((T * 0.8 + 0.015 * (r + 1)) * Hm) + Vector3(-0.025 * (r + 1), 0.0, -dz) * Hm
			add.call(Vector2i(-1 - r, b), vi, p, n0)
	var I := PackedInt32Array(); var nb := cj.size()
	for a in range(-hang, ri.size() - 1):
		for b in nb:
			var b2 := (b + 1) % nb
			var q := [Vector2i(a, b), Vector2i(a, b2), Vector2i(a + 1, b2), Vector2i(a + 1, b)]
			var ok := true
			for e in q: if not idx.has(e): ok = false
			if not ok: continue
			I.append_array([idx[q[0]], idx[q[2]], idx[q[1]], idx[q[0]], idx[q[3]], idx[q[2]]])
	if I.is_empty(): _hairs[st] = null; return null
	var arr := []; arr.resize(Mesh.ARRAY_MAX); arr[Mesh.ARRAY_VERTEX] = pv; arr[Mesh.ARRAY_NORMAL] = pn; arr[Mesh.ARRAY_TEX_UV] = pu; arr[Mesh.ARRAY_INDEX] = I
	var bsa := []
	for k in BS.size():
		var bv: PackedVector3Array = BS[k][Mesh.ARRAY_VERTEX]; var bn: PackedVector3Array = BS[k][Mesh.ARRAY_NORMAL]
		var sv := PackedVector3Array(); var sn := PackedVector3Array(); sv.resize(pv.size()); sn.resize(pv.size())
		for q in pv.size(): sv[q] = bv[src[q]] + off[q]; sn[q] = bn[src[q]]
		var e := []; e.resize(Mesh.ARRAY_MAX); e[Mesh.ARRAY_VERTEX] = sv; e[Mesh.ARRAY_NORMAL] = sn; bsa.append(e)
	var m := ArrayMesh.new(); m.blend_shape_mode = head.blend_shape_mode
	for k in BS.size(): m.add_blend_shape(head.get_blend_shape_name(k))
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr, bsa)
	_hairs[st] = m; return m

# the kit: the jersey's 31 parts, glove, stripe, trim, helmet, skin (only rebuilt when it changes)
func _colors(a: PackedFloat32Array, o: int) -> void:
	var c := a.slice(o, o + 108)
	if c == _cols: return
	_cols = c; var C := []
	for i in 36: C.append(Color8(int(c[i * 3]), int(c[i * 3 + 1]), int(c[i * 3 + 2])))
	setp(_mats["body"], "pal", pal(C.slice(0, 31)))
	var glove: Color = C[31]; var lum := glove.r * 0.299 + glove.g * 0.587 + glove.b * 0.114
	setp(_mats["glove"], "pal", pal([glove, C[32] if lum > 0.7 else C[33], C[32], Color8(176, 150, 112)]))
	setp(_mats["helmet"], "pal", pal([C[34], Color8(30, 32, 38), Color8(22, 24, 29)]))   # (the shell, its liner, the black ear covers and strap)
	_skin = C[35]; if _face_m: _face_key = PackedFloat32Array()   # (his skin: the face is painted again)

# a box: its centre and half sizes in a frame (the game's: o, x, y, z)
func _place(mi: MeshInstance3D, o: Vector3, x: Vector3, y: Vector3, z: Vector3, c: Vector3, h: Vector3) -> void:
	var p := o + x * c.x + y * c.y + z * c.z
	mi.transform = Transform3D(Basis(g(x) * (2.0 * h.x * FT), g(y) * (2.0 * h.y * FT), g(z) * (2.0 * h.z * FT)), g(p) * FT)

# one frame of his pose (natives.gd: a, from offset o - see chl_game.cpp world())
func apply(a: PackedFloat32Array, o: int) -> void:
	var kd := int(a[o + 352])
	if kd != kind:
		kind = kd; var offi := kd == 2 or kd == 4   # (an official: a linesman, or a referee with his orange bands)
		setp(_mats["body"], "stripes", (2.0 if kd == 4 else 1.0) if offi else 0.0)
		for b in _box: (b as Node3D).visible = not offi
		for gl in _glove: (gl as Node3D).visible = not offi
		for h in _hands: (h as Node3D).visible = offi
		_marks = PackedFloat32Array(); _crest = null
	# his size: the game poses him to his own height (s, the game's 1.6 a man of 6'0" and a half): his body, gloves,
	# skates and head drawn to it; and his build (how heavy for his height, how broad): the body filled out to it
	var k := clampf(a[o + 217] / 1.6, 0.85, 1.15)
	if a.size() >= o + 394: _build(a[o + 392], a[o + 393], k)
	var glob := []
	for b in 12: var gt := gfr(a, o + b * 12); gt.basis = gt.basis * k; glob.append(gt)
	for b in 12:
		var t: Transform3D = glob[b]; var p: int = _par[b]
		if p >= 0: t = (glob[BONES.find(_skel.get_bone_name(p))] as Transform3D).affine_inverse() * t
		_skel.set_bone_pose_position(_bi[b], t.origin); _skel.set_bone_pose_rotation(_bi[b], t.basis.get_rotation_quaternion())
		if p < 0: _skel.set_bone_pose_scale(_bi[b], Vector3.ONE * k)
	for j in 2:
		var h := gfr(a, o + 144 + j * 12)
		if a[o + 168 + j] > 0.5: h.basis.y = -h.basis.y
		h.basis = h.basis * k; (_glove[j] as Node3D).transform = h
		if kind == 2 or kind == 4: (_hands[j] as Node3D).transform = h
		var f := gfr(a, o + 170 + j * 12)
		if j == 1: f.basis.y = -f.basis.y
		f.basis = f.basis * k; (_skate[j] as Node3D).transform = f
	var hf := gfr(a, o + 194); hf.basis = hf.basis * (1.0 + (k - 1.0) * 0.4); _head.transform = hf; _helmet.transform = hf   # (heads differ less than heights do)
	var top := v3(a, o + 206); var blade := v3(a, o + 209); var sd := v3(a, o + 212); var side := a[o + 215]; var ba := a[o + 216]; var s := a[o + 217]
	# the stick, as the game builds it: the shaft from the knob to the heel, the knob's tape, the blade and its taped toe
	var a0 := top - sd * (0.07 * s); var L := (blade - a0).length(); var ax := (blade - a0) / maxf(L, 1e-4)
	var px := ax.cross(Vector3(0, 0, 1)); px = px.normalized() if px.length() > 1e-3 else Vector3(1, 0, 0); var py := ax.cross(px)
	_place(_box[0], (a0 + blade) * 0.5, px, py, ax, Vector3.ZERO, Vector3(0.04 * s, 0.04 * s, L * 0.5))
	_place(_box[1], top + sd * (0.02 * s), px, py, sd, Vector3.ZERO, Vector3(0.052 * s, 0.052 * s, 0.12 * s))
	var bz := maxf(0.08, blade.z); var bx := Vector3(cos(ba), sin(ba), 0); var by := Vector3(-sin(ba), cos(ba), 0); var bo := Vector3(blade.x, blade.y, bz)
	# (the blade: its heel where the shaft meets it, curving toward the toe - his forehand's way: side)
	_blade.transform = Transform3D(Basis(g(bx) * (FT * s), g(by) * (FT * s * (1.0 if side >= 0.0 else -1.0)), g(Vector3(0, 0, 1)) * FT), g(bo) * FT)
	_colors(a, o + 218)
	_sweater(a, o + 326)
	if a.size() >= o + 392: _face(a, o + 353)

# a sweater's number and name (nm: its letters' codes, 0 past the end) as kit_jersey.gdshaderinc reads them: the
# name as the sheet's glyphs (10-35: A-Z), < 0 past its end
static func marks(m: ShaderMaterial, num: float, nm: PackedFloat32Array) -> void:
	setp(m, "num", num)
	var gl := PackedFloat32Array()
	for k in nm.size():
		var ch := int(nm[k])
		if ch >= 65 and ch <= 90 and gl.size() == k: gl.append(10 + ch - 65)
	while gl.size() < 12: gl.append(-1.0)
	setp(m, "nm0", Vector4(gl[0], gl[1], gl[2], gl[3])); setp(m, "nm1", Vector4(gl[4], gl[5], gl[6], gl[7])); setp(m, "nm2", Vector4(gl[8], gl[9], gl[10], gl[11]))

# what's on his sweater (kit_jersey.gdshaderinc): his number, his name across the shoulders (the sheet's glyphs: the
# shader spaces and fits them), the number's colours, the collar's lace, his team's crest
func _sweater(a: PackedFloat32Array, o: int) -> void:
	var t := a.slice(o, o + 26); var m: ShaderMaterial = _mats["body"]
	var cr: Texture2D = crests[int(t[1]) & 1] if crests.size() == 2 and kind != 2 and kind != 4 else null
	if cr != _crest:
		_crest = cr; setp(m, "has_crest", 1.0 if cr else 0.0)
		if cr: setp(m, "crest", cr)
	if t == _marks: return
	_marks = t; marks(m, t[0], t.slice(2, 14))
	var hsh := int(t[0]) * 7 + int(t[1]) * 3 + int(t[2])
	_visor.visible = kind != 2 and kind != 4 and hsh % 11 != 3   # (most wear one: the officials don't, nor the odd old-timer)
	var black := hsh % 10 < 3   # (a few tape their blades black)
	setp(_blade.material_override, "pal", pal([Color8(20, 23, 29), Color8(34, 36, 41) if black else Color8(233, 237, 242)]))
	setp(m, "num_fill", Vector3(t[14], t[15], t[16]) / 255.0); setp(m, "num_line", Vector3(t[17], t[18], t[19]) / 255.0)
	setp(m, "num_sleeve", Vector3(t[20], t[21], t[22]) / 255.0); setp(m, "lace_col", Vector3(t[23], t[24], t[25]) / 255.0)
