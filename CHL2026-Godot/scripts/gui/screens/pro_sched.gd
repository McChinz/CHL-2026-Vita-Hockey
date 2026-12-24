# Be a Pro's schedule app (gui.h: "pro|sched"): twenty games a page in two columns - the game, its date, the opponent
# in his colours, how it went (W or L, the score, your points) or NEXT for the one coming up. L / R or the arrows turn
# the page, B goes back to the phone.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	var jc := GuiKit.hexc(d.get("jc", "#c8102e"))
	GuiKit.wash(self)
	GuiKit.header(self, "SCHEDULE", "%s   |   %s   |   80 GAMES" % [d.get("team", ""), d.get("rec", "")], "CASH", String(d.get("cash", "")), jc.lightened(0.35))
	back_id = "ph:close"; start_id = "ph:exit"; l_id = "sch:-"; r_id = "sch:+"
	var rows: Array = d.get("rows", []); var gap := 20.0; var cw := (GuiKit.W - 2 * GuiKit.M - gap) / 2; var rh := 42.0; var top := 124.0
	for k in rows.size():
		var q: Dictionary = rows[k]; var c := k / 10; var r := k % 10; var x := GuiKit.M + c * (cw + gap); var y := top + r * (rh + 6)
		var nx := bool(q.get("next", false))
		var p := GuiKit.panel(self, Rect2(x, y, cw, rh), Color(0.06, 0.1, 0.2, 0.9) if nx else Color(0.03, 0.05, 0.1, 0.72), 8); _anim.append(p)
		if nx: var bar := ColorRect.new(); bar.color = GuiKit.ACC; bar.size = Vector2(5, rh); p.add_child(bar)
		GuiKit.text_at(p, "G%d" % int(q.g), 14, 10, 50, 15, GuiKit.FAINT, 800)
		GuiKit.text_at(p, String(q.get("date", "")), 62, 10, 90, 15, GuiKit.DIM, 700)
		var chip := GuiKit.panel(p, Rect2(156, 8, 52, rh - 16), GuiKit.hexc(q.get("oc", "")), 6)
		GuiKit.text_at(chip, String(q.get("ab", "")), 0, 3, 52, 15, GuiKit.hexc(q.get("os", "#ffffff"), Color.WHITE), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.fit_at(p, String(q.get("opp", "")), 220, 9, cw * 0.42, 17, Color.WHITE, 800)
		if q.has("res"):
			var w := bool(q.get("w", false)); var me := String(q.get("me", ""))
			GuiKit.text_at(p, String(q.res), cw - 210, 9, 96, 17, Color("#4ade80") if w else Color("#f87171"), 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
			if me != "": GuiKit.text_at(p, me, cw - 106, 10, 92, 15, Color("#fde68a"), 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
		elif nx: GuiKit.text_at(p, "NEXT", cw - 106, 9, 92, 17, GuiKit.ACC, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
	var pg := int(d.get("pg", 0)); var pages := int(d.get("pages", 1)); var by := top + 10 * (rh + 6) + 14
	GuiKit.text_at(self, "PAGE %d / %d" % [pg + 1, pages], 0, by + 10, GuiKit.W, 16, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	button(Rect2(GuiKit.M, by, 200, 44), "sch:-", "< PREV", Color("#334155"), pg > 0, 18)
	button(Rect2(GuiKit.W - GuiKit.M - 200, by, 200, 44), "sch:+", "NEXT >", Color("#334155"), pg < pages - 1, 18)
	var bk := button(Rect2(GuiKit.W / 2 - 120, by + 52, 240, 42), "ph:close", "BACK"); first = bk
	GuiKit.prompts(self, [["L", "PREV"], ["R", "NEXT"], ["B", "BACK"]])
	settle()
