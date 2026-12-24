# A menu tile (kit.gd): a button - the pad's focus and A, a tap - that the screen puts its words and pictures on. At
# rest: dark glass, a thin edge, its accent along the foot. With focus: it lifts toward you, its edge goes bright and
# its accent glows round it. Pressing sends its id (gui.gd: to the game).
extends Button
class_name GuiTile

signal tapped(id: String)
var id := ""
var accent := Color("#f26b5b")
var bg := GuiKit.GLASS
var flat_foot := false               # (plain buttons: the accent is the fill, no bar along the foot)
var _lift := 0.0
var _tw: Tween

func setup() -> void:
	text = ""; flat = false; focus_mode = Control.FOCUS_ALL; pivot_offset = size / 2; clip_contents = false
	var n := GuiKit.box(bg, 10); var e := StyleBoxEmpty.new()
	for st in ["normal", "hover", "pressed", "disabled"]: add_theme_stylebox_override(st, n)
	var pr := GuiKit.box(bg.lightened(0.12), 10); add_theme_stylebox_override("pressed", pr)
	add_theme_stylebox_override("focus", e)
	focus_entered.connect(_focus.bind(true)); focus_exited.connect(_focus.bind(false))
	mouse_entered.connect(func() -> void: if not disabled and DisplayServer.is_touchscreen_available() == false: grab_focus())
	pressed.connect(func() -> void: if not disabled: tapped.emit(id))
	if disabled: modulate = Color(1, 1, 1, 0.55)

func _focus(on: bool) -> void:
	if _tw: _tw.kill()
	_tw = create_tween().set_parallel(true).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	_tw.tween_property(self, "scale", Vector2.ONE * (1.035 if on else 1.0), 0.16)
	_tw.tween_method(func(v: float) -> void: _lift = v; queue_redraw(), _lift, 1.0 if on else 0.0, 0.16)
	z_index = 1 if on else 0

func _draw() -> void:
	var r := Rect2(Vector2.ZERO, size)
	if not flat_foot:   # (the accent along its foot, fuller with focus)
		var h := 4.0 + 2.0 * _lift
		draw_rect(Rect2(10, size.y - h, size.x - 20, h), Color(accent.r, accent.g, accent.b, 0.55 + 0.45 * _lift))
	if _lift > 0.01:   # (the glow and the bright edge)
		for k in 4:
			var g := float(k + 1) * 3.0; var sb := GuiKit.box(Color(0, 0, 0, 0), 10 + int(g), Color(accent.r, accent.g, accent.b, 0.16 * _lift * (1.0 - k * 0.22)), 3)
			draw_style_box(sb, r.grow(g))
		draw_style_box(GuiKit.box(Color(1, 1, 1, 0.05 * _lift), 10, Color(1, 1, 1, 0.85 * _lift), 2), r)
