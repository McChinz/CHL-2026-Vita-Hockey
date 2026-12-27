# The players in a game, drawn by Godot (the full game: game.gd). Each frame the C++ game sends its players' poses
# (ChlGame.world(): natworld.h, chl_game.cpp) and this places Godot's models on them: a skater for each skater it drew,
# the two goalies. It also hands the game's camera to the models' shader (kit_native.gdshader), so they land exactly
# where the game draws everything else round them. Then the arena round them (nat_arena.gd): the frame's last part.
# This node's transform turns the models' space (metres, Y up - the export's) into the game's (feet, z up).
extends Node3D

const FT := 0.3048
const NatSkater := preload("res://scripts/nat_skater.gd")
const Goalie := preload("res://scripts/goalie.gd")
const SKF := 396
const GKF := 324

var skaters := []
var goalies := []
var arena: Node3D        # (the rink round them: nat_arena.gd, set by game.gd)
var crest_src: Callable  # (a team's crest picture, square RGBA: ChlGame.crest - set by game.gd; tests hand their own)
var focus := -1.0        # what the camera's on: how far ahead (feet) of it the player nearest the picture's middle is
                         # (or the puck; < 0 nothing near the middle) - broadcast.gd's depth of field
var _crestId := [0, 0]
var _layers := 0

func _ready() -> void:
	transform = Transform3D(Basis(Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)) * (1.0 / FT), Vector3.ZERO)
	Goalie.native = true
	visible = false

func update(a: PackedFloat32Array) -> void:
	if a.size() < 25 or a[0] < 0.5:
		visible = false
		if arena and arena.visible and not arena.get_meta("menu", false): arena.shown(false)   # (unless it's behind the menus: menu_stage.gd)
		return
	visible = true
	var M := Projection(Vector4(a[3], a[4], a[5], a[6]), Vector4(a[7], a[8], a[9], a[10]), Vector4(a[11], a[12], a[13], a[14]), Vector4(a[15], a[16], a[17], a[18]))
	RenderingServer.global_shader_parameter_set("chl_m", M)
	RenderingServer.global_shader_parameter_set("chl_f", Vector3(a[19], a[20], a[21]))
	RenderingServer.global_shader_parameter_set("chl_half", Vector3(a[22], a[23], a[24]))
	var nsk := int(a[1]); var ngk := int(a[2]); var o := 25
	_crests(a, 25 + nsk * SKF + ngk * GKF + 74)
	_focus(a, nsk, ngk)
	while skaters.size() < nsk:
		var n := NatSkater.new(); add_child(n); skaters.append(n)
	# the players on the ice first, then the benches, then the linesman: each keeps the same model frame to frame (the
	# benches come and go with the camera)
	var order := []
	for want in 3:
		for i in nsk:
			if int(a[o + i * SKF + 352]) == want or (want == 2 and int(a[o + i * SKF + 352]) > 2): order.append(i)
	for i in skaters.size():
		var n: Node3D = skaters[i]; n.visible = i < nsk
		if i < nsk: n.apply(a, o + int(order[i]) * SKF)
	o += nsk * SKF
	while goalies.size() < ngk:
		var g: Node3D = Goalie.new(); add_child(g); goalies.append(g)
	for i in goalies.size():
		var g: Node3D = goalies[i]; g.visible = i < ngk
		if i < ngk: g.apply_native(a, o + i * GKF)
	o += ngk * GKF
	_layers += 1
	if _layers % 30 == 1:   # (they cast shadows: the shadows' camera sees layer 2 - nat_arena.gd; and hide the boards' glow behind them: layer 3, broadcast.gd)
		for mi in find_children("*", "MeshInstance3D", true, false): (mi as MeshInstance3D).layers = 7
	if arena and a.size() >= o + 24:
		var ht := clampi(int(a[o + 23]), 0, 1)   # (the home team's crest at centre ice)
		if arena.has_method("ice_crest") and NatSkater.crests.size() == 2:
			arena.ice_crest(NatSkater.crests[ht])
			if arena.get("board"): arena.board.crests = [NatSkater.crests[ht], NatSkater.crests[1 - ht]]   # (the scoreboard's and the banners': home, visitors)
		arena.update(a, o, M, get_process_delta_time())

# what the camera's on (focus): of the skaters, goalies (their middles, a little above the pelvis) and the puck, the one
# nearest the middle of the picture - within 12 degrees of it, at least 3 ft off
func _focus(a: PackedFloat32Array, nsk: int, ngk: int) -> void:
	var oa := 25 + nsk * SKF + ngk * GKF; focus = -1.0
	if a.size() < oa + 6: return
	var eye := Vector3(a[oa], a[oa + 1], a[oa + 2]); var f := Vector3(a[19], a[20], a[21]).normalized(); var best := 0.978
	var pts := []
	for i in nsk:
		var kd := int(a[25 + i * SKF + 352])
		if kd == 3:   # (the menus' hero: always what the camera's on)
			focus = (Vector3(a[25 + i * SKF], a[25 + i * SKF + 1], a[25 + i * SKF + 2] + 0.8) - eye).dot(f); return
		if kd == 0: pts.append(Vector3(a[25 + i * SKF], a[25 + i * SKF + 1], a[25 + i * SKF + 2] + 0.8))   # (on the ice only)
	for i in ngk: var q := 25 + nsk * SKF + i * GKF; pts.append(Vector3(a[q], a[q + 1], a[q + 2] + 0.6))
	pts.append(Vector3(a[oa + 3], a[oa + 4], a[oa + 5]))
	for p: Vector3 in pts:
		var d := p - eye; var al := d.dot(f)
		if al < 3.0: continue
		var c := al / d.length()
		if c > best: best = c; focus = al

# each team's crest for the sweaters (nat_skater.gd): remade only when the game's picture of it changes
func _crests(a: PackedFloat32Array, o: int) -> void:
	if a.size() < o + 2 or not crest_src.is_valid(): return
	if NatSkater.crests.size() != 2: NatSkater.crests = [null, null]
	for t in 2:
		var id := int(a[o + t])
		if id == _crestId[t]: continue
		_crestId[t] = id; var px: PackedByteArray = crest_src.call(t) if id > 0 else PackedByteArray()
		var sz := int(sqrt(px.size() / 4.0) + 0.5)
		if sz < 16 or px.size() != sz * sz * 4: NatSkater.crests[t] = null; continue
		var img := Image.create_from_data(sz, sz, false, Image.FORMAT_RGBA8, px); img.generate_mipmaps()
		NatSkater.crests[t] = ImageTexture.create_from_image(img)
