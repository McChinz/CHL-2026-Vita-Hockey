# An Ultimate Franchise card (the screens' showcase): its rarity's colours run down it, the overall big at the top
# left, what he is (his style, or GOALIE) under it, a skater or goalie silhouette, his name across the foot on a
# dark band, the rarity at the very bottom. c: the game's card (ut_draw.cpp guiCard).
extends Control
class_name GuiCard

var c := {}
var t := 0.0
var portrait: Texture2D            # (the real model, from the studio: studio.gd)

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _process(dt: float) -> void:
	t += dt; queue_redraw()   # (the foil's sheen moves)
	if portrait == null and c.has("port") and GuiStudio.me:
		var p: Dictionary = c.port; portrait = GuiStudio.me.want("%s|%d" % [p.get("nm", ""), int(p.get("pose", 0))], p)

func _draw() -> void:
	var w := size.x; var h := size.y; var r := Rect2(Vector2.ZERO, size); var rad := w * 0.07
	var rc := GuiKit.hexc(c.get("rc", "#a8b3c4")); var rd := GuiKit.hexc(c.get("rd", "#3b4656"))
	GuiKit.draw_grad(self, r, rad, rc.lightened(0.1), rd)
	GuiKit.draw_grad(self, r.grow(-w * 0.035), rad * 0.8, Color(rd, 0.35), Color(rc, 0.25))
	# the sheen: a bright band sweeping across now and then
	var k := fmod(t * 0.35 + float(int(c.get("u", 0)) % 7) * 0.13, 1.6) - 0.3
	if k > 0 and k < 1:
		var x0 := (k * 1.4 - 0.2) * w; var pts := PackedVector2Array([Vector2(x0, 0), Vector2(x0 + w * 0.16, 0), Vector2(x0 + w * 0.16 - h * 0.35, h), Vector2(x0 - h * 0.35, h)])
		var cl := Rect2(r.grow(-2)); var q := PackedVector2Array()
		for p in pts: q.append(Vector2(clampf(p.x, cl.position.x, cl.end.x), p.y))
		draw_colored_polygon(q, Color(1, 1, 1, 0.12))
	# the overall and what he is
	var f := GuiKit.font(900, 75, true); var fs := int(h * 0.2)
	draw_string(f, Vector2(w * 0.09, h * 0.24), str(c.get("ovr", "")), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color.WHITE)
	draw_string(GuiKit.font(800, 75), Vector2(w * 0.1, h * 0.33), String(c.get("ar", "")), HORIZONTAL_ALIGNMENT_LEFT, w * 0.8, int(h * 0.055), Color(1, 1, 1, 0.85))
	# him: his portrait (the real model in his kit), or till it's taken a skater crouched or a goalie in his stance
	if portrait:
		var ph := h * 0.7; var pw := ph * 0.8
		draw_texture_rect(portrait, Rect2(w - pw + w * 0.04, h * 0.05, pw, ph), false)
	else: _figure(Vector2(w * 0.6, h * 0.56), h * 0.33, bool(c.get("g", false)), Color(1, 1, 1, 0.22))
	# his name on a band, the rarity under it
	draw_rect(Rect2(0, h * 0.72, w, h * 0.16), Color(0, 0, 0, 0.38))
	var nm := String(c.get("last", "")); var ns := int(h * 0.085); var nf := GuiKit.font(900, 75, true)
	while ns > 8 and nf.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, ns).x > w * 0.88: ns -= 1
	var nw := nf.get_string_size(nm, HORIZONTAL_ALIGNMENT_LEFT, -1, ns).x
	draw_string(nf, Vector2((w - nw) / 2, h * 0.8 + ns * 0.36), nm, HORIZONTAL_ALIGNMENT_LEFT, -1, ns, Color.WHITE)
	var rr := String(c.get("rar", "")); var rs := int(h * 0.045); var rf := GuiKit.font(800, 85); var rw := rf.get_string_size(rr, HORIZONTAL_ALIGNMENT_LEFT, -1, rs).x
	draw_string(rf, Vector2((w - rw) / 2, h * 0.94), rr, HORIZONTAL_ALIGNMENT_LEFT, -1, rs, rc.lightened(0.35))
	draw_polyline(GuiKit.rrect(r.grow(-1), rad), Color(rc.lightened(0.4), 0.8), 2.0, true)

# a little player made of discs and lines: a skater leaning into a stride with his stick down, or a goalie squared up
func _figure(o: Vector2, s: float, goalie: bool, col: Color) -> void:
	if goalie:
		draw_circle(o + Vector2(0, -s * 0.78), s * 0.13, col)
		draw_colored_polygon(PackedVector2Array([o + Vector2(-s * 0.3, -s * 0.62), o + Vector2(s * 0.3, -s * 0.62), o + Vector2(s * 0.36, -s * 0.05), o + Vector2(-s * 0.36, -s * 0.05)]), col)
		for sx in [-1.0, 1.0]: draw_colored_polygon(PackedVector2Array([o + Vector2(sx * s * 0.05, -s * 0.05), o + Vector2(sx * s * 0.36, -s * 0.05), o + Vector2(sx * s * 0.42, s * 0.5), o + Vector2(sx * s * 0.08, s * 0.5)]), col)
		draw_circle(o + Vector2(-s * 0.48, -s * 0.38), s * 0.13, col); draw_rect(Rect2(o + Vector2(s * 0.34, -s * 0.5), Vector2(s * 0.2, s * 0.26)), col)
	else:
		draw_circle(o + Vector2(s * 0.08, -s * 0.8), s * 0.13, col)
		draw_colored_polygon(PackedVector2Array([o + Vector2(-s * 0.18, -s * 0.66), o + Vector2(s * 0.26, -s * 0.64), o + Vector2(s * 0.14, -s * 0.12), o + Vector2(-s * 0.26, -s * 0.16)]), col)
		draw_line(o + Vector2(-s * 0.2, -s * 0.14), o + Vector2(-s * 0.42, s * 0.48), col, s * 0.13, true)
		draw_line(o + Vector2(s * 0.1, -s * 0.12), o + Vector2(s * 0.32, s * 0.24), col, s * 0.13, true); draw_line(o + Vector2(s * 0.32, s * 0.24), o + Vector2(s * 0.24, s * 0.5), col, s * 0.12, true)
		draw_line(o + Vector2(s * 0.18, -s * 0.52), o + Vector2(-s * 0.5, s * 0.5), col, s * 0.05, true); draw_line(o + Vector2(-s * 0.5, s * 0.5), o + Vector2(-s * 0.78, s * 0.5), col, s * 0.07, true)
