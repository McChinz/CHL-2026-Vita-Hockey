# Ultimate Franchise's hub (gui.h: "ut|main"): on the left a big PLAY GAME tile in the club's colours, the rest as a
# grid of tiles under it (the cup, the roster, camp, the shop, the inventory, settings, the main menu); on the right the
# top three cards of the lineup in a fan, the team's overall, whether the lineup's ready, the next even match.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	var c0 := GuiKit.hexc(d.get("c0", "#2563eb")); var c1 := GuiKit.hexc(d.get("c1", "#ffffff"))
	GuiKit.wash(self)
	GuiKit.header(self, String(d.get("nm", "")), "ULTIMATE FRANCHISE   |   RECORD %s   |   %d CARDS" % [d.get("rec", ""), int(d.get("ncards", 0))], "COINS", String(d.get("coins", "")), c0.lightened(0.3))
	back_id = "ut:quit"
	var items: Array = d.get("items", []); var x0 := GuiKit.M; var lw := 560.0; var y := 128.0
	# PLAY GAME, big
	if items.size() > 0:
		var it: Dictionary = items[0]
		var t := tile(Rect2(x0, y, lw, 150), it.id, c0)
		var band := GuiBand.new(); band.c0 = c0; band.c1 = c1; band.size = Vector2(lw, 150); band.modulate.a = 0.85; t.add_child(band)
		GuiKit.text_at(t, String(it.t), 26, 34, lw - 52, 50, Color.WHITE, 900, true)
		GuiKit.text_at(t, String(it.s), 28, 96, lw - 56, 18, Color(1, 1, 1, 0.85), 700)
		y += 166
	# the rest, three to a row; MAIN MENU (the last) a plain button under them (B does it too)
	var gw := (lw - 2 * 14.0) / 3; var gh := 112.0; var n := items.size() - 1
	for k in range(1, n):
		var it: Dictionary = items[k]; var col := (k - 1) % 3; var row := (k - 1) / 3
		var r := Rect2(x0 + col * (gw + 14), y + row * (gh + 14), gw, gh)
		var t := tile(r, it.id, GuiKit.hexc(it.get("acc", ""), GuiKit.ACC))
		GuiKit.fit_at(t, String(it.t), 16, 14, gw - 32, 21, GuiKit.INK, 900, true)
		var s := String(it.get("s", "")); if s != "": GuiKit.para_at(t, s, 16, 46, gw - 32, 13, 2)
		if it.has("badge"):
			var b := GuiKit.panel(t, Rect2(gw - 16 - 84, gh - 34, 84, 24), Color(GuiKit.hexc(it.get("acc", "")), 0.35), 12)
			GuiKit.text_at(b, String(it.badge), 0, 2, 84, 13, Color.WHITE, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	if n >= 1:
		var last: Dictionary = items[n]; var rows := (n - 2) / 3 + 1
		button(Rect2(x0, y + rows * (gh + 14) + 4, 200, 44), String(last.id), String(last.t), Color("#475569"), true, 17)
	# the right: the top of the lineup
	var rx := 660.0; var rw := GuiKit.W - GuiKit.M - rx
	GuiKit.text_at(self, "TOP OF THE LINEUP", rx, 124, rw, 16, GuiKit.ACC, 800)
	var best: Array = d.get("best", []); var cw := 150.0; var ch := cw * 1.4; var order := [1, 0, 2]
	var glow := GuiGlow.new(); glow.col = c0; glow.position = Vector2(rx, 150); glow.size = Vector2(rw, ch + 70); add_child(glow)
	for i in best.size():
		var k: int = order[i]; var w2 := cw * (1.1 if i == 0 else 0.92); var h2 := w2 * 1.4
		var cc := GuiCard.new(); cc.c = best[i]; cc.size = Vector2(w2, h2)
		cc.position = Vector2(rx + rw / 2 + (k - 1) * cw * 1.08 - w2 / 2, 160 + (0.0 if i == 0 else cw * 0.12)); cc.z_index = 2 if i == 0 else 1
		add_child(cc); _anim.append(cc)
	# the team: its overall, the lineup, the next match
	var py := 160 + ch * 1.1 + 34
	var pl := GuiKit.panel(self, Rect2(rx, py, rw, 92), Color(0.02, 0.04, 0.09, 0.72), 10); _anim.append(pl)
	GuiKit.text_at(pl, "TEAM OVR", 22, 12, 160, 14, GuiKit.DIM, 700)
	GuiKit.text_at(pl, str(d.get("ovr", "")), 22, 28, 160, 50, Color.WHITE, 900, true)
	var ready := bool(d.get("ready", false))
	GuiKit.text_at(pl, "LINEUP READY" if ready else "LINEUP INCOMPLETE", 190, 16, rw - 210, 18, Color("#7CFC9A") if ready else Color("#ff9a7a"), 800)
	if d.has("next"):
		GuiKit.text_at(pl, "NEXT EVEN MATCH", 190, 44, rw - 210, 13, GuiKit.DIM, 700)
		GuiKit.text_at(pl, String(d.next), 190, 60, rw - 210, 16, GuiKit.INK, 800)
	GuiKit.prompts(self, [["A", "SELECT"], ["B", "MAIN MENU"]])
	settle()
