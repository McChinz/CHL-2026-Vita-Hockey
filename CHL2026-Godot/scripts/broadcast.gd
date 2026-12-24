# The broadcast look over the game's 3D (game.gd; in a game only): the frame goes on screen through post_tv.gdshader -
# glow round the LED boards, depth of field, the TV's grade - fed by small pictures made each frame (post_blur.gdshader):
# the frame blurred at a quarter and an eighth of the screen (the depth of field, the crispness), and the boards' light
# (a camera of its own: glow_vp) blurred the same two ways. Each is a SubViewport after the frame's own in the tree, so
# it's drawn from this frame's picture, not the last one's.
# The depth of field needs to know how far each point is: dof.gdshader's veils write it into the frame's alpha. What
# the camera's on is the player (or goalie, or the puck) nearest the middle of the picture: on a close-up - a goal's
# celebration, a replay up close - everything well behind him goes soft; on the wide broadcast shot only the far
# stands, a touch.
extends Node

const BLUR := preload("res://shaders/post_blur.gdshader")
const TV := preload("res://shaders/post_tv.gdshader")
const DOF := preload("res://shaders/dof.gdshader")

var sv: SubViewport           # the 3D (game.gd)
var view: TextureRect         # and where it goes on screen
var mat: ShaderMaterial
var vps := []                 # dof1, dof2, glow1, glow2
var glow_vp: SubViewport      # the LED boards' light, the players black in front of it (a quarter the size)
var veils: MeshInstance3D
var veil_mat: ShaderMaterial
var on := false
var _focus := -1.0
var _k := 0.0

func setup(sv_: SubViewport, view_: TextureRect, parent: Node) -> void:
	sv = sv_; view = view_
	mat = ShaderMaterial.new(); mat.shader = TV; view.material = mat
	# what glows: the same world through a camera that sees only the LED boards (their light) and the players in front of
	# them (black) - layer 3; a 1-degree lens tells their shaders it's this one (the game's camera places everything)
	glow_vp = SubViewport.new(); glow_vp.world_3d = sv.find_world_3d(); glow_vp.transparent_bg = false; glow_vp.msaa_3d = Viewport.MSAA_DISABLED
	glow_vp.render_target_update_mode = SubViewport.UPDATE_DISABLED; sv.add_child(glow_vp)   # (inside the frame's: drawn before it)
	var gc := Camera3D.new(); gc.fov = 1.0; gc.cull_mask = 4; var env := Environment.new(); env.background_mode = Environment.BG_COLOR; env.background_color = Color.BLACK
	gc.environment = env; glow_vp.add_child(gc); gc.current = true; glow_vp.set_meta("div", 4)
	# the four small pictures: [source (-1 the frame, -2 the glow camera's), divisor, bright pass]
	var src: Texture2D = sv.get_texture()
	for d in [[-1, 4, 0.0], [0, 8, 0.0], [-2, 4, 0.0], [2, 8, 0.0]]:
		var v := SubViewport.new(); v.transparent_bg = false; v.disable_3d = true; v.render_target_update_mode = SubViewport.UPDATE_DISABLED
		var r := TextureRect.new(); r.texture = src if d[0] == -1 else (glow_vp.get_texture() if d[0] == -2 else (vps[d[0]] as SubViewport).get_texture())
		r.expand_mode = TextureRect.EXPAND_IGNORE_SIZE; r.stretch_mode = TextureRect.STRETCH_SCALE; r.texture_filter = CanvasItem.TEXTURE_FILTER_LINEAR
		var m := ShaderMaterial.new(); m.shader = BLUR; m.set_shader_parameter("bright", d[2]); m.set_shader_parameter("spread", 1.5); r.material = m
		v.add_child(r); parent.add_child(v); v.set_meta("div", d[1]); vps.append(v)
	mat.set_shader_parameter("dof1", vps[0].get_texture()); mat.set_shader_parameter("dof2", vps[1].get_texture())
	mat.set_shader_parameter("glow1", vps[2].get_texture()); mat.set_shader_parameter("glow2", vps[3].get_texture())
	# the depth of field's veils: six screen-wide quads (UV.x: which), in the 3D world
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for k in 6:
		for p in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, -1), Vector2(1, 1), Vector2(-1, 1)]:
			st.set_uv(Vector2(k, 0)); st.add_vertex(Vector3(p.x, p.y, 0))
	veils = MeshInstance3D.new(); veils.mesh = st.commit(); veils.layers = 1
	veils.custom_aabb = AABB(Vector3(-5e3, -5e3, -5e3), Vector3(1e4, 1e4, 1e4))
	veil_mat = ShaderMaterial.new(); veil_mat.shader = DOF; veil_mat.render_priority = 120; veils.material_override = veil_mat
	sv.add_child(veils)
	resize(sv.size)

func resize(sz: Vector2i) -> void:
	glow_vp.size = Vector2i(maxi(8, sz.x / 4), maxi(8, sz.y / 4))
	for v in vps:
		var dv: int = v.get_meta("div"); var s := Vector2i(maxi(8, sz.x / dv), maxi(8, sz.y / dv)); (v as SubViewport).size = s
		((v as SubViewport).get_child(0) as TextureRect).size = Vector2(s)

# each frame: in a game or not; the camera (its eye and the way it looks, the game's feet); what it's on (feet ahead
# of it along its view; < 0 nothing)
func frame(in_game: bool, focus: float, dt: float, soft := 0.0) -> void:
	mat.set_shader_parameter("soft", soft)
	if in_game != on:
		on = in_game; mat.set_shader_parameter("on", 1.0 if on else 0.0)
		for v in vps + [glow_vp]: (v as SubViewport).render_target_update_mode = SubViewport.UPDATE_ALWAYS if on else SubViewport.UPDATE_DISABLED
	if not on:
		veil_mat.set_shader_parameter("on", 0.0); return
	# (the focus eases to a new subject, the strength with it: close-ups strong, the wide shot only a touch)
	var e := 1.0 - exp(-dt * 5.0)
	if focus > 0.0:
		_focus = focus if _focus < 0.0 or absf(focus - _focus) > _focus * 0.8 else lerpf(_focus, focus, e)
	var k := 0.0 if _focus < 0.0 or focus < 0.0 else maxf(0.85 * smoothstep(42.0, 16.0, _focus), 0.22)
	_k = lerpf(_k, k, e)
	veil_mat.set_shader_parameter("on", 1.0 if _k > 0.01 else 0.0); veil_mat.set_shader_parameter("focus", maxf(_focus, 3.0))
	mat.set_shader_parameter("dof", _k)
