# Ultimate Franchise's shop (gui.h: "ut|utpacks"): the five packs as tall tiles - the pack itself, its odds, how many
# you own, its price (pressing buys it: it goes to the inventory) - then the inventory, more cap space, back.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	GuiKit.wash(self)
	GuiKit.header(self, "SHOP", "PACKS GO TO YOUR INVENTORY   |   SALARY CAP %s (PAYROLL %s)" % [d.get("cap", ""), d.get("pay", "")], "COINS", String(d.get("coins", "")))
	back_id = "ut:hub"
	var packs: Array = d.get("packs", []); var gap := 18.0; var n := packs.size(); var tw := (GuiKit.W - 2 * GuiKit.M - gap * (n - 1)) / maxf(1, n); var ty := 128.0; var th := 452.0
	for i in n:
		var p: Dictionary = packs[i]; var x := GuiKit.M + i * (tw + gap); var col := GuiKit.hexc(p.get("col", "")); var can := bool(p.get("can", false))
		var t := tile(Rect2(x, ty, tw, th), String(p.id), col, true)
		var pk := GuiPack.new(); pk.col = col; pk.nm = String(p.get("n", "")); pk.cards = int(p.get("k", 5)); var pw := tw * 0.62; pk.size = Vector2(pw, pw * 1.45); pk.position = Vector2((tw - pw) / 2, 18); t.add_child(pk)
		var y := 18 + pw * 1.45 + 14
		GuiKit.text_at(t, "%s PACK" % String(p.get("n", "")), 0, y, tw, 22, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, String(p.get("odds1", "")), 8, y + 32, tw - 16, 13, Color("#cbd5e1"), 600, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, String(p.get("odds2", "")), 8, y + 50, tw - 16, 13, GuiKit.DIM, 600, false, HORIZONTAL_ALIGNMENT_CENTER)
		if p.has("nhl"): GuiKit.text_at(t, String(p.nhl), 8, y + 70, tw - 16, 13, Color("#fbbf24"), 700, false, HORIZONTAL_ALIGNMENT_CENTER)
		if int(p.get("own", 0)) > 0: GuiKit.text_at(t, "IN INVENTORY: %d" % int(p.own), 0, th - 82, tw, 14, Color("#fbbf24"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		var pr := GuiKit.panel(t, Rect2(14, th - 56, tw - 28, 40), Color(col, 0.55) if can else Color(0.2, 0.24, 0.3, 0.6), 20)
		GuiKit.text_at(pr, "BUY  %s" % String(p.get("price", "")), 0, 7, tw - 28, 19, Color.WHITE if can else GuiKit.FAINT, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	var by := ty + th + 20; var bw := 280.0; var cx := GuiKit.W / 2
	var ni := int(d.get("ninv", 0))
	button(Rect2(cx - bw * 1.5 - 24, by, bw, 46), "ut:inv", "INVENTORY" + (" (%d)" % ni if ni > 0 else ""), Color("#16a34a"))
	button(Rect2(cx - bw / 2, by, bw, 46), "ut:cap", "CAP +%s   %s" % [d.get("capStep", ""), d.get("capCost", "")], Color("#0e7490") if bool(d.get("capCan", false)) else Color("#334155"), true, 18)
	button(Rect2(cx + bw / 2 + 24, by, bw, 46), "ut:hub", "BACK")
	GuiKit.prompts(self, [["A", "BUY"], ["B", "BACK"]])
	settle()
