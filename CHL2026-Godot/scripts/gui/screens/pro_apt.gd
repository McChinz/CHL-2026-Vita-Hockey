# Be a Pro's apartment as you walk round it (gui.h: "pro|main|apt"): the HUD over Godot's own 3D of it (nat_apt.gd).
# Nothing to press here - the game keeps the pad and touch (it walks you round; passive): your player at the top left
# with what's next, the cash and XP at the right, BUILD MODE while it's on, the dot in the middle (gold over something
# you can use) and what A does to it, the phone at the foot in your team's colours (START, or tap it), the controls.
extends GuiScreen

class Cross extends Control:
	var hot := false
	func _draw() -> void:
		var c := size / 2
		if hot:
			draw_arc(c, 9.0, 0, TAU, 28, Color(1.0, 0.84, 0.29, 0.95), 2.5, true); draw_circle(c, 3.5, Color(1.0, 0.84, 0.29))
		else:
			draw_circle(c, 4.0, Color(0, 0, 0, 0.35)); draw_circle(c, 2.6, Color(1, 1, 1, 0.8))

class Phone extends Control:
	var col := Color("#c8102e")
	var badge := 0
	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		draw_style_box(GuiKit.box(Color("#0a0a0c"), 12, Color(1, 1, 1, 0.22), 2), r)
		var s := r.grow(-5); s.size.y -= 10
		GuiKit.draw_grad(self, s, 8, col.lightened(0.18), col.darkened(0.35))
		draw_rect(Rect2(size.x / 2 - 9, size.y - 9, 18, 3), Color(1, 1, 1, 0.5))
		var f := GuiKit.font(900, 78); var tw := f.get_string_size("START", HORIZONTAL_ALIGNMENT_LEFT, -1, 13).x
		draw_string(f, Vector2((size.x - tw) / 2, size.y * 0.5), "START", HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color.WHITE)
		if badge > 0:
			draw_circle(Vector2(size.x - 4, 4), 11, Color("#ef4444")); var bs := str(badge) if badge < 10 else "9+"
			var bw := f.get_string_size(bs, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x; draw_string(f, Vector2(size.x - 4 - bw / 2, 9), bs, HORIZONTAL_ALIGNMENT_LEFT, -1, 14, Color.WHITE)

func build(dd: Dictionary) -> void:
	d = dd; passive = true; animate = false
	var jc := GuiKit.hexc(d.get("jc", "#c8102e"))
	# you, and what's next
	var p := GuiKit.panel(self, Rect2(GuiKit.M - 12, 22, 470, 66), Color(0.02, 0.04, 0.09, 0.66), 12)
	var bar := ColorRect.new(); bar.color = jc; bar.position = Vector2(0, 10); bar.size = Vector2(5, 46); p.add_child(bar)
	GuiKit.fit_at(p, "%s   |   OVR %s" % [d.get("nm", ""), str(d.get("ovr", ""))], 20, 8, 430, 24, Color.WHITE, 900, true)
	GuiKit.fit_at(p, String(d.get("next", "")), 20, 38, 430, 15, Color("#cbd5e1"), 700)
	# the money
	var q := GuiKit.panel(self, Rect2(GuiKit.W - GuiKit.M - 220 + 12, 22, 220, 66), Color(0.02, 0.04, 0.09, 0.66), 12)
	GuiKit.text_at(q, String(d.get("cash", "")), 14, 6, 192, 27, GuiKit.GOLD, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
	GuiKit.text_at(q, String(d.get("xp", "")), 14, 40, 192, 15, Color("#93c5fd"), 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
	if bool(d.get("build", false)):
		var b := GuiKit.panel(self, Rect2(GuiKit.W / 2 - 150, 26, 300, 44), Color(0.85, 0.47, 0.02, 0.92), 22)
		GuiKit.text_at(b, "BUILD MODE", 0, 9, 300, 21, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	# the dot, and what A does
	var cr := Cross.new(); cr.hot = bool(d.get("hot", false)); cr.size = Vector2(28, 28); cr.position = Vector2(GuiKit.W / 2 - 14, GuiKit.H / 2 - 14); cr.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(cr)
	var look := String(d.get("look", ""))
	if look != "":
		var f := GuiKit.font(800, 78); var tw := f.get_string_size(look, HORIZONTAL_ALIGNMENT_LEFT, -1, 20).x + 76
		var lp := GuiKit.panel(self, Rect2((GuiKit.W - tw) / 2, GuiKit.H / 2 + 40, tw, 42), Color(0.02, 0.04, 0.09, 0.82), 21)
		var a := GuiBadge.new(); a.letter = "A"; a.position = Vector2(12, 9); a.size = Vector2(24, 24); lp.add_child(a)
		GuiKit.text_at(lp, look, 46, 7, tw - 56, 20, GuiKit.GOLD, 800)
	# the phone (where the game takes a tap on it), the controls
	var ph := Phone.new(); ph.col = jc; ph.badge = int(d.get("badge", 0)); ph.position = Vector2(1200, 624); ph.size = Vector2(56, 88); ph.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(ph)
	var sit := bool(d.get("sit", false))
	if sit: GuiKit.prompts_left(self, [["R", "LOOK"], ["A", "STAND UP"], ["+", "PHONE"]], GuiKit.M - 12, GuiKit.H - 44)
	else: GuiKit.prompts_left(self, [["L", "MOVE"], ["R", "LOOK"], ["A", "USE"], ["+", "PHONE"], ["<", "EXIT BUILD" if bool(d.get("build", false)) else "BUILD MODE"]], GuiKit.M - 12, GuiKit.H - 44)
