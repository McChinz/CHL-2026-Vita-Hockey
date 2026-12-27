# Tests: the arena (nat_arena.gd) on its own, from the game's camera - no game running.
#   godot --path . res://tests/arena_test.tscn -- cam=EX,EY,EZ,TX,TY,TZ shot=OUT.png [zoom=K] [t=SECONDS] [cel=0|1] [phase=N]
#                                                 [hit=K] [pose=N] [empty=1] [puck=X,Y[,Z]] [net=SECONDS] [bottle=X,Y,Z]
# net: a goal in the far net that long ago (its bulge); bottle: its water bottle in the air there
# ledk=K: the boards' LED ads showing their run's Kth (nat_arena.gd PLAYLIST); wipe=FT,AT: a change FT ft round from AT
# world=PATH: a frame of a game (game.gd dump=PATH) - its players, goalies and arena - seen from this camera
# nohelm=1: the skaters' helmets off (their faces, for a look at them)
# post=1: through the game's broadcast look (broadcast.gd: glow, depth of field on what's nearest the middle, grade)
# cam: the eye and what it looks at, in the game's feet (the broadcast camera sits about 38 ft behind the play, 26 up).
extends Node3D

const NatArena := preload("res://scripts/nat_arena.gd")
const Natives := preload("res://scripts/natives.gd")
const Broadcast := preload("res://scripts/broadcast.gd")
var look: Node
var post := false
var arena: Node3D
var eye := Vector3(62, 42.5, 26)
var tgt := Vector3(107, 42.5, 0)
var zoom := 1.0
var t_end := 2.0
var shot := "/tmp/arena.png"
var cel := -1
var phase := 3
var hit := 0.0
var empty := 0
var puck := Vector3(100, 42.5, 0)
var net_t := -1.0
var bottle := Vector3.ZERO
var ledk := -1
var wipe_ft := -1.0
var led_at := 0.0
var _n := 0
var world := PackedFloat32Array()   # (world=PATH: a frame of a game - its players - from game.gd dump=)
var natives: Node3D
var world_path := ""
var nohelm := false

func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		var kv := a.split("=")
		if kv.size() < 2: continue
		var v := kv[1].split(",")
		match kv[0]:
			"cam": eye = Vector3(float(v[0]), float(v[1]), float(v[2])); tgt = Vector3(float(v[3]), float(v[4]), float(v[5]))
			"zoom": zoom = float(v[0])
			"t": t_end = float(v[0])
			"shot": shot = kv[1]
			"cel": cel = int(v[0])
			"phase": phase = int(v[0])
			"hit": hit = float(v[0])
			"empty": empty = int(v[0])
			"puck": puck = Vector3(float(v[0]), float(v[1]), float(v[2]) if v.size() > 2 else 0.0)
			"world": world = FileAccess.get_file_as_bytes(kv[1]).to_float32_array(); world_path = kv[1]
			"net": net_t = float(v[0])
			"bottle": bottle = Vector3(float(v[0]), float(v[1]), float(v[2]))
			"ledk": ledk = int(v[0])
			"wipe": wipe_ft = float(v[0]); led_at = float(v[1]) if v.size() > 1 else 0.0
			"post": post = int(v[0]) == 1
			"nohelm": nohelm = int(v[0]) == 1
	var holder: Node = self
	if post:   # (the 3D in its own picture, as the game has it, and the look over it)
		var sv := SubViewport.new(); sv.size = Vector2i(960, 544); sv.transparent_bg = true; sv.msaa_3d = Viewport.MSAA_4X; sv.own_world_3d = true
		sv.render_target_update_mode = SubViewport.UPDATE_ALWAYS; add_child(sv); holder = sv
		var lm := CanvasLayer.new(); add_child(lm); var view := TextureRect.new(); view.texture = sv.get_texture(); view.size = Vector2(960, 544); lm.add_child(view)
		look = Broadcast.new(); add_child(look); look.setup(sv, view, self)
	var cam := Camera3D.new(); holder.add_child(cam); cam.current = true
	arena = NatArena.new(); arena.data_dir = OS.get_user_data_dir() + "/data/"; holder.add_child(arena)
	if world.size() > 25:
		natives = Natives.new(); holder.add_child(natives); natives.arena = arena
		natives.crest_src = func(t: int) -> PackedByteArray: return FileAccess.get_file_as_bytes(world_path + ".crest%d" % t)   # (the dump's crests)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("pose="): arena.pose = float(a.substr(5))
	RenderingServer.global_shader_parameter_set("chl_vs", Vector4(1, 1, 0, 0))

func clip() -> Projection:
	const W := 960.0; const H := 544.0
	var F := W * 0.9 * zoom; var sx := W / 2; var sy := H * 0.5 + 0.05 * 544.0
	var f := (tgt - eye).normalized(); var r := Vector3(0, 0, 1).cross(f).normalized(); var u := f.cross(r)
	var n := 4.0; var fa := 500.0; var A := 2 * F / W; var B := 2 * sx / W - 1; var C := 2 * F / H; var D := 1 - 2 * sy / H
	var E := (fa + n) / (fa - n); var G := -2 * fa * n / (fa - n)
	var rows := [[A * r.x + B * f.x, A * r.y + B * f.y, A * r.z + B * f.z, -A * r.dot(eye) - B * f.dot(eye)],
		[C * u.x + D * f.x, C * u.y + D * f.y, C * u.z + D * f.z, -C * u.dot(eye) - D * f.dot(eye)],
		[E * f.x, E * f.y, E * f.z, -E * f.dot(eye) + G], [f.x, f.y, f.z, -f.dot(eye)]]
	var cols := []
	for c in 4: cols.append(Vector4(rows[0][c], rows[1][c], rows[2][c], rows[3][c]))
	RenderingServer.global_shader_parameter_set("chl_f", f)
	RenderingServer.global_shader_parameter_set("chl_half", (Vector3(-0.35, 0.45, 1).normalized() - f).normalized())
	return Projection(cols[0], cols[1], cols[2], cols[3])

func _process(_dt: float) -> void:
	_n += 1
	var M := clip(); RenderingServer.global_shader_parameter_set("chl_m", M)
	var a := PackedFloat32Array([eye.x, eye.y, eye.z, puck.x, puck.y, puck.z, 0.145, 0.388, 0.922, 0.973, 0.98, 0.988, 0.863, 0.149, 0.149, 0.973, 0.98, 0.988, phase, cel, 0, hit, empty, 0])
	# (the nets: a bulge in the far one, net_t after the goal; its bottle flying)
	var nt := net_t + t_end * minf(_n, 4) / 4.0 - t_end
	a.append_array([0, 0, 0, 0, 1 if net_t >= 0 else 0, 1.5, 2.0, maxf(nt, 0.0)])
	a.append_array([0, 0, 0, 0, 0])
	if bottle.x > 0: a.append_array([1, bottle.x, bottle.y, bottle.z, 2.3])
	else: a.append_array([0, 0, 0, 0, 0])
	for nm in ["NORTH STARS", "RIVER KINGS"]:   # (the teams' names)
		for k in 16: a.append(nm.unicode_at(k) if k < nm.length() else 0)
	# (the mood eases in: run the clock to t in steps, the last frames drawn)
	var dt := t_end / 4.0 if _n <= 4 else 0.0
	if natives:   # (the game's frame, seen from this camera)
		var w := world.duplicate(); var cm := clip()
		for c in 4:
			for r in 4: w[3 + c * 4 + r] = cm[c][r]
		var f := (tgt - eye).normalized(); var hv := (Vector3(-0.35, 0.45, 1).normalized() - f).normalized()
		w[19] = f.x; w[20] = f.y; w[21] = f.z; w[22] = hv.x; w[23] = hv.y; w[24] = hv.z
		var o := 25 + int(w[1]) * Natives.SKF + int(w[2]) * Natives.GKF
		w[o] = eye.x; w[o + 1] = eye.y; w[o + 2] = eye.z
		if cel >= 0: w[o + 19] = cel
		if phase != 3: w[o + 18] = phase
		natives.update(w)
		if nohelm:
			for n in natives.skaters: (n._helmet as Node3D).visible = false
		if look: look.frame(true, natives.focus, 1.0)
		if _n == 7:
			await RenderingServer.frame_post_draw
			get_viewport().get_texture().get_image().save_png(shot)
			if OS.get_environment("ARENA_DBG") != "" and arena.occ_vp:   # (the shadows' two pictures)
				arena.occ_vp.get_texture().get_image().save_png(shot.get_basename() + "_occ.png"); arena.sh_vp.get_texture().get_image().save_png(shot.get_basename() + "_sh.png")
			get_tree().quit()
		return
	if _n == 5 and ledk >= 0:   # (the boards showing one thing of their run, a change part way round)
		arena._led_show(arena._led_state(ledk), led_at); arena.led.until = 1e9; arena.led.k = ledk
	if _n == 5 and wipe_ft >= 0 and ledk < 0:
		for m in arena.led_mats: (m as ShaderMaterial).set_shader_parameter("wipe_at", led_at)
	if _n == 6: arena.led.wipe = wipe_ft if wipe_ft >= 0 else 1e4   # (the change all the way round, unless asked)
	arena.update(a, 0, M, dt)
	if _n == 6 and OS.get_environment("ARENA_DBG") != "":
		var nf := 0; var vis := 0; var fine := 0; var fh := 0; var fl := 0
		for ch in arena.chunks:
			nf += ch.n
			if (ch.lo as Node3D).visible or (ch.hi as Node3D).visible: vis += 1
			if (ch.hi as Node3D).visible: fine += 1; fh += ch.n
			elif (ch.lo as Node3D).visible: fl += ch.n
		var c0: Dictionary = arena.chunks[0]
		var vh: int = (c0.hi as MultiMeshInstance3D).multimesh.mesh.get_faces().size() / 3; var vlo: int = (c0.lo as MultiMeshInstance3D).multimesh.mesh.get_faces().size() / 3
		print("ARENA chunks ", arena.chunks.size(), " fans ", nf, " seen ", vis, " fine ", fine, " | fans fine ", fh, " plain ", fl, " | tris a fan ", vh, " / ", vlo, " -> ", fh * vh + fl * vlo, " tris")
	if _n == 7:
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png(shot); get_tree().quit()

func _input(_e: InputEvent) -> void: pass
