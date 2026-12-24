# A + in a ring (an empty save file: start a new one).
extends Control
class_name GuiPlus

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _draw() -> void:
	var c := size / 2; var r := minf(size.x, size.y) / 2
	draw_arc(c, r - 2, 0, TAU, 48, Color(0.48, 0.65, 1.0, 0.7), 3.0, true)
	draw_line(c - Vector2(r * 0.42, 0), c + Vector2(r * 0.42, 0), Color(0.85, 0.9, 1.0), 5.0, true)
	draw_line(c - Vector2(0, r * 0.42), c + Vector2(0, r * 0.42), Color(0.85, 0.9, 1.0), 5.0, true)
