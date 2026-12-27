# A game's result (gui.h: "menu|result" - menu.cpp menuGui): YOU WIN! or YOU LOSE (and a shootout), the two teams and
# the score big, the goals period by period, the shots and each goalie's save percentage (or your own game), what it
# paid, then on: CONTINUE, or PLAY AGAIN / MODES for Quick Play.
extends GuiScreen

func build(dd: Dictionary) -> void:
	d = dd; back_id = ""
	GuiKit.wash(self)
	var wn := bool(d.get("win", false)); var M := GuiKit.M; var W := GuiKit.W
	var hc := Color("#7CFC9A") if wn else Color("#ff5252")
	var tl := GuiKit.text_at(self, "YOU WIN!" if wn else "YOU LOSE", 0, 22, W, 64, hc, 900, true, HORIZONTAL_ALIGNMENT_CENTER); _anim.append(tl)
	if bool(d.get("so", false)): GuiKit.text_at(self, "DECIDED IN A SHOOTOUT", 0, 96, W, 18, Color("#ffb300"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	# the score: each team's name, its goals, a dash between
	var p := GuiKit.panel(self, Rect2(M + 120, 130, W - 2 * M - 240, 150), Color(0.03, 0.05, 0.1, 0.82), 16); _anim.append(p)
	var pw := p.size.x
	GuiKit.fit_at(p, String(d.get("hn", "")), 24, 22, pw * 0.36, 26, Color("#93c5fd"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.fit_at(p, String(d.get("an", "")), pw * 0.64 - 24, 22, pw * 0.36, 26, Color("#fca5a5"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(p, str(int(d.get("hs", 0))), 24, 54, pw * 0.36, 76, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(p, str(int(d.get("as", 0))), pw * 0.64 - 24, 54, pw * 0.36, 76, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(p, "FINAL", 0, 64, pw, 18, GuiKit.DIM, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	var pg: Array = d.get("pg", [])
	if pg.size() == 2:   # (the goals by period, under FINAL)
		var n: int = (pg[0] as Array).size(); var cw := 44.0; var x0 := pw / 2 - n * cw / 2
		for k in n:
			GuiKit.text_at(p, ["1", "2", "3", "OT"][mini(k, 3)], x0 + k * cw, 92, cw, 12, GuiKit.FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
			GuiKit.text_at(p, "%d-%d" % [int(pg[0][k]), int(pg[1][k])], x0 + k * cw, 108, cw, 15, GuiKit.INK, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	# the numbers
	var rows := [["SHOTS ON NET", str(int(d.get("hsh", 0))), str(int(d.get("ash", 0)))], ["GOALIE SV%", String(d.get("hsv", "")), String(d.get("asv", ""))]]
	if d.has("you"): var y: Dictionary = d.you; rows.append(["YOU", "%d G  %d A" % [int(y.get("g", 0)), int(y.get("a", 0))], "%d SOG  %d HITS" % [int(y.get("sog", 0)), int(y.get("hits", 0))]])
	var ry := 296.0
	for r in rows:
		var q: Array = r; var you: bool = q[0] == "YOU"
		var rp := GuiKit.panel(self, Rect2(M + 120, ry, W - 2 * M - 240, 52), Color(0.03, 0.05, 0.1, 0.7), 10); _anim.append(rp)
		GuiKit.text_at(rp, q[0], 0, 16, rp.size.x, 14, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		for s in 2: GuiKit.fit_at(rp, q[1 + s], 24 if s == 0 else rp.size.x * 0.64 - 24, 10, rp.size.x * 0.36, 24 if not you else 18, Color("#ffd54a") if you else Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		ry += 60
	if d.has("pay"): GuiKit.text_at(self, String(d.pay), 0, ry + 6, W, 20, GuiKit.GOLD, 900, false, HORIZONTAL_ALIGNMENT_CENTER); ry += 36
	var btns: Array = d.get("btns", []); var bw := 320.0; var bx := W / 2 - (btns.size() * bw + (btns.size() - 1) * 20) / 2
	for i in btns.size():
		var e: Dictionary = btns[i]; button(Rect2(bx + i * (bw + 20), ry + 10, bw, 58), String(e.id), String(e.t), GuiKit.hexc(String(e.get("c", ""))), true, 22)
	GuiKit.prompts(self, [["A", "SELECT"]])
	settle()
