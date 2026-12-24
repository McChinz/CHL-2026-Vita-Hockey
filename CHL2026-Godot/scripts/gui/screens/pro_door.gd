# Be a Pro's front door (gui.h: "pro|main|door"): game day. Where the season stands (the game, the series, an off day,
# an injury, a contract to sign), tonight's matchup - your team and theirs in their colours, home or away, their
# records - and what you can do: play it, sim it, rest, train, sign. B closes the door.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ad:close"; start_id = "ph:exit"
	var jc := GuiKit.hexc(d.get("jc", "#c8102e"))
	GuiKit.wash(self)
	GuiKit.header(self, "FRONT DOOR", String(d.get("sub2", "")), "CASH", String(d.get("cash", "")), Color("#f87171") if bool(d.get("warn", false)) else jc.lightened(0.35))
	var x := GuiKit.M; var w := 720.0; var y := 130.0
	if d.has("vs"):   # tonight's matchup
		var v: Dictionary = d.vs; var at := bool(v.get("at", false))
		var p := GuiKit.panel(self, Rect2(x, y, w, 150), Color(0.03, 0.05, 0.11, 0.86), 12); _anim.append(p)
		for side in 2:
			var me := side == 0; var cx := 24.0 if me else w - 24.0 - 120
			GuiKit.team_chip(p, Rect2(cx, 22, 120, 64), String(v.get("mab" if me else "oab", "")), GuiKit.hexc(v.get("mc" if me else "oc", "")), GuiKit.hexc(v.get("ms" if me else "os", "#ffffff"), Color.WHITE), 30)
			var al := HORIZONTAL_ALIGNMENT_LEFT if me else HORIZONTAL_ALIGNMENT_RIGHT
			GuiKit.fit_at(p, String(v.get("me" if me else "op", "")), 24.0 if me else w - 24.0 - 280, 96, 280, 20, Color.WHITE, 900, true, al)
			GuiKit.text_at(p, String(v.get("mrec" if me else "orec", "")), 24.0 if me else w - 24.0 - 280, 122, 280, 15, GuiKit.DIM, 800, false, al)
		GuiKit.text_at(p, "AT" if at else "VS", 0, 36, w, 34, GuiKit.ACC, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(p, "AWAY" if at else "HOME", 0, 80, w, 14, GuiKit.FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		y += 170
	var items: Array = d.get("items", [])
	for it in items:
		var big := bool(it.get("big", false)); var h := 74.0 if big else 54.0
		var t := tile(Rect2(x, y, w, h), String(it.id), jc.lightened(0.25) if big else Color("#64748b"))
		GuiKit.text_at(t, String(it.n), 24, (h - (28 if big else 21) * 1.35) / 2, w - 48, 28 if big else 21, Color.WHITE, 900, big)
		if big:
			var g := GuiBadge.new(); g.letter = "A"; g.position = Vector2(w - 48, (h - 26) / 2); g.size = Vector2(26, 26); t.add_child(g)
		y += h + 10
	button(Rect2(x, y + 6, 220, 46), "ad:close", "BACK")
	GuiKit.prompts(self, [["A", "SELECT"], ["B", "CLOSE"]])
	settle()
