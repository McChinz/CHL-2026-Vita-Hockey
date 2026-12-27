# The settings (gui.h: "menu|settings" - menu.cpp menuGui): a row each - its title and the line about it at the left,
# what it's set to at the right: a switch (A flips it), a choice of two or three (A moves along), the volumes (- and
# +), the rules and the display (three switches each). Saved as they change.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = String(d.get("back", "nav:modes"))
	GuiKit.wash(self)
	GuiKit.header(self, "SETTINGS", "CONTROLS, CAMERA, SOUND AND THE RULES")
	var rows: Array = d.get("rows", []); var y := 120.0; var M := GuiKit.M; var W := GuiKit.W - 2 * M; var cw := 430.0
	for r in rows:
		var q: Dictionary = r; var k := String(q.get("k", "")); var h := 50.0 if k == "sl" else 64.0
		var p := GuiKit.panel(self, Rect2(M, y, W, h - 6), Color(0.03, 0.05, 0.1, 0.72), 10); _anim.append(p)
		GuiKit.text_at(p, String(q.get("t", "")), 18, 6 if k != "sl" else 12, W - cw - 40, 18, Color.WHITE, 900)
		if q.has("d"): GuiKit.fit_at(p, String(q.d), 18, 32, W - cw - 40, 13, GuiKit.DIM, 600)
		var cx := M + W - cw - 10; var cy := y + 6
		match k:
			"sw":
				var on := bool(q.get("on", false)); var t := tile(Rect2(cx + cw - 200, cy, 200, h - 18), String(q.id), Color("#2dd4bf") if on else Color("#475569"), true, Color(0.18, 0.83, 0.75, 0.85) if on else Color(1, 1, 1, 0.1))
				GuiKit.text_at(t, "ON" if on else "OFF", 0, (h - 18) / 2 - 12, 200, 17, Color("#063b36") if on else Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
			"seg":
				var opts: Array = q.get("opts", []); var sel := int(q.get("sel", 0)); var t := tile(Rect2(cx, cy, cw, h - 18), String(q.id), GuiKit.ACC, true, Color(1, 1, 1, 0.08))
				var sw := cw / maxf(1, opts.size())
				for i in opts.size():
					if i == sel: GuiKit.panel(t, Rect2(i * sw + 3, 3, sw - 6, h - 24), Color.WHITE, 16)
					GuiKit.fit_at(t, String(opts[i]), i * sw + 6, (h - 18) / 2 - 10, sw - 12, 14, Color("#0b1220") if i == sel else GuiKit.DIM, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
			"sl":
				var v := int(q.get("v", 0)); var id := String(q.id)
				var mn := tile(Rect2(cx, cy - 2, 52, h - 14), id + "-", Color("#475569")); GuiKit.text_at(mn, "-", 0, 2, 52, 24, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
				var pl := tile(Rect2(cx + cw - 52, cy - 2, 52, h - 14), id + "+", Color("#475569")); GuiKit.text_at(pl, "+", 0, 2, 52, 24, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
				var tr := GuiKit.panel(self, Rect2(cx + 66, cy + (h - 14) / 2 - 6, cw - 200, 10), Color(1, 1, 1, 0.12), 5)
				GuiKit.panel(tr, Rect2(0, 0, (cw - 200) * v / 100.0, 10), Color("#2dd4bf"), 5)
				GuiKit.text_at(self, str(v) if v > 0 else "OFF", cx + cw - 128, cy + 4, 60, 17, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
			"multi":
				var sws: Array = q.get("sws", []); var sw := (cw - 2 * 10) / 3.0
				for i in sws.size():
					var e: Dictionary = sws[i]; var on := bool(e.get("on", false))
					var t := tile(Rect2(cx + i * (sw + 10), cy, sw, h - 18), String(e.id), Color("#16a34a") if on else Color("#475569"), true, Color(0.09, 0.64, 0.29, 0.8) if on else Color(1, 1, 1, 0.08))
					GuiKit.fit_at(t, String(e.get("lb", "")), 6, (h - 18) / 2 - 10, sw - 12, 13, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
		y += h
	button(Rect2(GuiKit.W / 2 - 130, y + 8, 260, 46), back_id, "BACK")
	GuiKit.prompts(self, [["A", "CHANGE"], ["B", "BACK"]])
	settle()
