# Ultimate Franchise's inventory (gui.h: "ut|utinv"): the packs you own, a tile each - the pack, how many, OPEN
# (pressing opens one: the game's own pack opening takes over) - then the shop and back.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	GuiKit.wash(self)
	GuiKit.header(self, "INVENTORY", "PACKS YOU OWN - OPEN THEM WHENEVER YOU LIKE", "COINS", String(d.get("coins", "")))
	back_id = "ut:hub"
	var packs: Array = d.get("packs", []); var n := maxi(4, packs.size()); var gap := 22.0
	var tw := minf(236.0, (GuiKit.W - 2 * GuiKit.M - gap * (n - 1)) / n); var ty := 140.0; var th := 420.0
	var x0 := (GuiKit.W - (packs.size() * tw + (packs.size() - 1) * gap)) / 2
	if packs.is_empty():
		var p := GuiKit.panel(self, Rect2(GuiKit.W / 2 - 360, 260, 720, 120), GuiKit.GLASS, 12); _anim.append(p)
		GuiKit.text_at(p, "NO PACKS YET", 0, 24, 720, 30, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(p, "Buy them in the shop, or win Road to the Cup", 0, 70, 720, 17, GuiKit.DIM, 600, false, HORIZONTAL_ALIGNMENT_CENTER)
	for i in packs.size():
		var p: Dictionary = packs[i]; var col := GuiKit.hexc(p.get("col", "")); var x := x0 + i * (tw + gap)
		var t := tile(Rect2(x, ty, tw, th), String(p.id), col)
		var pk := GuiPack.new(); pk.col = col; pk.nm = String(p.get("n", "")); pk.cards = int(p.get("k", 5)); var pw := tw * 0.64; pk.size = Vector2(pw, pw * 1.45); pk.position = Vector2((tw - pw) / 2, 22); t.add_child(pk)
		var y := 22 + pw * 1.45 + 16
		GuiKit.text_at(t, "%s PACK" % String(p.get("n", "")), 0, y, tw, 22, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, "x %d" % int(p.get("own", 0)), 0, y + 30, tw, 34, Color("#fbbf24"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		var pr := GuiKit.panel(t, Rect2(16, th - 58, tw - 32, 42), Color(col, 0.6), 21)
		GuiKit.text_at(pr, "OPEN", 0, 8, tw - 32, 20, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	var by := ty + th + 24; var bw := 280.0
	button(Rect2(GuiKit.W / 2 - bw - 12, by, bw, 46), "ut:packs", "SHOP", Color("#334155"))
	button(Rect2(GuiKit.W / 2 + 12, by, bw, 46), "ut:hub", "BACK")
	GuiKit.prompts(self, [["A", "OPEN"], ["B", "BACK"]])
	settle()
