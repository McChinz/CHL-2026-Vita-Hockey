# A turning look at one piece for the home stores (pro_store.gd, pro_pick.gd): the apartment builds it just as it
# would stand in your place - the version, the colour you're looking at (apt_world.preview) - and this lights it in a
# little studio of its own and sways it gently round its front.
extends Control

const GLOW_BIT := 1 << 18

var vp: SubViewport
var cam: Camera3D
var pivot: Node3D
var piece: Node3D
var disc: MeshInstance3D
var front := Vector3(-1, 0, 0)
var _key := ""
var _r := 5.0
var _t := 0.0
var _fade := 0.0
var _tex: TextureRect

func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	vp = SubViewport.new(); vp.own_world_3d = true; vp.transparent_bg = true; vp.msaa_3d = Viewport.MSAA_4X
	vp.size = Vector2i(maxi(64, int(size.x * 1.25)), maxi(64, int(size.y * 1.25))); vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(vp)
	cam = Camera3D.new(); cam.fov = 30.0; cam.keep_aspect = Camera3D.KEEP_WIDTH; cam.near = 0.2; cam.far = 200.0; cam.cull_mask = 0xFFFFF & ~GLOW_BIT; vp.add_child(cam); cam.current = true
	var e := Environment.new(); e.background_mode = Environment.BG_CLEAR_COLOR
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR; e.ambient_light_color = Color(0.78, 0.82, 0.9); e.ambient_light_energy = 0.75
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC; e.tonemap_exposure = 1.1; cam.environment = e
	var key := DirectionalLight3D.new(); key.light_color = Color(1.0, 0.93, 0.84); key.light_energy = 1.5; key.shadow_enabled = true
	key.directional_shadow_mode = DirectionalLight3D.SHADOW_ORTHOGONAL; key.directional_shadow_max_distance = 60.0; key.shadow_normal_bias = 1.2
	vp.add_child(key); key.basis = Basis.looking_at(Vector3(-0.5, -0.8, -0.35).normalized(), Vector3.UP); key.set_meta("key", true)
	var fill := DirectionalLight3D.new(); fill.light_color = Color(0.7, 0.8, 1.0); fill.light_energy = 0.45
	vp.add_child(fill); fill.basis = Basis.looking_at(Vector3(0.6, -0.3, 0.7).normalized(), Vector3.UP)
	pivot = Node3D.new(); vp.add_child(pivot)
	_tex = TextureRect.new(); _tex.texture = vp.get_texture(); _tex.expand_mode = TextureRect.EXPAND_IGNORE_SIZE; _tex.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_tex.size = size; _tex.mouse_filter = Control.MOUSE_FILTER_IGNORE; _tex.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR; add_child(_tex)
	_tex.modulate.a = 0.0

# put up a piece (root: built by apt_world.preview; front: which way it faces, the game's x and y)
func show_piece(key: String, root: Node3D, front_xy: Vector2) -> void:
	if key == _key:
		if root: root.queue_free()
		return
	_key = key
	if piece: piece.queue_free(); piece = null
	if disc: disc.queue_free(); disc = null
	if root == null: _tex.modulate.a = 0.0; return
	var box := AABB(); var any := false
	for mi in root.find_children("*", "MeshInstance3D", true, false):
		var m := mi as MeshInstance3D
		if m.mesh == null or (m.layers & GLOW_BIT): continue
		var b := m.transform * m.mesh.get_aabb()
		var p := m.get_parent()
		while p != null and p != root: b = (p as Node3D).transform * b; p = p.get_parent()
		box = b if not any else box.merge(b); any = true
	if not any: root.queue_free(); _tex.modulate.a = 0.0; return
	var c := box.get_center(); _r = maxf(0.6, box.size.length() * 0.5)
	pivot.add_child(root); root.position = -c; piece = root
	front = Vector3(front_xy.x, 0, -front_xy.y).normalized()
	# a dark round plinth under it, to stand on (and take its shadow)
	var dm := CylinderMesh.new(); dm.top_radius = _r * 1.05; dm.bottom_radius = _r * 1.1; dm.height = 0.08; dm.radial_segments = 48
	var mat := StandardMaterial3D.new(); mat.albedo_color = Color("#1b2333"); mat.roughness = 0.6
	dm.material = mat; disc = MeshInstance3D.new(); disc.mesh = dm; pivot.add_child(disc); disc.position = Vector3(0, box.position.y - c.y - 0.04, 0)
	_t = 0.0; _fade = 0.0; _frame()

func _frame() -> void:
	var sway := sin(_t * 0.55) * 0.55
	pivot.basis = Basis(Vector3.UP, sway)
	var dist := _r / tan(deg_to_rad(cam.fov * 0.5)) * 1.12
	var dir := (front + Vector3(0, 0.42, 0)).normalized() + front.cross(Vector3.UP).normalized() * -0.35
	cam.position = dir.normalized() * dist; cam.look_at(Vector3.ZERO, Vector3.UP)

func _process(dt: float) -> void:
	if piece == null: return
	_t += dt; _fade = minf(1.0, _fade + dt * 4.0); _tex.modulate.a = _fade
	_frame()
