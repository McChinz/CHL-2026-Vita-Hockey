# An Ultimate Franchise pack (the shop): a foil wrapper in the pack's colour - a darker crimped strip along its top,
# its name and how many cards down the middle, a sheen running across it.
extends Control
class_name GuiPack

var col := Color("#64748b")
var nm := ""
var cards := 5
var t := 0.0

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _process(dt: float) -> void: t += dt; queue_redraw()

func _draw() -> void:
	var w := size.x; var h := size.y; var r := Rect2(Vector2.ZERO, size)
	GuiKit.draw_grad(self, r, w * 0.06, col.lightened(0.25), col.darkened(0.45))
	draw_rect(Rect2(0, h * 0.04, w, h * 0.09), Color(0, 0, 0, 0.28))
	for i in 18: draw_line(Vector2(w * (i + 0.5) / 18, h * 0.045), Vector2(w * (i + 0.5) / 18, h * 0.125), Color(1, 1, 1, 0.12), 1.0)
	var k := fmod(t * 0.3 + nm.length() * 0.11, 1.4) - 0.2
	if k > 0 and k < 1:
		var x0 := k * w * 1.6 - w * 0.3
		draw_colored_polygon(PackedVector2Array([Vector2(clampf(x0, 0, w), 0), Vector2(clampf(x0 + w * 0.2, 0, w), 0), Vector2(clampf(x0 + w * 0.2 - h * 0.3, 0, w), h), Vector2(clampf(x0 - h * 0.3, 0, w), h)]), Color(1, 1, 1, 0.14))
	var f := GuiKit.font(900, 75, true); var fs := int(w * 0.2)
	while fs > 8 and f.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x > w * 0.86: fs -= 1
	var tw := f.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	draw_string(f, Vector2((w - tw) / 2, h * 0.5), nm, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color.WHITE)
	var s := "%d CARDS" % cards if cards != 1 else "1 CARD"; var sf := GuiKit.font(800, 85); var ss := int(w * 0.1)
	var sw := sf.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, ss).x
	draw_string(sf, Vector2((w - sw) / 2, h * 0.5 + ss * 1.6), s, HORIZONTAL_ALIGNMENT_LEFT, -1, ss, Color(1, 1, 1, 0.75))
	draw_string(GuiKit.font(900, 75, true), Vector2(w * 0.08, h * 0.93), "CHL", HORIZONTAL_ALIGNMENT_LEFT, -1, int(w * 0.12), Color(1, 1, 1, 0.35))
	draw_polyline(GuiKit.rrect(r.grow(-1), w * 0.06), Color(1, 1, 1, 0.3), 1.5, true)
