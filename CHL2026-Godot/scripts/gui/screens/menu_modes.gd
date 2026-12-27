# The main menu (gui.h: "menu|modes" - menu.cpp menuGui), a modern NHL front end: over the arena with your hero on
# the ice at the right (the game puts him there: sk_draw3d.cpp sk3HeroNat - your pro, your best card, or the best of
# the team you last played as). The wordmark in the bar across the top with the version; down the left a wide
# JUMP BACK IN tile to carry on with the save you played last, under it the four modes as tall tiles in their own
# colours (the one with focus tells you about itself under the row), SETTINGS beside the wordmark; the legend bar
# across the foot.
extends GuiScreen

const COLS := {"mode:pro": "#c8102e", "mode:ut": "#d97706", "mode:quick": "#2563eb", "mode:practice": "#16a34a", "nav:settings": "#64748b"}
const MARK := {"mode:pro": "PRO", "mode:ut": "UF", "mode:quick": "QP", "mode:practice": "PR"}

class Art extends Control:   # a mode's tile: its colour running dark to the foot, a slash of light, its letters huge and faint
	var c := Color.WHITE; var mark := ""
	func _draw() -> void:
		var w := size.x; var h := size.y
		GuiKit.draw_grad(self, Rect2(Vector2.ZERO, size), GuiKit.RAD, c.lightened(0.05), Color(c.r * 0.18, c.g * 0.18, c.b * 0.22, 1.0))
		draw_colored_polygon(PackedVector2Array([Vector2(w * 0.5, 0), Vector2(w * 0.78, 0), Vector2(w * 0.3, h), Vector2(w * 0.02, h)]), Color(1, 1, 1, 0.06))
		var f := GuiKit.display(); var fs := int(h * 0.42)
		draw_string(f, Vector2(w * 0.08, h * 0.5), mark, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, 0.13))
		GuiKit.draw_grad(self, Rect2(0, h * 0.55, w, h * 0.45), 0, Color(0, 0, 0, 0), Color(0, 0, 0, 0.55))

var _blurb: Label

func build(dd: Dictionary) -> void:
	d = dd; back_id = ""
	var g := Gradient.new(); g.set_color(0, Color(0.01, 0.015, 0.035, 0.92)); g.set_color(1, Color(0.01, 0.015, 0.035, 0.0))
	var gt := GradientTexture2D.new(); gt.gradient = g; gt.fill_from = Vector2(0, 0); gt.fill_to = Vector2(0.66, 0); gt.width = 256; gt.height = 8
	var wash := TextureRect.new(); wash.texture = gt; wash.size = size; wash.stretch_mode = TextureRect.STRETCH_SCALE; wash.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(wash)
	var M := GuiKit.M
	# the bar across the top: the wordmark, the version
	var tb := Gradient.new(); tb.set_color(0, Color(0.01, 0.015, 0.03, 0.85)); tb.set_color(1, Color(0.01, 0.015, 0.03, 0.0))
	var tt := GradientTexture2D.new(); tt.gradient = tb; tt.fill_to = Vector2(0, 1); tt.width = 4; tt.height = 32
	var bar := TextureRect.new(); bar.texture = tt; bar.size = Vector2(GuiKit.W, 120); bar.stretch_mode = TextureRect.STRETCH_SCALE; bar.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(bar)
	var wm := GuiKit.text_at(self, "CHL", M, 22, 120, 54, Color.WHITE, 900, true)
	var sl := Polygon2D.new(); sl.polygon = PackedVector2Array([Vector2(M + 96, 98), Vector2(M + 114, 30), Vector2(M + 126, 30), Vector2(M + 108, 98)]); sl.color = GuiKit.ACC; add_child(sl)
	GuiKit.text_at(self, "2026", M + 132, 22, 160, 54, Color.WHITE, 900, true); _anim.append(wm)
	GuiKit.text_at(self, String(d.get("ver", "")), GuiKit.W - M - 200, 58, 200, 13, Color(0.8, 0.84, 0.88, 0.55), 700, false, HORIZONTAL_ALIGNMENT_RIGHT)
	var items: Array = d.get("items", []); var setI := -1
	for i in items.size(): if String((items[i] as Dictionary).id) == "nav:settings": setI = i
	if setI >= 0:   # (SETTINGS: up in the bar, out of the way)
		var se: Dictionary = items[setI]; var st := button(Rect2(GuiKit.W - M - 180, 22, 180, 34), String(se.id), "SETTINGS", Color("#64748b"), true, 14)
		st.focus_entered.connect(_say.bind(String(se.get("s", ""))))
	# JUMP BACK IN: the save you played last
	var lw := 640.0; var jc := GuiKit.hexc(String(d.get("j", "")), GuiKit.ACC); var on := bool(d.get("cont", false)); var y := 150.0
	var c := tile(Rect2(M, y, lw, 150), "cont", jc, on, Color(0.03, 0.04, 0.07, 0.92))
	var band := GuiBand.new(); band.c0 = jc; band.c1 = GuiKit.hexc(String(d.get("s", "")), Color.WHITE); band.size = Vector2(lw * 0.36, 150); band.position = Vector2(lw * 0.64, 0); band.modulate.a = 0.9; c.add_child(band)
	GuiKit.text_at(c, "JUMP BACK IN" if on else "WELCOME TO THE CHL", 24, 18, lw * 0.6, 13, jc.lightened(0.35), 900)
	GuiKit.fit_at(c, String(d.get("contT", "")), 24, 38, lw * 0.6, 38, Color.WHITE, 900, true)
	GuiKit.para_at(c, String(d.get("contS", "")), 24, 94, lw * 0.6, 14, 2, Color("#cbd5e1"), 700)
	var tag := String(d.get("tag", ""))
	if tag != "": GuiKit.fit_at(c, tag, lw * 0.64 + 12, 116, lw * 0.36 - 24, 13, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
	if on: first = c
	c.focus_entered.connect(_say.bind(String(d.get("contS", ""))))
	# the modes: four tall tiles in a row
	y += 168.0; var n := 0
	for e in items: if String((e as Dictionary).id) != "nav:settings": n += 1
	var gap := 12.0; var tw := (lw - gap * (n - 1)) / maxf(1, n); var th := 230.0; var k := 0
	for i in items.size():
		var e: Dictionary = items[i]; var id := String(e.id)
		if id == "nav:settings": continue
		var col := GuiKit.hexc(String(COLS.get(id, "#475569")))
		var t := tile(Rect2(M + k * (tw + gap), y, tw, th), id, col, true, Color(0, 0, 0, 0))
		var a := Art.new(); a.c = col; a.mark = String(MARK.get(id, "")); a.size = Vector2(tw, th); a.mouse_filter = Control.MOUSE_FILTER_IGNORE; t.add_child(a)
		var lines: Array[String] = []; var f := GuiKit.display()   # (its name over as few lines as fit)
		for wd in String(e.t).split(" "):
			if lines.size() > 0 and f.get_string_size(lines[-1] + " " + wd, HORIZONTAL_ALIGNMENT_LEFT, -1, 30).x <= tw - 28: lines[-1] += " " + wd
			else: lines.append(wd)
		var ly := th - 18 - 32 * lines.size()
		for ln in lines: GuiKit.fit_at(t, ln, 14, ly, tw - 28, 30, Color.WHITE, 900, true); ly += 32
		t.focus_entered.connect(_say.bind(String(e.get("s", ""))))
		if not first: first = t
		k += 1
	_blurb = GuiKit.text_at(self, "", M, y + th + 16, lw, 16, Color(0.88, 0.91, 0.95, 0.9), 700)
	GuiKit.prompts(self, [["A", "SELECT"], ["D-PAD", "MOVE"]])
	settle()

func _say(s: String) -> void: if _blurb: _blurb.text = s
