# A red badge with a count (or "!") - something waiting in an app.
extends Control
class_name GuiDot

var text := "1"

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _draw() -> void:
	var r := size.y / 2; draw_circle(size / 2, r, Color("#ef4444")); draw_arc(size / 2, r, 0, TAU, 24, Color(1, 1, 1, 0.8), 1.5, true)
	var f := GuiKit.font(900, 78); var fs := int(size.y * 0.6); var tw := f.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	draw_string(f, Vector2((size.x - tw) / 2, size.y / 2 + fs * 0.36), text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color.WHITE)
