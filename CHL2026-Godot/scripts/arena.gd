# The arena, built when the game starts: the ice (the painted sheet and its skate marks), the boards with their
# yellow kick plate and top rail, the glass on its stanchions, the two nets, the stands full of people, the roof and
# the scoreboard over centre ice, and the light. The rink is the C++ game's (game.h's Rink: 200 x 85 ft, 28 ft
# corners, goal lines 11 ft from the ends); its space is the game's (feet, x along the rink, y across, z up), turned
# into Godot's (metres, Y up) by Skater.gv.
extends Node3D

const L := 200.0
const WD := 85.0
const CR := 28.0
const CY := 42.5
const GL := 11.0
const BH := 3.6        # the boards' height
const GH := 5.5        # the glass above them
const FT := 0.3048

static func gv(x: float, y: float, z: float) -> Vector3: return Vector3(y, z, x) * FT

# the rink's outline, round the corners (n points a corner), counter-clockwise seen from above
static func outline(n: int = 14, inset: float = 0.0) -> PackedVector2Array:
	var pts := PackedVector2Array(); var r := CR - inset
	var cs := [[L - CR, CR, -PI / 2], [L - CR, WD - CR, 0.0], [CR, WD - CR, PI / 2], [CR, CR, PI]]
	for c in cs:
		for i in n + 1:
			var a: float = c[2] + PI / 2 * i / n
			pts.append(Vector2(c[0] + cos(a) * r, c[1] + sin(a) * r))
	return pts

func _ready() -> void:
	_ice(); _boards(); _glass(); _net(0); _net(1)
	_stands(); _roof(); _light()

func _mat(c: Color, rough := 0.6, spec := 0.4) -> StandardMaterial3D:
	var m := StandardMaterial3D.new(); m.albedo_color = c; m.roughness = rough; m.metallic_specular = spec; m.cull_mode = BaseMaterial3D.CULL_DISABLED; return m

func _mesh(st: SurfaceTool, m: Material, shadows := true) -> MeshInstance3D:
	st.generate_normals(); var mi := MeshInstance3D.new(); mi.mesh = st.commit(); mi.material_override = m
	if not shadows: mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mi); return mi

func _ice() -> void:
	var o := outline(16); var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var uv := func(p: Vector2) -> Vector2: return Vector2(p.x / L, (WD - p.y) / WD)
	var c := Vector2(L / 2, CY)
	for i in o.size():
		var a := o[i]; var b := o[(i + 1) % o.size()]
		for p in [c, b, a]:
			st.set_normal(Vector3.UP); st.set_uv(uv.call(p)); st.add_vertex(gv(p.x, p.y, 0))
	var mi := MeshInstance3D.new(); mi.mesh = st.commit()
	var sm := ShaderMaterial.new(); sm.shader = load("res://shaders/ice.gdshader")
	sm.set_shader_parameter("sheet", load("res://assets/textures/ice.png")); sm.set_shader_parameter("cuts", load("res://assets/textures/ice_cuts.png"))
	mi.material_override = sm; mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; add_child(mi)

# a band round the rink (the outline pushed out by `out`), from z0 to z1
func _band(o: PackedVector2Array, out: float, z0: float, z1: float, m: Material, shadows := true) -> MeshInstance3D:
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES); var c := Vector2(L / 2, CY)
	for i in o.size():
		var a := o[i]; var b := o[(i + 1) % o.size()]
		var na := a + (a - c).normalized() * out; var nb := b + (b - c).normalized() * out
		for q in [[na, z0], [nb, z0], [nb, z1], [na, z0], [nb, z1], [na, z1]]: st.add_vertex(gv(q[0].x, q[0].y, q[1]))
	return _mesh(st, m, shadows)

func _boards() -> void:
	var o := outline(16)
	_band(o, 0.0, 0.0, 0.85, _mat(Color(0.95, 0.78, 0.12), 0.55))            # the kick plate
	_band(o, 0.0, 0.85, BH - 0.25, _mat(Color(0.93, 0.94, 0.95), 0.45, 0.5))  # the boards
	_band(o, 0.0, BH - 0.25, BH, _mat(Color(0.08, 0.2, 0.55), 0.4))           # the top rail
	# the cap on top of the boards (the ledge the glass stands in)
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES); var c := Vector2(L / 2, CY)
	for i in o.size():
		var a := o[i]; var b := o[(i + 1) % o.size()]; var na := a + (a - c).normalized() * 0.9; var nb := b + (b - c).normalized() * 0.9
		for p in [a, nb, b, a, na, nb]: st.add_vertex(gv(p.x, p.y, BH))
	_mesh(st, _mat(Color(0.1, 0.12, 0.16), 0.5))

func _glass() -> void:
	var o := outline(16)
	var gm := StandardMaterial3D.new(); gm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA; gm.albedo_color = Color(0.82, 0.9, 1.0, 0.1)
	gm.roughness = 0.04; gm.metallic_specular = 1.0; gm.cull_mode = BaseMaterial3D.CULL_DISABLED
	_band(o, 0.35, BH, BH + GH, gm, false)
	var edge := StandardMaterial3D.new(); edge.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA; edge.albedo_color = Color(0.9, 0.95, 1.0, 0.45); edge.cull_mode = BaseMaterial3D.CULL_DISABLED
	_band(o, 0.35, BH + GH - 0.12, BH + GH, edge, false)
	# the stanchions: about every 8 ft round the rink
	var per := 0.0
	for i in o.size(): per += o[i].distance_to(o[(i + 1) % o.size()])
	var ns := int(per / 8.0); var step := per / ns; var acc := 0.0; var nxt := step * 0.5; var c := Vector2(L / 2, CY)
	var sm := _mat(Color(0.88, 0.9, 0.93), 0.35, 0.6); var box := BoxMesh.new(); box.size = Vector3(0.22, GH, 0.22) * FT
	var mm := MultiMesh.new(); mm.transform_format = MultiMesh.TRANSFORM_3D; mm.mesh = box; mm.instance_count = ns; var k := 0
	for i in o.size():
		var a := o[i]; var b := o[(i + 1) % o.size()]; var sl := a.distance_to(b)
		while nxt <= acc + sl and k < ns:
			var p := a + (b - a) * ((nxt - acc) / sl); p += (p - c).normalized() * 0.35
			var d := (b - a).normalized(); var yaw := atan2(d.x, d.y)
			mm.set_instance_transform(k, Transform3D(Basis(Vector3.UP, yaw), gv(p.x, p.y, BH + GH / 2))); k += 1; nxt += step
		acc += sl
	var mmi := MultiMeshInstance3D.new(); mmi.multimesh = mm; mmi.material_override = sm; add_child(mmi)

func _net(e: int) -> void:
	var gx := L - GL if e else GL; var d := -1.0 if e else 1.0   # (d: out of the net, toward centre ice)
	var post := 4.1; var hgt := 5.3; var dep := 3.6
	var red := _mat(Color(0.82, 0.08, 0.1), 0.3, 0.6); var white := _mat(Color(0.95, 0.95, 0.96), 0.5)
	var root := Node3D.new(); add_child(root)
	var tube := func(a: Vector3, b: Vector3, r: float, m: Material) -> void:
		var mi := MeshInstance3D.new(); var cy := CylinderMesh.new(); cy.top_radius = r * FT; cy.bottom_radius = r * FT; cy.height = a.distance_to(b) * FT; cy.radial_segments = 10
		mi.mesh = cy; mi.material_override = m; root.add_child(mi)
		var A := gv(a.x, a.y, a.z); var B := gv(b.x, b.y, b.z); var up := (B - A).normalized()
		var side := up.cross(Vector3(0.3, 0.1, 1).normalized()).normalized(); var fw := side.cross(up)
		mi.transform = Transform3D(Basis(side, up, fw), (A + B) / 2)
	for sy in [-1.0, 1.0]: tube.call(Vector3(gx, CY + sy * post, 0), Vector3(gx, CY + sy * post, hgt), 0.16, red)
	tube.call(Vector3(gx, CY - post, hgt), Vector3(gx, CY + post, hgt), 0.16, red)
	# the base frame behind, in a curve, and the netting over it
	var back := []
	for i in 9:
		var a := -PI / 2 + PI * i / 8.0; back.append(Vector2(gx - d * (dep * 0.55 + dep * 0.45 * cos(a)), CY + sin(a) * post))
	for i in 8: tube.call(Vector3(back[i].x, back[i].y, 0.1), Vector3(back[i + 1].x, back[i + 1].y, 0.1), 0.1, white)
	var nm := StandardMaterial3D.new(); nm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA; nm.albedo_texture = _net_tex(); nm.uv1_scale = Vector3(6, 3, 1)
	nm.cull_mode = BaseMaterial3D.CULL_DISABLED; nm.roughness = 0.9; nm.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 8:   # the back and sides: from the base curve up to the crossbar's line, leaning in
		var a: Vector2 = back[i]; var b: Vector2 = back[i + 1]
		var at := Vector2(gx - d * 0.6, a.y); var bt := Vector2(gx - d * 0.6, b.y)
		var q := [[a, 0.1, i / 8.0, 0.0], [b, 0.1, (i + 1) / 8.0, 0.0], [bt, hgt, (i + 1) / 8.0, 1.0], [a, 0.1, i / 8.0, 0.0], [bt, hgt, (i + 1) / 8.0, 1.0], [at, hgt, i / 8.0, 1.0]]
		for v in q: st.set_uv(Vector2(v[2], v[3])); st.add_vertex(gv(v[0].x, v[0].y, v[1]))
	var top := [Vector2(gx, CY - post), Vector2(gx, CY + post), Vector2(gx - d * 0.6, CY + post), Vector2(gx - d * 0.6, CY - post)]
	for v in [[top[0], 0, 0], [top[1], 1, 0], [top[2], 1, 1], [top[0], 0, 0], [top[2], 1, 1], [top[3], 0, 1]]: st.set_uv(Vector2(v[1], v[2])); st.add_vertex(gv(v[0].x, v[0].y, hgt))
	var mi := MeshInstance3D.new(); mi.mesh = st.commit(); mi.material_override = nm; root.add_child(mi)

static func _net_tex() -> ImageTexture:
	var img := Image.create(64, 64, true, Image.FORMAT_RGBA8); img.fill(Color(1, 1, 1, 0))
	for i in 64:
		for w in 3:
			img.set_pixel(i, w, Color(0.96, 0.96, 0.97, 0.85)); img.set_pixel(w, i, Color(0.96, 0.96, 0.97, 0.85))
	img.generate_mipmaps(); return ImageTexture.create_from_image(img)

# the crowd: rows of people in seats, mostly in the home club's colours (made once, tiled round the bowl)
static func crowd_tex(home: Array, away: Array) -> ImageTexture:
	var W := 1024; var H := 512; var rows := 16; var rh := H / rows
	var img := Image.create(W, H, true, Image.FORMAT_RGB8); img.fill(Color(0.1, 0.11, 0.14))
	var rng := RandomNumberGenerator.new(); rng.seed = 26
	var hc := Color8(int(home[0]), int(home[1]), int(home[2])); var ac := Color8(int(away[0]), int(away[1]), int(away[2]))
	var shirts := [hc, hc, Color(0.92, 0.93, 0.95), ac, Color(0.15, 0.16, 0.2), Color(0.45, 0.47, 0.52), Color(0.6, 0.15, 0.12), Color(0.2, 0.3, 0.5)]
	var skins := [Color(0.93, 0.76, 0.63), Color(0.8, 0.6, 0.45), Color(0.55, 0.38, 0.27), Color(0.98, 0.84, 0.72), Color(0.36, 0.25, 0.18)]
	for r in rows:
		var y0 := r * rh
		img.fill_rect(Rect2i(0, y0 + rh - 5, W, 5), Color(0.16, 0.18, 0.24))   # the seat backs
		var x := rng.randi_range(0, 6)
		while x < W - 12:
			if rng.randf() < 0.9:
				var sw := rng.randi_range(14, 20); var sh: Color = shirts[rng.randi() % shirts.size()] * rng.randf_range(0.75, 1.05)
				var hy := y0 + rng.randi_range(2, 6); var hs := rng.randi_range(8, 10)
				img.fill_rect(Rect2i(x, hy + hs + 1, sw, rh - (hy - y0) - hs - 4), sh)                 # body
				var hx := x + (sw - hs) / 2 + rng.randi_range(-1, 1)
				img.fill_rect(Rect2i(hx, hy, hs, hs + 1), skins[rng.randi() % skins.size()])           # head
				if rng.randf() < 0.35: img.fill_rect(Rect2i(hx - 1, hy - 1, hs + 2, 4), Color(0.08, 0.07, 0.07) if rng.randf() < 0.6 else sh)   # hair / a cap
				if rng.randf() < 0.08: img.fill_rect(Rect2i(x + sw - 4, hy - 8, 4, 12), sh)              # an arm up
				x += sw + rng.randi_range(2, 5)
			else: x += rng.randi_range(18, 26)
	img.generate_mipmaps(); return ImageTexture.create_from_image(img)

var crowd_mat: ShaderMaterial
func _stands() -> void:
	var kits: Dictionary = get_parent().get("kits_json")
	var home: Array = kits["VAN"]["home"]["jersey"]; var away: Array = kits["CGY"]["home"]["jersey"]
	crowd_mat = ShaderMaterial.new(); crowd_mat.shader = load("res://shaders/crowd.gdshader"); crowd_mat.set_shader_parameter("people", crowd_tex(home, away))
	var o := outline(10); var c := Vector2(L / 2, CY); var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var per := 0.0
	for i in o.size(): per += o[i].distance_to(o[(i + 1) % o.size()])
	var u := 0.0
	# three tiers: the lower bowl right behind the glass, a club level, the upper deck
	for tier in [[4.0, 40.0, 6.0, 24.0, 2.0], [46.0, 70.0, 30.0, 46.0, 1.0], [74.0, 110.0, 52.0, 82.0, 1.0]]:
		u = 0.0
		for i in o.size():
			var a := o[i]; var b := o[(i + 1) % o.size()]; var sl := a.distance_to(b)
			var da := (a - c).normalized(); var db := (b - c).normalized()
			var p := [a + da * tier[0], b + db * tier[0], b + db * tier[1], a + da * tier[1]]
			var u0: float = u / 34.0 * tier[4]; var u1: float = (u + sl) / 34.0 * tier[4]
			var q := [[p[0], tier[2], u0, 1.0], [p[1], tier[2], u1, 1.0], [p[2], tier[3], u1, 0.0], [p[0], tier[2], u0, 1.0], [p[2], tier[3], u1, 0.0], [p[3], tier[3], u0, 0.0]]
			for v in q:
				st.set_uv(Vector2(v[2], v[3] * 2.0)); st.set_uv2(Vector2(0, (v[1] - 6.0) / 90.0)); st.add_vertex(gv(v[0].x, v[0].y, v[1]))
			u += sl
	var mi := _mesh(st, crowd_mat, false)
	# the walls between the tiers and the fronts of the decks: dark, with a band of light
	_band(o, 40.0, 24.0, 30.0, _mat(Color(0.12, 0.13, 0.18), 0.7), false)
	_band(o, 70.0, 46.0, 52.0, _mat(Color(0.1, 0.11, 0.15), 0.7), false)
	var lit := _mat(Color(0.9, 0.92, 1.0)); lit.emission_enabled = true; lit.emission = Color(0.55, 0.7, 1.0); lit.emission_energy_multiplier = 1.4
	_band(o, 40.2, 28.6, 29.4, lit, false)

func _roof() -> void:
	# the roof's dark and the scoreboard over centre ice
	var dark := _mat(Color(0.05, 0.055, 0.07), 0.9)
	var st := SurfaceTool.new(); st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for p in [Vector2(-120, -120), Vector2(L + 120, -120), Vector2(L + 120, WD + 120), Vector2(-120, -120), Vector2(L + 120, WD + 120), Vector2(-120, WD + 120)]: st.add_vertex(gv(p.x, p.y, 95.0))
	_mesh(st, dark, false)
	var sb := Node3D.new(); add_child(sb); sb.position = gv(L / 2, CY, 52)
	var body := MeshInstance3D.new(); var bm := BoxMesh.new(); bm.size = Vector3(30, 16, 22) * FT; body.mesh = bm; body.material_override = _mat(Color(0.06, 0.07, 0.09), 0.5); sb.add_child(body)
	body.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var scr := StandardMaterial3D.new(); scr.albedo_color = Color(0.02, 0.03, 0.06); scr.emission_enabled = true; scr.emission = Color(0.25, 0.45, 0.95); scr.emission_energy_multiplier = 1.2
	for f in [Vector3(0, 0, 1), Vector3(0, 0, -1), Vector3(1, 0, 0), Vector3(-1, 0, 0)]:
		var s := MeshInstance3D.new(); var q := QuadMesh.new(); var wide: bool = f.z != 0
		q.size = Vector2((27 if wide else 19) * FT, 11 * FT); s.mesh = q; s.material_override = scr; sb.add_child(s); s.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		s.position = f * Vector3(15.05, 0, 11.05) * FT; s.rotation.y = atan2(f.x, f.z)
	var ring := MeshInstance3D.new(); var rm := BoxMesh.new(); rm.size = Vector3(32, 1.4, 24) * FT; ring.mesh = rm
	var rl := _mat(Color(1, 1, 1)); rl.emission_enabled = true; rl.emission = Color(0.9, 0.2, 0.25); rl.emission_energy_multiplier = 1.5; ring.material_override = rl; sb.add_child(ring); ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF; ring.position.y = -8.5 * FT

func _light() -> void:
	var sun := DirectionalLight3D.new(); add_child(sun)
	sun.rotation_degrees = Vector3(-62, 28, 0); sun.light_energy = 1.25; sun.light_color = Color(1.0, 0.98, 0.95)
	sun.shadow_enabled = true; sun.shadow_blur = 1.6; sun.directional_shadow_max_distance = 70.0; sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun.light_angular_distance = 2.0
	var fill := DirectionalLight3D.new(); add_child(fill)   # (the light off the boards and the far side: no shadows)
	fill.rotation_degrees = Vector3(-35, -150, 0); fill.light_energy = 0.35; fill.light_color = Color(0.85, 0.9, 1.0)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR; env.background_color = Color(0.03, 0.035, 0.05)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR; env.ambient_light_color = Color(0.72, 0.78, 0.9); env.ambient_light_energy = 0.55
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC; env.tonemap_exposure = 1.05; env.tonemap_white = 5.0
	env.glow_enabled = true; env.glow_intensity = 0.35; env.glow_bloom = 0.04; env.glow_hdr_threshold = 1.05
	env.fog_enabled = true; env.fog_light_color = Color(0.45, 0.5, 0.6); env.fog_density = 0.003; env.fog_sky_affect = 0.0
	env.adjustment_enabled = true; env.adjustment_contrast = 1.06; env.adjustment_saturation = 1.08
	var we := WorldEnvironment.new(); we.environment = env; add_child(we)
