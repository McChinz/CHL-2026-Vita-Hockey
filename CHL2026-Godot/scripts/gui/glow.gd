# A soft glow in a club's colour (behind the hub's cards): an oval of light fading out, specks of gold dust rising.
extends Control
class_name GuiGlow

var col := Color("#2563eb")
var t := 0.0

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _process(dt: float) -> void: t += dt; queue_redraw()

func _draw() -> void:
	var c := size / 2
	for k in 10:
		var f := 1.0 - k / 10.0
		draw_set_transform(c, 0, Vector2(1.0, 0.62)); draw_circle(Vector2.ZERO, size.x * 0.5 * f, Color(col, 0.035)); draw_set_transform(Vector2.ZERO, 0, Vector2.ONE)
	for i in 18:
		var a := fmod(t * 0.08 + i * 0.137, 1.0); var px := size.x * (0.08 + 0.84 * fmod(i * 0.618, 1.0)); var py := size.y * (1.0 - a) * 0.92
		draw_circle(Vector2(px, py), 1.5 + i % 3, Color(1, 0.92, 0.6, sin(a * PI) * 0.5))
