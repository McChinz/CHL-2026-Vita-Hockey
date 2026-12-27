# A menu tile (kit.gd): a button - the pad's focus and A, a tap - that the screen puts its words and pictures on. At
# rest: a near-black panel, square-cut, lighter toward its top, a hairline of light along its top edge and a short
# tick of its accent at the foot. With focus: it steps toward you in a crisp white frame, its accent runs the full
# width of its foot, and a band of light sweeps across it once. Pressing sends its id (gui.gd: to the game).
extends Button
class_name GuiTile

signal tapped(id: String)
var id := ""
var accent := Color("#f26b5b")
var bg := GuiKit.GLASS
var flat_foot := false               # (plain buttons: the accent is the fill, no bar along the foot)
var _lift := 0.0
var _sweep := 1.0                    # (the light crossing it as it takes focus: 0..1)
var _tw: Tween

func setup() -> void:
	text = ""; flat = false; focus_mode = Control.FOCUS_ALL; pivot_offset = size / 2; clip_contents = false
	var n := GuiKit.box(bg, 3, Color(0, 0, 0, 0), 0); var e := StyleBoxEmpty.new()
	for st in ["normal", "hover", "pressed", "disabled"]: add_theme_stylebox_override(st, n)
	var pr := GuiKit.box(bg.lightened(0.15), 3, Color(0, 0, 0, 0), 0); add_theme_stylebox_override("pressed", pr)
	add_theme_stylebox_override("focus", e)
	focus_entered.connect(_focus.bind(true)); focus_exited.connect(_focus.bind(false))
	mouse_entered.connect(func() -> void: if not disabled and DisplayServer.is_touchscreen_available() == false: grab_focus())
	pressed.connect(func() -> void: if not disabled: tapped.emit(id))
	if disabled: modulate = Color(1, 1, 1, 0.5)

func _focus(on: bool) -> void:
	if _tw: _tw.kill()
	_tw = create_tween().set_parallel(true).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	_tw.tween_property(self, "scale", Vector2.ONE * ((1.0 + minf(0.045, 9.0 / maxf(size.x, 1.0))) if on else 1.0), 0.14)
	_tw.tween_method(func(v: float) -> void: _lift = v; queue_redraw(), _lift, 1.0 if on else 0.0, 0.14)
	if on: _sweep = 0.0; _tw.tween_method(func(v: float) -> void: _sweep = v; queue_redraw(), 0.0, 1.0, 0.5).set_delay(0.04)
	z_index = 1 if on else 0

func _draw() -> void:
	var r := Rect2(Vector2.ZERO, size)
	if bg.a > 0.05:   # (lighter toward the top, a hairline of light along it)
		GuiKit.draw_grad(self, r, 3, Color(1, 1, 1, 0.045 + 0.05 * _lift), Color(1, 1, 1, 0.0))
		draw_rect(Rect2(3, 0, size.x - 6, 1), Color(1, 1, 1, 0.1 + 0.15 * _lift))
	if not flat_foot:   # (its accent at the foot: a tick at rest, the full width with focus)
		var h := 3.0 + 1.0 * _lift; var w := lerpf(minf(36.0, size.x * 0.3), size.x, _lift)
		draw_rect(Rect2(0, size.y - h, w, h), Color(accent.r, accent.g, accent.b, 0.8 + 0.2 * _lift))
	elif _lift > 0.01 and accent.s > 0.3:
		draw_rect(Rect2(0, size.y - 3, size.x, 3), Color(accent.r, accent.g, accent.b, _lift))
	if _lift > 0.01:   # (the white frame, a soft light round it, the sweep of light)
		for k in 3:
			var g := float(k + 1) * 2.5
			draw_style_box(GuiKit.box(Color(0, 0, 0, 0), 4 + int(g), Color(1, 1, 1, 0.07 * _lift * (1.0 - k * 0.3)), 2), r.grow(g))
		draw_style_box(GuiKit.box(Color(0, 0, 0, 0), 3, Color(1, 1, 1, 0.95 * _lift), 3), r)
		if _sweep < 1.0:
			var x := lerpf(-size.y, size.x + size.y, _sweep); var w := minf(90.0, size.x * 0.35)
			var pts := PackedVector2Array([Vector2(x, 0), Vector2(x + w, 0), Vector2(x + w - size.y * 0.5, size.y), Vector2(x - size.y * 0.5, size.y)])
			var box := PackedVector2Array([Vector2.ZERO, Vector2(size.x, 0), size, Vector2(0, size.y)])
			for cl in Geometry2D.intersect_polygons(pts, box):
				if (cl as PackedVector2Array).size() >= 3: draw_colored_polygon(cl, Color(1, 1, 1, 0.12 * _lift * sin(_sweep * PI)))
