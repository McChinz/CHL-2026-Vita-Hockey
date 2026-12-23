# The players in a game, drawn by Godot (the full game: game.gd). Each frame the C++ game sends its players' poses
# (ChlGame.world(): natworld.h, chl_game.cpp) and this places Godot's models on them: a skater for each skater it drew,
# the two goalies. It also hands the game's camera to the models' shader (kit_native.gdshader), so they land exactly
# where the game draws everything else round them. Then the arena round them (nat_arena.gd): the frame's last part.
# This node's transform turns the models' space (metres, Y up - the export's) into the game's (feet, z up).
extends Node3D

const FT := 0.3048
const NatSkater := preload("res://scripts/nat_skater.gd")
const Goalie := preload("res://scripts/goalie.gd")
const SKF := 326
const GKF := 294

var skaters := []
var goalies := []
var arena: Node3D        # (the rink round them: nat_arena.gd, set by game.gd)

func _ready() -> void:
	transform = Transform3D(Basis(Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)) * (1.0 / FT), Vector3.ZERO)
	Goalie.native = true
	visible = false

func update(a: PackedFloat32Array) -> void:
	if a.size() < 25 or a[0] < 0.5:
		visible = false
		if arena: arena.visible = false
		return
	visible = true
	var M := Projection(Vector4(a[3], a[4], a[5], a[6]), Vector4(a[7], a[8], a[9], a[10]), Vector4(a[11], a[12], a[13], a[14]), Vector4(a[15], a[16], a[17], a[18]))
	RenderingServer.global_shader_parameter_set("chl_m", M)
	RenderingServer.global_shader_parameter_set("chl_f", Vector3(a[19], a[20], a[21]))
	RenderingServer.global_shader_parameter_set("chl_half", Vector3(a[22], a[23], a[24]))
	var nsk := int(a[1]); var ngk := int(a[2]); var o := 25
	while skaters.size() < nsk:
		var n := NatSkater.new(); add_child(n); skaters.append(n)
	for i in skaters.size():
		var n: Node3D = skaters[i]; n.visible = i < nsk
		if i < nsk: n.apply(a, o + i * SKF)
	o += nsk * SKF
	while goalies.size() < ngk:
		var g: Node3D = Goalie.new(); add_child(g); goalies.append(g)
	for i in goalies.size():
		var g: Node3D = goalies[i]; g.visible = i < ngk
		if i < ngk: g.apply_native(a, o + i * GKF)
	o += ngk * GKF
	if arena and a.size() >= o + 24: arena.update(a, o, M, get_process_delta_time())
