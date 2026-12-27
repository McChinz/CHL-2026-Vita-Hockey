# The portrait studio: the real 3D player - the same model, kit, crest and look as on the ice - posed by the game
# (ChlGame.portrait: sk_draw3d.cpp sk3PortraitNat) and photographed once for a card or a panel, then kept. A card
# asks for one by its key (want()); the game poses him on its own thread a few a frame; here each pose is lit and
# shot in a small picture of its own. The game's 3D shares one camera with everything Godot draws (chl.gdshaderinc's
# globals), so on the frame a portrait is taken the main picture holds its last frame (it isn't drawn), and the
# camera's put back after.
extends Node
class_name GuiStudio

const NatSkater := preload("res://scripts/nat_skater.gd")
const Goalie := preload("res://scripts/goalie.gd")
const FT := 0.3048
const SKF := 356
const GKF := 324
const PW := 320
const PH := 400

static var me: GuiStudio
var game: Object
var main_vp: SubViewport           # (the game's 3D: held while a portrait's taken)
var look: Node                     # (broadcast.gd: its glow camera shares that world)
var cache := {}                    # key -> Texture2D
var _asked := {}
var _jobs := []                    # [key, world, crest] posed, waiting for their picture
var _shooting := ""
var _hold := 0                     # (frames the picture's camera stays set: the picture is drawn a frame after it's asked for)
var _cam := {}
var _keep := {}
var _vp: SubViewport
var _sk: Node3D
var _gk: Node3D

func _ready() -> void:
	me = self
	_vp = SubViewport.new(); _vp.size = Vector2i(PW, PH); _vp.transparent_bg = true; _vp.own_world_3d = true; _vp.msaa_3d = Viewport.MSAA_4X
	_vp.render_target_update_mode = SubViewport.UPDATE_DISABLED; add_child(_vp)
	var cam := Camera3D.new(); _vp.add_child(cam); cam.current = true   # (the models place themselves: chl_m)
	var holder := Node3D.new(); holder.transform = Transform3D(Basis(Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(1, 0, 0)) * (1.0 / FT), Vector3.ZERO); _vp.add_child(holder)
	_sk = NatSkater.new(); holder.add_child(_sk); _gk = Goalie.new(); holder.add_child(_gk); _sk.visible = false; _gk.visible = false

# a portrait for key (spec: the player - nm, j, s, k, g, r, num, tm; pose, turn): the picture if it's been taken,
# else null (and it's asked for)
func want(key: String, spec: Dictionary) -> Texture2D:
	if cache.has(key): return cache[key]
	if not _asked.has(key) and game:
		_asked[key] = true; game.portrait(key, JSON.stringify(spec))
	return null

# each frame, last (game.gd): the picture taken last frame kept, the game's camera put back; the poses done since
# collected; the next one shot
func frame() -> void:
	if _shooting != "" and _hold > 0:   # (still being drawn: its camera again)
		_hold -= 1; _set_cam(); return
	if _shooting != "":
		var img := _vp.get_texture().get_image()
		if img: img.generate_mipmaps(); cache[_shooting] = ImageTexture.create_from_image(img)
		_shooting = ""; _sk.visible = false; _gk.visible = false
		if main_vp: main_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		if look and _keep.has("glow"): look.glow_vp.render_target_update_mode = _keep.glow
		if _keep.has("vs"): RenderingServer.global_shader_parameter_set("chl_vs", _keep.vs)
		_vp.render_target_update_mode = SubViewport.UPDATE_DISABLED
	if game:
		var done: Dictionary = game.portraits()
		for k in done: var e: Dictionary = done[k]; _jobs.append([k, e.get("w", PackedFloat32Array()), e.get("crest", PackedByteArray())])
	if _jobs.is_empty(): return
	var job: Array = _jobs.pop_front(); _shoot(job[0], job[1], job[2])

func _shoot(key: String, a: PackedFloat32Array, crest: PackedByteArray) -> void:
	if a.size() < 25 or a[0] < 0.5: cache[key] = null; return
	var nsk := int(a[1]); var ngk := int(a[2]); var ar := 25 + nsk * SKF + ngk * GKF
	# his club's crest on his chest (the sweaters' shared pictures, his for a moment)
	var keep: Array = NatSkater.crests; var tex: Texture2D = null
	var sz := int(sqrt(crest.size() / 4.0) + 0.5)
	if sz >= 16 and crest.size() == sz * sz * 4:
		var im := Image.create_from_data(sz, sz, false, Image.FORMAT_RGBA8, crest); im.generate_mipmaps(); tex = ImageTexture.create_from_image(im)
	NatSkater.crests = [tex, tex]
	if nsk > 0: _sk.visible = true; _sk.apply(a, 25)
	elif ngk > 0: _gk.visible = true; _gk.apply_native(a, 25)
	for mi in _vp.find_children("*", "MeshInstance3D", true, false):   # (no reflection under him: there's no ice here)
		var m := (mi as MeshInstance3D).material_override
		if m: m.next_pass = null
	NatSkater.crests = keep
	# the camera: the way the game looked at him, back far enough that all of him fits, his middle in the middle
	var f := Vector3(a[19], a[20], a[21]).normalized(); var tgt := Vector3(0, 0, 3.3 if nsk > 0 else 3.2); var eye := tgt - f * 15.0
	var hv := (Vector3(-0.35, 0.45, 1).normalized() - f).normalized()
	_keep = {"vs": RenderingServer.global_shader_parameter_get("chl_vs")}
	_cam = {"m": _clip(eye, tgt, 790.0 if nsk > 0 else 660.0), "f": f, "h": hv, "e": eye}; _set_cam()
	if main_vp: main_vp.render_target_update_mode = SubViewport.UPDATE_DISABLED
	if look: _keep["glow"] = look.glow_vp.render_target_update_mode; look.glow_vp.render_target_update_mode = SubViewport.UPDATE_DISABLED
	_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS; _shooting = key; _hold = 1

func _set_cam() -> void:
	RenderingServer.global_shader_parameter_set("chl_m", _cam.m); RenderingServer.global_shader_parameter_set("chl_vs", Vector4(1, 1, 0, 0))
	RenderingServer.global_shader_parameter_set("chl_f", _cam.f); RenderingServer.global_shader_parameter_set("chl_half", _cam.h); RenderingServer.global_shader_parameter_set("chl_e", _cam.e)

# the game's own camera matrix (chl.gdshaderinc), for this picture's size: F its focal length in pixels
static func _clip(eye: Vector3, tgt: Vector3, F: float) -> Projection:
	var W := float(PW); var H := float(PH); var sx := W / 2; var sy := H * 0.5
	var f := (tgt - eye).normalized(); var r := Vector3(0, 0, 1).cross(f).normalized(); var u := f.cross(r)
	var n := 4.0; var fa := 500.0; var A := 2 * F / W; var B := 2 * sx / W - 1; var C := 2 * F / H; var D := 1 - 2 * sy / H
	var E := (fa + n) / (fa - n); var G := -2 * fa * n / (fa - n)
	var rows := [[A * r.x + B * f.x, A * r.y + B * f.y, A * r.z + B * f.z, -A * r.dot(eye) - B * f.dot(eye)],
		[C * u.x + D * f.x, C * u.y + D * f.y, C * u.z + D * f.z, -C * u.dot(eye) - D * f.dot(eye)],
		[E * f.x, E * f.y, E * f.z, -E * f.dot(eye) + G], [f.x, f.y, f.z, -f.dot(eye)]]
	return Projection(Vector4(rows[0][0], rows[1][0], rows[2][0], rows[3][0]), Vector4(rows[0][1], rows[1][1], rows[2][1], rows[3][1]),
		Vector4(rows[0][2], rows[1][2], rows[2][2], rows[3][2]), Vector4(rows[0][3], rows[1][3], rows[2][3], rows[3][3]))
