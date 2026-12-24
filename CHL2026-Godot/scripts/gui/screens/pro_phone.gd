# Be a Pro's phone, its home screen (gui.h: "pro|main" with the phone up): over the apartment, out of focus, your
# player at the top - his name, team, overall, what's next, his cash and XP - and every app as a tile in its colours,
# with a red badge where something's waiting. A opens an app, B puts the phone away.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	var jc := GuiKit.hexc(d.get("jc", "#c8102e"))
	GuiKit.wash(self)
	GuiKit.header(self, String(d.get("nm", "")), "%s   |   OVR %s   |   %s" % [d.get("team", ""), str(d.get("ovr", "")), d.get("next", "")], "CASH", String(d.get("cash", "")), jc.lightened(0.35))
	GuiKit.text_at(self, String(d.get("xp", "")), GuiKit.W - GuiKit.M - 220, 86, 220 - 18, 16, Color("#93c5fd"), 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
	back_id = "ph:close"; start_id = "ph:exit"
	var apps: Array = d.get("apps", []); var cols := 6; var gap := 14.0
	var tw := (GuiKit.W - 2 * GuiKit.M - gap * (cols - 1)) / cols; var th := 132.0; var y0 := 132.0
	var last := String(d.get("last", ""))
	for i in apps.size():
		var a: Dictionary = apps[i]; var c := i % cols; var r := i / cols
		var c0 := GuiKit.hexc(a.get("c0", "")); var c1 := GuiKit.hexc(a.get("c1", ""))
		var exit := i == apps.size() - 1
		var t := tile(Rect2(GuiKit.M + c * (tw + gap), y0 + r * (th + gap), tw, th), String(a.id), c1.lightened(0.2), true, Color(0.03, 0.05, 0.1, 0.82) if not exit else Color(0.08, 0.1, 0.14, 0.82))
		if bool(a.get("dim", false)): t.modulate = Color(1, 1, 1, 0.55)
		var ic := GuiIcon.new(); ic.k = int(a.get("k", i)) if not exit else 99; ic.c0 = c0; ic.c1 = c1; ic.size = Vector2(58, 58); ic.position = Vector2(16, 16); t.add_child(ic)
		GuiKit.fit_at(t, String(a.n), 16, th - 44, tw - 32, 18, GuiKit.INK, 900, true)
		if a.has("badge"):
			var b := GuiDot.new(); b.text = String(a.badge); b.position = Vector2(tw - 42, 14); b.size = Vector2(28, 28); t.add_child(b)
		if String(a.id) == last: first = t
	GuiKit.prompts(self, [["A", "OPEN"], ["B", "CLOSE"]])
	settle()
