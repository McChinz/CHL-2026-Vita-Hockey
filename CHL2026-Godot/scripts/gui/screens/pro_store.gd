# Be a Pro's home stores (gui.h): "pro|main|store" - what you can put in a spot of the apartment you looked at in
# build mode (a couch, a TV, the floor, the paint, the drywall...) - and "pro|main|ctr", the kitchen counter's small
# appliances (four out at most). Each as a row: its name, what it is, what it does for you, what it costs or that you
# own it, the one in use lit (and its colour). A buys or swaps in (some ask for a colour first: pro_pick.gd); B closes.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ph:close"; start_id = "ph:exit"
	var ctr := String(d.get("sub", "")) == "ctr"
	GuiKit.wash(self)
	if ctr: GuiKit.header(self, "THE COUNTER", String(d.get("out", "")), "CASH", String(d.get("cash", "")), Color("#38bdf8"))
	else: GuiKit.header(self, String(d.get("title", "HOME STORE")), "HOME STORE" + ("   |   FIX THE DRYWALL FIRST" if bool(d.get("wall", false)) else ""), "CASH", String(d.get("cash", "")), Color("#fca5a5") if bool(d.get("wall", false)) else Color("#38bdf8"))
	var rows: Array = d.get("rows", []); var n := rows.size()
	var two := n > 6; var cols := 2 if two else 1; var gap := 14.0
	var cw := (GuiKit.W - 2 * GuiKit.M - gap * (cols - 1)) / cols if two else 860.0
	var per := int(ceil(n / float(cols))); var top := 126.0
	var rh := minf(96.0, (GuiKit.H - top - 96 - gap * (per - 1)) / maxf(1, per))
	var want := String(d.get("first", ""))
	for i in n:
		var q: Dictionary = rows[i]; var c := i / per if two else 0; var r := i % per if two else i
		var lit := bool(q.get("eq", false)) or bool(q.get("on", false)); var ok := bool(q.get("ok", false))
		var t := tile(Rect2(GuiKit.M + c * (cw + gap), top + r * (rh + gap * 0.6), cw, rh), String(q.id), Color("#38bdf8") if lit else Color("#64748b"), ok, Color(0.05, 0.12, 0.22, 0.88) if lit else GuiKit.GLASS)
		if lit:
			var bar := ColorRect.new(); bar.color = Color("#38bdf8"); bar.position = Vector2(0, 10); bar.size = Vector2(4, rh - 20); t.add_child(bar)
		var tag := String(q.get("tag", "")); var tc := GuiKit.hexc(q.get("tc", "#ffd54a"))
		GuiKit.fit_at(t, String(q.n), 20, 10, cw * 0.6, 21, Color.WHITE if ok else GuiKit.DIM, 900, true)
		GuiKit.text_at(t, tag, cw * 0.6, 12, cw * 0.4 - 20, 17, tc, 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
		if q.has("col"):
			var sw := GuiKit.panel(t, Rect2(cw - 20 - GuiKit.font(900).get_string_size(tag, HORIZONTAL_ALIGNMENT_LEFT, -1, 17).x - 34, 14, 22, 22), GuiKit.hexc(q.col), 11)
			sw.add_theme_stylebox_override("panel", GuiKit.box(GuiKit.hexc(q.col), 11, Color(1, 1, 1, 0.6), 2))
		var yy := 40.0
		var ds := String(q.get("d", ""))
		if ds != "" and rh > 70: GuiKit.fit_at(t, ds, 20, yy, cw - 40, 15, Color("#cbd5e1"), 600); yy += 22
		var fx := String(q.get("fx", ""))
		if fx != "": GuiKit.fit_at(t, fx, 20, yy, cw - 40, 14, Color("#7CFC9A"), 800)
		if String(q.id) == want and ok: first = t
	GuiKit.prompts(self, [["A", "BUY / PUT OUT / AWAY" if ctr else "BUY / USE"], ["B", "CLOSE"]])
	settle()
