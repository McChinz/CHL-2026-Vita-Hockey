# Quick Play (gui.h: "menu|quick") and a mode that isn't here yet ("menu|soon"): a title, a line or two, the big
# choices, back to the modes.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = String(d.get("back", "nav:modes"))
	GuiKit.wash(self)
	var soon := d.has("title")
	GuiKit.header(self, String(d.get("title", "QUICK PLAY")), String(d.get("sub", "ONE EXHIBITION GAME  |  NO PROGRESS SAVED  |  SAME 3V3 GAME, SAME RINKS, RANDOM TEAMS")))
	if soon:
		GuiKit.para_at(self, String(d.get("sub2", "")), GuiKit.M, 150, 700, 20, 2, GuiKit.DIM)
	else:
		var btns: Array = d.get("btns", []); var w := 520.0; var x := GuiKit.M
		for i in btns.size():
			var e: Dictionary = btns[i]; var c := GuiKit.hexc(String(e.get("c", "")))
			var t := tile(Rect2(x + i * (w + 28), 170, w, 300), String(e.id), c, bool(e.get("on", true)))
			var band := GuiBand.new(); band.c0 = c; band.c1 = c.lightened(0.3); band.size = Vector2(w, 150); t.add_child(band)
			GuiKit.text_at(t, "PLAY AS", 26, 168, w - 52, 22, GuiKit.DIM, 800)
			GuiKit.text_at(t, String(e.t).replace("PLAY AS ", ""), 26, 192, w - 52, 58, Color.WHITE, 900, true)
			if e.has("s"): GuiKit.text_at(t, String(e.s), 26, 258, w - 52, 16, GuiKit.GOLD, 800)
	button(Rect2(GuiKit.M, 520, 260, 50), back_id, "MODES")
	GuiKit.prompts(self, [["A", "SELECT"], ["B", "BACK"]])
	settle()
