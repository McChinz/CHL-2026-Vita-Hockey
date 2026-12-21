# CHL 2026 in Godot - the first build: the arena, two clubs of skaters in their kits, a puck, and a little game
# between them (skate, carry, pass, shoot) so the models can be seen moving. You can take over the home centre:
#   left stick  skate              A  pass            B  shoot (or poke check without the puck)
#   Y / tap     change the camera  (broadcast, behind your player, high, showcase, the goalie)
# Leave the stick alone for a couple of seconds and he plays himself again.
#
# The game's space is the C++ game's: feet, x along the rink (0..200), y across (0..85), z up. Godot's is metres,
# X = the game's y, Y = up, Z = the game's x (Skater.gv).
#
# Test runs (desktop): godot --path CHL2026-Godot -- shot=/tmp/a.png frames=240 cam=0 seed=3
extends Node3D

const Skater := preload("res://scripts/skater.gd")
const Arena := preload("res://scripts/arena.gd")
const Goalie := preload("res://scripts/goalie.gd")
const FT := 0.3048
const L := 200.0
const WD := 85.0
const CY := 42.5
const GL := 11.0
const ROLES := ["C", "LW", "RW", "LD", "RD"]

var kits_json: Dictionary
var home_id := "VAN"
var away_id := "CGY"

class P:
	var node: Skater
	var team := 0
	var role := "C"
	var pos := Vector2.ZERO
	var vel := Vector2.ZERO
	var ang := 0.0
	var cool := 0.0          # can't take the puck back yet (he just passed or shot it)
	var human := false
	var idle := 99.0         # seconds since the stick was touched
	var wob := 0.0
	var stick := Vector2.ZERO

var players: Array[P] = []
var goalies: Array = []
var held_by = null                  # a goalie holding the puck (caught it, covered it): the whistle soon
var held_t := 0.0
var stats := {"shots": 0, "saves": 0, "catches": 0, "covers": 0, "goals": 0}
var carrier: P = null
var puck := Vector3(100, 42.5, 0)    # the game's space, feet
var puck_v := Vector3.ZERO
var puck_mesh: MeshInstance3D
var score := [0, 0]
var pass_t := 3.0
var drop_t := 1.2
var goal_t := 0.0
var t := 0.0
var rng := RandomNumberGenerator.new()

var cam: Camera3D
var cam_mode := 0
var cam_pos := Vector3.ZERO
var cam_look := Vector3.ZERO
var hud: Label
var banner: Label
var _btn := {}

var _shot := ""
var gcam := "0"
var _frames := 240
var _fixed_dt := 0.0

func _ready() -> void:
	var args := {}
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=", true, 1)
		args[kv[0]] = kv[1] if kv.size() > 1 else "1"
	gcam = args.get("gcam", "0"); _shot = args.get("shot", ""); _frames = int(args.get("frames", "240")); cam_mode = int(args.get("cam", "0"))
	home_id = args.get("home", home_id); away_id = args.get("away", away_id)
	rng.seed = int(args.get("seed", str(Time.get_ticks_usec())))
	if _shot != "": _fixed_dt = 1.0 / 60.0
	var f := FileAccess.open("res://data/kits.json", FileAccess.READ); kits_json = JSON.parse_string(f.get_as_text())
	add_child(Arena.new())
	_spawn()
	_puck_make()
	cam = Camera3D.new(); cam.fov = 40.0
	cam.near = 0.3; cam.far = 400.0; add_child(cam); cam.make_current()
	_hud()
	_faceoff()
	for i in int(args.get("skip", "0")): _step(1.0 / 60.0)    # (tests: play on a while before the first picture)
	if args.has("gpose"):   # (tests: the goalie you shoot at making a save, held: gpose=OFF,HEIGHT,T - feet across him (+ his glove side), feet up, seconds in)
		var v: PackedStringArray = String(args["gpose"]).split(","); goalies[1].force_save(float(v[0]), float(v[1]), float(v[2])); drop_t = 99.0; puck = Vector3(150, 20, 0)
	_cam_update(1.0, true)

func _spawn() -> void:
	var kits := [kits_json[home_id]["home"], kits_json[away_id]["away"]]
	for team in 2:
		for i in ROLES.size():
			var p := P.new(); p.team = team; p.role = ROLES[i]; p.wob = rng.randf() * TAU
			var sk: Skater = Skater.new(); sk.kit = kits[team]; sk.lefty = rng.randf() < 0.62; sk.number = [97, 9, 40, 44, 6][i] + team
			sk.ph = rng.randf() * 10.0; add_child(sk); p.node = sk
			players.append(p)
	players[0].human = true
	for team in 2:
		var g: Goalie = Goalie.new(); g.kit = kits[team]; g.club = kits_json[home_id if team == 0 else away_id]; g.ti = team
		g.net_x = GL if team == 0 else L - GL; g.dir = 1.0 if team == 0 else -1.0; add_child(g); goalies.append(g)

func _puck_make() -> void:
	puck_mesh = MeshInstance3D.new(); var cy := CylinderMesh.new(); cy.top_radius = 2.1 / 12.0 * FT; cy.bottom_radius = cy.top_radius; cy.height = 1.3 / 12.0 * FT;   # (a touch bigger than a real one, to read on a small screen) cy.radial_segments = 16
	puck_mesh.mesh = cy; var m := StandardMaterial3D.new(); m.albedo_color = Color(0.02, 0.02, 0.025); m.roughness = 0.35; puck_mesh.material_override = m; add_child(puck_mesh)

func _hud() -> void:
	var cl := CanvasLayer.new(); add_child(cl)
	var bar := PanelContainer.new(); cl.add_child(bar); bar.position = Vector2(24, 20)
	var sb := StyleBoxFlat.new(); sb.bg_color = Color(0.04, 0.05, 0.08, 0.72); sb.set_corner_radius_all(10); sb.content_margin_left = 18; sb.content_margin_right = 18; sb.content_margin_top = 8; sb.content_margin_bottom = 8
	bar.add_theme_stylebox_override("panel", sb)
	hud = Label.new(); hud.add_theme_font_size_override("font_size", 30); bar.add_child(hud)
	banner = Label.new(); cl.add_child(banner); banner.add_theme_font_size_override("font_size", 120); banner.add_theme_color_override("font_outline_color", Color(0, 0, 0)); banner.add_theme_constant_override("outline_size", 18)
	banner.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT); banner.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	banner.vertical_alignment = VERTICAL_ALIGNMENT_CENTER; banner.visible = false

static func gv(x: float, y: float, z: float) -> Vector3: return Vector3(y, z, x) * FT

func _faceoff() -> void:
	carrier = null; puck = Vector3(L / 2, CY, 3.0); puck_v = Vector3.ZERO; drop_t = 1.0; held_by = null
	for g in goalies: g.place(g.net_x + g.dir * 3.0, CY)
	for p in players:
		var d := 1.0 if p.team == 0 else -1.0
		var o: Vector2 = {"C": Vector2(-3.5, 0), "LW": Vector2(-14, 22), "RW": Vector2(-14, -22), "LD": Vector2(-42, 12), "RD": Vector2(-42, -12)}[p.role]
		p.pos = Vector2(L / 2 + o.x * d, CY + o.y * d); p.vel = Vector2.ZERO; p.ang = 0.0 if d > 0 else PI; p.cool = 0.0

func _process(delta: float) -> void:
	var dt := _fixed_dt if _fixed_dt > 0.0 else minf(delta, 1.0 / 20.0)
	_input_poll(dt)
	_step(dt)
	_cam_update(dt, false)
	hud.text = "%s %d  –  %d %s      %d fps" % [home_id, score[0], score[1], away_id, Engine.get_frames_per_second()]
	if _shot != "":
		_frames -= 1
		if _frames == 0: _save_shot()
		elif _frames % 600 == 0: print("CHL test: %.1f s, %d - %d, puck %.0f,%.0f" % [t, score[0], score[1], puck.x, puck.y])

func _step(dt: float) -> void:
	t += dt
	_sim(dt)
	for p in players:
		var sk: Skater = p.node
		sk.vel = p.vel; sk.ang = p.ang; sk.has_puck = p == carrier
		sk.position = gv(p.pos.x, p.pos.y, 0); sk.rotation = Vector3(0, p.ang, 0)
		sk.pose(dt)
	if carrier != null:
		var g: Vector3 = carrier.node.to_global(carrier.node.puck_spot)
		puck = Vector3(g.z / FT, g.x / FT, 0.0)
	for gl in goalies:   # (a shooter coming in on him, the puck on his stick: he gets set)
		var sc := 0.0
		if carrier != null and carrier.team != gl.ti: sc = clampf(1.0 - (Vector2(carrier.pos.x - gl.net_x, carrier.pos.y - CY).length() - 18.0) / 25.0, 0.0, 1.0) * 0.8
		gl.think(dt, puck, sc)
	if held_by != null: puck = held_by.glove_spot() if held_by.holding else puck
	puck_mesh.position = gv(puck.x, puck.y, puck.z + 0.5 / 12.0)

func _save_shot() -> void:
	print("CHL test: %.1f s played, %s %d - %d %s, carrier %s, %s" % [t, home_id, score[0], score[1], away_id, "none" if carrier == null else "%d %s" % [carrier.team, carrier.role], stats])
	if DisplayServer.get_name() == "headless": get_tree().quit(); return   # (no picture without a renderer: the test is the play)
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_shot)
	get_tree().quit()

# ---- input: the left stick moves your man (relative to the camera), A pass, B shoot, Y camera
func _pressed(b: int) -> bool:
	var now := Input.is_joy_button_pressed(0, b); var was: bool = _btn.get(b, false); _btn[b] = now; return now and not was

func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventScreenTouch and e.pressed: cam_mode = (cam_mode + 1) % 5
	if e is InputEventKey and e.pressed and not e.echo and e.keycode == KEY_C: cam_mode = (cam_mode + 1) % 5

func _input_poll(dt: float) -> void:
	var h := players[0]
	var jv := Vector2(Input.get_joy_axis(0, JOY_AXIS_LEFT_X), Input.get_joy_axis(0, JOY_AXIS_LEFT_Y))
	var kv := Vector2(float(Input.is_key_pressed(KEY_D)) - float(Input.is_key_pressed(KEY_A)), float(Input.is_key_pressed(KEY_S)) - float(Input.is_key_pressed(KEY_W)))
	if kv.length() > 0.1: jv = kv
	if jv.length() < 0.2: jv = Vector2.ZERO
	h.idle = 0.0 if jv != Vector2.ZERO else h.idle + dt
	h.stick = jv
	if _pressed(JOY_BUTTON_Y): cam_mode = (cam_mode + 1) % 5
	var a := _pressed(JOY_BUTTON_A); var b := _pressed(JOY_BUTTON_B)
	if a or b: h.idle = 0.0
	if carrier == h:
		if a: _pass(h)
		elif b: _shoot(h)
	elif b and carrier != null and carrier.team != h.team and _blade_dist(h, Vector2(puck.x, puck.y)) < 5.0 and rng.randf() < 0.55:
		_loose(Vector3(rng.randf_range(-20, 20), rng.randf_range(-20, 20), 0)); h.cool = 0.3

# ---- the little game
func _net_x(team: int) -> float: return L - GL if team == 0 else GL      # the net this team shoots at
func _dir(team: int) -> float: return 1.0 if team == 0 else -1.0

func _blade_dist(p: P, q: Vector2) -> float:
	var g: Vector3 = p.node.to_global(p.node.puck_spot)
	return Vector2(g.z / FT, g.x / FT).distance_to(q)

func _loose(v: Vector3) -> void:
	carrier = null; puck_v = v

func _pass(p: P) -> void:
	var best: P = null; var bs := -1e9
	for q in players:
		if q.team != p.team or q == p: continue
		var ahead := (q.pos.x - p.pos.x) * _dir(p.team); var d := q.pos.distance_to(p.pos)
		var open := 99.0
		for o in players:
			if o.team != p.team: open = minf(open, o.pos.distance_to(q.pos))
		var sc := ahead * 0.6 + minf(open, 20.0) * 1.5 - absf(d - 35.0) * 0.4 + rng.randf() * 6.0
		if sc > bs: bs = sc; best = q
	if best == null: return
	var aim := best.pos + best.vel * 0.45; var d2 := Vector2(puck.x, puck.y).distance_to(aim)
	var dirv := (aim - Vector2(puck.x, puck.y)).normalized(); var sp := clampf(d2 * 1.6 + 30.0, 45.0, 85.0)
	_loose(Vector3(dirv.x * sp, dirv.y * sp, 0)); p.cool = 0.5; pass_t = rng.randf_range(2.0, 4.5)

func _shoot(p: P) -> void:
	var gx := _net_x(p.team); var on := rng.randf() < 0.55
	var ty := CY + (rng.randf_range(-3.3, 3.3) if on else rng.randf_range(-9.0, 9.0) * (1 if rng.randf() < 0.5 else -1))
	var dirv := (Vector2(gx, ty) - Vector2(puck.x, puck.y)).normalized(); var sp := rng.randf_range(80.0, 105.0)
	_loose(Vector3(dirv.x * sp, dirv.y * sp, rng.randf_range(1.0, 16.0))); p.cool = 0.6; pass_t = rng.randf_range(2.0, 4.0)
	goalies[1 - p.team].react(puck, puck_v, rng, 0.8); stats["shots"] += 1

# the rink is a rectangle with its corners rounded (radius 28): the nearest point of the inner rectangle, and how
# far from it, says if a point is on the ice
static func _wall(p: Vector2, margin: float) -> Array:
	var c := Vector2(clampf(p.x, 28.0, L - 28.0), clampf(p.y, 28.0, WD - 28.0)); var d := p - c; var r := 28.0 - margin
	if d.length() <= r: return [false, p, Vector2.ZERO]
	var n := d.normalized(); return [true, c + n * r, n]

func _steer(p: P, target: Vector2, vmax: float, dt: float) -> void:
	var d := target - p.pos; var dist := d.length()
	var want := d / maxf(dist, 1e-3) * minf(vmax, dist * 1.6) if dist > 0.5 else Vector2.ZERO
	var acc := 22.0 if want.length() > p.vel.length() else 30.0
	var dv := want - p.vel
	if dv.length() > acc * dt: dv = dv.normalized() * acc * dt
	p.vel += dv

func _sim(dt: float) -> void:
	if held_by != null:   # the goalie has it: everyone eases up, then the faceoff
		held_t -= dt
		for p in players:
			p.vel *= pow(0.5, dt); p.pos += p.vel * dt
		if held_t <= 0.0: _faceoff()
		return
	if goal_t > 0.0:
		goal_t -= dt
		for p in players:
			p.vel *= pow(0.4, dt); p.pos += p.vel * dt
		if goal_t <= 0.0:
			banner.visible = false; _faceoff()
		return
	pass_t -= dt
	if drop_t > 0.0:
		drop_t -= dt
		if drop_t <= 0.0: puck = Vector3(L / 2, CY, 0); puck_v = Vector3(rng.randf_range(-4, 4), rng.randf_range(-4, 4), 0)
	var pk := Vector2(puck.x, puck.y)
	# who chases a loose puck, or the man who has it: the nearest of each team
	var chaser := [null, null]
	for team in 2:
		var bd := 1e9
		for p in players:
			if p.team == team and not (carrier != null and carrier.team == team):
				var d := p.pos.distance_to(pk)
				if d < bd: bd = d; chaser[team] = p
	for p in players:
		p.cool = maxf(0.0, p.cool - dt)
		var d := _dir(p.team); var own := L - _net_x(p.team); var target := p.pos; var vmax := 25.0
		var stick := p.stick
		if p.human and p.idle < 2.0:
			# the stick, turned from the screen into the rink (by the camera's facing)
			var f3 := -cam.global_transform.basis.z; var r3 := cam.global_transform.basis.x
			var fw := Vector2(f3.z, f3.x).normalized(); var rt := Vector2(r3.z, r3.x).normalized()
			target = p.pos + (fw * -stick.y + rt * stick.x) * 30.0; vmax = 27.0
		elif drop_t > 0.0:
			target = p.pos
		elif p == carrier:
			var gx := _net_x(p.team); var to_net := absf(gx - p.pos.x)
			target = Vector2(p.pos.x + d * 30.0, CY + sin(t * 0.55 + p.wob) * 20.0 * clampf(to_net / 60.0, 0.3, 1.0)); vmax = 23.0
			if to_net < 60.0: target = Vector2(gx - d * 22.0, CY + sin(t * 0.8 + p.wob) * 10.0)
			if to_net < 48.0 and to_net > 12.0 and absf(p.pos.y - CY) < 28.0 and rng.randf() < 1.5 * dt: _shoot(p)
			elif pass_t <= 0.0: _pass(p)
		elif p == chaser[p.team]:
			var lead := Vector2(puck_v.x, puck_v.y) * 0.25 if carrier == null else carrier.vel * 0.3
			target = pk + lead; vmax = 27.0
		elif carrier != null and carrier.team == p.team:
			var o: Vector2 = {"C": Vector2(-8, 0), "LW": Vector2(6, 22), "RW": Vector2(6, -22), "LD": Vector2(-30, 14), "RD": Vector2(-30, -14)}[p.role]
			target = Vector2(pk.x + o.x * d, CY + o.y * d)
			var blue := L / 2 - d * 25.0
			if p.role.ends_with("D"): target.x = maxf(target.x, blue) if d > 0 else minf(target.x, blue)
		else:
			var k: float = {"C": 0.25, "LW": 0.38, "RW": 0.38, "LD": 0.62, "RD": 0.62}[p.role]
			var lat: float = {"C": 0.0, "LW": 17.0, "RW": -17.0, "LD": 9.0, "RD": -9.0}[p.role]
			target = pk.lerp(Vector2(own, CY), k) + Vector2(0, lat * d)
		target.x = clampf(target.x, 4.0, L - 4.0); target.y = clampf(target.y, 4.0, WD - 4.0)
		_steer(p, target, vmax, dt)
	# keep apart, keep on the ice
	for i in players.size():
		for j in range(i + 1, players.size()):
			var a := players[i]; var b := players[j]; var dd := b.pos - a.pos; var l := dd.length()
			if l < 3.2 and l > 1e-3:
				var push := dd / l * (3.2 - l) * 0.5; a.pos -= push; b.pos += push
	for p in players:   # (and off the goalies)
		for gl in goalies:
			var dd: Vector2 = p.pos - gl.gpos; var l := dd.length()
			if l < 3.6 and l > 1e-3: p.pos += dd / l * (3.6 - l); p.vel -= dd / l * minf(0.0, p.vel.dot(dd / l))
	for p in players:
		p.pos += p.vel * dt
		var w := _wall(p.pos, 2.2)
		if w[0]:
			p.pos = w[1]; var n: Vector2 = w[2]; var vn := p.vel.dot(n)
			if vn > 0: p.vel -= n * vn
		var sp := p.vel.length()
		var face := p.ang
		if sp > 2.0: face = atan2(p.vel.y, p.vel.x)
		elif carrier != p: face = atan2(pk.y - p.pos.y, pk.x - p.pos.x)
		p.ang = lerp_angle(p.ang, face, 1.0 - exp(-dt * (5.0 if sp > 2.0 else 2.5)))
	# the puck
	if carrier == null:
		var p_prev := puck
		puck += puck_v * dt
		for gl in goalies:   # off the goalie: the trapper catches it, everything else stops it and it bounces off
			var h: Array = gl.hit(p_prev, puck)
			if h[0] == 0: continue
			var n: Vector3 = h[1]; var spd := puck_v.length(); stats["p%d" % h[0]] = stats.get("p%d" % h[0], 0) + 1
			if h[0] == 1 and spd > 20.0 and rng.randf() < 0.85:
				gl.catch_it(); held_by = gl; held_t = 1.6; puck_v = Vector3.ZERO; stats["catches"] += 1; break
			stats["saves"] += 1
			var vn := puck_v.dot(n)
			if vn < 0: puck_v -= n * vn * 1.35
			puck_v = puck_v * 0.45 + Vector3(rng.randf_range(-6, 6), rng.randf_range(-6, 6), 0); puck_v.z = clampf(puck_v.z, -2.0, 6.0)
			puck = h[2] + n * 0.35; puck.z = maxf(0.0, puck.z)
			if h[0] == 4: puck_v.z = minf(puck_v.z, 1.0)
			break
		if held_by != null: return
		for gl in goalies:   # a loose puck at his feet: he covers it
			if Vector2(puck.x, puck.y).distance_to(gl.gpos) < 2.4 and Vector2(puck_v.x, puck_v.y).length() < 9.0 and puck.z < 0.5:
				gl.holding = false; held_by = gl; held_t = 1.2; puck_v = Vector3.ZERO; stats["covers"] += 1; return
		if puck.z > 0.0 or puck_v.z > 0.0: puck_v.z -= 32.0 * dt
		if puck.z < 0.0:   # (back on the ice: a little hop if it came down hard)
			puck.z = 0.0; puck_v.z = -puck_v.z * 0.3 if puck_v.z < -4.0 else 0.0
		var f := pow(0.86, dt); puck_v.x *= f; puck_v.y *= f
		var w2 := _wall(Vector2(puck.x, puck.y), 0.15)
		if w2[0]:
			var n2: Vector2 = w2[2]; var v2 := Vector2(puck_v.x, puck_v.y); var vn2 := v2.dot(n2)
			puck.x = w2[1].x; puck.y = w2[1].y
			if vn2 > 0:
				v2 -= n2 * vn2 * 1.75; puck_v.x = v2.x; puck_v.y = v2.y
		# into a net?
		for team in 2:
			var gx := _net_x(team)
			var crossed := (puck.x >= gx and puck.x - puck_v.x * dt < gx) if team == 0 else (puck.x <= gx and puck.x - puck_v.x * dt > gx)
			if crossed and absf(puck.y - CY) < 3.0 and puck.z < 4.0:
				score[team] += 1; goal_t = 2.6; stats["goals"] += 1; if OS.get_cmdline_user_args().size() > 0: print("goal y %.1f z %.1f v %.0f" % [puck.y - CY, puck.z, puck_v.length()]); banner.text = "GOAL!  %s" % (home_id if team == 0 else away_id); banner.visible = true
				puck_v = Vector3(puck_v.x * 0.1, puck_v.y * 0.1, 0)
			elif crossed and absf(puck.y - CY) < 3.6 and puck.z < 4.6:   # off the post
				puck_v.x = -puck_v.x * 0.5
		# picked up
		if drop_t <= 0.0 and puck.z < 1.0:
			for p in players:
				if p.cool <= 0.0 and _blade_dist(p, Vector2(puck.x, puck.y)) < 2.6 and Vector2(puck_v.x, puck_v.y).length() < 95.0:
					carrier = p; puck_v = Vector3.ZERO; pass_t = rng.randf_range(1.5, 4.0); break
	else:
		# a check / a poke: the other team's man on his puck takes it, sometimes
		for p in players:
			if p.team != carrier.team and not p.human and p.cool <= 0.0 and _blade_dist(p, pk) < 3.0 and rng.randf() < 1.2 * dt:
				carrier.cool = 0.8; _loose(Vector3(p.vel.x * 0.6 + rng.randf_range(-12, 12), p.vel.y * 0.6 + rng.randf_range(-12, 12), 0)); break

# ---- the cameras
func _cam_update(dt: float, snap: bool) -> void:
	var h := players[0]; var e: Vector3; var tg: Vector3
	match cam_mode:
		0:   # broadcast: from behind the play along the rink, 27 degrees down, the far end and its crowd in view
			var tx := clampf(puck.x - 4.0, 24.0, L - 34.0); var ty := CY + (puck.y - CY) * 0.55
			e = Vector3(tx - 42.0, CY + (ty - CY) * 0.8, 28.0); tg = Vector3(tx + 12.0, ty, 0.0)
		1:   # behind your man
			var fw := Vector2(cos(h.ang), sin(h.ang))
			e = Vector3(h.pos.x - fw.x * 16.0, h.pos.y - fw.y * 16.0, 7.5); tg = Vector3(h.pos.x + fw.x * 10.0, h.pos.y + fw.y * 10.0, 2.0)
		2:   # high, from the side
			var tx2 := clampf(puck.x, 60.0, L - 60.0)
			e = Vector3(tx2, -46.0, 62.0); tg = Vector3(tx2, CY, 0.0)
		3:   # showcase: a slow turn round your man, close
			var a := t * 0.35
			e = Vector3(h.pos.x + cos(a) * 10.0, h.pos.y + sin(a) * 10.0, 4.6); tg = Vector3(h.pos.x, h.pos.y, 2.9)
		_:   # the goalie you shoot at, from out in the slot (goalie=1: from his side; goalie=2: a slow turn)
			var gl = goalies[1]; var gp: Vector2 = gl.gpos; var fw := Vector2(cos(gl.yaw), sin(gl.yaw))
			var sv := gcam
			if sv == "1": e = Vector3(gp.x + fw.x * 7.0 - fw.y * 9.0, gp.y + fw.y * 7.0 + fw.x * 9.0, 4.4)
			elif sv == "2": var a2 := t * 0.4; e = Vector3(gp.x + cos(a2) * 11.0, gp.y + sin(a2) * 11.0, 5.0)
			else: e = Vector3(gp.x + fw.x * 15.0, gp.y + fw.y * 15.0 + 2.5, 5.2)
			tg = Vector3(gp.x, gp.y, 2.8)
	var k := 1.0 if snap else 1.0 - exp(-dt * 4.0)
	cam_pos = cam_pos.lerp(e, k); cam_look = cam_look.lerp(tg, k)
	cam.position = gv(cam_pos.x, cam_pos.y, cam_pos.z)
	cam.look_at(gv(cam_look.x, cam_look.y, cam_look.z), Vector3.UP)
