# The main menu (gui.h: "menu|modes" - menu.cpp menuGui): over the arena with your hero on the ice at the right (the
# game puts him there: sk_draw3d.cpp sk3HeroNat - your pro, your best card, or the best of the team you last played
# as), the wordmark, the five modes down the left - the one with focus big and bright with the line about it - and
# the band at the right to carry on with the save you played last.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = ""
	var g := Gradient.new(); g.set_color(0, Color(0.01, 0.02, 0.05, 0.9)); g.set_color(1, Color(0.01, 0.02, 0.05, 0.0))
	var gt := GradientTexture2D.new(); gt.gradient = g; gt.fill_from = Vector2(0, 0); gt.fill_to = Vector2(0.62, 0); gt.width = 256; gt.height = 8
	var wash := TextureRect.new(); wash.texture = gt; wash.size = size; wash.stretch_mode = TextureRect.STRETCH_SCALE; wash.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(wash)
	var M := GuiKit.M
	# the wordmark: CHL, a slash in the accent, 2026
	var wm := GuiKit.text_at(self, "CHL", M, 30, 120, 52, Color.WHITE, 900, true)
	var sl := Polygon2D.new(); sl.polygon = PackedVector2Array([Vector2(M + 112, 92), Vector2(M + 128, 40), Vector2(M + 140, 40), Vector2(M + 124, 92)]); sl.color = GuiKit.ACC; add_child(sl)
	GuiKit.text_at(self, "2026", M + 146, 30, 160, 52, Color.WHITE, 900, true); _anim.append(wm)
	GuiKit.text_at(self, String(d.get("ver", "")), GuiKit.W - M - 200, 40, 200, 14, Color(0.8, 0.84, 0.88, 0.6), 700, false, HORIZONTAL_ALIGNMENT_RIGHT)
	# the modes
	var items: Array = d.get("items", []); var y := 150.0; var w := 470.0
	for i in items.size():
		var e: Dictionary = items[i]
		var t := tile(Rect2(M - 12, y, w, 84), String(e.id), GuiKit.ACC, true, Color(0.03, 0.05, 0.1, 0.0))
		var lb := GuiKit.text_at(t, String(e.t), 20, 10, w - 40, 34, Color.WHITE, 900, true); lb.name = "lb"
		var sb := GuiKit.text_at(t, String(e.s), 22, 52, w - 44, 15, Color("#cbd5e1"), 600); sb.name = "sb"
		t.focus_entered.connect(_lit.bind(t, true)); t.focus_exited.connect(_lit.bind(t, false)); _lit(t, false)
		y += 92
	# carry on: the band at the right
	var cw := 560.0; var cx := GuiKit.W - M - cw; var cy := 520.0; var jc := GuiKit.hexc(String(d.get("j", "")), GuiKit.ACC)
	var on := bool(d.get("cont", false))
	var c := tile(Rect2(cx, cy, cw, 112), "cont", jc, on, Color(jc.r * 0.25, jc.g * 0.25, jc.b * 0.3, 0.86))
	GuiKit.fit_at(c, String(d.get("contT", "")), 24, 18, cw - 120, 34, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
	GuiKit.fit_at(c, String(d.get("contS", "")), 24, 64, cw - 120, 15, Color("#cbd5e1"), 700, false, HORIZONTAL_ALIGNMENT_RIGHT)
	if on:
		var b := GuiBadge.new(); b.letter = "A"; b.position = Vector2(cw - 78, 38); b.size = Vector2(36, 36); c.add_child(b)
	var tag := String(d.get("tag", ""))
	if tag != "": GuiKit.text_at(self, tag, cx, cy - 34, cw, 16, Color(1, 1, 1, 0.8), 800, true, HORIZONTAL_ALIGNMENT_RIGHT)
	GuiKit.prompts_left(self, [["A", "SELECT"], ["D-PAD", "MOVE"]])
	settle()

# the one with focus: big and white, its line under it; the rest back in grey
func _lit(t: GuiTile, on: bool) -> void:
	var lb: Label = t.get_node("lb"); var sb: Label = t.get_node("sb")
	lb.add_theme_color_override("font_color", Color.WHITE if on else Color("#8b98ab")); lb.add_theme_font_size_override("font_size", 38 if on else 30)
	sb.visible = on
