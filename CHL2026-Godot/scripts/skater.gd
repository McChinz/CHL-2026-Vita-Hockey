# A skater: the pack's body (skinned to the game's 12 bones), his gloves, skates, head, helmet and stick, posed every
# frame by the same math as the C++ game's drawSkater3 / sk3Bones (GoalieSimVita/cpp/src/sk_draw3d.cpp, skater3.inc):
# the stride (each leg pushing out to the side and back, then recovering under his hips), the crouch and lean, the
# carve into turns, two hands on the stick with the blade on the ice ahead.
#
# The pose is worked out in the game's own space - feet, x forward, y his left, z up, him at the origin - then turned
# into Godot's (metres, X his left, Y up, Z forward). Godot isn't mirrored the way the C++ camera is, so a left shot
# carries the blade on his left (+y).
extends Node3D

const FT := 0.3048
const S := 1.6                     # the skater unit, feet (SCL)
const BONES := ["PELVIS", "CHEST", "CLAV_L", "CLAV_R", "UARM_L", "UARM_R", "FARM_L", "FARM_R", "THIGH_L", "THIGH_R", "SHIN_L", "SHIN_R"]

static var _scenes := {}
static var _rig := {}

var kit: Dictionary
var lefty := true
var vel := Vector2.ZERO            # feet/s, the rink's x and y
var ang := 0.0                     # where he faces (the rink's angle)
var ph := 0.0                      # the stride's clock
var number := 0
var hi_detail := false
var has_puck := false
var puck_spot := Vector3.ZERO      # where the puck sits on his blade (his own space, Godot's)
var _t := 0.0

var _skel: Skeleton3D
var _bi := {}
var _bind := {}                    # bone -> Transform3D in the game's space (feet)
var _glove := []
var _skate := []
var _head: Node3D
var _helmet: Node3D
var _shaft: MeshInstance3D
var _blade: MeshInstance3D
var _tape: MeshInstance3D
var _blob: MeshInstance3D

static func _scene(path: String) -> PackedScene:
	if not _scenes.has(path): _scenes[path] = load(path)
	return _scenes[path]

static func rig() -> Dictionary:
	if _rig.is_empty():
		var f := FileAccess.open("res://data/skater_rig.json", FileAccess.READ)
		_rig = JSON.parse_string(f.get_as_text())
	return _rig

# ---- the game's space -> Godot's
static func gv(v: Vector3) -> Vector3: return Vector3(v.y, v.z, v.x) * FT
static func gbasis(b: Basis) -> Basis: return Basis(Vector3(b.x.y, b.x.z, b.x.x), Vector3(b.y.y, b.y.z, b.y.x), Vector3(b.z.y, b.z.z, b.z.x))
static func gxf(t: Transform3D) -> Transform3D: return Transform3D(gbasis(t.basis), gv(t.origin))

# ---- the game's frame helpers (sk_draw3d.cpp)
static func pitch(m: Transform3D, a: float) -> Transform3D:
	var c := cos(a); var s := sin(a); var o := m
	o.basis.x = m.basis.x * c - m.basis.z * s; o.basis.z = m.basis.x * s + m.basis.z * c; return o
static func roll(m: Transform3D, a: float) -> Transform3D:
	var c := cos(a); var s := sin(a); var o := m
	o.basis.y = m.basis.y * c + m.basis.z * s; o.basis.z = -m.basis.y * s + m.basis.z * c; return o
static func move_to(m: Transform3D, p: Vector3) -> Transform3D:
	var o := m; o.origin = m * p; return o
static func ik2(a: Vector3, b: Vector3, l1: float, l2: float, pole: Vector3) -> Array:
	var d := b - a; var L := d.length()
	if L < 1e-4: return [a, b]
	var dn := d / L; var mx := (l1 + l2) * 0.985
	if L > mx: L = mx; b = a + dn * L
	var x := (l1 * l1 - l2 * l2 + L * L) / (2.0 * L); var h := sqrt(maxf(0.0, l1 * l1 - x * x))
	var pp := pole - dn * pole.dot(dn); pp = pp.normalized() if pp.length_squared() > 1e-6 else Vector3(0, 0, -1)
	return [a + dn * x + pp * h, b]
static func rframe(xd: Vector3, hinge: Vector3) -> Basis:
	var X := xd.normalized(); var Z := (hinge - X * hinge.dot(X)).normalized(); return Basis(X, Z.cross(X), Z)
static func limb(d1: Vector3, d2: Vector3, href: Vector3) -> Basis:
	var h := d1.cross(d2); var l := h.length(); var k := clampf((l - 0.05) / 0.2, 0.0, 1.0)
	var n1 := d1.normalized(); var hr := href - n1 * href.dot(n1)
	if l > 1e-6:
		h /= l
		if h.dot(hr) < 0.0 and k < 0.5: h = -h
	else: h = hr
	return rframe(d1, (hr * (1.0 - k) + h * k).normalized())
static func rpart(R: Basis, t: float) -> Basis:
	var q := R.get_rotation_quaternion()
	if q.w < 0: q = -q
	var o := Quaternion(q.x * t, q.y * t, q.z * t, 1.0 - t + q.w * t).normalized(); return Basis(o)

func _ready() -> void:
	var r := rig()
	for i in BONES.size():
		var bn: String = BONES[i]; var br: Array = r["br"][bn]; var bo: Array = r["bo"][bn]
		_bind[bn] = Transform3D(Basis(Vector3(br[0][0], br[0][1], br[0][2]), Vector3(br[1][0], br[1][1], br[1][2]), Vector3(br[2][0], br[2][1], br[2][2])), Vector3(bo[0], bo[1], bo[2]) * S)
	var body := _scene("res://assets/models/skater_hi.glb" if hi_detail else "res://assets/models/skater.glb").instantiate()
	add_child(body)
	_skel = body.find_children("*", "Skeleton3D", true, false)[0]
	for i in _skel.get_bone_count(): _bi[_skel.get_bone_name(i)] = i
	var pal := _pal_tex(kit["mc"])
	var bm := _kit_mat(pal, 0.76, 0.3); bm.set_shader_parameter("rest_uv", 1.0)
	for mi in body.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = bm
	var gl_pal := _pal_tex([kit["glove"], kit["stripe"] if _lum(kit["glove"]) > 0.7 else kit["trim"], kit["stripe"], [176, 150, 112]])
	for k in 2:
		var g := _gear("res://assets/models/glove.glb", _kit_mat(gl_pal, 0.6, 0.35)); _glove.append(g)
	var sk_pal := _pal_tex([[28, 30, 36], [236, 238, 242], [190, 198, 208], [222, 226, 232], [70, 74, 82]])
	for k in 2:
		var s := _gear("res://assets/models/skate.glb", _kit_mat(sk_pal, 0.3, 0.6)); _skate.append(s)
	var hm_pal := _pal_tex([kit["helm"], [30, 32, 38]])
	_helmet = _gear("res://assets/models/helmet.glb", _kit_mat(hm_pal, 0.22, 0.7))
	_head = _scene("res://assets/models/head.glb").instantiate(); add_child(_head)
	# the stick: a dark composite shaft, the blade taped white
	var stick_m := StandardMaterial3D.new(); stick_m.albedo_color = Color(0.08, 0.085, 0.1); stick_m.roughness = 0.35
	var tape_m := StandardMaterial3D.new(); tape_m.albedo_color = Color(0.92, 0.93, 0.95); tape_m.roughness = 0.8
	_shaft = _box(stick_m); _blade = _box(stick_m); _tape = _box(tape_m)
	# the soft dark round his skates
	_blob = MeshInstance3D.new(); var q := QuadMesh.new(); q.size = Vector2(1.9, 1.9); q.orientation = PlaneMesh.FACE_Y; _blob.mesh = q
	var sm := ShaderMaterial.new(); sm.shader = load("res://shaders/shadow.gdshader"); sm.set_shader_parameter("strength", 0.45); _blob.material_override = sm
	_blob.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(_blob)

static func _lum(c: Array) -> float: return (0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]) / 255.0

static func _pal_tex(cols: Array) -> ImageTexture:
	var img := Image.create(32, 1, false, Image.FORMAT_RGB8)
	for i in 32:
		var c: Array = cols[mini(i, cols.size() - 1)]
		img.set_pixel(i, 0, Color8(int(c[0]), int(c[1]), int(c[2])))
	return ImageTexture.create_from_image(img)

static func _kit_mat(pal: Texture2D, rough: float, spec: float) -> ShaderMaterial:
	var m := ShaderMaterial.new(); m.shader = load("res://shaders/kit.gdshader")
	m.set_shader_parameter("pal", pal); m.set_shader_parameter("rough", rough); m.set_shader_parameter("spec", spec); return m

func _gear(path: String, mat: Material) -> Node3D:
	var n: Node3D = _scene(path).instantiate(); add_child(n)
	for mi in n.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = mat
	return n

func _box(m: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new(); var b := BoxMesh.new(); b.size = Vector3.ONE; mi.mesh = b; mi.material_override = m; add_child(mi); return mi

# a box between two points (the game's space, feet), w wide across (along side), t thick
func _span(mi: MeshInstance3D, a: Vector3, b: Vector3, side: Vector3, w: float, t: float) -> void:
	var d := b - a; var L := d.length()
	if L < 1e-4: return
	var Z := d / L; var X := (side - Z * side.dot(Z)).normalized(); var Y := Z.cross(X)
	mi.transform = gxf(Transform3D(Basis(X * (w * FT), Y * (t * FT), Z * (L * FT)), (a + b) * 0.5))   # (the box is 1 m: its size in feet, made metres)

func _set_bone(bn: String, R: Basis, o: Vector3, glob: Dictionary) -> void:
	glob[bn] = Transform3D(gbasis(R), gv(o))

func pose(dt: float) -> void:
	var s := S
	var sp := vel.length(); var m := clampf(sp / 14.0, 0.0, 1.0)
	ph += sp * dt * 0.45
	var st := sin(ph * 1.05) * m
	var latv := -vel.x * sin(ang) + vel.y * cos(ang)
	var carve := clampf(latv / 26.0, -0.32, 0.32)
	var lean := 0.55 + 0.3 * m
	var side := 1.0 if lefty else -1.0
	var base := roll(Transform3D.IDENTITY, -carve)
	var hipZ := (1.84 - 0.14 * m) * s; var hipX := -0.12 * s * (1.0 + m)
	var LT := 1.0 * s; var LS := 1.0 * s
	var H := [Vector3.ZERO, Vector3.ZERO]; var K := [Vector3.ZERO, Vector3.ZERO]; var A := [Vector3.ZERO, Vector3.ZERO]; var foot := [Transform3D(), Transform3D()]
	for k: int in [-1, 1]:
		var u := sin(ph * 1.05 + (0.0 if k > 0 else PI)) * m; var e := maxf(0.0, u); var r := maxf(0.0, -u)
		var fl := Vector3(-0.12 * s - 0.95 * s * e, k * (0.36 + 0.62 * e) * s, 0.3 * s) if e > 0 else Vector3((-0.12 + 0.32 * r) * s, k * (0.36 - 0.05 * r) * s, (0.3 + 0.32 * r) * s)
		var h: Vector3 = base * Vector3(hipX, k * 0.25 * s, hipZ); var a: Vector3 = base * fl
		var res := ik2(h, a, LT, LS, base.basis.x + base.basis.y * (k * 0.22)); var kn: Vector3 = res[0]; a = res[1]
		var ta := k * (0.12 + 0.5 * e); var c := cos(ta); var sn := sin(ta)
		var fb := Transform3D(Basis(base.basis.x * c + base.basis.y * sn, base.basis.x * -sn + base.basis.y * c, base.basis.z), a)
		var i := 0 if k > 0 else 1                       # (0: his left, +y)
		H[i] = h; K[i] = kn; A[i] = a; foot[i] = fb
	var tor := pitch(move_to(base, Vector3(hipX, 0, hipZ + 0.05 * s)), lean)
	tor = roll(tor, -st * 0.1)
	var torH := tor
	if true:   # two hands on the stick: the shoulders turn and dip toward his stick side
		var a2 := -side * 0.3; var c2 := cos(a2); var s2 := sin(a2); var X := tor.basis.x; var Y := tor.basis.y
		tor.basis.x = X * c2 + Y * s2; tor.basis.y = Y * c2 - X * s2; tor = roll(tor, -side * 0.15)
	var shL: Vector3 = tor * Vector3(0, 0.5 * s, 1.22 * s); var shR: Vector3 = tor * Vector3(0, -0.5 * s, 1.22 * s)
	var hf := pitch(move_to(torH, Vector3(0.03 * s, 0, 1.41 * s)), -lean * 0.7); hf.origin = tor * Vector3(0.03 * s, 0, 1.41 * s)
	# the stick: the blade on the ice ahead on his stick side, the knob in his top hand
	var fwd := base.basis.x; var lat := base.basis.y * side
	var top: Vector3 = tor * Vector3(0.42 * s, -side * 0.1 * s, 0.52 * s)
	_t += dt
	var blade := fwd * (2.3 * s) + lat * (0.85 * s); blade.z = 0.1
	if has_puck: blade += base.basis.y * (sin(_t * 6.5) * 0.42 * s) + fwd * (cos(_t * 6.5) * 0.15 * s)   # (handling it)
	var tt: Vector3 = tor * Vector3(0.55 * s, -side * 0.05 * s, 0.32 * s); var tf := blade + (tt - blade).normalized() * (3.05 * s); var sT := shR if side > 0 else shL
	top = tf if (tf - sT).length() < 1.3 * s else tt
	var shTop := shR if side > 0 else shL; var shBot := shL if side > 0 else shR
	var reach := func(q: Vector3) -> Vector3:
		var d := q - shBot; var l := d.length(); return shBot + d * (minf(0.12 * s, l) / l) if l > 1e-6 else shBot
	var t := 0.48; var handLow := top
	while t > 0.25:
		var q := top + (blade - top) * t
		if (q - reach.call(q)).length() < 1.34 * s: break
		t -= 0.01
	handLow = top + (blade - top) * t
	var sd := (blade - top).normalized(); var shBotR: Vector3 = reach.call(handLow)
	var top_ := 1 if side > 0 else 0
	var gr := [Vector3.ZERO, Vector3.ZERO]; gr[top_] = top; gr[1 - top_] = handLow
	var sh := [Vector3.ZERO, Vector3.ZERO]; var el := [Vector3.ZERO, Vector3.ZERO]; var hand := [Transform3D(), Transform3D()]; var flip := [false, false]
	for k in 2:
		var outv := -0.9 if k == top_ else 0.9
		sh[k] = shTop if k == top_ else shBotR
		var res := ik2(sh[k], gr[k], 0.68 * s, 0.7 * s, Vector3(0, 0, -1) + lat * outv - fwd * 0.45); el[k] = res[0]; gr[k] = res[1]
		var fd: Vector3 = (gr[k] - el[k]).normalized(); var pk: Vector3 = gr[k] - top; var off := (pk - sd * pk.dot(sd)).length()
		var ax := sd if off < 0.15 * s else fd.cross(Vector3(0, 0, 1)).normalized()
		var ay := ax - fd * ax.dot(fd)
		if ay.length() < 0.25: ay = lat - fd * lat.dot(fd)
		var X := fd; var Y := ay.normalized(); var Z := X.cross(Y)
		var fl2 := Z.dot(fwd + Vector3(0, 0, 0.4)) < 0.0
		if fl2: Y = -Y; Z = -Z
		if k == 1: fl2 = not fl2
		hand[k] = Transform3D(Basis(X, Y, Z), gr[k]); flip[k] = fl2
	# ---- the bones (sk3Bones): each from its joints, its hinge carried by its parent
	var rg := rig(); var pk_: float = rg["pk"]
	var glob := {}
	var P0 := move_to(base, Vector3(hipX, 0, hipZ)); var pel := pitch(P0, lean * pk_)
	var delta := {}
	var setb := func(bn: String, R: Basis, o: Vector3) -> void:
		var bb: Transform3D = _bind[bn]; delta[bn] = R * bb.basis.transposed(); _set_bone(bn, R, o, glob)
	setb.call("PELVIS", pel.basis, P0.origin); setb.call("CHEST", tor.basis, tor.origin)
	for k in 2:
		var sfx: String = "_L" if k == 0 else "_R"
		var dtv: Vector3 = K[k] - H[k]; var dsv: Vector3 = A[k] - K[k]
		var dP: Basis = delta["PELVIS"]; var bT: Transform3D = _bind["THIGH" + sfx]
		var Rt := limb(dtv, dsv, dP * bT.basis.z)
		setb.call("THIGH" + sfx, Rt, H[k]); setb.call("SHIN" + sfx, rframe(dsv, Rt.z), K[k])
		var du: Vector3 = el[k] - sh[k]; var df: Vector3 = gr[k] - el[k]; var dC: Basis = delta["CHEST"]; var bU: Transform3D = _bind["UARM" + sfx]
		var Ru := limb(du, df, dC * bU.basis.z)
		setb.call("UARM" + sfx, Ru, sh[k]); setb.call("FARM" + sfx, rframe(df, Ru.z), el[k])
		var dU: Basis = delta["UARM" + sfx]; var rel: Basis = dC.transposed() * dU; var bC: Transform3D = _bind["CLAV" + sfx]
		setb.call("CLAV" + sfx, dC * rpart(rel, 0.33) * bC.basis, sh[k])
	for bn in BONES:
		var i: int = _bi[bn]; var g: Transform3D = glob[bn]; var p := _skel.get_bone_parent(i)
		var loc := g
		if p >= 0:
			var pg: Transform3D = glob[_skel.get_bone_name(p)]; loc = pg.affine_inverse() * g
		_skel.set_bone_pose_position(i, loc.origin); _skel.set_bone_pose_rotation(i, loc.basis.get_rotation_quaternion())
	# ---- the gear, each in its frame
	for k in 2:
		var hb: Transform3D = hand[k]
		if flip[k]: hb.basis.y = -hb.basis.y
		(_glove[k] as Node3D).transform = gxf(hb)
		var fb2: Transform3D = foot[k]
		if k == 1: fb2.basis.y = -fb2.basis.y
		(_skate[k] as Node3D).transform = gxf(fb2)
	_head.transform = gxf(hf); _helmet.transform = gxf(hf)
	var heel := blade; var knob := top - sd * (0.35 * s)
	_span(_shaft, heel, knob, lat, 0.09, 0.055)
	var hs := Vector3(sd.x, sd.y, 0).normalized(); var toe := hs.cross(Vector3(0, 0, 1))
	if toe.dot(lat) < 0: toe = -toe
	toe = (toe * 0.8 + hs * 0.35).normalized()
	_span(_blade, heel + Vector3(0, 0, 0.1), heel + toe * 1.05 + Vector3(0, 0, 0.12), Vector3(0, 0, 1), 0.28, 0.05)
	_span(_tape, heel + toe * 0.12 + Vector3(0, 0, 0.1), heel + toe * 0.98 + Vector3(0, 0, 0.12), Vector3(0, 0, 1), 0.3, 0.06)
	_blob.position = Vector3(0, 0.02, 0)
	puck_spot = gv(heel + toe * 0.5 + Vector3(0, 0, 0.0)) + Vector3(0, 0.0, 0)
