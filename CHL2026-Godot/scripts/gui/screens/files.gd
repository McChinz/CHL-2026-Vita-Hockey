# The save files - Ultimate Franchise's teams, Be a Pro's careers (gui.h: "ut|utslots", "pro|proslots"): three big
# tiles side by side. A saved one shows its club's colours at the top, its name, its overall big, what it's done; an
# empty one a + to start a new one. DELETE under each saved one (or X on it) - the game asks first.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; var ut := String(d.get("mode", "")) == "ut"
	GuiKit.wash(self)
	GuiKit.header(self, "ULTIMATE FRANCHISE" if ut else "BE A PRO", "CHOOSE A SAVE FILE" if ut else "CHOOSE A CAREER", "", "", GuiKit.ACC)
	back_id = "ut:quit" if ut else "nav:modes"
	var slots: Array = d.get("slots", []); var gap := 28.0; var tw := (GuiKit.W - 2 * GuiKit.M - 2 * gap) / 3; var ty := 140.0; var th := 400.0
	for i in slots.size():
		var s: Dictionary = slots[i]; var x := GuiKit.M + i * (tw + gap); var on := bool(s.get("on", false))
		var c0 := GuiKit.hexc(s.get("c0", s.get("jc", "#2563eb"))); var c1 := GuiKit.hexc(s.get("c1", s.get("js", "#ffffff")))
		var id := ("uslot:%d" if ut else "pslot:%d") % i
		var t := tile(Rect2(x, ty, tw, th), id, c0 if on else Color("#7aa7ff"))
		if on:
			var band := GuiBand.new(); band.c0 = c0; band.c1 = c1; band.position = Vector2(0, 0); band.size = Vector2(tw, 130); t.add_child(band)
			GuiKit.text_at(t, "FILE %d" % (i + 1), 22, 14, tw - 44, 15, Color(1, 1, 1, 0.8), 800)
			if not ut and int(s.get("num", 0)) > 0: GuiKit.text_at(t, "#%d" % int(s.num), 22, 40, tw - 44, 64, Color(1, 1, 1, 0.92), 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
			GuiKit.text_at(t, String(s.get("nm", "")), 22, 146, tw - 44, 34, GuiKit.INK, 900, true)
			if ut:
				GuiKit.text_at(t, "TEAM OVR", 22, 196, tw - 44, 14, GuiKit.DIM, 700)
				GuiKit.text_at(t, str(s.get("ovr", "")), 22, 210, tw - 44, 72, Color.WHITE, 900, true)
				_line(t, 300, tw, "RECORD", String(s.get("rec", "")))
				_line(t, 326, tw, "CARDS", str(s.get("cards", 0)))
				_line(t, 352, tw, "COINS", String(s.get("coins", "")))
			else:
				var ret := bool(s.get("retired", false))
				GuiKit.text_at(t, "RETIRED" if ret else String(s.get("team", "")), 22, 186, tw - 44, 18, c0.lightened(0.45), 800)
				GuiKit.text_at(t, "OVR", 22, 214, tw - 44, 14, GuiKit.DIM, 700)
				GuiKit.text_at(t, str(s.get("ovr", "")), 22, 228, tw - 44, 72, Color.WHITE, 900, true)
				_line(t, 318, tw, "AGE", str(s.get("age", "")))
				_line(t, 344, tw, "SEASON", str(s.get("season", "")))
				var ti := int(s.get("titles", 0)); _line(t, 370, tw, "CHAMPIONSHIPS", str(ti))
			button(Rect2(x + tw / 2 - 80, ty + th + 16, 160, 40), ("udel:%d" if ut else "pdel:%d") % i, "DELETE", Color("#7f1d1d"), true, 16)
			x_for[id] = ("udel:%d" if ut else "pdel:%d") % i
		else:
			var plus := GuiPlus.new(); plus.position = Vector2(tw / 2 - 44, 110); plus.size = Vector2(88, 88); t.add_child(plus)
			GuiKit.text_at(t, "FILE %d" % (i + 1), 0, 226, tw, 16, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
			GuiKit.text_at(t, "NEW TEAM" if ut else "NEW CAREER", 0, 250, tw, 34, GuiKit.INK, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
			GuiKit.text_at(t, "Name your club and open your first packs" if ut else "Create your player, then the draft", 20, 296, tw - 40, 16, GuiKit.DIM, 600, false, HORIZONTAL_ALIGNMENT_CENTER)
	if d.has("hof"): GuiKit.text_at(self, String(d.hof), GuiKit.M, 612, 700, 15, GuiKit.DIM, 700)
	GuiKit.prompts(self, [["A", "SELECT"], ["X", "DELETE"], ["B", "BACK"]])
	settle()

func _line(t: Control, y: float, tw: float, k: String, v: String) -> void:
	GuiKit.text_at(t, k, 22, y, tw * 0.55, 15, GuiKit.DIM, 700)
	GuiKit.text_at(t, v, tw * 0.45, y, tw * 0.55 - 22, 17, GuiKit.INK, 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
