# A goalie: the pack's goalie body (jersey over the chest protector, sleeves over the arm pads, pants), his pads that
# bend at the knee, skates, trapper, blocker, the one-piece stick, the head in his mask painted in the club's colours -
# all posed every frame by a straight port of the C++ game's gBody (GoalieSimVita/cpp/src/sk_draw3d.cpp): the ready
# stance (feet wide, knees in, the pads a V, the glove out and open, the blocker out with the stick across the
# five-hole), the butterfly and half splits, reaching for the shot through his whole body (hips, spine, lean, the
# shoulders turning, the other arm out for balance, the overshoot), sealing a post, sliding, the set when a shooter
# winds up, the little bounce between saves, his head on the puck, the shuffles and strides, and the stick that turns
# in his blocker hand.
#
# The pose is worked out in his own space, exactly as the game draws him: feet, x ahead of him, y across with +y his
# BLOCKER side (the game's frame is mirrored), z up, his feet at the origin. Godot shows that space mirrored across his
# middle (the Mirror node), so here he catches with his left hand, the real way round.
extends Node3D

const FT := 0.3048
const GSCL := 1.72
const G_UA := 0.8
const G_UF := 0.86
const G_TH := 1.09
const G_SH := 1.15
const G_TL := 1.32
const G_GLV := 0.8
const G_ICE := 1.38 / 1.72
const HEADH := 0.47 * 1.6
const GHEAD := 1.72 / 1.3 * 1.18
const ST := [1.35, 0.34, 1.38, 1.9, 1.02, 1.42]
enum { GP_NONE, GP_LO, GP_KICK, GP_HI, GP_BODY, GP_DIVE, GP_POKE, GP_COVER, GP_LOOK, GP_SPRAWL, GP_SHOVE }

static var _rig := {}
static var _scenes := {}
static var native := false         # (the full game: the C++ game poses him and Godot draws him - natives.gd, apply_native)
var _bmat: ShaderMaterial
var _gmat: ShaderMaterial
var _mstyle := -1
var _cols := PackedFloat32Array()

var kit: Dictionary                # the sweater he's in (kits.json: home or away)
var club: Dictionary               # his club (kits.json), for the mask's paint (its home colours)
var ti := 0

# ---- what the game tells him (his own space: see above). The save: pose, which side (+1 his glove side), its clock
var an_p := GP_NONE
var an_s := 1.0
var an_t := 0.0
var an_i := 0.09
var an_h := 0.38
var an_o := 0.22
var has_an := false
var aim_on := false                # reaching for where he reads the shot going ...
var aty := 0.0                     # ... across him (in units of his size, + his glove side)
var atz := 0.0                     # ... and how high
var hug_k := 0.0                   # sealing a post (0..1), and which (+1 his glove side)
var hug_s := 1.0
var slide_k := 0.0                 # a butterfly slide
var set_k := 0.0                   # a shooter winding up in front of him
var gv := Vector2.ZERO             # how he's skating (feet/s, his own space)
var g_ph := 0.0
var push_t := 0.0
var flash_t := -9.0                # (seconds since the glove save he held on to: the flourish)
var look := Vector3(30, 0, 0)      # the puck (his space, feet)
var gt := 0.0

# ---- the pose (his space, feet)
var s := GSCL
var base := Transform3D()
var base0 := Transform3D()
var k := 1.0
var low := 0.0
var drop := 0.0
var split := 0.0
var flat := 0.0
var FX := Vector3.RIGHT
var UP := Vector3.BACK
var ank := [Vector3.ZERO, Vector3.ZERO]
var kn := [Vector3.ZERO, Vector3.ZERO]
var hip := [Vector3.ZERO, Vector3.ZERO]
var D := [Vector3.ZERO, Vector3.ZERO]
var F := [Vector3.ZERO, Vector3.ZERO]
var Wd := [Vector3.ZERO, Vector3.ZERO]
var bot := [Vector3.ZERO, Vector3.ZERO]
var top := [Vector3.ZERO, Vector3.ZERO]
var Du := [Vector3.ZERO, Vector3.ZERO]
var pel := Vector3.ZERO
var neck := Vector3.ZERO
var sp := Vector3.ZERO
var SD := Vector3.ZERO
var SF := Vector3.ZERO
var SW := Vector3.ZERO
var nb := Vector3.ZERO
var nt := Vector3.ZERO
var hm := Transform3D()
var shL := Vector3.ZERO
var shR := Vector3.ZERO
var gH := Vector3.ZERO
var bH := Vector3.ZERO
var elG := Vector3.ZERO
var elB := Vector3.ZERO
var gm := Transform3D()
var bm := Transform3D()
var heel := Vector3.ZERO
var S_ := Vector3.ZERO             # the stick: heel to hand (the paddle)
var Bd := Vector3.ZERO             # the blade, heel to toe
var Hh := Vector3.ZERO             # up the blade's face
var HL := 0.0
var wroll := 0.0
var wax := Vector3.RIGHT

# ---- the models
var _mirror: Node3D
var _bskel: Skeleton3D
var _gskel: Skeleton3D
var _bbi := []
var _gbi := []
var _bind_b := []                  # the body bones' bind joints (his space, feet)
var _head: Node3D
var _mask: Node3D
var _blob: MeshInstance3D

static func rig() -> Dictionary:
	if _rig.is_empty(): _rig = JSON.parse_string(FileAccess.open("res://data/goalie_rig.json", FileAccess.READ).get_as_text())
	return _rig
static func _scene(path: String) -> PackedScene:
	if not _scenes.has(path): _scenes[path] = load(path)
	return _scenes[path]

# ---- his space -> Godot's (the same turn the skaters use: Skater.gv)
static func g3(v: Vector3) -> Vector3: return Vector3(v.y, v.z, v.x) * FT
static func gb(b: Basis) -> Basis: return Basis(Vector3(b.x.y, b.x.z, b.x.x), Vector3(b.y.y, b.y.z, b.y.x), Vector3(b.z.y, b.z.z, b.z.x))
static func gx(t: Transform3D) -> Transform3D: return Transform3D(gb(t.basis), g3(t.origin))

# ---- the game's frame helpers
static func frame_at(x: float, y: float, z: float, yaw: float) -> Transform3D:
	return Transform3D(Basis(Vector3(cos(yaw), sin(yaw), 0), Vector3(-sin(yaw), cos(yaw), 0), Vector3(0, 0, 1)), Vector3(x, y, z))
static func pitch(m: Transform3D, a: float) -> Transform3D:
	var c := cos(a); var sn := sin(a); var o := m
	o.basis.x = m.basis.x * c - m.basis.z * sn; o.basis.z = m.basis.x * sn + m.basis.z * c; return o
static func roll(m: Transform3D, a: float) -> Transform3D:
	var c := cos(a); var sn := sin(a); var o := m
	o.basis.y = m.basis.y * c + m.basis.z * sn; o.basis.z = -m.basis.y * sn + m.basis.z * c; return o
static func lerp3(a: Vector3, b: Vector3, t: float) -> Vector3: return a + (b - a) * t
static func ik2(a: Vector3, b: Vector3, l1: float, l2: float, pole: Vector3) -> Vector3:
	var d := b - a; var L := d.length()
	if L < 1e-4: return a
	var dn := d / L; var mx := (l1 + l2) * 0.985
	if L > mx: L = mx
	var x := (l1 * l1 - l2 * l2 + L * L) / (2.0 * L); var h := sqrt(maxf(0.0, l1 * l1 - x * x))
	var pp := pole - dn * pole.dot(dn); pp = pp.normalized() if pp.length_squared() > 1e-6 else Vector3(0, 0, -1)
	return a + dn * x + pp * h
static func cl(v: float, a: float = 0.0, b: float = 1.0) -> float: return clampf(v, a, b)
func _elbow(sh: Vector3, hd: Vector3, sgn: float) -> Vector3:
	var UA := G_UA * s; var UF := G_UF * s; var dv := hd - sh; var dl := maxf(1e-3, dv.length()); var dn := dv / dl; dl = minf(dl, (UA + UF) * 0.99)
	var pole := -UP + base.basis.y * (sgn * 0.7) - FX * 0.2; var pp := pole - dn * pole.dot(dn); pp = pp.normalized() if pp.length_squared() > 1e-6 else -UP
	var a := (UA * UA - UF * UF + dl * dl) / (2.0 * dl)
	return sh + dn * a + pp * sqrt(maxf(0.0, UA * UA - a * a))

# ---- the pose (gBody)
func body_pose(gait: bool) -> void:
	s = GSCL
	base = frame_at(0, 0, 0, 0); base.basis.y = -base.basis.y                    # mirrored: +y is his glove (left) hand
	var P := an_p if has_an else GP_NONE; var side := an_s if has_an else 1.0
	k = 1.0
	if has_an:
		var t := an_t; k = t / an_i if t < an_i else (1.0 if t < an_i + an_h else maxf(0.0, 1.0 - (t - an_i - an_h) / an_o))
		if t >= an_i + an_h: k = k * k * (3.0 - 2.0 * k)
	base0 = base
	var aim := has_an and aim_on and P != GP_POKE and P != GP_COVER and P != GP_LOOK and P != GP_NONE and P != GP_SPRAWL and P != GP_SHOVE
	var ay := aty if aim else 0.0; var az := atz if aim else 0.0
	var sj := 1.0 if ay > 0 else -1.0
	drop = cl((2.5 - az) / 0.85) * k if aim else 0.0   # (down for anything below his shoulders)
	split = cl((absf(ay) - 1.2) / 1.2) * drop if aim else 0.0
	low = maxf(k if (P == GP_LO or P == GP_KICK) else 0.0, drop)
	var hug := 0.0 if aim else hug_k
	if hug > 0.01: sj = hug_s; low = maxf(low, 0.85 * hug); split = maxf(split, 0.7 * hug)
	low = maxf(low, 0.9 * slide_k * (0.5 if aim else 1.0))
	if P == GP_DIVE: base = roll(base, -side * 1.15 * k)
	elif P == GP_SPRAWL: base = pitch(base, 1.38 * k); base.origin.z += 0.45 * s * k
	elif aim:
		var lean := cl((absf(ay) - 2.3) / 1.6) * (0.45 - 0.25 * drop) * k
		if lean > 0: base = roll(base, -sj * lean)
	var up := k if (P == GP_HI or P == GP_BODY) and not aim else 0.0; var gUp := up if side > 0 else 0.0; var bUp := up if side < 0 else 0.0
	var L := func(p: Vector3) -> Vector3: return base * (p * s)
	var J := func(a: Vector3, b: Vector3) -> Vector3: return base * (lerp3(a, b, low) * s)
	FX = base.basis.x; UP = base.basis.z
	var BY := base.basis.y
	# skating: which way he's going in his own frame, and how hard
	var gSp := gv.length() if gait else 0.0
	var gAmt := cl((gSp - 0.45) / 3.0) if gait and P == GP_NONE and not aim and low < 0.3 else 0.0
	var gfx := 0.0; var gfy := 0.0
	if gAmt > 0: var v3 := Vector3(gv.x, gv.y, 0); gfx = v3.dot(base.basis.x) / gSp; gfy = v3.dot(BY) / gSp
	var fwdSk := gSp > 9.0 and not (push_t > 0.0)
	# the save through his whole body
	var aimK := k if aim else 0.0
	if aim and has_an and an_t > an_i: var e := an_t - an_i; aimK *= 1.0 + 0.22 * exp(-e * 9.0) * cos(e * 22.0)
	var wide := cl((absf(ay) - 0.35) / 1.5); var hiK := cl((az - 1.7) / 1.3)
	var shY := sj * 0.2 * wide * (1.0 - 0.7 * drop) * aimK
	var bendY := sj * (0.3 + 0.32 * hiK) * wide * (1.0 - 0.45 * drop) * aimK
	var twist := sj * 0.36 * cl(absf(ay) / 1.3) * (1.0 - 0.35 * drop) * aimK
	var leanIn := (0.2 + 0.1 * drop) * aimK
	var setK := set_k if P == GP_NONE and not aim else 0.0
	low = maxf(low, 0.14 * setK); leanIn += 0.16 * setK
	var idle := (1.0 - cl(gAmt * 3.0)) * (1.0 - cl(low * 2.0)) * (1.0 - cl(slide_k)) * (1.0 - setK) if P == GP_NONE and not aim else 0.0
	var iph := gt * 5.6 + ti * 2.3; var bob := -idle * 0.03 * s * (0.5 + 0.5 * sin(iph))
	for li in 2:
		var j := 1.0 if li else -1.0
		var sx := split if j == sj else 0.0
		var a: Vector3 = J.call(Vector3(0.1, j * ST[0], 0.3 * G_ICE), Vector3(-0.15 + 0.4 * sx, j * (1.65 + 1.05 * sx), 0.3 * G_ICE))
		var kk: Vector3 = J.call(Vector3(0.72, j * ST[1], 1.3), Vector3(0.48 - 0.08 * sx, j * (0.33 + 0.8 * sx), (0.5 - 0.08 * sx) * G_ICE))
		var h: Vector3 = J.call(Vector3(-0.25, j * 0.3, 1.98), Vector3(-0.12, j * 0.32, 1.38))
		h += BY * (shY * s) + base.basis.z * bob
		kk = lerp3(ik2(h, a, G_TH * s, G_SH * s, FX - BY * (j * 0.55) + UP * 0.15), kk, low)
		if gAmt > 0:
			var ph := g_ph + (PI if li else 0.0); var push := maxf(0.0, sin(ph)); var rec := maxf(0.0, -sin(ph)); var off: Vector3
			if fwdSk: off = Vector3(-gfx * 0.9 * push + gfx * 0.35 * rec, j * 0.45 * push, 0.22 * rec)
			else:
				var trail := gfy * j < 0; var big := 1.7 if push_t > 0 else 1.0
				off = Vector3(-gfx * 0.3 * push, j * 0.55 * big * push, 0.05 * rec) if trail else Vector3(gfx * 0.25 * push, j * 0.3 * push, 0.16 * push)
			a += base.basis.x * (off.x * s * gAmt) + BY * (off.y * s * gAmt) + base.basis.z * (off.z * s * gAmt)
			kk += base.basis.x * (off.x * 0.5 * s * gAmt) + BY * (off.y * 0.45 * s * gAmt) + base.basis.z * (off.z * 0.6 * s * gAmt)
		var d := (kk - a).normalized(); var f := (FX - d * FX.dot(d)).normalized(); var w := d.cross(f).normalized()
		if w.dot(BY * j) < 0: w = -w
		ank[li] = a; kn[li] = kk; hip[li] = h; D[li] = d; F[li] = f; Wd[li] = w; bot[li] = a - d * ((0.17 + 0.13 * low) * s * G_ICE)
		# the thigh rise: the pad is one stiff piece strapped to his shin, so above the knee it carries on along the shin -
		# standing, broken back a little at the knee; down in the butterfly flat along the ice with the rest of the pad,
		# the two rises crossing in front of his knees (the glove side's in front) and his padded pants up behind them
		var th := (h - kk).normalized(); var up0 := (d * 0.76 + th * 0.24).normalized()
		var dh := d - UP * d.dot(UP); dh = dh.normalized() if dh.length_squared() > 1e-6 else d
		var fl := (dh + (FX * 0.8 + UP * 0.15 if li else UP * 0.12)).normalized()
		Du[li] = (up0 * (1.0 - low) + fl * low).normalized()
		top[li] = kk + Du[li] * (0.72 * s)
	pel = J.call(Vector3(-0.27, 0, 2.07), Vector3(-0.12, 0, 1.45)); neck = J.call(Vector3(0.55, 0, 3.15), Vector3(0.2, 0, 2.95))
	pel += BY * (shY * s) + base.basis.z * bob; neck += BY * ((shY + bendY) * s) + FX * (leanIn * s) + base.basis.z * bob
	neck = pel + (neck - pel).normalized() * (G_TL * s)
	if gAmt > 0:
		var bb := absf(sin(g_ph)) * 0.07 * s * gAmt; pel.z -= bb; neck.z -= bb
		if fwdSk: neck += base.basis.x * (0.4 * s * gAmt) - base.basis.z * (0.15 * s * gAmt)
	sp = neck - pel; SD = sp.normalized(); SF = (FX - SD * FX.dot(SD)).normalized(); SW = SD.cross(SF).normalized()
	if SW.dot(BY) < 0: SW = -SW
	if twist != 0.0:
		var c := cos(twist); var sn := sin(twist); var sw := SW * c + SF * sn; var sf := SF * c - SW * sn; SW = sw; SF = sf
	# the neck and head: the head pivots on the neck, his eyes on the puck (or on where he reads the shot going)
	var Hh2 := HEADH * GHEAD; var ND := (SD * 0.5 + UP * 0.5).normalized()
	nb = pel + sp * 0.975 + SF * (0.04 * s); nt = nb + ND * (0.27 * s)
	var hy := 0.0; var hp := 0.0
	var tgt: Vector3 = base0 * (Vector3(1.4, ay, az) * s) if aim else look
	var dd := tgt - nt; var dx := dd.dot(base0.basis.x); var dy := dd.dot(base0.basis.y); var hd := sqrt(dx * dx + dy * dy)
	if hd > 0.5 and dx > -0.3 * hd:
		hy = -clampf(atan2(dy, maxf(0.3, dx)), -0.85, 0.85) * (1.0 if aim else 0.8); hp = clampf(atan2(nt.z - tgt.z, hd) - 0.12, -0.35, 0.55) * 0.75
	hm = pitch(frame_at(0, 0, 0, hy), -0.06 + hp); hm.origin = nt - hm.basis * Vector3(-0.07 * Hh2, 0, 0.3 * Hh2)
	shL = pel + sp * 0.88 + SW * (0.52 * s) - SF * (0.04 * s); shR = pel + sp * 0.88 - SW * (0.52 * s) - SF * (0.04 * s)
	gH = J.call(Vector3(1.1, ST[2], ST[3] + gUp * 1.35), Vector3(0.95, 1.42, 2.15 + gUp * 1.3)); bH = J.call(Vector3(1.0, -ST[4], ST[5] + bUp * 1.25), Vector3(0.92, -1.2, 1.75 + bUp * 1.2))
	if gAmt > 0:
		var sw2 := sin(g_ph) * (0.75 if fwdSk else 0.15) * gAmt; var inn := (0.45 if fwdSk else 0.1) * gAmt
		gH += base.basis.x * (-sw2 * s) - base.basis.z * (inn * 0.8 * s) - BY * (inn * 0.5 * s)
		bH += base.basis.x * (sw2 * s) - base.basis.z * (inn * 0.6 * s) + BY * (inn * 0.3 * s)
	flat = maxf(k if P == GP_LO else 0.0, k if P == GP_POKE else 0.0)
	var useHand := aim and not (drop > 0.5 and absf(ay) < 0.7); var useG := ay > -0.35
	if aim and (not useHand or useG): flat = maxf(flat, drop)
	bH = lerp3(bH, L.call(lerp3(Vector3(1.15, -0.95, 0.62), Vector3(1.0, -1.05, 0.5), low)), flat)
	if idle > 0:
		gH += (FX * (0.025 * sin(iph * 0.5 + 1.0)) + base.basis.z * (0.035 * sin(iph * 0.8)) + BY * (0.02 * sin(iph * 0.37))) * (s * idle) + base.basis.z * bob
		bH += (base.basis.z * (0.02 * sin(iph * 0.6 + 2.0)) + FX * (0.015 * sin(iph * 0.45))) * (s * idle) + base.basis.z * bob
	if useHand:
		var shh := shL if useG else shR; var tw: Vector3 = base0 * (Vector3(1.2, ay, maxf(0.3, az)) * s); var dv := tw - shh; var dl := dv.length(); var R := (G_UA + G_UF) * 0.98 * s
		if dl > R: tw = shh + dv * (R / dl)
		if useG: gH = lerp3(gH, tw, k)
		else: bH = lerp3(bH, tw, k)
		var bk := aimK * cl(absf(ay) / 1.2); var bal := BY * (-sj * 0.28 * s) - FX * (0.12 * s) + base.basis.z * (0.1 * s)
		if useG: bH += bal * (bk * (1.0 - flat))
		else: gH += bal * bk
		if useG and has_an and an_t > an_i:
			var e2 := cl((an_t - an_i) / 0.3); gH = lerp3(gH, pel + sp * 0.7 + SF * (0.6 * s) + SW * (0.45 * s), 0.18 * e2 * e2 * (3.0 - 2.0 * e2) * k)
	if setK > 0: gH += FX * (0.2 * s * setK) - base.basis.z * (0.08 * s * setK); bH += FX * (0.12 * s * setK)
	if flash_t >= 0.0 and flash_t < 1.15:   # the flourish: a glove save he holds - in to his chest, then up and out, showing it
		var e3 := flash_t; var inn2 := cl(e3 / 0.2); var upk := cl((e3 - 0.22) / 0.28); var outk := cl((e3 - 0.8) / 0.35)
		var chest := pel + sp * 0.72 + SF * (0.6 * s) + SW * (0.35 * s); var show: Vector3 = base0 * (Vector3(1.2, 1.35, 3.35) * s)
		gH = lerp3(gH, lerp3(chest, show, upk * upk * (3.0 - 2.0 * upk)), inn2 * (1.0 - outk * outk * (3.0 - 2.0 * outk)))
	var reach := func(shh: Vector3, hh: Vector3) -> Vector3:
		var d2 := hh - shh; var l2 := d2.length(); var R2 := (G_UA + G_UF) * 0.98 * s
		return shh + d2 * (R2 / l2) if l2 > R2 else hh
	gH = reach.call(shL, gH); bH = reach.call(shR, bH)
	elG = _elbow(shL, gH, 1.0); elB = _elbow(shR, bH, -1.0)
	# the trapper: it follows the forearm, the way a wrist holds it
	var g2 := pitch(frame_at(gH.x, gH.y, gH.z, 0.3), -0.15)
	var fa := gH - elG; var fl := fa.length(); var ext := (gH - shL).length() / ((G_UA + G_UF) * s); var fw := cl((ext - 0.9) / 0.08) * 0.55
	if fl > 1e-4:
		var Zn := ((g2.basis.z * 0.92 + BY * 0.34) * (1.0 - fw) + fa * (fw / fl)).normalized(); var Xn := g2.basis.x - Zn * g2.basis.x.dot(Zn)
		if Xn.length_squared() > 1e-6: Xn = Xn.normalized(); g2.basis.z = Zn; g2.basis.x = Xn; g2.basis.y = Zn.cross(Xn)
	g2.basis.y = -g2.basis.y; gm = g2
	var b2 := pitch(frame_at(bH.x, bH.y, bH.z, -0.22), -0.1); b2.basis.y = -b2.basis.y
	# his blocker hand turns with his arm: the forearm rolls as it comes up, the board and the stick with it
	wroll = 0.0; wax = FX
	var bH0: Vector3 = J.call(Vector3(1.0, -ST[4], ST[5]), Vector3(0.92, -1.2, 1.75)); var el0 := _elbow(shR, bH0, -1.0); var Fh := Vector3(FX.x, FX.y, 0).normalized()
	var a0 := bH0 - el0; var a1 := bH - elB; a0 -= Fh * a0.dot(Fh); a1 -= Fh * a1.dot(Fh)
	if a0.length_squared() > 1e-6 and a1.length_squared() > 1e-6:
		var ang := atan2(Fh.dot(a0.cross(a1)), a0.dot(a1)); var lift := cl((bH.z - bH0.z) / (0.9 * s)); wroll = ang * 0.7 * lift; wax = Fh
	if wroll != 0.0: b2.basis = Basis(wax, wroll) * b2.basis
	bm = b2
	# the stick: one rigid piece, held at the top of the paddle; it tips back about the blade's line just as far as it
	# must for the blade to rest on the ice, and as the hand gets down to the ice it turns along the ice until it lies flat
	var LIE := deg_to_rad(58.0); var CL := cos(LIE); var SL := sin(LIE); HL = 1.7 * s
	var Yh := Vector3(base0.basis.y.x, base0.basis.y.y, 0).normalized()
	var ch := cl(bH.z / (SL * HL)); var sn2 := sqrt(1.0 - ch * ch)
	var al := -1.01 * (1.0 - ch) * (1.0 - ch)
	if P == GP_POKE: al += 0.45 * k
	var Bl := Yh * cos(al) + Fh * sin(al); var Pf := Fh * cos(al) - Yh * sin(al)
	var Upv := Vector3(0, 0, 1) * ch - Pf * sn2
	var S0 := Bl * (-CL) + Upv * SL; var Blr := Bl; var Upr := Upv
	if wroll != 0.0:
		var ff := 1.0
		for it in 8:
			var R3 := Basis(wax, wroll * ff); var s2 := R3 * S0; var bl2 := R3 * Bl; var u2 := R3 * Upv; var hl := bH - s2 * HL; var toe := hl + bl2 * (0.94 * s)
			if minf(minf(hl.z, toe.z), minf((hl + u2 * (0.21 * s)).z, (toe + u2 * (0.21 * s)).z)) > 0.02 * s: S0 = s2; Blr = bl2; Upr = u2; break
			ff *= 0.7
	heel = bH - S0 * HL; S_ = S0; Bd = Blr; Hh = Upr

# a frame from its z and a hint for its x (as the dump wrote them: sk3GoalieDump)
static func fr(o: Vector3, z: Vector3, xh: Vector3) -> Transform3D:
	z = z.normalized(); var x := (xh - z * xh.dot(z)).normalized(); return Transform3D(Basis(x, z.cross(x), z), o)

# ---- the models
func _ready() -> void:
	var r := rig()
	for i in 9: var jv: Array = r["skel"][r["joints"][i]]; _bind_b.append(Vector3(jv[0], jv[1], jv[2]))
	_mirror = Node3D.new(); _mirror.scale = Vector3.ONE if native else Vector3(-1, 1, 1); add_child(_mirror)   # (Godot's x is his across: shown mirrored, he catches left - in the full game the game's camera mirrors him itself)
	var body := _scene("res://assets/models/goalie_body.glb").instantiate(); _mirror.add_child(body)
	_bskel = body.find_children("*", "Skeleton3D", true, false)[0]
	for bn in r["bones"]: _bbi.append(_bskel.find_bone(bn))
	var bpal := _pal([[255, 255, 255]]) if native else _pal(kit["goalie"]["gmc"])
	_bmat = _mk(bpal, 0.74, 0.3, 0.1, 6)
	NatSkater.setp(_bmat, "rest_uv", 1.0)   # (his body carries its bind pose: kit_native / kit.gdshader)
	if native: NatSkater.setp(_bmat, "glyphs", NatSkater.GLYPHS)
	for mi in body.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = _bmat
	var gear := _scene("res://assets/models/goalie_gear.glb").instantiate(); _mirror.add_child(gear)
	_gskel = gear.find_children("*", "Skeleton3D", true, false)[0]
	for bn in r["gear"]: _gbi.append(_gskel.find_bone(bn))
	var cols := []
	for nm in r["slots"]: cols.append([255, 255, 255] if native else (club["home"]["goalie"] if String(nm).begins_with("m") else kit["goalie"])[nm])
	for c in r["fixed"]: cols.append(c)
	var gpal := _pal(cols)
	_gmat = _mk(gpal, 0.42, 0.45, 0.3, 7)
	for mi in gear.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = _gmat
	_head = _scene("res://assets/models/head.glb").instantiate(); _mirror.add_child(_head)
	if native:
		for mi in _head.find_children("*", "MeshInstance3D", true, false):
			var sm: Material = (mi as MeshInstance3D).mesh.surface_get_material(0); var hmat := NatSkater.mat(null, 0.1, Color.WHITE, 4)
			if sm is BaseMaterial3D and (sm as BaseMaterial3D).albedo_texture: NatSkater.setp(hmat, "tex", (sm as BaseMaterial3D).albedo_texture); NatSkater.setp(hmat, "use_tex", 1.0)
			(mi as MeshInstance3D).material_override = hmat
		_set_mask(0); NatSkater.unculled(self); return
	_mask = _scene("res://assets/models/goalie_mask%d.glb" % int(club["home"]["goalie"]["mstyle"])).instantiate(); _mirror.add_child(_mask)
	for mi in _mask.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = _mat(gpal, 0.25, 0.7)
	_blob = MeshInstance3D.new(); var q := QuadMesh.new(); q.size = Vector2(2.6, 2.4); q.orientation = PlaneMesh.FACE_Y; _blob.mesh = q
	var sm := ShaderMaterial.new(); sm.shader = load("res://shaders/shadow.gdshader"); sm.set_shader_parameter("strength", 0.5); _blob.material_override = sm
	_blob.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; _blob.position = Vector3(0, 0.02, 0.3); add_child(_blob)
	body_pose(false); apply()

const NatSkater := preload("res://scripts/nat_skater.gd")
func _mk(pal: Texture2D, rough: float, spec: float, gloss: float, kind := 0) -> ShaderMaterial: return NatSkater.mat(pal, gloss, Color.WHITE, kind) if native else _mat(pal, rough, spec)
var _mmat: ShaderMaterial   # (the full game: his mask - the gear's colours, glossy)
func _set_mask(style: int) -> void:
	if style == _mstyle and _mask: return
	_mstyle = style
	if _mask: _mask.queue_free()
	_mask = _scene("res://assets/models/goalie_mask%d.glb" % clampi(style, 0, 3)).instantiate(); _mirror.add_child(_mask)
	var mm: Material = _gmat
	if native:
		if not _mmat:
			_mmat = _gmat.duplicate(true); NatSkater.setp(_mmat, "kind", 8); NatSkater.setp(_mmat, "pal", _gmat.get_shader_parameter("pal"))
		mm = _mmat
	for mi in _mask.find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).material_override = mm
	NatSkater.unculled(_mask)

# ---- the full game: one frame of his pose and his colours from the C++ game (natives.gd; chl_game.cpp world(): 324 floats)
static func _fr12(a: PackedFloat32Array, i: int) -> Transform3D:
	return Transform3D(Basis(Vector3(a[i + 3], a[i + 4], a[i + 5]), Vector3(a[i + 6], a[i + 7], a[i + 8]), Vector3(a[i + 9], a[i + 10], a[i + 11])), Vector3(a[i], a[i + 1], a[i + 2]))
func apply_native(a: PackedFloat32Array, o: int) -> void:
	var q := func(i: int) -> Vector3: return Vector3(a[o + i * 3], a[o + i * 3 + 1], a[o + i * 3 + 2])
	pel = q.call(0); SF = q.call(1); SW = q.call(2); SD = q.call(3); FX = q.call(4); UP = q.call(5)
	shL = q.call(6); shR = q.call(7); elG = q.call(8); elB = q.call(9); gH = q.call(10); bH = q.call(11)
	heel = q.call(12); S_ = q.call(13); Bd = q.call(14); Hh = q.call(15); nb = q.call(16); nt = q.call(17); sp = q.call(18)
	for li in 2:
		var b := 19 + li * 8
		hip[li] = q.call(b); kn[li] = q.call(b + 1); ank[li] = q.call(b + 2); bot[li] = q.call(b + 3); top[li] = q.call(b + 4); D[li] = q.call(b + 5); F[li] = q.call(b + 6); Du[li] = q.call(b + 7)
	gm = _fr12(a, o + 144); bm = _fr12(a, o + 156); hm = _fr12(a, o + 168); low = a[o + 180]; s = a[o + 181]
	var c := a.slice(o + 182, o + 294)
	if c != _cols:
		_cols = c; var gmc := []; var gear := []
		for i in 25: gmc.append([c[i * 3], c[i * 3 + 1], c[i * 3 + 2]])
		for i in 11: gear.append([c[75 + i * 3], c[75 + i * 3 + 1], c[75 + i * 3 + 2]])
		for f in rig()["fixed"]: gear.append(f)
		var gp := _pal(gear); NatSkater.setp(_bmat, "pal", _pal(gmc)); NatSkater.setp(_gmat, "pal", gp); _set_mask(int(c[111]))
		if _mmat: NatSkater.setp(_mmat, "pal", gp)
	_sweater(a, o + 294)
	apply()

# what's on his sweater (natives: chl_game.cpp world() - his number, team, name, the number's two colours, the collar's
# lace, insert and V-neck): kit_jersey.gdshaderinc paints it, and his team's crest (natives.gd)
var _marks := PackedFloat32Array()
var _crest: Texture2D
func _sweater(a: PackedFloat32Array, o: int) -> void:
	var t := a.slice(o, o + 29)
	var cr: Texture2D = NatSkater.crests[int(t[1]) & 1] if NatSkater.crests.size() == 2 else null
	if cr != _crest:
		_crest = cr; NatSkater.setp(_bmat, "has_crest", 1.0 if cr else 0.0)
		if cr: NatSkater.setp(_bmat, "crest", cr)
	if t == _marks: return
	_marks = t; NatSkater.marks(_bmat, t[0], t.slice(2, 14))
	var c := func(i: int) -> Vector3: return Vector3(t[i], t[i + 1], t[i + 2]) / 255.0
	NatSkater.setp(_bmat, "num_fill", c.call(14)); NatSkater.setp(_bmat, "num_line", c.call(17)); NatSkater.setp(_bmat, "lace_col", c.call(20))
	NatSkater.setp(_bmat, "collar_col", c.call(23)); NatSkater.setp(_bmat, "vneck_col", c.call(26))

static func _pal(cols: Array) -> ImageTexture:
	var img := Image.create(maxi(32, cols.size()), 1, false, Image.FORMAT_RGB8)
	for i in img.get_width():
		var c: Array = cols[mini(i, cols.size() - 1)]; img.set_pixel(i, 0, Color8(int(c[0]), int(c[1]), int(c[2])))
	return ImageTexture.create_from_image(img)
static func _mat(pal: Texture2D, rough: float, spec: float) -> ShaderMaterial:
	var m := ShaderMaterial.new(); m.shader = load("res://shaders/kit.gdshader")
	m.set_shader_parameter("pal", pal); m.set_shader_parameter("rough", rough); m.set_shader_parameter("spec", spec); return m

# rotation taking direction a to direction b, the shortest way (bodyBones' rFromTo)
static func from_to(a: Vector3, b: Vector3) -> Basis:
	var c := a.dot(b)
	if c < -0.9995:
		var ax := (a.cross(Vector3(1, 0, 0)) if absf(a.x) < 0.9 else a.cross(Vector3(0, 1, 0))).normalized(); return Basis(ax, PI)
	var v := a.cross(b); if v.length_squared() < 1e-12: return Basis()
	return Basis(v.normalized(), acos(clampf(c, -1.0, 1.0)))

func _set_bone(sk: Skeleton3D, i: int, R: Basis, o: Vector3) -> void:
	sk.set_bone_pose_position(i, g3(o)); sk.set_bone_pose_rotation(i, gb(R).get_rotation_quaternion())
# (a body bone: its bind frame is unturned, so the turn itself goes over to Godot's axes - not a frame's axes)
func _set_bbone(i: int, R: Basis, o: Vector3) -> void:
	var cv := func(v: Vector3) -> Vector3: return Vector3(v.y, v.z, v.x)
	_bskel.set_bone_pose_position(i, g3(o)); _bskel.set_bone_pose_rotation(i, Basis(cv.call(R.y), cv.call(R.z), cv.call(R.x)).get_rotation_quaternion())

# every bone and piece from the pose
func apply() -> void:
	# the body (bodyGoalie / bodyBones): the torso's frame, then each limb turned from its bind direction to its own
	var Rt := Basis(SF, -SW, SD)
	var jb := func(i: int) -> Vector3: return _bind_b[i]
	_set_bbone(_bbi[0], Rt, pel)
	var fz := (gH - elG).normalized(); var fb := (bH - elB).normalized()
	var H := [hip[1], hip[0]]; var Kn := [kn[1], kn[0]]; var A := [ank[1], ank[0]]
	var sh := [shL, shR]; var el := [elG, elB]; var wr := [gH - fz * (0.3 * G_GLV * s), bH - fb * (0.16 * s)]
	var sk: Array = _rig["skel"]
	var bj := func(n: int) -> Vector3: var q: Array = sk[n]; return Vector3(q[0], q[1], q[2])
	for side in 2:
		var Hb: Vector3 = bj.call(1 + side); var Kb: Vector3 = bj.call(3 + side); var Ab: Vector3 = bj.call(5 + side)
		var Rth := Rt * from_to((Kb - Hb).normalized(), Rt.transposed() * ((Kn[side] - H[side]) as Vector3).normalized())
		_set_bbone(_bbi[1 + side], Rth, H[side])
		var Rsh := Rth * from_to((Ab - Kb).normalized(), Rth.transposed() * ((A[side] - Kn[side]) as Vector3).normalized())
		_set_bbone(_bbi[3 + side], Rsh, Kn[side])
		var Sb: Vector3 = bj.call(7 + side); var Eb: Vector3 = bj.call(9 + side); var Wb: Vector3 = bj.call(11 + side)
		var Rua := Rt * from_to((Eb - Sb).normalized(), Rt.transposed() * ((el[side] - sh[side]) as Vector3).normalized())
		_set_bbone(_bbi[5 + side], Rua, sh[side])
		var Rfa := Rua * from_to((Wb - Eb).normalized(), Rua.transposed() * ((wr[side] - el[side]) as Vector3).normalized())
		_set_bbone(_bbi[7 + side], Rfa, el[side])
	# the gear: each piece at its frame (sk3GoalieDump's)
	var fr_ := []
	for li in 2: fr_.append(fr(kn[li], kn[li] - bot[li], F[li])); fr_.append(fr(kn[li], Du[li], F[li]))
	for li in 2:
		var j := 1.0 if li else -1.0; var dd := Vector3(FX.x, FX.y, 0).normalized()
		fr_.append(frame_at(ank[li].x, ank[li].y, 0, atan2(dd.y, dd.x) - j * 0.25 * (1.0 - low)))
	var fa := gH - elG; var fz2 := fa.normalized() if fa.length() > 1e-4 else -gm.basis.z; var cx := (gm.basis.x - fz2 * gm.basis.x.dot(fz2)).normalized()
	fr_.append(Transform3D(Basis(cx, fz2.cross(cx), fz2), gH - fz2 * (0.24 * s * G_GLV)))
	fr_.append(Transform3D(Basis(gm.basis.x, -gm.basis.y, gm.basis.z), gm.origin))
	fr_.append(Transform3D(Basis(bm.basis.x, -bm.basis.y, bm.basis.z), bm.origin))
	fr_.append(fr(heel, S_, Bd))
	fr_.append(fr(nb, nt - nb, SF))
	for i in fr_.size():
		var t: Transform3D = fr_[i]; _set_bone(_gskel, _gbi[i], t.basis, t.origin)
		if i == 4 or i == 5: _gskel.set_bone_pose_scale(_gbi[i], Vector3.ONE if low < 0.5 else Vector3.ONE * 0.001)   # (down in the butterfly, the skates are under him: the game leaves them out)
	_head.transform = gx(hm).scaled_local(Vector3.ONE * (GHEAD / 1.25)); _mask.transform = gx(hm)

# where things are, for the game (Godot's space, in the world): his glove, his blocker, his pads, his body
func world(p: Vector3) -> Vector3: return _mirror.to_global(g3(p))

# ======================================================================== in the game
# His place on the rink (the game's feet: x along it, y across) and where he faces; his net and which way it faces
var gpos := Vector2(11, 42.5)
var yaw := 0.0
var vel := Vector2.ZERO
var net_x := 11.0
var dir := 1.0
var holding := false
var force_t := -1.0

const CY := 42.5
const POST := 4.1

# his space <-> the rink (his space is mirrored: its +y is his blocker side, his right)
func pw(p: Vector3) -> Vector3:
	var lx := p.x; var ly := -p.y; var c := cos(yaw); var sn := sin(yaw)
	return Vector3(gpos.x + lx * c - ly * sn, gpos.y + lx * sn + ly * c, p.z)
func wp(w: Vector3) -> Vector3:
	var rx := w.x - gpos.x; var ry := w.y - gpos.y; var c := cos(yaw); var sn := sin(yaw)
	return Vector3(rx * c + ry * sn, -(-rx * sn + ry * c), w.z)

func place(x: float, y: float) -> void:
	gpos = Vector2(x, y); vel = Vector2.ZERO; yaw = 0.0 if dir > 0 else PI; has_an = false; hug_k = 0.0; holding = false

# one frame: where he wants to be (on the line from the middle of his net out to the puck, a few feet out; on the post
# when it's behind the net), skating there - shuffles across, a push for a long way - turned to the puck, his saves'
# clocks, then the pose
func think(dt: float, puck: Vector3, shooter_close: float) -> void:
	gt += dt
	var rel := Vector2(puck.x - net_x, puck.y - CY); var ahead := rel.x * dir
	var want: Vector2; var face: float; var hug_want := 0.0
	if ahead > 1.0:
		var d := rel.length(); var depth := clampf(1.2 + d * 0.06, 1.4, 4.4)
		want = Vector2(net_x, CY) + rel.normalized() * depth
		want.y = clampf(want.y, CY - POST + 0.6, CY + POST - 0.6)
		face = atan2(puck.y - want.y, puck.x - want.x)
	else:   # behind his goal line: on the post on that side, square along the line
		var sy := 1.0 if rel.y > 0 else -1.0
		want = Vector2(net_x + dir * 0.9, CY + sy * (POST - 0.7)); face = atan2(rel.y, dir * 0.6)
		hug_want = clampf((1.0 - ahead) / 4.0, 0.0, 1.0)
		# which of his sides that post is (his glove side: his left, +y of the rink turned by his facing)
		var left := Vector2(-sin(yaw), cos(yaw)); hug_s = 1.0 if Vector2(0, sy).dot(left) > 0 else -1.0
	var fa := 0.0 if dir > 0 else PI
	face = fa + clampf(wrapf(face - fa, -PI, PI), -1.35, 1.35)
	if holding: want = gpos
	var dv := want - gpos; var spd := 11.0
	var wv := dv.normalized() * minf(spd, dv.length() * 4.0) if dv.length() > 0.05 else Vector2.ZERO
	var acc := 40.0; var ch := wv - vel
	if ch.length() > acc * dt: ch = ch.normalized() * acc * dt
	vel += ch; gpos += vel * dt
	yaw = lerp_angle(yaw, face, 1.0 - exp(-dt * 9.0))
	hug_k = move_toward(hug_k, hug_want, dt * 3.0)
	push_t = maxf(0.0, push_t - dt)
	if vel.length() > 6.0 and push_t <= 0.0 and dv.length() > 3.0: push_t = 0.35
	# the save's clock
	if force_t >= 0.0: has_an = true; aim_on = true; an_t = force_t   # (tests: a save held at one moment)
	elif has_an:
		an_t += dt
		if an_t > an_i + an_h + an_o: has_an = false; aim_on = false
	if flash_t >= 0.0: flash_t += dt
	if flash_t > 1.3: flash_t = -9.0
	set_k = move_toward(set_k, shooter_close, dt * 4.0)
	# his space: the puck, how he's moving
	look = wp(Vector3(puck.x, puck.y, maxf(0.05, puck.z)))
	var lv := Vector2(vel.x * cos(yaw) + vel.y * sin(yaw), -(-vel.x * sin(yaw) + vel.y * cos(yaw)))
	gv = lv; g_ph += dt * (4.0 + vel.length() * 0.55)
	body_pose(true); apply()
	position = Vector3(gpos.y, 0, gpos.x) * FT; rotation = Vector3(0, yaw, 0)

# a shot: where it crosses in front of him and how high - he reads it (well, mostly) and goes for it
func react(puck: Vector3, pv: Vector3, rng: RandomNumberGenerator, skill: float) -> void:
	var f := Vector2(cos(yaw), sin(yaw)); var r := Vector2(puck.x - gpos.x, puck.y - gpos.y); var v := Vector2(pv.x, pv.y)
	var vf := v.dot(f); if vf > -5.0: return
	var t := (r.dot(f) - 1.2) / -vf; if t < 0.02 or t > 2.0: return
	var at := r + v * t; var left := Vector2(-sin(yaw), cos(yaw)); var off := at.dot(left)
	var z := maxf(0.0, puck.z + pv.z * t - 16.0 * t * t)
	if absf(off) > 9.0: return
	# the read: a good one puts the glove, blocker or pad right where it's going; a misread somewhere near it
	if rng.randf() > skill: off += rng.randf_range(-1.6, 1.6); z = maxf(0.0, z + rng.randf_range(-1.2, 1.2))
	else: off += rng.randf_range(-0.25, 0.25); z = maxf(0.0, z + rng.randf_range(-0.2, 0.2))
	aty = off / s; atz = (z + 0.15) / s; aim_on = true
	has_an = true; an_t = 0.0; an_s = 1.0 if off > 0 else -1.0
	an_p = GP_LO if z < 1.25 else GP_HI; an_i = 0.09; an_h = 0.38; an_o = 0.22

# the puck against him, as he's posed (the shapes he's drawn with, roughly): the trapper (it catches), the blocker,
# the pads, the stick, his body and mask. p0 -> p1: where the puck went this step (the rink, feet). Returns the part
# hit (0 none, 1 glove, 2 blocker, 3 pads, 4 stick, 5 body) and the way it bounces off
func hit(p0: Vector3, p1: Vector3) -> Array:
	if (Vector2(p1.x, p1.y) - gpos).length() > 9.0 and (Vector2(p0.x, p0.y) - gpos).length() > 9.0: return [0, Vector3.ZERO]
	var gs := s * G_GLV
	var caps := []   # [a, b, radius, part] in his space
	var gc := gm * (Vector3(0.22, 0.12, 0.3) * gs); caps.append([gc - gm.basis.z * (0.3 * gs), gc + gm.basis.z * (0.35 * gs), 0.42, 1])
	var bc := bm * (Vector3(0.13, -0.08, 0.06) * s); caps.append([bc - bm.basis.z * (0.38 * s), bc + bm.basis.z * (0.38 * s), 0.38, 2])
	for li in 2:
		caps.append([bot[li], kn[li], 0.52, 3]); caps.append([kn[li], top[li], 0.48, 3])
	caps.append([heel, heel + S_ * (1.6 * s), 0.2, 4]); caps.append([heel, heel + Bd * (0.94 * s), 0.18, 4])
	caps.append([pel, pel + sp * 0.9, 0.95, 5]); caps.append([hm.origin + hm.basis.z * 0.3, hm.origin + hm.basis.z * 0.9, 0.5, 5])
	caps.append([elG, gH, 0.35, 5]); caps.append([elB, bH, 0.32, 5]); caps.append([shL, elG, 0.4, 5]); caps.append([shR, elB, 0.4, 5])
	var a0 := wp(p0); var a1 := wp(p1)
	for i in 7:
		var q := a0.lerp(a1, i / 6.0)
		for c in caps:
			var A: Vector3 = c[0]; var B: Vector3 = c[1]; var ab := B - A; var tt := clampf((q - A).dot(ab) / maxf(1e-6, ab.length_squared()), 0.0, 1.0)
			var dd := q - (A + ab * tt)
			if dd.length() < float(c[2]) + 0.12:
				var n := dd.normalized() if dd.length() > 1e-4 else Vector3(1, 0, 0)
				var wn := pw(n) - pw(Vector3.ZERO); wn.z = n.z
				return [int(c[3]), wn.normalized(), pw(q)]
	return [0, Vector3.ZERO]

# (tests: a shot off across him and h high, the save held t seconds in)
func force_save(off: float, h: float, t: float) -> void:
	aty = off / s; atz = (h + 0.15) / s; an_s = 1.0 if off > 0 else -1.0; an_p = GP_LO if h < 1.25 else GP_HI; force_t = t; has_an = true; aim_on = true

func glove_spot() -> Vector3: return pw(gm * (Vector3(0.3, 0.1, 0.35) * s * G_GLV))
func catch_it() -> void: holding = true; flash_t = 0.0; has_an = false
