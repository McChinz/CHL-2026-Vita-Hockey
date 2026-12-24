# Ultimate Franchise's training camp (gui.h: "ut|utcamp"): the card picked for camp on the left; on the right what
# it can work on - each stat group as a row with its average now and after (pressing one sends him: 3 games away
# from the lineup) - or, with him away, which group and how many games are left. No card picked: how to pick one.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd
	GuiKit.wash(self)
	GuiKit.header(self, "TRAINING CAMP", "3 GAMES AWAY FROM THE LINEUP  |  ONE STAT GROUP IMPROVES  |  ONCE PER PLAYER PER RARITY", "COINS", String(d.get("coins", "")), Color("#4ade80"))
	back_id = "ut:hub"
	var by := 600.0; var bw := 280.0
	if not d.has("card"):
		var p := GuiKit.panel(self, Rect2(GuiKit.W / 2 - 400, 230, 800, 150), GuiKit.GLASS, 12); _anim.append(p)
		GuiKit.text_at(p, "PICK A PLAYER", 0, 24, 800, 30, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(p, "MY ROSTER  >  A CARD  >  TRAINING CAMP", 0, 68, 800, 18, Color("#5eead4"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.para_at(p, "Upgrade a card's rarity and it can go to camp again. Grind any card - even an AHL depth guy - to the top.", 60, 100, 680, 15, 2).horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		button(Rect2(GuiKit.W / 2 - bw - 12, by, bw, 46), "ut:roster", "MY ROSTER", Color("#16a34a"))
		button(Rect2(GuiKit.W / 2 + 12, by, bw, 46), "ut:hub", "BACK")
		GuiKit.prompts(self, [["A", "SELECT"], ["B", "BACK"]]); settle(); return
	var cw := 250.0; var cc := GuiCard.new(); cc.c = d.card; cc.size = Vector2(cw, cw * 1.4); cc.position = Vector2(GuiKit.M, 140); add_child(cc); _anim.append(cc)
	var rx := GuiKit.M + cw + 44; var rw := GuiKit.W - GuiKit.M - rx; var y := 138.0
	GuiKit.fit_at(self, "%s   |   %s   |   OVR %s" % [d.get("pnm", ""), d.get("rar", ""), str(d.card.get("ovr", ""))], rx, y, rw, 26, Color.WHITE, 900, true); y += 44
	var ok := bool(d.get("ok", false)); var away := d.has("at")
	if away: GuiKit.text_at(self, "AT CAMP: %s   |   %d GAME%s LEFT" % [d.at, int(d.left), "S" if int(d.left) > 1 else ""], rx, y, rw, 19, Color("#5eead4"), 800)
	else: GuiKit.para_at(self, "CHOOSE WHAT HE WORKS ON  (+%d TO EVERY STAT IN THE GROUP AT %s)" % [int(d.get("amt", 0)), d.get("rar", "")] if ok else String(d.get("why", "")), rx, y, rw, 16, 2, Color("#cbd5e1") if ok else Color("#ff9a7a"), 700)
	y += 40
	GuiKit.text_at(self, "TRAINED AT: %s" % d.get("trained", ""), rx, y, rw, 14, GuiKit.DIM, 700); y += 34
	var gs: Array = d.get("groups", [])
	for g in gs.size():
		var q: Dictionary = gs[g]; var cur := away and int(d.get("atG", -1)) == g
		var t := tile(Rect2(rx, y, rw, 62), String(q.id), Color("#2dd4bf") if cur else Color("#4ade80"), ok, Color(0.06, 0.24, 0.22, 0.85) if cur else GuiKit.GLASS)
		GuiKit.text_at(t, String(q.n), 22, 16, rw * 0.5, 22, GuiKit.INK, 900, true)
		GuiKit.text_at(t, str(q.now), rw - 240, 14, 70, 26, GuiKit.DIM, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
		GuiKit.text_at(t, ">", rw - 160, 14, 40, 26, GuiKit.FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(t, str(q.to), rw - 110, 14, 80, 26, Color("#4ade80"), 900, true, HORIZONTAL_ALIGNMENT_LEFT)
		y += 74
	button(Rect2(GuiKit.W / 2 - bw - 12, by, bw, 46), "ut:roster", "MY ROSTER", Color("#334155"))
	button(Rect2(GuiKit.W / 2 + 12, by, bw, 46), "ut:hub", "BACK")
	GuiKit.prompts(self, [["A", "TRAIN"], ["B", "BACK"]])
	settle()
