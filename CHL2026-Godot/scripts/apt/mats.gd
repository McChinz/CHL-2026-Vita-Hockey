# The apartment's materials (mk.gd's buckets go to these by name), made the first time each is wanted: what it's
# made of (assets/apt: tools/apt_textures.py), how big its pattern is, how rough and shiny; the colour comes with
# each vertex. Lit ones (apt.gdshader), light-giving ones (apt_emit: bulbs fade with their switch), glass, the
# marks on the walls (apt_decal), and the glow camera's copies of whatever gives off light (broadcast.gd).
extends RefCounted

const SH := preload("res://shaders/apt.gdshader")
const SH_EMIT := preload("res://shaders/apt_emit.gdshader")
const SH_GLASS := preload("res://shaders/apt_glass.gdshader")
const SH_DECAL := preload("res://shaders/apt_decal.gdshader")
const SH_HL := preload("res://shaders/apt_hl.gdshader")
const SH_SHAFT := preload("res://shaders/apt_shaft.gdshader")
const D := "res://assets/apt/"

# lit: [texture ("" none), feet a repeat, rough x, rough +, metallic, specular, bump, ao mode (apt.gdshader), texture shading]
const LIT := {
	"wall": ["plaster", 4.0, 1.0, 0.0, 0.0, 0.3, 0.3, 2, 0.8],
	"wtile": ["tile", 2.0, 1.0, 0.0, 0.0, 0.55, 1.0, 2, 1.0],
	"splash": ["tile", 1.0, 1.0, 0.0, 0.0, 0.6, 1.0, 2, 1.0],
	"ceil": ["ceiling", 4.0, 1.0, 0.0, 0.0, 0.2, 0.35, 3, 0.6],
	"carpet": ["carpet", 3.0, 1.0, 0.0, 0.0, 0.2, 1.3, 1, 1.0],
	"lino": ["lino", 4.0, 1.0, 0.0, 0.0, 0.5, 1.0, 1, 1.0],
	"vinyl": ["vinyl", 8.0, 1.0, 0.0, 0.0, 0.5, 1.0, 1, 1.0],
	"oak": ["oak", 8.0, 1.0, 0.0, 0.0, 0.5, 1.0, 1, 1.0],
	"marble": ["marble", 4.0, 1.0, 0.0, 0.0, 0.6, 0.8, 1, 1.0],
	"btile": ["tile", 3.0, 1.0, 0.0, 0.0, 0.55, 1.0, 1, 1.0],
	"trim": ["", 1.0, 0.0, 0.42, 0.0, 0.45, 0.0, 2, 1.0],
	"wood": ["wood", 2.0, 1.0, 0.0, 0.0, 0.5, 1.0, 0, 1.0],
	"wood_l": ["wood", 2.0, 0.4, 0.0, 0.0, 0.6, 0.5, 0, 1.0],
	"fabric": ["fabric", 1.0, 1.0, 0.0, 0.0, 0.2, 1.0, 0, 1.0],
	"boucle": ["fabric", 0.45, 1.0, 0.0, 0.0, 0.15, 1.8, 0, 0.8],
	"corduroy": ["corduroy", 0.8, 1.0, 0.0, 0.0, 0.25, 1.0, 0, 1.0],
	"leather": ["leather", 0.8, 1.0, 0.0, 0.0, 0.55, 0.8, 0, 1.0],
	"metal": ["metal", 1.0, 1.0, 0.0, 0.55, 0.5, 0.5, 0, 1.0],
	"chrome": ["", 1.0, 0.0, 0.12, 0.7, 0.6, 0.0, 0, 1.0],
	"brass": ["metal", 1.5, 0.6, 0.0, 0.65, 0.5, 0.3, 0, 1.0],
	"plastic": ["", 1.0, 0.0, 0.42, 0.0, 0.5, 0.0, 0, 1.0],
	"gloss": ["", 1.0, 0.0, 0.1, 0.0, 0.65, 0.0, 0, 1.0],
	"matte": ["", 1.0, 0.0, 0.88, 0.0, 0.3, 0.0, 0, 1.0],
	"rubber": ["", 1.0, 0.0, 0.95, 0.0, 0.2, 0.0, 0, 1.0],
	"stone": ["stone", 2.0, 1.0, 0.0, 0.0, 0.6, 0.6, 0, 1.0],
	"felt": ["felt", 2.0, 1.0, 0.0, 0.0, 0.1, 0.8, 0, 1.0],
	"butcher": ["butcher", 2.0, 1.0, 0.0, 0.0, 0.45, 0.8, 0, 1.0],
	"paper": ["", 1.0, 0.0, 0.85, 0.0, 0.2, 0.0, 0, 1.0],
	"card": ["carpet", 2.0, 0.0, 0.9, 0.0, 0.2, 0.25, 0, 0.3],
	"bag": ["leather", 0.5, 0.0, 0.22, 0.0, 0.75, 1.6, 0, 0.15],
	"books": ["books", 1.0, 0.0, 0.7, 0.0, 0.3, 0.0, 0, 1.0],
	"cloth": ["fabric", 0.7, 1.0, 0.0, 0.0, 0.15, 0.8, 0, 0.6],
	"leaf": ["", 1.0, 0.0, 0.45, 0.0, 0.45, 0.0, 0, 1.0],
	"canvas": ["fabric", 0.35, 0.0, 0.85, 0.0, 0.2, 0.6, 0, 0.25],
}
# light-giving: [texture, mode (apt_emit), brightness, switched off, the glow camera's brightness (0: none)]
const EMIT := {
	"emit": ["", 0, 1.0, 1.0, 0.9],
	"screen": ["broadcast", 1, 1.0, 1.0, 0.3],
	"crt": ["broadcast", 2, 0.95, 1.0, 0.25],
	"sky": ["skyline", 3, 1.0, 1.0, 0.1],
	"mirror": ["", 0, 1.0, 1.0, 0.0],
}
const GLASS := {   # [tint (sRGB + alpha), edge, roughness, frost]
	"glass": [Color(0.8, 0.9, 0.95, 0.06), 0.45, 0.03, 0.0],
	"frost": [Color(0.92, 0.96, 0.98, 0.45), 0.2, 0.3, 0.12],
	"smoke": [Color(0.18, 0.24, 0.26, 0.55), 0.3, 0.05, 0.0],
	"bottle": [Color(1, 1, 1, 0.62), 0.25, 0.05, 0.0],
}
const DECAL := ["d_hole", "d_crack", "d_stain", "d_scuff", "d_shadow", "crest"]

var _m := {}
var _g := {}
var _black: Material
var _hl: ShaderMaterial
var _hl2: ShaderMaterial
var ao_w: Texture2D
var ao_f: Texture2D
var ao_size := Vector2(34, 26)
var ceil_z := 9.0
var crest_tex: Texture2D
var _on := PackedFloat32Array([1, 1, 1, 1, 1, 1])

func _tex(n: String) -> Texture2D: return load(D + n + ".png") if n != "" else null

func no_shadow(m: String) -> bool:
	return EMIT.has(m) or GLASS.has(m) or m in DECAL or m.begins_with("bulb") or m == "shaft"

func mat(m: String) -> Material:
	var r: Material = _m.get(m)
	if r != null: return r
	var s := ShaderMaterial.new()
	if LIT.has(m):
		var d: Array = LIT[m]; s.shader = SH
		if d[0] != "": s.set_shader_parameter("tex", _tex(d[0])); s.set_shader_parameter("ntex", _tex(d[0] + "_n") if d[0] not in ["books"] else null)
		s.set_shader_parameter("uv_k", 1.0 / float(d[1])); s.set_shader_parameter("rough_k", d[2]); s.set_shader_parameter("rough_add", d[3])
		s.set_shader_parameter("metal", d[4]); s.set_shader_parameter("spec", d[5]); s.set_shader_parameter("nk", d[6]); s.set_shader_parameter("ao_mode", d[7])
		s.set_shader_parameter("tex_mix", d[8])
		if int(d[7]) > 0: _ao_on(s)
	elif EMIT.has(m) or m.begins_with("bulb"):
		var d: Array = EMIT.get(m, ["", 0, 1.6, 0.22, 2.0]); s.shader = SH_EMIT
		if d[0] != "": s.set_shader_parameter("tex", _tex(d[0]))
		s.set_shader_parameter("mode", d[1]); s.set_shader_parameter("k", d[2]); s.set_shader_parameter("off_k", d[3])
		if m.begins_with("bulb"): s.set_shader_parameter("on", _on[int(m.substr(4))]); s.set_shader_parameter("off_col", Color(0.55, 0.54, 0.5))
	elif GLASS.has(m):
		var d: Array = GLASS[m]; s.shader = SH_GLASS
		s.set_shader_parameter("tint", d[0]); s.set_shader_parameter("edge", d[1]); s.set_shader_parameter("rough", d[2]); s.set_shader_parameter("frost", d[3])
	elif m == "shaft": s.shader = SH_SHAFT
	elif m in DECAL:
		s.shader = SH_DECAL; s.set_shader_parameter("tex", crest_tex if m == "crest" else _tex(m))
		s.set_shader_parameter("rough", 0.5 if m == "crest" else 0.9)
	else:
		push_error("apt: no material " + m); return mat("matte")
	_m[m] = s; return s

# the glow camera's copy (null: it doesn't glow - the camera sees it black, or through it)
func glow(m: String) -> Material:
	if not (EMIT.has(m) or m.begins_with("bulb")): return null
	if _g.has(m): return _g[m]
	var d: Array = EMIT.get(m, ["", 0, 1.6, 0.22, 2.0]); var r: ShaderMaterial = null
	if float(d[4]) > 0.0:
		r = ShaderMaterial.new(); r.shader = SH_EMIT
		if d[0] != "": r.set_shader_parameter("tex", _tex(d[0]))
		r.set_shader_parameter("mode", d[1]); r.set_shader_parameter("k", d[4]); r.set_shader_parameter("off_k", 0.0)
		if m.begins_with("bulb"): r.set_shader_parameter("on", _on[int(m.substr(4))])
	_g[m] = r
	return r

# a lit material in one colour all over (meshes without vertex colours: the banner's numbers)
func tinted(m: String, c: Color) -> Material:
	var k := m + c.to_html()
	if not _m.has(k):
		var s := (mat(m) as ShaderMaterial).duplicate() as ShaderMaterial; s.set_shader_parameter("tint", c); _m[k] = s
	return _m[k]

func black() -> Material:
	if _black == null:
		var s := StandardMaterial3D.new(); s.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED; s.albedo_color = Color.BLACK; _black = s
	return _black

# build mode's highlight (drawn over what you're looking at); soft: the things you can use, outside build mode
func hl(soft := false) -> Material:
	if _hl == null:
		_hl = ShaderMaterial.new(); _hl.shader = SH_HL
		_hl2 = ShaderMaterial.new(); _hl2.shader = SH_HL; _hl2.set_shader_parameter("col", Color(1.0, 0.85, 0.55)); _hl2.set_shader_parameter("k", 0.45)
	return _hl2 if soft else _hl

func _ao_on(s: ShaderMaterial) -> void:
	s.set_shader_parameter("ao_w", ao_w); s.set_shader_parameter("ao_f", ao_f); s.set_shader_parameter("ao_size", ao_size); s.set_shader_parameter("ceil_z", ceil_z)

func set_ao(tw: Texture2D, tf: Texture2D, size: Vector2, cz: float) -> void:
	ao_w = tw; ao_f = tf; ao_size = size; ceil_z = cz
	for m in _m:
		if LIT.has(m) and int(LIT[m][7]) > 0: _ao_on(_m[m])

func set_crest(t: Texture2D) -> void:
	crest_tex = t
	if _m.has("crest"): (_m["crest"] as ShaderMaterial).set_shader_parameter("tex", t)

# a light group's bulbs (and lamps) fading with its switch
func set_on(g: int, v: float) -> void:
	if absf(_on[g] - v) < 0.002: return
	_on[g] = v; var k := "bulb%d" % g
	if _m.has(k): (_m[k] as ShaderMaterial).set_shader_parameter("on", v)
	if _g.has(k) and _g[k] != null: (_g[k] as ShaderMaterial).set_shader_parameter("on", v)
