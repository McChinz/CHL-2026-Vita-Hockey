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
var _box := []                     # the shaft, the knob's tape, the blade, the toe's tape
var _mats := {}
var _cols := PackedFloat32Array()
var _marks := PackedFloat32Array()   # (what's on his sweater, as last set: number, team, name, colours)
var _crest: Texture2D
var kind := 0                      # 0 on the ice, 1 on his bench, 2 the linesman (natworld.h NatSk kind)
var _hands := []                   # (the linesman's: bare)
var _hand_c := Vector3.ZERO        # (where a hand is in a glove's frame: the middle of the glove model, a little in from its cuff)
var _hand_s := Vector3.ONE
const GLYPHS := preload("res://assets/textures/kit_glyphs.png")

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
	for mi in _head.find_children("*", "MeshInstance3D", true, false):
		var sm: Material = (mi as MeshInstance3D).mesh.surface_get_material(0); var hm := mat(null, 0.1, Color.WHITE, 4)
		if sm is BaseMaterial3D and (sm as BaseMaterial3D).albedo_texture: setp(hm, "tex", (sm as BaseMaterial3D).albedo_texture); setp(hm, "use_tex", 1.0)
		(mi as MeshInstance3D).material_override = hm
	var gm: Array = (_glove[0] as Node3D).find_children("*", "MeshInstance3D", true, false)
	if gm.size() > 0:
		var gmi: MeshInstance3D = gm[0]; var bb: AABB = gmi.mesh.get_aabb(); var tr: Transform3D = (_glove[0] as Node3D).global_transform.affine_inverse() * gmi.global_transform if gmi.is_inside_tree() else gmi.transform
		_hand_c = tr * bb.get_center(); _hand_s = (tr.basis * bb.size).abs() * 0.5
	for k in 2:   # (the linesman's bare hands: no hockey gloves)
		var hm := MeshInstance3D.new(); var sp := SphereMesh.new(); sp.radius = 0.5; sp.height = 1.0; sp.radial_segments = 10; sp.rings = 6; hm.mesh = sp
		hm.material_override = mat(null, 0.1, Color8(224, 168, 120), 4); add_child(hm); unculled(hm); hm.visible = false; _hands.append(hm)
	for c in [Color8(32, 37, 46), Color8(233, 237, 242), Color8(20, 23, 29), Color8(233, 237, 242)]:
		var mi := MeshInstance3D.new(); var b := BoxMesh.new(); b.size = Vector3.ONE; mi.mesh = b; mi.material_override = mat(null, 0.45, c, 5); add_child(mi); unculled(mi); _box.append(mi)

# the kit: the jersey's 31 parts, glove, stripe, trim, helmet, skin (only rebuilt when it changes)
func _colors(a: PackedFloat32Array, o: int) -> void:
	var c := a.slice(o, o + 108)
	if c == _cols: return
	_cols = c; var C := []
	for i in 36: C.append(Color8(int(c[i * 3]), int(c[i * 3 + 1]), int(c[i * 3 + 2])))
	setp(_mats["body"], "pal", pal(C.slice(0, 31)))
	var glove: Color = C[31]; var lum := glove.r * 0.299 + glove.g * 0.587 + glove.b * 0.114
	setp(_mats["glove"], "pal", pal([glove, C[32] if lum > 0.7 else C[33], C[32], Color8(176, 150, 112)]))
	setp(_mats["helmet"], "pal", pal([C[34], Color8(30, 32, 38)]))

# a box: its centre and half sizes in a frame (the game's: o, x, y, z)
func _place(mi: MeshInstance3D, o: Vector3, x: Vector3, y: Vector3, z: Vector3, c: Vector3, h: Vector3) -> void:
	var p := o + x * c.x + y * c.y + z * c.z
	mi.transform = Transform3D(Basis(g(x) * (2.0 * h.x * FT), g(y) * (2.0 * h.y * FT), g(z) * (2.0 * h.z * FT)), g(p) * FT)

# one frame of his pose (natives.gd: a, from offset o - see chl_game.cpp world())
func apply(a: PackedFloat32Array, o: int) -> void:
	var kd := int(a[o + 352])
	if kd != kind:
		kind = kd; setp(_mats["body"], "stripes", 1.0 if kd == 2 else 0.0)
		for b in _box: (b as Node3D).visible = kd != 2
		for gl in _glove: (gl as Node3D).visible = kd != 2
		for h in _hands: (h as Node3D).visible = kd == 2
		_marks = PackedFloat32Array(); _crest = null
	var glob := []
	for b in 12: glob.append(gfr(a, o + b * 12))
	for b in 12:
		var t: Transform3D = glob[b]; var p: int = _par[b]
		if p >= 0: t = (glob[BONES.find(_skel.get_bone_name(p))] as Transform3D).affine_inverse() * t
		_skel.set_bone_pose_position(_bi[b], t.origin); _skel.set_bone_pose_rotation(_bi[b], t.basis.get_rotation_quaternion())
	for k in 2:
		var h := gfr(a, o + 144 + k * 12)
		if a[o + 168 + k] > 0.5: h.basis.y = -h.basis.y
		(_glove[k] as Node3D).transform = h
		if kind == 2: (_hands[k] as Node3D).transform = Transform3D(h.basis * Basis.from_scale(_hand_s * 1.05), h * _hand_c)
		var f := gfr(a, o + 170 + k * 12)
		if k == 1: f.basis.y = -f.basis.y
		(_skate[k] as Node3D).transform = f
	var hf := gfr(a, o + 194); _head.transform = hf; _helmet.transform = hf
	var top := v3(a, o + 206); var blade := v3(a, o + 209); var sd := v3(a, o + 212); var side := a[o + 215]; var ba := a[o + 216]; var s := a[o + 217]
	# the stick, as the game builds it: the shaft from the knob to the heel, the knob's tape, the blade and its taped toe
	var a0 := top - sd * (0.07 * s); var L := (blade - a0).length(); var ax := (blade - a0) / maxf(L, 1e-4)
	var px := ax.cross(Vector3(0, 0, 1)); px = px.normalized() if px.length() > 1e-3 else Vector3(1, 0, 0); var py := ax.cross(px)
	_place(_box[0], (a0 + blade) * 0.5, px, py, ax, Vector3.ZERO, Vector3(0.04 * s, 0.04 * s, L * 0.5))
	_place(_box[1], top + sd * (0.02 * s), px, py, sd, Vector3.ZERO, Vector3(0.052 * s, 0.052 * s, 0.12 * s))
	var bz := maxf(0.08, blade.z); var bx := Vector3(cos(ba), sin(ba), 0); var by := Vector3(-sin(ba), cos(ba), 0); var bo := Vector3(blade.x, blade.y, bz)
	_place(_box[2], bo, bx, by, Vector3(0, 0, 1), Vector3(0.16 * s, 0, 0.03), Vector3(0.21 * s, 0.034 * s, 0.09 * s))
	var ta := ba - side * 0.28; var tx := Vector3(cos(ta), sin(ta), 0); var ty := Vector3(-sin(ta), cos(ta), 0); var to := bo + bx * (0.35 * s)
	_place(_box[3], to, tx, ty, Vector3(0, 0, 1), Vector3(0.18 * s, 0, 0.035), Vector3(0.2 * s, 0.032 * s, 0.085 * s))
	_colors(a, o + 218)
	_sweater(a, o + 326)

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
	var cr: Texture2D = crests[int(t[1]) & 1] if crests.size() == 2 and kind != 2 else null
	if cr != _crest:
		_crest = cr; setp(m, "has_crest", 1.0 if cr else 0.0)
		if cr: setp(m, "crest", cr)
	if t == _marks: return
	_marks = t; marks(m, t[0], t.slice(2, 14))
	setp(m, "num_fill", Vector3(t[14], t[15], t[16]) / 255.0); setp(m, "num_line", Vector3(t[17], t[18], t[19]) / 255.0)
	setp(m, "num_sleeve", Vector3(t[20], t[21], t[22]) / 255.0); setp(m, "lace_col", Vector3(t[23], t[24], t[25]) / 255.0)
