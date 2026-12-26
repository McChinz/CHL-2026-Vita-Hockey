# Be a Pro's apartment, built by Godot (game.gd): apt.cpp keeps the rules - where the walls and furniture stand
# for walking into, what you're looking at, the doors and switches - and hands over a layout (ChlGame.apt_layout:
# the rooms, their windows, paint and floors, what you've bought for each slot and in which colour, the mess you
# haven't thrown out, your team) and each frame where you are (apt_state). This builds it all from that - walls,
# floors, windows, every piece of furniture (arch.gd, furn.gd: mk.gd's shapes in mats.gd's materials) - and lights
# it the way a room is lit: a bulb in each room on its switch (fading up and down), the afternoon sun through the
# windows with its shadows. Only what changed is built again (a new couch: just the couch).
extends Node3D

const Mk := preload("res://scripts/apt/mk.gd")
const Mats := preload("res://scripts/apt/mats.gd")
const Arch := preload("res://scripts/apt/arch.gd")
const Furn := preload("res://scripts/apt/furn.gd")

const ROOM_BIT := 1 << 10         # (each room's things on a layer of their own: its bulbs light only them)
const GLOW_BIT := 1 << 18         # (what only the glow's camera sees)
const NONE := -1
# the switches' rooms: what each group's bulbs light (the living room and the kitchen are one open space; the office
# opens onto the man cave)
const LIGHTS := [[0, 1], [0, 1], [2], [3, 5], [4], [5, 3]]

var game: Object
var glow_cam: Camera3D
var on := false
var mats := Mats.new()
var L := {}                       # the layout (apt.cpp aptLayout)
var dm := {}                      # its dimensions
var lvl := 0
var _ver := -1
var _crest_ver := -1
var _pieces := {}                 # name -> [signature, node]
var _hl_ids := {}                 # look id -> [MeshInstance3D]
var _look := NONE
var _hl_on: Array = []
var _lights := []                 # [OmniLight3D, group, full energy]
var _xl := []                     # (the pieces' own lights: the same)
var _fnt: Font
var _expo := -1.0                 # (how much light: your eyes on the room you're in)
var _room_k := PackedFloat32Array()   # (each room's: from how bright it's painted)
var _lit := PackedFloat32Array([1, 1, 1, 1, 1, 1])
var _sun: DirectionalLight3D
var _env: Environment
var _doors := []                  # hall doors: [Node3D, yaw shut, turn sign]
var _toggles := []                # light switches: [Node3D, group, base position (Godot)]
var _saved := {}
var _cam: Camera3D

func _ready() -> void:
	visible = false
	Engine.set_meta("apt_world", self)   # (the home stores ask for their pieces: preview())
	if OS.has_environment("APT_VIEWS"):   # (tests: "x y yaw pitch;..." - each held a moment, then the screen saved: /tmp/avm_N.png)
		for v in OS.get_environment("APT_VIEWS").split(";"):
			var q := v.split(" ", false)
			if q.size() == 4: _views.append(Vector4(float(q[0]), float(q[1]), float(q[2]), float(q[3])))

var _views := []
var _vi := 0
var _vt := 0
func _view_tick() -> void:
	_vt += 1
	if _vt == 14:
		get_tree().root.get_texture().get_image().save_png("/tmp/avm_%d.png" % _vi); print("apt: view ", _vi)
		if OS.has_environment("APT_GLOW") and glow_cam: glow_cam.get_viewport().get_texture().get_image().save_png("/tmp/avg_%d.png" % _vi)
		_vt = 0; _vi += 1
		if _vi >= _views.size(): game.stop(); get_tree().quit()

static func G(p: Vector3) -> Vector3: return Vector3(p.x, p.z, -p.y)

# ---------------------------------------------------------------- the layout's helpers (the builders use these)
func room_at(x: float, y: float) -> int:   # apt.cpp homeRoomAt
	var KX: float = dm.KX; var AX: float = dm.AX
	if x >= KX and KX < AX - 0.5: return 5
	if x >= 14 and x <= 20 and y >= dm.BY: return 4
	if x >= 18 and y < dm.KY: return 1
	if x >= 20 and y >= dm.KY: return 3
	if x < 14 and y >= dm.LY: return 2
	return 0
func inside(x: float, y: float) -> bool: return x > 0.0 and y > 0.0 and x < dm.AX and y < dm.AY
func sel(s: int) -> int: return int(L.sel[s])
# a slot's colour: the swatch you picked, or the piece's own
func K(s: int, orig: String) -> Color:
	var c: String = L.col[s]
	return Color(c) if c != "" else Color(orig)
func team(k: String, orig: String) -> Color:
	var t: Dictionary = L.get("team", {})
	return Color(t[k]) if t.has(k) and str(t[k]) != "" else Color(orig)
func junk(bit: int) -> bool: return not (int(L.junk) & bit)   # (still there: not thrown out)

# the builders hand these over: a hall door (its node at the hinge; which way it points shut, which way it swings)
# and a switch's toggle (moved up and down with its switch)
func add_door(n: Node3D, yaw: float, turn: float) -> void: _doors.append([n, yaw, turn])
func add_toggle(n: Node3D, g: int, base: Vector3) -> void: _toggles.append([n, g, base])

# ---------------------------------------------------------------- each frame (a: ChlGame.apt_state()); false: no apartment
func frame(a: PackedFloat32Array, dt: float) -> bool:
	if a.size() < 18 or a[0] < 0.5:
		if on: _off()
		return false
	if not on: _on()
	var v := int(a[1])
	if v != _ver:
		_ver = v; var t0 := Time.get_ticks_usec()
		var j = JSON.parse_string(game.apt_layout())
		if j is Dictionary: L = j; dm = L.dim; lvl = int(L.lvl); _rebuild()
		if OS.has_environment("APT_LAY"):
			var f := FileAccess.open(OS.get_environment("APT_LAY"), FileAccess.WRITE); f.store_string(game.apt_layout()); f.close()
		var nv := 0
		for mi in find_children("*", "MeshInstance3D", true, false):
			var m: Mesh = (mi as MeshInstance3D).mesh
			if m is ArrayMesh:
				for k in (m as ArrayMesh).get_surface_count(): nv += (m as ArrayMesh).surface_get_array_len(k)
		print("apt: built in %.0f ms (%d pieces, %d vertices)" % [(Time.get_ticks_usec() - t0) / 1000.0, _pieces.size(), nv])
	var cv := int(a[15])
	if cv != _crest_ver:
		_crest_ver = cv; var b: PackedByteArray = game.apt_crest()
		var sz := int(sqrt(b.size() / 4.0) + 0.5)
		if sz >= 16 and b.size() == sz * sz * 4:
			var img := Image.create_from_data(sz, sz, false, Image.FORMAT_RGBA8, b); img.generate_mipmaps()
			mats.set_crest(ImageTexture.create_from_image(img))
	# the camera: yours (the game's 72-degree lens across), and the glow camera's with it
	var ge := Vector3(a[2], a[3], a[4]); var gf := Vector3(a[5], a[6], a[7])
	if not _views.is_empty(): var vw: Vector4 = _views[mini(_vi, _views.size() - 1)]; ge = Vector3(vw.x, vw.y, 5.4); gf = Vector3(cos(vw.z) * cos(vw.w), sin(vw.z) * cos(vw.w), sin(vw.w)); _view_tick()
	var eye := G(ge); var fw := G(gf)
	var xf := Transform3D(Basis.looking_at(fw, Vector3.UP), eye)
	_cam.global_transform = xf
	if glow_cam: glow_cam.global_transform = xf
	# the bulbs on their switches (a quick warm-up, a quicker fade); the switch plates' toggles
	var lit := int(a[8]); var e := 1.0 - exp(-dt * 9.0)
	for g in 6:
		var want := 1.0 if lit & (1 << g) else 0.0
		_lit[g] = want if dt <= 0.0 else lerpf(_lit[g], want, e)
		if absf(_lit[g] - want) < 0.003: _lit[g] = want
		mats.set_on(g, _lit[g])
	# your eyes getting used to the room: a white room needs less light than a dingy one (there's no tonemapping to
	# catch it), so everything's light is scaled by how bright the walls of the room you're in are painted
	var rr := room_at(ge.x, ge.y)
	var want_k: float = _room_k[rr] if rr < _room_k.size() else 1.0
	_expo = want_k if _expo < 0.0 or dt <= 0.0 else lerpf(_expo, want_k, 1.0 - exp(-dt * 1.8))
	for l in _lights:
		var ol: OmniLight3D = l[0]; ol.light_energy = l[2] * _lit[l[1]] * _expo; ol.visible = _lit[l[1]] > 0.004
	for i in range(_xl.size() - 1, -1, -1):
		var l: Array = _xl[i]
		if not is_instance_valid(l[0]): _xl.remove_at(i); continue
		var ol: OmniLight3D = l[0]; var on_k := _lit[l[1]] if int(l[1]) >= 0 else 1.0
		ol.light_energy = l[2] * on_k * _expo; ol.visible = on_k > 0.004
	if _sun: _sun.light_energy = 1.45 * _expo
	if _env: _env.ambient_light_energy = 0.5 * _expo
	for t in _toggles:
		(t[0] as Node3D).position = t[2] + Vector3(0, 0.045 if lit & (1 << int(t[1])) else -0.045, 0)
	_shadow_pick(ge)
	# the hall doors, swung as far as the game says
	for i in mini(3, _doors.size()):
		var dd: Array = _doors[i]; (dd[0] as Node3D).basis = Basis(Vector3.UP, dd[1] + dd[2] * a[12 + i] * 1.55)
	# what you're looking at: build mode shows it
	_set_look(int(a[11]), a[9] > 0.5)
	return true

func _on() -> void:
	on = true; visible = true
	_cam = get_viewport().get_camera_3d()
	if _cam:
		_saved = {"fov": _cam.fov, "ka": _cam.keep_aspect, "near": _cam.near, "far": _cam.far, "mask": _cam.cull_mask, "env": _cam.environment}
		_cam.fov = 72.0; _cam.keep_aspect = Camera3D.KEEP_WIDTH; _cam.near = 0.25; _cam.far = 220.0; _cam.cull_mask = _cam.cull_mask & ~GLOW_BIT
		if _env == null: _env = _make_env()
		_cam.environment = _env
	if glow_cam:
		glow_cam.fov = 72.0; glow_cam.keep_aspect = Camera3D.KEEP_WIDTH; glow_cam.near = 0.25; glow_cam.far = 220.0; glow_cam.cull_mask = 4 | GLOW_BIT

func _off() -> void:
	on = false; visible = false
	if _cam and not _saved.is_empty():
		_cam.fov = _saved.fov; _cam.keep_aspect = _saved.ka; _cam.near = _saved.near; _cam.far = _saved.far; _cam.cull_mask = _saved.mask; _cam.environment = _saved.env
		_cam.transform = Transform3D.IDENTITY
	if glow_cam:
		glow_cam.fov = 1.0; glow_cam.keep_aspect = Camera3D.KEEP_HEIGHT; glow_cam.near = 0.05; glow_cam.far = 4000.0; glow_cam.cull_mask = 4; glow_cam.transform = Transform3D.IDENTITY

func _font() -> Font:   # (Anton: a tall, heavy face for numbers - assets/fonts, OFL)
	if _fnt == null: _fnt = load("res://assets/fonts/Anton-Regular.ttf")
	return _fnt

func _make_env() -> Environment:
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR; e.background_color = Color(0.55, 0.62, 0.7)
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR; e.ambient_light_color = Color(0.82, 0.84, 0.9); e.ambient_light_energy = 0.5
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC; e.tonemap_exposure = 0.95; e.tonemap_white = 7.0
	return e

# ---------------------------------------------------------------- the home stores' look at a piece (scripts/apt/preview.gd)
# built just as it would stand here: slot, its version, a colour ("" its own); ctr: a counter appliance (opt its id).
# [the piece (a Node3D, not in the tree yet), which way it faces (the game's x, y)] - or [] (nothing to show)
func preview(slot: int, opt: int, colhex: String, ctr := false) -> Array:
	if L.is_empty(): return []
	var pw = (get_script() as GDScript).new()
	pw.mats = mats; pw.L = L.duplicate(true); pw.dm = dm; pw.lvl = lvl
	if ctr:
		pw.L.ctr = [opt, -1, -1, -1]; var cc: Array = pw.L.ctrCol
		if opt >= 0 and opt < cc.size(): cc[opt] = colhex
	elif slot >= 0 and slot < (pw.L.sel as Array).size(): pw.L.sel[slot] = opt; pw.L.col[slot] = colhex
	var r: Array = Furn.preview_parts(pw, slot, opt, ctr)
	var root := Node3D.new()
	for p in r[0]:
		if not (p as Dictionary).has("omni"): pw._commit(root, p)
	pw.free()
	if root.get_child_count() == 0: root.free(); return []
	return [root, r[1]]

# ---------------------------------------------------------------- building
func _rebuild() -> void:
	var want := {}
	Arch.pieces(self, want)
	Furn.pieces(self, want)
	for n in _pieces.keys():
		if not want.has(n): (_pieces[n][1] as Node).queue_free(); _pieces.erase(n)
	for n in want:
		var w: Array = want[n]   # [signature, builder]
		if _pieces.has(n) and _pieces[n][0] == w[0]: continue
		if _pieces.has(n): (_pieces[n][1] as Node).free()
		if n == "switches": _toggles.clear()
		if n == "hdoors": _doors.clear()
		var root := Node3D.new(); root.name = n; add_child(root)
		var parts: Array = (w[1] as Callable).call()
		for p in parts: _commit(root, p)
		_pieces[n] = [w[0], root]
	_hl_index()
	_room_k.clear()
	for c in L.paint:
		var pc := Color(c); var lum := 0.2126 * pow(pc.r, 2.2) + 0.7152 * pow(pc.g, 2.2) + 0.0722 * pow(pc.b, 2.2)
		_room_k.append(clampf(0.36 / maxf(lum, 0.05), 0.5, 1.2))
	_lights_build()
	_ao_build()
	_look = -2

# a part: {mk, room (-1 none), shadow (0 1 2), ids (look ids that light it up), node (where it goes: default the piece's)}
func _commit(root: Node3D, p: Dictionary) -> void:
	if p.has("omni"):   # (a piece's own light: a lamp, the TV, the bar)
		var o: Array = p.omni; var ol := OmniLight3D.new(); ol.position = G(o[0]); ol.light_color = o[1]; ol.omni_range = o[3]; ol.omni_attenuation = 0.7
		ol.light_specular = 0.25; var mask := 0
		for r in o[4]: mask |= ROOM_BIT << int(r)
		ol.light_cull_mask = mask; ol.light_energy = float(o[2]) * 2.5; root.add_child(ol); _xl.append([ol, int(o[5]), float(o[2]) * 2.5])
		return
	if p.has("text"):   # (lettering: the banner's number)
		var tm := TextMesh.new(); tm.text = p.text; tm.font = _font(); tm.font_size = 64; tm.pixel_size = float(p.size) / 64.0 / 0.74; tm.depth = 0.012; tm.curve_step = 2.0
		var mi := MeshInstance3D.new(); mi.mesh = tm; mi.material_override = mats.tinted("plastic", p.col)
		var g := G(p.face).normalized(); mi.basis = Basis(Vector3.UP.cross(g), Vector3.UP, g); mi.position = G(p.pos) + g * 0.02
		mi.layers = 1 | (ROOM_BIT << int(p.get("room", 0))); mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; root.add_child(mi)
		return
	var mk: Mk = p.mk
	if mk.empty(): return
	var room: int = p.get("room", -1)
	var layers := 1 | (ROOM_BIT << room if room >= 0 else 0)
	for r in p.get("rooms", []): layers |= ROOM_BIT << int(r)
	var at: Node3D = p.get("node", root)
	if at != root and at.get_parent() == null: root.add_child(at)
	var mis: Array = mk.commit(mats, at, layers, p.get("shadow", 1))
	mk.commit_glow(mats, at, GLOW_BIT)
	for mi in mis:
		if mi != null: (mi as Node).set_meta("ids", p.get("ids", []))
	mk.clear()

func _hl_index() -> void:
	_hl_ids.clear()
	for mi in find_children("*", "MeshInstance3D", true, false):
		for id in (mi as Node).get_meta("ids", []):
			if not _hl_ids.has(id): _hl_ids[id] = []
			_hl_ids[id].append(mi)

func _set_look(id: int, build: bool) -> void:
	var key := id * 2 + (1 if build else 0)
	if key == _look: return
	_look = key
	for mi in _hl_on:
		if is_instance_valid(mi): (mi as GeometryInstance3D).material_overlay = null
	_hl_on = []
	if id < 0: return
	var soft := id < 100   # (APT_SLOT and on: build mode's slots; below, the things you can use)
	if not soft and not build: return
	for mi in _hl_ids.get(id, []):
		(mi as GeometryInstance3D).material_overlay = mats.hl(soft); _hl_on.append(mi)

# the floor plan's soft shadows (apt.gdshader): where the walls stand, and the furniture (its footprint, what the game
# walks round), each blurred into a picture of its own
func _ao_build() -> void:
	var W := int(ceil(float(dm.AX) * 4.0)); var H := int(ceil(float(dm.AY) * 4.0))
	var wi := Image.create(W, H, false, Image.FORMAT_L8); wi.fill(Color(1, 1, 1))
	var fi := Image.create(W, H, false, Image.FORMAT_L8); fi.fill(Color(1, 1, 1))
	var WT: float = dm.WT
	for w in L.walls:
		var cur: float = w.a; var segs := []
		for g in w.g:
			if float(g[2]) > 0.0: continue   # (windows: wall under them)
			segs.append([cur, float(g[0])]); cur = g[1]
		segs.append([cur, float(w.b)])
		for s in segs:
			if w.x: _ao_rect(wi, s[0], float(w.f) - WT, s[1], float(w.f) + WT, 0.0)
			else: _ao_rect(wi, float(w.f) - WT, s[0], float(w.f) + WT, s[1], 0.0)
	for r in Furn.footprints(self): _ao_rect(fi, r[0], r[1], r[2], r[3], r[4] if r.size() > 4 else 0.2)
	wi.resize(maxi(4, W / 3), maxi(4, H / 3), Image.INTERPOLATE_LANCZOS)
	fi.resize(maxi(4, W / 4), maxi(4, H / 4), Image.INTERPOLATE_LANCZOS)
	if OS.has_environment("APT_AO_PNG"): wi.save_png(OS.get_environment("APT_AO_PNG")); fi.save_png(OS.get_environment("APT_AO_PNG") + ".f.png")
	mats.set_ao(ImageTexture.create_from_image(wi), ImageTexture.create_from_image(fi), Vector2(W / 4.0, H / 4.0), float(dm.CEIL))

func _ao_rect(im: Image, x0: float, y0: float, x1: float, y1: float, v: float) -> void:
	var r := Rect2i(int(floor(minf(x0, x1) * 4.0)), int(floor(minf(y0, y1) * 4.0)), maxi(1, int(ceil(absf(x1 - x0) * 4.0))), maxi(1, int(ceil(absf(y1 - y0) * 4.0))))
	r = r.intersection(Rect2i(0, 0, im.get_width(), im.get_height()))
	if r.size.x > 0 and r.size.y > 0: im.fill_rect(r, Color(v, v, v))

# ---------------------------------------------------------------- the light
func _lights_build() -> void:
	for l in _lights: (l[0] as Node).queue_free()
	_lights.clear()
	for b in L.bulbs:
		var g := int(b[4]); var ol := OmniLight3D.new()
		ol.position = G(Vector3(b[0], b[1], float(b[2]) - 0.35))
		var mask := 0
		for r in LIGHTS[g]: mask |= ROOM_BIT << r
		ol.light_cull_mask = mask
		ol.light_color = Color(1.0, 0.9, 0.79) if lvl == 0 else (Color(1.0, 0.93, 0.85) if lvl == 1 else Color(1.0, 0.95, 0.9))
		ol.omni_range = 30.0; ol.omni_attenuation = 0.6   # (feet, not metres: a gentler falloff than the real thing)
		ol.light_specular = 0.6; ol.shadow_enabled = false; ol.shadow_bias = 0.08; ol.shadow_normal_bias = 1.5
		ol.omni_shadow_mode = OmniLight3D.SHADOW_CUBE
		var full := (2.6 + float(b[3]) * 4.0) * (0.6 if g == 4 else 1.0)   # (the bathroom's small: less)
		add_child(ol); _lights.append([ol, g, full])
	if _sun == null:
		_sun = DirectionalLight3D.new(); add_child(_sun)
		_sun.light_color = Color(1.0, 0.84, 0.64); _sun.light_energy = 1.45; _sun.shadow_enabled = true
		_sun.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL; _sun.directional_shadow_max_distance = 90.0
		_sun.shadow_bias = 0.04; _sun.shadow_normal_bias = 1.2; _sun.light_angular_distance = 0.8
		_sun.directional_shadow_blend_splits = false
	var sd := G(Vector3(0.42, 0.86, -0.36)).normalized()   # (the way the light travels: from the south-west, low - late afternoon)
	_sun.basis = Basis.looking_at(sd, Vector3.UP)
	_sun.light_cull_mask = 1 | (ROOM_BIT * 63)

# the bulb nearest you, in the room you're in, gets shadows (just the one: they cost)
var _shadowed: OmniLight3D
func _shadow_pick(eye: Vector3) -> void:
	if dm.is_empty(): return
	var r := room_at(eye.x, eye.y); var g := 4 if r == 4 else (5 if r == 5 else (r if r < 4 else 0))
	var best: OmniLight3D = null; var bd := 1e9
	for l in _lights:
		if int(l[1]) != g: continue
		var d := (l[0] as Node3D).position.distance_squared_to(G(eye))
		if d < bd: bd = d; best = l[0]
	if best != _shadowed:
		if is_instance_valid(_shadowed): _shadowed.shadow_enabled = false
		_shadowed = best
		if best: best.shadow_enabled = true
