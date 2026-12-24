# Be a Pro's office computer, the apartment finder (gui.h: "pro|main|pc"): each place as a card - its floor plan (the
# bigger, the more rooms; the penthouse's man cave in gold), its name and blurb, what living there does for you - and
# buying it, moving back in, or where you live now. B logs off.
extends GuiScreen

class Plan extends Control:
	var lv := 0
	var here := false
	func _draw() -> void:
		var PX := [34.0, 40.0, 58.0]; var PY := [26.0, 30.0, 32.0]; var PL := [14.0, 18.0, 20.0]; var PK := [12.0, 14.0, 16.0]; var PKX := [34.0, 40.0, 44.0]
		var q := clampi(lv, 0, 2); var k := minf(size.x / PX[q], size.y / PY[q]); var w: float = PX[q] * k; var h: float = PY[q] * k
		var o := Vector2((size.x - w) / 2, (size.y - h) / 2); var line := Color(1, 1, 1, 0.55); var t := 2.0
		draw_rect(Rect2(o, Vector2(w, h)), Color(1, 1, 1, 0.06))
		if q == 2: draw_rect(Rect2(o + Vector2(PKX[q] * k, 0), Vector2(w - PKX[q] * k, h)), Color(0.99, 0.83, 0.29, 0.16))
		draw_rect(Rect2(o, Vector2(w, h)), Color(0.22, 0.74, 0.97) if here else line, false, t)
		# (north up: the bedroom bottom-left, the office bottom-right, the bathroom between them - as the game draws it)
		var Y := func(y: float) -> float: return o.y + h - y * k
		draw_line(Vector2(o.x, Y.call(PL[q])), Vector2(o.x + 14 * k, Y.call(PL[q])), line, t)
		draw_line(Vector2(o.x + 14 * k, Y.call(PL[q])), Vector2(o.x + 14 * k, o.y + h), line, t)
		draw_line(Vector2(o.x + 20 * k, Y.call(PK[q])), Vector2(o.x + 20 * k, o.y + h), line, t)
		draw_line(Vector2(o.x + 20 * k, Y.call(PK[q])), Vector2(o.x + PKX[q] * k, Y.call(PK[q])), line, t)
		draw_line(Vector2(o.x + 14 * k, Y.call(PY[q] - 7)), Vector2(o.x + 20 * k, Y.call(PY[q] - 7)), line, t)
		if q == 2: draw_line(Vector2(o.x + PKX[q] * k, o.y), Vector2(o.x + PKX[q] * k, o.y + h), Color(0.99, 0.83, 0.29, 0.8), t)

func build(dd: Dictionary) -> void:
	d = dd; back_id = "pc:close"; start_id = "ph:exit"
	GuiKit.wash(self)
	GuiKit.header(self, "APARTMENT FINDER", "MOVING KEEPS EVERYTHING YOU OWN  |  SOME FURNITURE ONLY FITS THE BIGGER PLACE", "CASH", String(d.get("cash", "")), Color("#38bdf8"))
	var apts: Array = d.get("apts", []); var n := maxi(1, apts.size()); var gap := 22.0
	var cw := (GuiKit.W - 2 * GuiKit.M - gap * (n - 1)) / n; var ch := 470.0; var y := 128.0
	var want := String(d.get("first", ""))
	for i in apts.size():
		var a: Dictionary = apts[i]; var here := bool(a.get("here", false)); var own := bool(a.get("own", false)); var ok := bool(a.get("ok", false))
		var acc := Color("#38bdf8") if here else (Color("#22c55e") if own else Color("#3b82f6"))
		var t := tile(Rect2(GuiKit.M + i * (cw + gap), y, cw, ch), String(a.id), acc, ok, Color(0.03, 0.06, 0.12, 0.86))
		if here: t.modulate = Color.WHITE
		var pl := Plan.new(); pl.lv = int(a.get("lv", i)); pl.here = here; pl.position = Vector2(20, 18); pl.size = Vector2(cw - 40, 150); pl.mouse_filter = Control.MOUSE_FILTER_IGNORE; t.add_child(pl)
		GuiKit.fit_at(t, String(a.n), 20, 184, cw - 40, 28, Color.WHITE, 900, true)
		GuiKit.para_at(t, String(a.get("d", "")), 20, 226, cw - 40, 16, 4, Color("#cbd5e1"))
		var fx := String(a.get("fx", ""))
		if fx != "": GuiKit.para_at(t, "LIVING HERE: " + fx, 20, 330, cw - 40, 15, 2, Color("#7CFC9A"), 800)
		var lb := GuiKit.panel(t, Rect2(20, ch - 70, cw - 40, 48), Color(acc.r, acc.g, acc.b, 0.3 if ok else 0.14), 10)
		GuiKit.text_at(lb, String(a.get("lb", "")), 0, 11, cw - 40, 20, Color.WHITE if ok or here else GuiKit.FAINT, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
		if String(a.id) == want and ok: first = t
	button(Rect2(GuiKit.W / 2 - 120, y + ch + 18, 240, 44), "pc:close", "LOG OFF")
	GuiKit.prompts(self, [["A", "BUY / MOVE"], ["B", "LOG OFF"]])
	settle()
