# The apartment's mesh kit (apt_world.gd builds everything with it): shapes in the game's feet - x and y across the
# floor, z up - handed to Godot turned (not mirrored) so the picture is the game's own: (x, y, z) -> (x, z, -y).
# Each shape lands in the bucket of its material (mats.gd): position, normal, tangent, texture coordinates (feet,
# planar off the face's own axes, unless given), its colour (sRGB) and, in the colour's alpha, how much light
# reaches it: the bottoms of things standing on the floor, undersides, the creases of cushions.
# Faces are given counter-clockwise as seen from outside (the game's own habit); Godot's front faces are clockwise,
# so each comes out reversed.
extends RefCounted

class Bk:
	var v := PackedVector3Array()
	var n := PackedVector3Array()
	var t := PackedFloat32Array()
	var uv := PackedVector2Array()
	var c := PackedColorArray()
	var i := PackedInt32Array()

var bk := {}                      # material -> Bk
var M := Transform3D.IDENTITY     # (the game's coordinates: where the next shapes go - turned, moved)
var uvk := 1.0                    # (planar texture coordinates: feet times this, then the material's own scale)
var uvo := Vector2.ZERO           # (and moved along: two planks of one wood don't start the grain together)
var floor_ao := 0.55              # (sides of things on the floor: this much light at the floor, all of it a foot up; 1: none)
var under_ao := 0.6               # (faces looking down)

static func G(p: Vector3) -> Vector3: return Vector3(p.x, p.z, -p.y)

func _bk(m: String) -> Bk:
	var k: Bk = bk.get(m)
	if k == null: k = Bk.new(); bk[m] = k
	return k

func empty() -> bool:
	for m in bk:
		if not (bk[m] as Bk).v.is_empty(): return false
	return true

# ---------------------------------------------------------------- the one place vertices are written
# four corners (a b c d counter-clockwise from outside), their normals and texture coordinates; T / B: the texture's
# right and up across the face (the game's coordinates)
func _q4(m: String, a: Vector3, b: Vector3, c: Vector3, d: Vector3, na: Vector3, nb: Vector3, nc: Vector3, nd: Vector3,
		ua: Vector2, ub: Vector2, uc: Vector2, ud: Vector2, col: Color, ao: Vector4, T: Vector3, B: Vector3) -> void:
	var k := _bk(m); var s := k.v.size(); var bs := M.basis
	var nf := bs * (na + nb + nc + nd)
	var Tg := G(bs * T).normalized(); var Ng := G(nf).normalized()
	Tg = (Tg - Ng * Ng.dot(Tg)).normalized()
	var w := 1.0 if Ng.cross(Tg).dot(G(bs * B)) >= 0.0 else -1.0
	var P := [a, b, c, d]; var N := [na, nb, nc, nd]; var U := [ua, ub, uc, ud]; var A := [ao.x, ao.y, ao.z, ao.w]
	for j in 4:
		var p: Vector3 = M * (P[j] as Vector3); var n: Vector3 = (bs * (N[j] as Vector3)).normalized()
		var l: float = A[j]
		if floor_ao < 1.0 and absf(n.z) < 0.7: l *= lerpf(floor_ao, 1.0, clampf(p.z, 0.0, 1.0))
		elif n.z < -0.7: l *= under_ao
		k.v.append(G(p)); k.n.append(G(n)); k.uv.append((U[j] as Vector2) * uvk + uvo); k.c.append(Color(col.r, col.g, col.b, l))
		k.t.append(Tg.x); k.t.append(Tg.y); k.t.append(Tg.z); k.t.append(w)
	k.i.append(s); k.i.append(s + 2); k.i.append(s + 1); k.i.append(s); k.i.append(s + 3); k.i.append(s + 2)

# planar texture coordinates for a face with normal n: [u, v] of p, the texture's right and up
static func _ax(n: Vector3) -> int:
	var ax := absf(n.x); var ay := absf(n.y); var az := absf(n.z)
	if az >= ax and az >= ay: return 2
	return 0 if ax >= ay else 1
static func _uv(p: Vector3, a: int) -> Vector2:
	if a == 2: return Vector2(p.x, -p.y)
	if a == 0: return Vector2(p.y, -p.z)
	return Vector2(p.x, -p.z)
const _TT := [Vector3(0, 1, 0), Vector3(1, 0, 0), Vector3(1, 0, 0)]
const _BB := [Vector3(0, 0, 1), Vector3(0, 0, 1), Vector3(0, 1, 0)]

# ---------------------------------------------------------------- flat faces
func quad(m: String, a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color, ao := Vector4.ONE) -> void:
	var n := (b - a).cross(d - a)
	if n.length_squared() < 1e-12: n = (c - a).cross(d - b)
	if n.length_squared() < 1e-14: return
	n = n.normalized(); var x := _ax(n)
	_q4(m, a, b, c, d, n, n, n, n, _uv(a, x), _uv(b, x), _uv(c, x), _uv(d, x), col, ao, _TT[x], _BB[x])

# a picture on a face: uv0 its top-left, uv1 its bottom-right (a b c d: bottom-left, bottom-right, top-right, top-left)
func quv(m: String, a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color, uv0 := Vector2(0, 0), uv1 := Vector2(1, 1), ao := Vector4.ONE) -> void:
	var n := (b - a).cross(d - a)
	if n.length_squared() < 1e-14: return
	n = n.normalized(); var ok := uvk; var oo := uvo; uvk = 1.0; uvo = Vector2.ZERO
	_q4(m, a, b, c, d, n, n, n, n, Vector2(uv0.x, uv1.y), uv1, Vector2(uv1.x, uv0.y), uv0, col, ao, (b - a).normalized(), (d - a).normalized())
	uvk = ok; uvo = oo

# a patch on a surface: centre p, half sizes along u and v (u x v faces out), a picture (decals)
func patch(m: String, p: Vector3, u: Vector3, v: Vector3, col: Color, uv0 := Vector2(0, 0), uv1 := Vector2(1, 1)) -> void:
	quv(m, p - u - v, p + u - v, p + u + v, p - u + v, col, uv0, uv1)

# a quad that faces the way given, whichever way round its corners come
func oquad(m: String, a: Vector3, b: Vector3, c: Vector3, d: Vector3, col: Color, want: Vector3, ao := Vector4.ONE) -> void:
	if (b - a).cross(d - a).dot(want) < 0.0: quad(m, a, d, c, b, col, Vector4(ao.x, ao.w, ao.z, ao.y))
	else: quad(m, a, b, c, d, col, ao)

# a picture laid on a surface facing n: centre p, half width hu, half height hv, turned rot (radians); "up" on a
# wall is up, on a floor or ceiling +y
func decal(m: String, p: Vector3, n: Vector3, hu: float, hv: float, col: Color, rot := 0.0) -> void:
	var v := Vector3(0, 0, 1) if absf(n.z) < 0.7 else Vector3(0, -signf(n.z), 0)
	var u := v.cross(n).normalized(); v = n.cross(u).normalized()
	var u2 := u * cos(rot) + v * sin(rot); var v2 := -u * sin(rot) + v * cos(rot)
	patch(m, p + n * 0.012, u2 * hu, v2 * hv, col)

# a triangle (as a quad with its last corner twice)
func tri(m: String, a: Vector3, b: Vector3, c: Vector3, col: Color) -> void: quad(m, a, b, c, c, col)

# ---------------------------------------------------------------- boxes
# skip bits: 1 bottom, 2 top, 4 -y, 8 +y, 16 -x, 32 +x
func box(m: String, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float, col: Color, skip := 1) -> void:
	if x1 < x0: var t := x0; x0 = x1; x1 = t
	if y1 < y0: var t := y0; y0 = y1; y1 = t
	if not (skip & 2): quad(m, Vector3(x0, y0, z1), Vector3(x1, y0, z1), Vector3(x1, y1, z1), Vector3(x0, y1, z1), col)
	if not (skip & 1): quad(m, Vector3(x0, y0, z0), Vector3(x0, y1, z0), Vector3(x1, y1, z0), Vector3(x1, y0, z0), col)
	if not (skip & 4): quad(m, Vector3(x0, y0, z0), Vector3(x1, y0, z0), Vector3(x1, y0, z1), Vector3(x0, y0, z1), col)
	if not (skip & 8): quad(m, Vector3(x1, y1, z0), Vector3(x0, y1, z0), Vector3(x0, y1, z1), Vector3(x1, y1, z1), col)
	if not (skip & 16): quad(m, Vector3(x0, y1, z0), Vector3(x0, y0, z0), Vector3(x0, y0, z1), Vector3(x0, y1, z1), col)
	if not (skip & 32): quad(m, Vector3(x1, y0, z0), Vector3(x1, y1, z0), Vector3(x1, y1, z1), Vector3(x1, y0, z1), col)

# a box with its edges rounded (radius r): soft highlights along every edge - furniture, cushions, appliances.
# puff: the top swells this much in the middle (cushions, mattresses); seg: steps round each edge (1 or 2)
func rbox(m: String, x0: float, y0: float, z0: float, x1: float, y1: float, z1: float, r: float, col: Color, skip := 1, puff := 0.0, seg := 1) -> void:
	if x1 < x0: var t := x0; x0 = x1; x1 = t
	if y1 < y0: var t := y0; y0 = y1; y1 = t
	var lo := Vector3(x0, y0, z0); var hi := Vector3(x1, y1, z1)
	r = minf(r, minf((x1 - x0), minf(y1 - y0, z1 - z0)) * 0.49)
	if r < 0.004: box(m, x0, y0, z0, x1, y1, z1, col, skip); return
	var ilo := lo + Vector3(r, r, r); var ihi := hi - Vector3(r, r, r)
	var ctr := (lo + hi) * 0.5; var hw := (hi - lo) * 0.5
	var stops := func(a: float, b: float) -> PackedFloat32Array:
		if seg >= 2: return PackedFloat32Array([a, a + r * 0.38, a + r, b - r, b - r * 0.38, b])
		return PackedFloat32Array([a, a + r, b - r, b])
	# the six faces: [normal axis, side (0 lo / 1 hi), axis u, axis v, skip bit]
	for f in [[2, 1, 0, 1, 2], [2, 0, 1, 0, 1], [1, 0, 0, 2, 4], [1, 1, 2, 0, 8], [0, 0, 2, 1, 16], [0, 1, 1, 2, 32]]:
		if skip & (f[4] as int): continue
		var na: int = f[0]; var au: int = f[2]; var av: int = f[3]
		var fv: float = hi[na] if f[1] == 1 else lo[na]
		var su: PackedFloat32Array = stops.call(lo[au], hi[au]); var sv: PackedFloat32Array = stops.call(lo[av], hi[av])
		var P := []; var N := []
		for j in sv.size():
			for i in su.size():
				var p := Vector3.ZERO; p[na] = fv; p[au] = su[i]; p[av] = sv[j]
				var q := p.clamp(ilo, ihi); var dn := (p - q).normalized(); var w := q + dn * r
				if puff != 0.0 and dn.z > 0.2:   # (the swell: highest in the middle, none at the edges)
					var u := (w.x - ctr.x) / hw.x; var v := (w.y - ctr.y) / hw.y; var k := (1.0 - u * u) * (1.0 - v * v)
					w.z += puff * k * dn.z
					dn = (dn + Vector3(2.0 * puff * u * (1.0 - v * v) / hw.x, 2.0 * puff * v * (1.0 - u * u) / hw.y, 0.0) * dn.z).normalized()
				P.append(w); N.append(dn)
		var nu := su.size(); var x := _ax(Vector3(1 if na == 0 else 0, 1 if na == 1 else 0, 1 if na == 2 else 0))
		for j in sv.size() - 1:
			for i in nu - 1:
				var ia := j * nu + i; var ib := ia + 1; var ic := ia + nu + 1; var id := ia + nu
				var A: Vector3 = P[ia]; var Bv: Vector3 = P[ib]; var C: Vector3 = P[ic]; var D: Vector3 = P[id]
				_q4(m, A, Bv, C, D, N[ia], N[ib], N[ic], N[id], _uv(A, x), _uv(Bv, x), _uv(C, x), _uv(D, x), col, Vector4.ONE, _TT[x], _BB[x])

# a box turned on the floor: centre (cx, cy), half sizes along its own x (hx) and y (hy), yaw (radians)
func obox(m: String, cx: float, cy: float, z0: float, z1: float, hx: float, hy: float, yaw: float, col: Color, r := 0.0, skip := 1) -> void:
	var keep := M
	M = M * Transform3D(Basis(Vector3(0, 0, 1), yaw), Vector3(cx, cy, 0))
	if r > 0.0: rbox(m, -hx, -hy, z0, hx, hy, z1, r, col, skip)
	else: box(m, -hx, -hy, z0, hx, hy, z1, col, skip)
	M = keep

# ---------------------------------------------------------------- round things
# a cylinder or cone round the z axis at (cx, cy): r0 at z0, r1 at z1; caps: 1 bottom, 2 top
func cyl(m: String, cx: float, cy: float, z0: float, z1: float, r0: float, r1: float, col: Color, n := 12, caps := 2, a0 := 0.0) -> void:
	var sl := (r0 - r1) / maxf(0.001, z1 - z0)
	for i in n:
		var t0 := a0 + i * TAU / n; var t1 := a0 + (i + 1) * TAU / n
		var c0 := Vector2(cos(t0), sin(t0)); var c1 := Vector2(cos(t1), sin(t1))
		var n0 := Vector3(c0.x, c0.y, sl).normalized(); var n1 := Vector3(c1.x, c1.y, sl).normalized()
		var rm := (r0 + r1) * 0.5
		_q4(m, Vector3(cx + c0.x * r0, cy + c0.y * r0, z0), Vector3(cx + c1.x * r0, cy + c1.y * r0, z0), Vector3(cx + c1.x * r1, cy + c1.y * r1, z1), Vector3(cx + c0.x * r1, cy + c0.y * r1, z1),
			n0, n1, n1, n0, Vector2(t0 * rm, -z0), Vector2(t1 * rm, -z0), Vector2(t1 * rm, -z1), Vector2(t0 * rm, -z1), col, Vector4.ONE, Vector3(-sin((t0 + t1) * 0.5), cos((t0 + t1) * 0.5), 0), Vector3(0, 0, 1))
		if (caps & 2) and r1 > 0.001: quad(m, Vector3(cx, cy, z1), Vector3(cx + c0.x * r1, cy + c0.y * r1, z1), Vector3(cx + c1.x * r1, cy + c1.y * r1, z1), Vector3(cx, cy, z1), col)
		if (caps & 1) and r0 > 0.001: quad(m, Vector3(cx, cy, z0), Vector3(cx + c1.x * r0, cy + c1.y * r0, z0), Vector3(cx + c0.x * r0, cy + c0.y * r0, z0), Vector3(cx, cy, z0), col)

# a turned shape round the z axis at (cx, cy): its profile (radius, height) from the bottom up; smooth all the way
func lathe(m: String, cx: float, cy: float, prof: PackedVector2Array, col: Color, n := 16, caps := 2) -> void:
	var L := prof.size()
	if L < 2: return
	var nr := PackedVector2Array(); nr.resize(L)   # (each ring's normal in the profile: (out, up))
	for j in L:
		var d := prof[mini(j + 1, L - 1)] - prof[maxi(j - 1, 0)]
		nr[j] = Vector2(d.y, -d.x).normalized()
	var arc := PackedFloat32Array(); arc.resize(L); arc[0] = 0.0
	for j in range(1, L): arc[j] = arc[j - 1] + prof[j].distance_to(prof[j - 1])
	for i in n:
		var t0 := i * TAU / n; var t1 := (i + 1) * TAU / n; var c0 := Vector2(cos(t0), sin(t0)); var c1 := Vector2(cos(t1), sin(t1))
		var tg := Vector3(-sin((t0 + t1) * 0.5), cos((t0 + t1) * 0.5), 0)
		for j in L - 1:
			var p0 := prof[j]; var p1 := prof[j + 1]; var q0 := nr[j]; var q1 := nr[j + 1]
			if p0.distance_squared_to(p1) < 1e-10: continue
			var rm := (p0.x + p1.x) * 0.5 + 0.05
			_q4(m, Vector3(cx + c0.x * p0.x, cy + c0.y * p0.x, p0.y), Vector3(cx + c1.x * p0.x, cy + c1.y * p0.x, p0.y), Vector3(cx + c1.x * p1.x, cy + c1.y * p1.x, p1.y), Vector3(cx + c0.x * p1.x, cy + c0.y * p1.x, p1.y),
				Vector3(c0.x * q0.x, c0.y * q0.x, q0.y), Vector3(c1.x * q0.x, c1.y * q0.x, q0.y), Vector3(c1.x * q1.x, c1.y * q1.x, q1.y), Vector3(c0.x * q1.x, c0.y * q1.x, q1.y),
				Vector2(t0 * rm, -arc[j]), Vector2(t1 * rm, -arc[j]), Vector2(t1 * rm, -arc[j + 1]), Vector2(t0 * rm, -arc[j + 1]), col, Vector4.ONE, tg, Vector3(0, 0, 1))
		var top := prof[L - 1]; var bot := prof[0]
		if (caps & 2) and top.x > 0.001: quad(m, Vector3(cx, cy, top.y), Vector3(cx + c0.x * top.x, cy + c0.y * top.x, top.y), Vector3(cx + c1.x * top.x, cy + c1.y * top.x, top.y), Vector3(cx, cy, top.y), col)
		if (caps & 1) and bot.x > 0.001: quad(m, Vector3(cx, cy, bot.y), Vector3(cx + c1.x * bot.x, cy + c1.y * bot.x, bot.y), Vector3(cx + c0.x * bot.x, cy + c0.y * bot.x, bot.y), Vector3(cx, cy, bot.y), col)

# a squashed ball: centre c, radii; bump: how lumpy (laundry, trash bags), seed for the lumps
func ball(m: String, c: Vector3, rx: float, ry: float, rz: float, col: Color, n := 10, bump := 0.0, seed := 0, zmin := -1e9) -> void:
	var nl := maxi(4, n / 2)
	var at := func(i: int, j: int) -> Vector3:
		var th := (i % n) * TAU / n; var ph := -PI * 0.5 + j * PI / nl
		var d := Vector3(cos(ph) * cos(th), cos(ph) * sin(th), sin(ph))
		var k := 1.0
		if bump > 0.0 and j > 0 and j < nl: k += bump * (sin(th * 3.0 + seed * 1.7 + ph * 2.0) * 0.6 + sin(th * 5.0 - seed * 2.3 + ph * 4.0) * 0.4)
		return Vector3(d.x * rx * k, d.y * ry * k, d.z * rz * k)
	for j in nl:
		for i in n:
			var a: Vector3 = at.call(i, j); var b: Vector3 = at.call(i + 1, j); var cc: Vector3 = at.call(i + 1, j + 1); var d: Vector3 = at.call(i, j + 1)
			var pa := c + a; var pb := c + b; var pc := c + cc; var pd := c + d
			pa.z = maxf(pa.z, zmin); pb.z = maxf(pb.z, zmin); pc.z = maxf(pc.z, zmin); pd.z = maxf(pd.z, zmin)
			var sc := Vector3(1.0 / rx, 1.0 / ry, 1.0 / rz)
			_q4(m, pa, pb, pc, pd, (a * sc * sc).normalized(), (b * sc * sc).normalized(), (cc * sc * sc).normalized(), (d * sc * sc).normalized(),
				Vector2(i, -j) * 0.3, Vector2(i + 1, -j) * 0.3, Vector2(i + 1, -j - 1) * 0.3, Vector2(i, -j - 1) * 0.3, col, Vector4.ONE, Vector3(1, 0, 0), Vector3(0, 0, 1))

# a tube along a path (legs, rods, rails, handles); round: sides
func tube(m: String, pts: Array, r: float, col: Color, round := 6) -> void:
	for s in pts.size() - 1:
		var a: Vector3 = pts[s]; var b: Vector3 = pts[s + 1]; var ax := (b - a)
		if ax.length_squared() < 1e-10: continue
		ax = ax.normalized(); var up := Vector3(0, 0, 1) if absf(ax.z) < 0.9 else Vector3(1, 0, 0)
		var e1 := ax.cross(up).normalized(); var e2 := ax.cross(e1)
		var ln := a.distance_to(b)
		for i in round:
			var t0 := i * TAU / round; var t1 := (i + 1) * TAU / round
			var d0 := e1 * cos(t0) + e2 * sin(t0); var d1 := e1 * cos(t1) + e2 * sin(t1)
			_q4(m, a + d0 * r, a + d1 * r, b + d1 * r, b + d0 * r, d0, d1, d1, d0, Vector2(t0 * r, 0), Vector2(t1 * r, 0), Vector2(t1 * r, -ln), Vector2(t0 * r, -ln), col, Vector4.ONE, d1 - d0, ax)
		if s > 0: ball(m, a, r, r, r, col, round, 0.0)   # (the bends)

# a flat shape on a plane (rugs, puddles, the jersey): its outline (game coordinates), filled from its middle
func fan(m: String, ctr: Vector3, ring: Array, col: Color) -> void:
	for i in ring.size():
		quad(m, ctr, ring[i], ring[(i + 1) % ring.size()], ctr, col)

# hanging cloth in soft folds (curtains, drapes, the shower curtain): from a along u for len, z0 to z1, its folds
# amp deep out along n (the way it faces), smooth all the way across; both sides
func pleats(m: String, a: Vector3, u: Vector3, ln: float, z0: float, z1: float, n: Vector3, amp: float, folds: int, col: Color) -> void:
	var seg := folds * 4; var k := TAU * folds / ln
	for i in seg:
		var t0 := ln * i / seg; var t1 := ln * (i + 1) / seg
		var d0 := amp * sin(k * t0); var d1 := amp * sin(k * t1)
		var s0 := amp * k * cos(k * t0); var s1 := amp * k * cos(k * t1)
		var n0 := (n - u * s0).normalized(); var n1 := (n - u * s1).normalized()
		var p0 := a + u * t0 + n * d0; var p1 := a + u * t1 + n * d1
		var sh0 := 0.9 + 0.1 * sin(k * t0); var sh1 := 0.9 + 0.1 * sin(k * t1)
		var c0 := Color(col.r * sh0, col.g * sh0, col.b * sh0); var _c1 := sh1
		var A := Vector3(p0.x, p0.y, z0); var B := Vector3(p1.x, p1.y, z0); var C := Vector3(p1.x, p1.y, z1); var D := Vector3(p0.x, p0.y, z1)
		var fr := (B - A).cross(D - A).dot(n) >= 0.0
		if fr: _q4(m, A, B, C, D, n0, n1, n1, n0, Vector2(t0, -z0), Vector2(t1, -z0), Vector2(t1, -z1), Vector2(t0, -z1), c0, Vector4.ONE, u, Vector3(0, 0, 1))
		else: _q4(m, A, D, C, B, n0, n0, n1, n1, Vector2(t0, -z0), Vector2(t0, -z1), Vector2(t1, -z1), Vector2(t1, -z0), c0, Vector4.ONE, Vector3(0, 0, 1), u)
		var bc := col.darkened(0.25)
		if fr: _q4(m, A, D, C, B, -n0, -n0, -n1, -n1, Vector2(t0, -z0), Vector2(t0, -z1), Vector2(t1, -z1), Vector2(t1, -z0), bc, Vector4.ONE, Vector3(0, 0, 1), u)
		else: _q4(m, A, B, C, D, -n0, -n1, -n1, -n0, Vector2(t0, -z0), Vector2(t1, -z0), Vector2(t1, -z1), Vector2(t0, -z1), bc, Vector4.ONE, u, Vector3(0, 0, 1))

# ---------------------------------------------------------------- into Godot
# the buckets as one MeshInstance3D (each material its own surface); what doesn't cast a shadow (glass, light,
# decals: mats.no_shadow) goes in a second one beside it. Both returned: [solid, the rest] (either may be null)
func commit(mats: Object, parent: Node3D, layers: int, shadow := 1) -> Array:
	var out := [null, null]
	for pass_ in 2:
		var am := ArrayMesh.new()
		for m in bk:
			var k: Bk = bk[m]
			if k.v.is_empty() or (mats.no_shadow(m) != (pass_ == 1)): continue
			var arr := []; arr.resize(Mesh.ARRAY_MAX)
			arr[Mesh.ARRAY_VERTEX] = k.v; arr[Mesh.ARRAY_NORMAL] = k.n; arr[Mesh.ARRAY_TANGENT] = k.t
			arr[Mesh.ARRAY_TEX_UV] = k.uv; arr[Mesh.ARRAY_COLOR] = k.c; arr[Mesh.ARRAY_INDEX] = k.i
			am.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr)
			am.surface_set_material(am.get_surface_count() - 1, mats.mat(m))
		if am.get_surface_count() == 0: continue
		var mi := MeshInstance3D.new(); mi.mesh = am; mi.layers = layers
		if pass_ == 1: mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		else: mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_DOUBLE_SIDED if shadow == 2 else (GeometryInstance3D.SHADOW_CASTING_SETTING_ON if shadow == 1 else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF)
		parent.add_child(mi); out[pass_] = mi
	return out

# what the glow's camera sees of these buckets (broadcast.gd): everything solid in black (it hides what's behind it),
# what gives off light in its glow colour - one mesh, its own layer (the game's own camera doesn't see it)
func commit_glow(mats: Object, parent: Node3D, layer: int) -> MeshInstance3D:
	var am := ArrayMesh.new()
	var occ := Bk.new()
	for m in bk:
		var k: Bk = bk[m]
		if k.v.is_empty(): continue
		var g: Material = mats.glow(m)
		if g == null:
			if mats.no_shadow(m): continue   # (glass, decals, sunbeams: see-through)
			var o := occ.v.size(); occ.v.append_array(k.v)
			for ix in k.i: occ.i.append(ix + o)
			continue
		var arr := []; arr.resize(Mesh.ARRAY_MAX)
		arr[Mesh.ARRAY_VERTEX] = k.v; arr[Mesh.ARRAY_TEX_UV] = k.uv; arr[Mesh.ARRAY_COLOR] = k.c; arr[Mesh.ARRAY_INDEX] = k.i
		am.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr); am.surface_set_material(am.get_surface_count() - 1, g)
	if not occ.v.is_empty():
		var arr := []; arr.resize(Mesh.ARRAY_MAX); arr[Mesh.ARRAY_VERTEX] = occ.v; arr[Mesh.ARRAY_INDEX] = occ.i
		am.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr); am.surface_set_material(am.get_surface_count() - 1, mats.black())
	if am.get_surface_count() == 0: return null
	var mi := MeshInstance3D.new(); mi.mesh = am; mi.layers = layer; mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi); return mi

func clear() -> void: bk.clear(); M = Transform3D.IDENTITY; uvk = 1.0; uvo = Vector2.ZERO
