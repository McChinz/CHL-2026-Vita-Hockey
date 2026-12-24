# Ultimate Franchise's Road to the Cup (gui.h: "ut|utcup"). No run: what it is, START A RUN. A run: the two divisions'
# tables (the regular season) or the bracket (the playoffs) on the left; on the right the next game - the opponent in
# its colours, the two overalls, PLAY, the lineup locked for the run - or, when it's over, how it ended.
extends GuiScreen

const GOLD := Color("#d97706")

func build(dd: Dictionary) -> void:
	d = dd
	GuiKit.wash(self); back_id = "ut:hub"
	if not d.has("phase"):
		GuiKit.header(self, "ROAD TO THE CUP", "A SHORT SEASON WITH YOUR CURRENT LINEUP", "COINS", String(d.get("coins", "")), Color("#fbbf24"))
		var w := 900.0; var p := GuiKit.panel(self, Rect2((GuiKit.W - w) / 2, 140, w, 330), GuiKit.GLASS, 14); _anim.append(p)
		var band := GuiBand.new(); band.c0 = GOLD; band.c1 = Color("#fde68a"); band.size = Vector2(w, 8); p.add_child(band)
		var ln := ["16 teams, two divisions of 8. A 20-game season: everyone in your division twice, 6 from the other.",
			"The top 4 in each division make the playoffs: single-game quarterfinal, semifinal and Cup Final.",
			"Every game pays coins like an EVEN match. Win the Cup and 3 STANDARD packs go to your INVENTORY.",
			"Your lineup LOCKS when the run starts and stays that way until it ends. Opponents are rated around your OVR (%s)." % str(d.get("ovr", ""))]
		for i in 4: GuiKit.para_at(p, ln[i], 40, 36 + i * 72, w - 80, 18, 2, Color("#cbd5e1"), 600)
		var bw := 300.0
		button(Rect2(GuiKit.W / 2 - bw - 12, 500, bw, 54), "cup:new", "START A RUN", GOLD, bool(d.get("full", false)), 22)
		button(Rect2(GuiKit.W / 2 + 12, 500, bw, 54), "ut:hub", "BACK", Color("#475569"), true, 22)
		if not bool(d.get("full", false)): GuiKit.text_at(self, "FILL YOUR LINEUP FIRST (MY ROSTER)", 0, 566, GuiKit.W, 15, Color("#ff9a7a"), 700, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.prompts(self, [["A", "SELECT"], ["B", "BACK"]]); settle(); return
	var ph := String(d.phase)
	var sub := "REGULAR SEASON   |   GAME %s / %s   |   RECORD %s" % [str(d.g), str(d.n), d.rec] if ph == "reg" else ("PLAYOFFS   |   %s   |   SEASON %s" % [d.rd, d.rec] if ph == "po" else "RUN OVER   |   SEASON %s" % d.rec)
	GuiKit.header(self, "ROAD TO THE CUP", sub, "COINS", String(d.get("coins", "")), Color("#fbbf24"))
	var lw := 770.0; var top := 124.0; var bot := 668.0
	if d.has("divs"): _tables(d.divs, Rect2(GuiKit.M, top, lw, bot - top))
	elif d.has("bracket"): _bracket(d.bracket, Rect2(GuiKit.M, top, lw, bot - top))
	var rx := GuiKit.M + lw + 24; var rw := GuiKit.W - GuiKit.M - rx
	var rp := GuiKit.panel(self, Rect2(rx, top, rw, bot - top), GuiKit.GLASS, 12); _anim.append(rp)
	if d.has("next"):
		var q: Dictionary = d.next; var c0 := GuiKit.hexc(q.get("c0", "")); var c1 := GuiKit.hexc(q.get("c1", "#ffffff"))
		var band := GuiBand.new(); band.c0 = c0; band.c1 = c1; band.size = Vector2(rw, 120); rp.add_child(band)
		GuiKit.text_at(rp, "NEXT GAME" if ph == "reg" else String(d.rd), 20, 12, rw - 40, 15, c1, 800)
		GuiKit.text_at(rp, String(q.get("city", "")), 20, 38, rw - 40, 17, Color.WHITE, 800)
		GuiKit.fit_at(rp, String(q.get("nick", "")), 20, 58, rw - 40, 38, Color.WHITE, 900, true)
		_kv(rp, 138, rw, "OPPONENT OVR", str(q.get("ovr", ""))); _kv(rp, 176, rw, "YOUR TEAM OVR", str(q.get("mine", "")))
		var pt := tile(Rect2(rx + 16, top + 222, rw - 32, 56), "cup:play", GOLD, true, Color(GOLD, 0.5))
		GuiKit.text_at(pt, "PLAY", 0, 12, rw - 32, 26, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(rp, "LINEUP LOCKED FOR THIS RUN", 20, 300, rw - 40, 14, Color("#fbbf24"), 800)
		var lk: Array = d.get("lock", [])
		for i in lk.size(): GuiKit.fit_at(rp, String(lk[i]), 20, 326 + i * 26, rw - 40, 15, Color("#cbd5e1"), 700)
	else:
		var ch := bool(d.get("champs", false))
		GuiKit.fit_at(rp, "CUP CHAMPIONS!" if ch else "RUN OVER", 20, 30, rw - 40, 40, Color("#fbbf24") if ch else Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		var t := GuiKit.para_at(rp, String(d.get("out", "")), 20, 96, rw - 40, 17, 4, Color("#cbd5e1"), 600); t.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		button(Rect2(rx + 16, top + 200, rw - 32, 52), "cup:new", "NEW RUN", GOLD, bool(d.get("full", false)), 21)
		if ch or int(d.get("ninv", 0)) > 0: button(Rect2(rx + 16, top + 264, rw - 32, 46), "ut:inv", "INVENTORY (%d)" % int(d.get("ninv", 0)), Color("#16a34a"), int(d.get("ninv", 0)) > 0, 18)
	if ph != "done": button(Rect2(rx + 16, bot - 116, rw - 32, 44), "cup:quit", "ABANDON RUN", Color("#7f1d1d"), true, 17)
	button(Rect2(rx + 16, bot - 62, rw - 32, 46), "ut:hub", "BACK")
	if d.has("next") and first: focus_order_first("cup:play")
	GuiKit.prompts(self, [["A", "SELECT"], ["B", "BACK"]])
	settle()

func focus_order_first(id: String) -> void:
	for n in _anim: if n is GuiTile and (n as GuiTile).id == id: first = n

func _kv(p: Control, y: float, w: float, k: String, v: String) -> void:
	GuiKit.text_at(p, k, 20, y + 6, w * 0.6, 15, GuiKit.DIM, 700); GuiKit.text_at(p, v, w * 0.5, y - 4, w * 0.5 - 20, 32, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)

func _tables(divs: Array, r: Rect2) -> void:
	var gap := 18.0; var tw := (r.size.x - gap) / 2
	for dv in divs.size():
		var x := r.position.x + dv * (tw + gap); var p := GuiKit.panel(self, Rect2(x, r.position.y, tw, r.size.y), GuiKit.GLASS, 12); _anim.append(p)
		GuiKit.text_at(p, "NORTH DIVISION" if dv == 1 else "SOUTH DIVISION", 18, 12, tw - 36, 16, GuiKit.ACC, 800)
		GuiKit.text_at(p, "W-L", tw * 0.66, 14, 70, 13, GuiKit.DIM, 700, false, HORIZONTAL_ALIGNMENT_CENTER); GuiKit.text_at(p, "PTS", tw - 70, 14, 52, 13, GuiKit.DIM, 700, false, HORIZONTAL_ALIGNMENT_RIGHT)
		var rows: Array = divs[dv]; var rh := (r.size.y - 52) / 8.0
		for k in rows.size():
			var t: Dictionary = rows[k]; var y := 44 + k * rh; var me := bool(t.get("me", false))
			if me: GuiKit.panel(p, Rect2(6, y, tw - 12, rh - 2), Color(0.98, 0.75, 0.14, 0.16), 6)
			if k == 4: var ln := ColorRect.new(); ln.color = Color(0.95, 0.42, 0.36, 0.6); ln.position = Vector2(12, y - 1); ln.size = Vector2(tw - 24, 2); p.add_child(ln)
			var sw := ColorRect.new(); sw.color = GuiKit.hexc(t.get("c0", "")); sw.position = Vector2(14, y + rh * 0.22); sw.size = Vector2(5, rh * 0.56); p.add_child(sw)
			GuiKit.fit_at(p, "%d. %s" % [k + 1, t.nm], 28, y + (rh - 22) / 2, tw * 0.6 - 28, 16, Color("#fbbf24") if me else GuiKit.INK, 800)
			GuiKit.text_at(p, String(t.rec), tw * 0.66, y + (rh - 22) / 2, 70, 16, Color("#cbd5e1"), 700, false, HORIZONTAL_ALIGNMENT_CENTER)
			GuiKit.text_at(p, str(t.pts), tw - 70, y + (rh - 24) / 2, 52, 18, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)

func _bracket(br: Array, r: Rect2) -> void:
	var p := GuiKit.panel(self, r, GuiKit.GLASS, 12); _anim.append(p)
	var cw := (r.size.x - 64) / 3; var bh := 64.0
	for ri in br.size():
		var rd: Dictionary = br[ri]; var cx := 16 + ri * (cw + 16); var ms: Array = rd.get("m", [])
		GuiKit.text_at(p, String(rd.get("n", "")), cx, 12, cw, 15, GuiKit.ACC, 800)
		for i in ms.size():
			var m: Dictionary = ms[i]; var cy := 44 + (r.size.y - 70) * (i + 0.5) / ms.size() - bh / 2
			var bx := GuiKit.panel(p, Rect2(cx, cy, cw, bh), Color(0.02, 0.04, 0.09, 0.9), 8)
			if not m.has("a"): GuiKit.text_at(bx, "TBD", 0, bh / 2 - 11, cw, 16, GuiKit.FAINT, 700, false, HORIZONTAL_ALIGNMENT_CENTER); continue
			for j in 2:
				var t: Dictionary = m.a if j == 0 else m.b; var y := 6 + j * (bh / 2 - 2); var won := bool(t.get("won", false)); var done := bool(m.get("done", false))
				if bool(t.get("me", false)): GuiKit.panel(bx, Rect2(2, y - 2, cw - 4, bh / 2 - 4), Color(0.98, 0.75, 0.14, 0.18), 5)
				GuiKit.fit_at(bx, String(t.nm), 10, y, cw - 56, 15, GuiKit.FAINT if done and not won else (Color("#fbbf24") if bool(t.get("me", false)) else Color.WHITE), 800)
				if done: GuiKit.text_at(bx, str(t.sc), cw - 44, y - 1, 34, 17, Color.WHITE if won else GuiKit.FAINT, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
	if d.has("champ"): GuiKit.text_at(p, "CHAMPION: %s" % d.champ, 0, r.size.y - 36, r.size.x, 20, Color("#fbbf24"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
