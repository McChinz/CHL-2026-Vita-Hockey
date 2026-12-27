# A club's colours as a band across a tile's top (the save files, the opponents): its main colour running dark toward
# the foot, a slash of its second colour, a line of it along the bottom.
extends Control
class_name GuiBand

var c0 := Color("#2563eb")
var c1 := Color.WHITE

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _draw() -> void:
	var w := size.x; var h := size.y
	var p := GuiKit.rrect(Rect2(0, 0, w, h + 12), GuiKit.RAD); var q := PackedVector2Array(); var cols := PackedColorArray()
	for v in p: q.append(Vector2(v.x, minf(v.y, h)))
	for v in q: cols.append(c0.lightened(0.12).lerp(c0.darkened(0.35), v.y / h))
	draw_polygon(q, cols)
	draw_colored_polygon(PackedVector2Array([Vector2(w * 0.55, 0), Vector2(w * 0.72, 0), Vector2(w * 0.6, h), Vector2(w * 0.43, h)]), Color(c1, 0.22))
	draw_rect(Rect2(0, h - 4, w, 4), Color(c1, 0.75))
