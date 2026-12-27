# Ultimate Franchise: the roster (gui.h: "ut|utroster" - ut_draw.cpp utGui). At the left the three lines (LW, C, RW)
# and the two goalies, each card in its slot with its salary - the one picked lit, the one being replaced glowing -
# and the team's overall and payroll against the cap; at the right the cards that fit the picked slot, eight to a
# page, each tagged with where it plays, its salary, or (selling) what it's worth. Picking a filled slot opens its
# card's options; an empty one goes straight to the cards that fit it. L / R turn the page.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ut:hub"; l_id = "ut:prev"; r_id = "ut:next"
	GuiKit.wash(self)
	GuiKit.header(self, "MY ROSTER", String(d.get("sub", "")), "COINS", String(d.get("coins", "")))
	var M := GuiKit.M; var top := 128.0; var rowH := 172.0; var ch := rowH - 34.0; var cw := ch / 1.4; var cg := 10.0
	var slots: Array = d.get("slots", [])
	for i in slots.size():
		var e: Dictionary = slots[i]; var g := i >= 9; var col := 3 if g else i % 3; var row := i - 9 if g else i / 3
		var x0 := M + col * (cw + cg) + (16.0 if g else 0.0); var y0 := top + row * rowH
		GuiKit.text_at(self, String(e.get("lab", "")), x0, y0, cw, 13, GuiKit.ACC if col == 0 and not g else (Color("#93c5fd") if g else Color("#cbd5e1")), 900)
		if e.has("sal"): GuiKit.text_at(self, String(e.sal), x0, y0, cw, 12, Color("#86efac"), 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
		var sel := e.has("sel"); var sw := e.has("swap")
		var t := tile(Rect2(x0, y0 + 20, cw, ch), String(e.id), Color("#fbbf24") if sel or sw else GuiKit.ACC, true, Color(0, 0, 0, 0)); t.flat_foot = true
		if e.has("card"): var gc := GuiCard.new(); gc.c = e.card; gc.size = Vector2(cw, ch); t.add_child(gc)
		else:
			var em := GuiKit.panel(t, Rect2(2, 2, cw - 4, ch - 4), Color(1, 1, 1, 0.04), 8); (em as Panel).add_theme_stylebox_override("panel", GuiKit.box(Color(1, 1, 1, 0.04), 8, Color(0.58, 0.64, 0.72, 0.5), 2))
			GuiKit.text_at(em, "EMPTY", 0, ch / 2 - 14, cw - 4, 14, GuiKit.FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		if sel or sw:
			var ring := GuiKit.panel(t, Rect2(-4, -4, cw + 8, ch + 8), Color(0, 0, 0, 0), 10); (ring as Panel).add_theme_stylebox_override("panel", GuiKit.box(Color(0.98, 0.75, 0.14, 0.12 if sw else 0.0), 10, Color("#fbbf24"), 4 if sw else 3))
			if sw: var b := GuiKit.panel(t, Rect2(0, ch - 26, cw, 26), Color("#fbbf24"), 0); GuiKit.text_at(b, String(e.swap), 0, 4, cw, 13, Color("#0f172a"), 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	# the team: its overall, the payroll against the cap
	var tx := M + 3 * (cw + cg) + 16; var ty := top + 2 * rowH + 20
	var tp := GuiKit.panel(self, Rect2(tx, ty, cw, ch), Color(0.03, 0.05, 0.1, 0.82), 10); _anim.append(tp)
	GuiKit.text_at(tp, "TEAM OVR", 0, 10, cw, 13, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(tp, str(int(d.get("tovr", 0))), 0, 26, cw, 40, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(tp, "PAYROLL", 0, 80, cw, 11, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.fit_at(tp, String(d.get("pay", "")), 4, 96, cw - 8, 13, Color("#f87171") if bool(d.get("over", false)) else Color("#7CFC9A"), 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(tp, "%d CARDS" % int(d.get("ncards", 0)), 0, 116, cw, 11, GuiKit.FAINT, 700, false, HORIZONTAL_ALIGNMENT_CENTER)
	# the right: the cards that fit
	var rx := M + 4 * (cw + cg) + 48; var rw := GuiKit.W - rx - M
	GuiKit.fit_at(self, String(d.get("ltitle", "")), rx, top - 6, rw, 18, Color.WHITE, 900, true)
	var lst: Array = d.get("list", []); var cols := 4; var lcw := minf((rw - 3 * 16.0) / cols, 138.0); var lch := lcw * 1.4; var lg := (rw - cols * lcw) / (cols - 1)
	for k in lst.size():
		var e: Dictionary = lst[k]; var x0 := rx + (k % cols) * (lcw + lg); var y0 := top + 24 + (k / cols) * (lch + 32)
		var t := tile(Rect2(x0, y0, lcw, lch), String(e.id), GuiKit.hexc(String((e.card as Dictionary).get("rc", "#ffffff"))), true, Color(0, 0, 0, 0)); t.flat_foot = true
		var gc := GuiCard.new(); gc.c = e.card; gc.size = Vector2(lcw, lch); t.add_child(gc)
		var tg := GuiKit.panel(self, Rect2(x0, y0 + lch + 4, lcw, 22), GuiKit.hexc(String(e.get("tb", "#334155"))), 4)
		GuiKit.fit_at(tg, String(e.get("tt", "")), 4, 3, lcw - 8, 12, GuiKit.hexc(String(e.get("tf", "#ffffff"))), 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	if lst.is_empty(): GuiKit.text_at(self, "NO CARDS FOR THIS SLOT YET", rx, top + 200, rw, 20, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	var py := top + 24 + 2 * (lch + 32) + 2; var pg := int(d.get("page", 1)); var pgs := int(d.get("pages", 1))
	button(Rect2(rx, py, 130, 44), "ut:prev", "PREV", Color("#475569"), pg > 1, 17)
	GuiKit.text_at(self, "PAGE %d / %d" % [pg, pgs], rx, py + 10, rw, 17, Color("#cbd5e1"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	button(Rect2(rx + rw - 130, py, 130, 44), "ut:next", "NEXT", Color("#475569"), pg < pgs, 17)
	var ay := py + 52; var abw := (rw - 30) / 4
	var sell := bool(d.get("sell", false))
	button(Rect2(rx, ay, abw, 48), "ut:auto", "AUTO BEST", Color("#16a34a"), true, 16)
	button(Rect2(rx + abw + 10, ay, abw, 48), "ut:sellm", "SELL: ON" if sell else "SELL: OFF", Color("#dc2626") if sell else Color("#334155"), true, 16)
	button(Rect2(rx + 2 * (abw + 10), ay, abw, 48), "ut:dupes", "SELL DUPLICATES", Color("#b45309"), true, 15)
	button(Rect2(rx + 3 * (abw + 10), ay, abw, 48), "ut:hub", "CANCEL" if bool(d.get("swapping", false)) else "BACK", Color("#475569"), true, 16)
	settle()
