# Be a Pro's phone ringing (gui.h: "pro|main|call"): the GM or your agent - a trade, a call-up, your contract, teams
# asking about you. The phone in the middle, rings pulsing out from the caller; ANSWER takes you to it, DECLINE (B)
# lets it go to voicemail.
extends GuiScreen

class Rings extends Control:
	var t := 0.0
	func _process(dt: float) -> void: t += dt; queue_redraw()
	func _draw() -> void:
		var c := size / 2
		for k in 3:
			var ph := fmod(t * 0.9 + k * 0.33, 1.0)
			draw_arc(c, 58 + ph * 70, 0, TAU, 48, Color(0.29, 0.87, 0.5, 0.5 * (1.0 - ph)), 3.0, true)
		draw_circle(c, 56, Color("#e2e8f0")); draw_circle(c + Vector2(0, -12), 18, Color("#14532d"))
		draw_rect(Rect2(c + Vector2(-26, 10), Vector2(52, 22)), Color("#14532d"))

func build(dd: Dictionary) -> void:
	d = dd; back_id = "call:no"
	var w := 420.0; var h := 640.0; var x := (GuiKit.W - w) / 2; var y := (GuiKit.H - h) / 2
	var body := GuiKit.panel(self, Rect2(x - 10, y - 10, w + 20, h + 20), Color("#0a0a0c"), 46); _anim.append(body)
	var scr := GuiKit.panel(body, Rect2(10, 10, w, h), Color("#052e16"), 38)
	(scr as Panel).add_theme_stylebox_override("panel", GuiKit.box(Color("#0b3d20"), 38, Color(0.29, 0.87, 0.5, 0.25), 1))
	GuiKit.text_at(scr, "INCOMING CALL", 0, 34, w, 16, Color("#86efac"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	var r := Rings.new(); r.size = Vector2(w, 280); r.position = Vector2(0, 70); r.mouse_filter = Control.MOUSE_FILTER_IGNORE; scr.add_child(r)
	GuiKit.fit_at(scr, String(d.get("who", "")), 30, 360, w - 60, 26, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.para_at(scr, String(d.get("why", "")), 30, 402, w - 60, 18, 3, Color("#d1fae5"))
	var no := GuiKit.button(scr, Rect2(30, h - 110, (w - 80) / 2, 64), "call:no", "DECLINE", Color("#ef4444"), true, 20); no.tapped.connect(tap); _anim.append(no)
	var yes := GuiKit.button(scr, Rect2(50 + (w - 80) / 2, h - 110, (w - 80) / 2, 64), "call:yes", "ANSWER", Color("#22c55e"), true, 20); yes.tapped.connect(tap); _anim.append(yes)
	first = yes
	GuiKit.prompts(self, [["A", "ANSWER"], ["B", "DECLINE"]])
	settle()
