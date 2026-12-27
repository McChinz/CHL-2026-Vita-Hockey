# The wipe between modes (game.gd hands it ChlGame.wipe_state() each frame: ui.cpp drawTrans - the game runs its clock
# and loads the next mode under it): a fade to deep navy with the mode's colour glowing in it and light streaking
# across, the mode's name sweeping in big over an accent bar with the wordmark above, a line under it (LOADING... for
# a menu), then out the other side.
extends Control

const W := 1280.0
const H := 720.0
var d := {}
var _json := ""
var _glow: GradientTexture2D

func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE; set_anchors_preset(Control.PRESET_FULL_RECT); visible = false
	var g := Gradient.new(); g.set_color(0, Color(1, 1, 1, 1)); g.set_color(1, Color(1, 1, 1, 0))
	_glow = GradientTexture2D.new(); _glow.gradient = g; _glow.fill = GradientTexture2D.FILL_RADIAL; _glow.fill_from = Vector2(0.5, 0.5); _glow.fill_to = Vector2(1.0, 0.5); _glow.width = 128; _glow.height = 128

func frame(s: String) -> void:
	if s == "": visible = false; return
	if s != _json:
		_json = s; var p: Variant = JSON.parse_string(s); d = p if typeof(p) == TYPE_DICTIONARY else {}
	visible = true; queue_redraw()

static func _ez(k: float) -> float: return 1.0 - pow(1.0 - clampf(k, 0.0, 1.0), 3.0)
static func _ei(k: float) -> float: return pow(clampf(k, 0.0, 1.0), 3.0)

func _draw() -> void:
	var vs := get_viewport_rect().size; var k0 := minf(vs.y / H, vs.x / W); var org := Vector2((vs.x - W * k0) / 2, (vs.y - H * k0) / 2)
	var t := float(d.get("t", 0)); var TI := float(d.get("in", 0.36)); var TO := float(d.get("out", 1.3)); var TE := float(d.get("end", 1.68))
	var col := Color.from_string(String(d.get("c", "#f26b5b")), GuiKit.ACC)
	var cov := _ez((t - 0.05) / TI) if t < TO else 1.0 - _ez((t - TO) / (TE - TO - 0.1))
	var k := clampf((t - 0.02) / (TI * 0.7) if t < TO else cov * 1.15, 0.0, 1.0)
	draw_rect(Rect2(Vector2.ZERO, vs), Color(0.02, 0.031, 0.086, k))   # (the whole window, bars and all)
	draw_set_transform(org, 0.0, Vector2(k0, k0))
	draw_texture_rect(_glow, Rect2(W * 0.5 - W * 0.55, H * 0.45 - H * 0.55, W * 1.1, H * 1.1), false, Color(col.r, col.g, col.b, 0.3 * k))
	draw_texture_rect(_glow, Rect2(W * 0.78 - W * 0.4, H * 0.2 - H * 0.4, W * 0.8, H * 0.8), false, Color(0.11, 0.31, 0.85, 0.2 * k))
	if cov > 0.05:   # (light streaking across)
		for i in 9:
			var y := H * (0.12 + 0.09 * i); var sp := fmod(t * 2.6 + i * 0.37, 1.0); var ln := W * (0.18 + 0.1 * (i % 3)); var x := W - sp * (W + ln * 2) + ln
			draw_rect(Rect2(x, y, ln, 2), Color(0.86, 0.92, 1.0, clampf(cov, 0, 1) * 0.5))
	if cov < 0.15: return
	var a := clampf((cov - 0.15) / 0.5, 0.0, 1.0)
	var ent := _ez((t - 0.12) / 0.4); var lv := _ei((t - TO) / 0.3) if t > TO else 0.0
	var nx := W / 2 + (1.0 - ent) * W * 0.35 - lv * W * 0.45 + (t - 0.4) * 12.0; var ny := H * 0.4
	var fb := GuiKit.font(900, 78, true); var nm := String(d.get("name", "")); var fs := 92
	while fs > 30 and fb.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x > W * 0.9: fs -= 4
	draw_rect(Rect2(nx - 260, ny + 46, 520, 6), Color(col.r, col.g, col.b, a))
	var nw := fb.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	draw_string(fb, Vector2(nx - nw / 2, ny + fs * 0.36), nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, a))
	# the wordmark over it
	var wf := GuiKit.font(900, 78, true); var wx := W / 2 - 84; var wy := ny - 78
	draw_string(wf, Vector2(wx, wy), "CHL", HORIZONTAL_ALIGNMENT_LEFT, -1, 30, Color(1, 1, 1, a))
	draw_colored_polygon(PackedVector2Array([Vector2(wx + 64, wy + 2), Vector2(wx + 74, wy - 26), Vector2(wx + 82, wy - 26), Vector2(wx + 72, wy + 2)]), Color(GuiKit.ACC.r, GuiKit.ACC.g, GuiKit.ACC.b, a))
	draw_string(wf, Vector2(wx + 88, wy), "2026", HORIZONTAL_ALIGNMENT_LEFT, -1, 30, Color(1, 1, 1, a))
	var sub := String(d.get("sub", ""))
	if sub != "":
		var f := GuiKit.font(700, 78); var sw := f.get_string_size(sub, HORIZONTAL_ALIGNMENT_LEFT, -1, 24).x
		draw_string(f, Vector2(nx - minf(sw, W * 0.86) / 2, ny + 102), sub, HORIZONTAL_ALIGNMENT_LEFT, W * 0.86, 24, Color(0.89, 0.91, 0.94, a))
	if not bool(d.get("game", false)):
		var f2 := GuiKit.font(800, 78); var lw := f2.get_string_size("LOADING...", HORIZONTAL_ALIGNMENT_LEFT, -1, 18).x
		draw_string(f2, Vector2(W / 2 - lw / 2, H * 0.6), "LOADING" + "...".substr(0, 1 + int(floor(t * 4.0)) % 3), HORIZONTAL_ALIGNMENT_LEFT, -1, 18, Color(0.58, 0.64, 0.72, a))
