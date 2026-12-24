# Ultimate Franchise: pick an opponent (gui.h: "ut|utopp") - three tall tiles, each club's colours at the top with how
# hard it is, its city and nickname, its overall big, what a win and a loss pay. Pressing one plays it.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	GuiKit.wash(self)
	GuiKit.header(self, "PICK AN OPPONENT", "YOUR TEAM OVR %s   |   WIN THE REWARD, A QUARTER OF IT FOR A LOSS, +10 A GOAL" % str(d.get("ovr", "")), "COINS", String(d.get("coins", "")))
	back_id = "ut:hub"
	var opp: Array = d.get("opp", []); var gap := 28.0; var tw := (GuiKit.W - 2 * GuiKit.M - 2 * gap) / 3; var ty := 136.0; var th := 440.0
	for i in opp.size():
		var o: Dictionary = opp[i]; var x := GuiKit.M + i * (tw + gap)
		var c0 := GuiKit.hexc(o.get("c0", "")); var c1 := GuiKit.hexc(o.get("c1", "#ffffff")); var dc := GuiKit.hexc(o.get("dc", ""))
		var t := tile(Rect2(x, ty, tw, th), String(o.id), dc)
		var band := GuiBand.new(); band.c0 = c0; band.c1 = c1; band.size = Vector2(tw, 170); t.add_child(band)
		var chip := GuiKit.panel(t, Rect2(20, 18, 110, 30), dc, 15); GuiKit.text_at(chip, String(o.get("diff", "")), 0, 4, 110, 16, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, String(o.get("city", "")), 22, 84, tw - 44, 18, c1, 800)
		GuiKit.text_at(t, String(o.get("nick", "")), 22, 106, tw - 44, 44, Color.WHITE, 900, true)
		GuiKit.text_at(t, "OVR", 0, 190, tw, 16, GuiKit.DIM, 700, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, str(o.get("ovr", "")), 0, 206, tw, 96, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, "WIN  +%s COINS" % str(o.get("win", "")), 0, 330, tw, 22, GuiKit.GOLD, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, "LOSS  +%s   (+10 A GOAL)" % str(o.get("loss", "")), 0, 362, tw, 16, GuiKit.DIM, 700, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, "PLAY", 0, 398, tw, 20, dc.lightened(0.4), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	button(Rect2(GuiKit.W / 2 - 120, ty + th + 22, 240, 46), "ut:hub", "BACK")
	GuiKit.prompts(self, [["A", "PLAY"], ["B", "BACK"]])
	settle()
