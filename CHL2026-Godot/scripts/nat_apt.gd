# The Be a Pro apartment, drawn by Godot (game.gd): apt.cpp builds it as ever - the rooms, what you've bought for
# them, the mess you haven't thrown out - and hands it over (ChlGame.apt_state / apt_mesh / apt_ao: natworld.h NatApt).
# This makes a mesh of it when it changes (a new couch, a coat of paint), the hallway doors' mesh when they swing, and
# each frame hands its shader (apt_nat.gdshader) the game's camera and the bulbs: each on its switch, fading up and down.
extends Node3D

const SH := preload("res://shaders/apt_nat.gdshader")
const FLAGS := (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) | (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT) | (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM2_SHIFT)

var game: Object          # (ChlGame: set by game.gd)
var on := false
var _mi: MeshInstance3D
var _md: MeshInstance3D
var _mat: ShaderMaterial
var _ver := -1
var _dver := -1
var _lamp_on := PackedFloat32Array()
var _room_on := PackedFloat32Array()

func _ready() -> void:
	_mat = ShaderMaterial.new(); _mat.shader = SH
	for k in 2:
		var mi := MeshInstance3D.new(); mi.material_override = _mat; mi.layers = 1 | 4   # (and the glow's camera: broadcast.gd)
		mi.custom_aabb = AABB(Vector3(-5e3, -5e3, -5e3), Vector3(1e4, 1e4, 1e4)); mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(mi)
		if k == 0: _mi = mi
		else: _md = mi
	_lamp_on.resize(12); _room_on.resize(6)
	if OS.has_environment("APT_DBG"): _mat.set_shader_parameter("dbg", int(OS.get_environment("APT_DBG")))
	visible = false

func _mesh(arr: Array) -> ArrayMesh:
	if arr.size() < Mesh.ARRAY_MAX: return null
	var m := ArrayMesh.new(); m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arr, [], {}, FLAGS); return m

# each frame (a: ChlGame.apt_state()); false when there's no apartment to draw
func frame(a: PackedFloat32Array, dt: float) -> bool:
	if a.size() < 163 or a[0] < 0.5:
		if on: on = false; visible = false
		return false
	var first := not on
	on = true; visible = true
	var v := int(a[1])
	if v != _ver:
		_ver = v; _mi.mesh = _mesh(game.apt_mesh(false))
		var aw := int(a[102]); var ah := int(a[103]); var b: PackedByteArray = game.apt_ao()
		if aw > 0 and ah > 0 and b.size() == aw * ah * 4:
			var img := Image.create_from_data(aw, ah, false, Image.FORMAT_RGBA8, b)
			if OS.has_environment("APT_AO_PNG"): img.save_png(OS.get_environment("APT_AO_PNG"))   # (tests: the floor plan)
			_mat.set_shader_parameter("ao_map", ImageTexture.create_from_image(img)); _mat.set_shader_parameter("has_ao", 1.0)
			_mat.set_shader_parameter("ao_size", Vector2(aw, ah) / 4.0)
		_mat.set_shader_parameter("size", Vector3(a[104], a[105], a[101]))
		var wa: Array[Vector4] = []; var wb: Array[Vector4] = []; var nw := int(a[106])
		for i in 8:
			var o := 107 + i * 7
			wa.append(Vector4(a[o], a[o + 1], a[o + 2], a[o + 3])); wb.append(Vector4(a[o + 4], a[o + 5], a[o + 6], 0))
		_mat.set_shader_parameter("win_a", wa); _mat.set_shader_parameter("win_b", wb); _mat.set_shader_parameter("nwin", nw)
		_mat.set_shader_parameter("sun", Vector3(-0.3, -0.8, 0.52).normalized())
	var dv := int(a[2])
	if dv != _dver: _dver = dv; _md.mesh = _mesh(game.apt_mesh(true))
	var M := Projection(Vector4(a[3], a[4], a[5], a[6]), Vector4(a[7], a[8], a[9], a[10]), Vector4(a[11], a[12], a[13], a[14]), Vector4(a[15], a[16], a[17], a[18]))
	RenderingServer.global_shader_parameter_set("chl_m", M)
	RenderingServer.global_shader_parameter_set("chl_f", Vector3(a[22], a[23], a[24]))
	var eye := Vector3(a[19], a[20], a[21]); _mat.set_shader_parameter("eye", eye)
	RenderingServer.global_shader_parameter_set("chl_e", eye)
	# the bulbs, each on its switch: fading on and off (a bare bulb's quick warm-up)
	var n := int(a[25]); var lit := int(a[26]); var e := 1.0 if first else 1.0 - exp(-dt * 14.0)
	var lp: Array[Vector4] = []
	for i in 12:
		var o := 29 + i * 6
		lp.append(Vector4(a[o], a[o + 1], a[o + 2], a[o + 3]))
		_lamp_on[i] = lerpf(_lamp_on[i], a[o + 5] if i < n else 0.0, e)
	for r in 6: _room_on[r] = lerpf(_room_on[r], 1.0 if lit & (1 << r) else 0.0, e)
	_mat.set_shader_parameter("lamp_p", lp); _mat.set_shader_parameter("lamp_on", _lamp_on)
	_mat.set_shader_parameter("room_on", _room_on); _mat.set_shader_parameter("nlamp", n)
	return true
