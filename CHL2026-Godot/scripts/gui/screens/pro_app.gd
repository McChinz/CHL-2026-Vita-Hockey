# Be a Pro's phone apps and career screens (gui.h: "pro|<screen>"), laid out from what the game sends - one look for
# all of them, EA NHL's: the title and its line at the top (the cash at the right), then columns of glass panels, each
# a stack of items (pro_draw.cpp's proGui writes them):
#   lab        a small grey caption                    big     a big italic word or number (c: its colour)
#   txt        a line (z: its size, c: its colour)     para    words over a few lines (n)
#   kv         a label at the left, a value at the right (c: the value's colour; sub: a grey line under it)
#   bar        a rating or a factor: label, value, a bar filled to f (c), a grey line under it (why)
#   btn        a tile you press (id): its name, a tag at the right (tag, tc), a line under it (sub); on: false greys it
#   row        a table's row: cells [{s, w (of the width), c, al: "r" / "c"}]; hd: the heading; hi: lit; id: pressable
#   chip       a team in its colours (ab, c0, c1) with a name beside it (s)    gap     space (h)
#   bub        a text message (s; me: yours, at the right)                     pill    a row of choices [{id, n, on}]
# Each column: w (of the width; the rest share what's left), acc (its accent bar), title, items; scroll: a long list
# that follows the focus. Foot: buttons along the bottom. back / l / r / start: what B, L, R and START send.
extends GuiScreen

var _tile_h := 200.0

# the playoffs: the East's side from the left, the West's from the right, the final in the middle; each series its two
# teams (their colour along the edge, the games won - or the record, before it starts), lines joining the rounds
class Bracket extends Control:
	var rounds := []
	var final := ""
	var champ := ""
	func _place(r: int, i: int) -> Vector2:   # (which column, how far down 0..1)
		var n := 8 >> r; var half := n / 2
		if r == 3: return Vector2(3, 0.5)
		var side := 0 if i < half else 1; var k := i - half * side
		return Vector2(6 - r if side else r, (k + 0.5) / half)
	func _draw() -> void:
		var cw := minf(150.0, (size.x - 6 * 14) / 7); var gx := (size.x - cw * 7) / 6; var bh := 54.0; var top := 26.0; var bot := size.y - 34.0
		var X := func(c: float) -> float: return c * (cw + gx)
		var Y := func(f: float) -> float: return top + (bot - top) * f
		for r in 3:
			for i in (8 >> r):
				var a := _place(r, i); var b := _place(r + 1, i / 2); var left := a.x < 3
				var x0: float = X.call(a.x) + (cw if left else 0.0); var x1: float = X.call(b.x) + (0.0 if left else cw); var xm := (x0 + x1) / 2
				var ya: float = Y.call(a.y); var yb: float = Y.call(b.y); var lc := Color(0.58, 0.64, 0.72, 0.35)
				draw_line(Vector2(x0, ya), Vector2(xm, ya), lc, 1.5); draw_line(Vector2(xm, ya), Vector2(xm, yb), lc, 1.5); draw_line(Vector2(xm, yb), Vector2(x1, yb), lc, 1.5)
		var f := GuiKit.font(900, 78)
		for r in 4:
			for i in (8 >> r):
				var pl := _place(r, i); var x: float = X.call(pl.x); var y: float = Y.call(pl.y) - bh / 2; var fin := r == 3
				draw_style_box(GuiKit.box(Color(1.0, 0.84, 0.29, 0.12) if fin else Color(0.06, 0.09, 0.16, 0.92), 8, Color("#ffd54a") if fin else Color(1, 1, 1, 0.08), 2 if fin else 1), Rect2(x, y, cw, bh))
				var e: Dictionary = rounds[r][i] if r < rounds.size() and i < rounds[r].size() else {}
				for k in 2:
					var yy := y + bh * (0.27 if k == 0 else 0.73); var t: Dictionary = e.get("a" if k == 0 else "b", {})
					if t.is_empty(): draw_string(f, Vector2(x + 12, yy + 6), "TBD", HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Color("#475569")); continue
					var lost := bool(t.get("lost", false)); var won := bool(t.get("won", false)); var me := bool(t.get("me", false))
					if me: draw_rect(Rect2(x, yy - bh / 4, cw, bh / 2), Color(1.0, 0.84, 0.29, 0.2))
					draw_rect(Rect2(x, yy - bh / 4 + 3, 4, bh / 2 - 6), GuiKit.hexc(t.get("c0", "")))
					draw_string(f, Vector2(x + 12, yy + 6), String(t.get("ab", "")), HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color("#64748b") if lost else (Color("#ffd54a") if me else Color.WHITE))
					var v := String(t.get("v", "")); var vw := f.get_string_size(v, HORIZONTAL_ALIGNMENT_LEFT, -1, 15).x
					draw_string(f, Vector2(x + cw - 10 - vw, yy + 6), v, HORIZONTAL_ALIGNMENT_LEFT, -1, 15, Color("#7CFC9A") if won else (Color("#64748b") if lost else Color("#cbd5e1")))
		var fx: float = X.call(3) + cw / 2; var fy: float = Y.call(0.5)
		var tw := f.get_string_size(final, HORIZONTAL_ALIGNMENT_LEFT, -1, 17).x; draw_string(f, Vector2(fx - tw / 2, fy - bh / 2 - 12), final, HORIZONTAL_ALIGNMENT_LEFT, -1, 17, Color("#ffd54a"))
		if champ != "":
			var cwid := f.get_string_size(champ, HORIZONTAL_ALIGNMENT_LEFT, -1, 22).x; draw_string(f, Vector2(fx - cwid / 2, fy + bh / 2 + 34), champ, HORIZONTAL_ALIGNMENT_LEFT, -1, 22, Color("#ffd54a"))
			var l := "CHAMPIONS"; var lw := f.get_string_size(l, HORIZONTAL_ALIGNMENT_LEFT, -1, 13).x; draw_string(f, Vector2(fx - lw / 2, fy + bh / 2 + 14), l, HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color("#94a3b8"))
		var CL := ["EAST  R1", "R2", "EAST FINAL", "", "WEST FINAL", "R2", "WEST  R1"]
		for k in 7:
			var lw2 := f.get_string_size(CL[k], HORIZONTAL_ALIGNMENT_LEFT, -1, 13).x; draw_string(f, Vector2(X.call(k) + cw / 2 - lw2 / 2, size.y - 8), CL[k], HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color("#94a3b8"))

func build(dd: Dictionary) -> void:
	d = dd
	back_id = String(d.get("back", "ph:close")); l_id = String(d.get("l", "")); r_id = String(d.get("r", "")); start_id = String(d.get("start", "ph:exit"))
	var jc := GuiKit.hexc(d.get("jc", "#c8102e"))
	GuiKit.wash(self)
	GuiKit.header(self, String(d.get("title", "")), String(d.get("sub", "")), "CASH" if d.has("cash") and not d.has("nocash") else "", String(d.get("cash", "")) if not d.has("nocash") else "", GuiKit.hexc(d.get("subc", ""), jc.lightened(0.35)))
	var top := 124.0; var foot: Array = d.get("foot", [])
	if d.has("tabs"):   # (a row of tabs under the title: L / R step through them)
		_item(self, d.tabs, GuiKit.M, 118, GuiKit.W - 2 * GuiKit.M, String(d.get("focus", ""))); top = 172.0
	var bot := GuiKit.H - (112.0 if foot.size() else 60.0)
	var cols: Array = d.get("cols", []); var gap := 18.0; var x := GuiKit.M; var tw := GuiKit.W - 2 * GuiKit.M - gap * maxf(0, cols.size() - 1)
	var fixed := 0.0; var nfree := 0
	for c in cols:
		if c.has("w"): fixed += float(c.w) * tw
		else: nfree += 1
	var want := String(d.get("focus", ""))
	for c in cols:
		var w: float = float(c.w) * tw if c.has("w") else (tw - fixed) / maxf(1, nfree)
		_column(c, Rect2(x, top, w, bot - top), want)
		x += w + gap
	if foot.size():
		var fw := minf(300.0, (GuiKit.W - 2 * GuiKit.M - 14 * (foot.size() - 1)) / foot.size()); var fx := (GuiKit.W - (fw * foot.size() + 14 * (foot.size() - 1))) / 2
		for b in foot:
			var t := button(Rect2(fx, GuiKit.H - 100, fw, 46), String(b.id), String(b.n), GuiKit.hexc(b.get("c", "#475569")), bool(b.get("on", true)), 18)
			if String(b.id) == want: first = t
			fx += fw + 14
	if d.has("note"): GuiKit.fit_at(self, String(d.note), GuiKit.M, GuiKit.H - 40, GuiKit.W * 0.6, 14, GuiKit.DIM, 700)   # (a word on the screen, at the foot)
	var pr: Array = d.get("prompts", [["A", "SELECT"], ["B", "BACK"]])
	GuiKit.prompts(self, pr)
	settle()

func _column(c: Dictionary, r: Rect2, want: String) -> void:
	var host: Control = self; var ox := r.position.x; var oy := r.position.y
	if not bool(c.get("bare", false)):
		var p := GuiKit.panel(self, r, Color(0.03, 0.05, 0.11, 0.78), 12); _anim.append(p)
		if c.has("acc"): var bar := ColorRect.new(); bar.color = GuiKit.hexc(c.acc); bar.position = Vector2(0, 12); bar.size = Vector2(5, minf(r.size.y - 24, 160)); p.add_child(bar)
		host = p; ox = 0; oy = 0
	var pad := 22.0 if not bool(c.get("bare", false)) else 0.0
	var w := r.size.x - 2 * pad; var y := oy + (18.0 if pad > 0 else 0.0); var x := ox + pad
	if bool(c.get("scroll", false)):
		var sc := ScrollContainer.new(); sc.position = Vector2(ox, oy + 8); sc.size = Vector2(r.size.x, r.size.y - 16); sc.follow_focus = true
		sc.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED; sc.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_SHOW_NEVER; host.add_child(sc)
		var inner := Control.new(); inner.custom_minimum_size = Vector2(r.size.x, 10); inner.mouse_filter = Control.MOUSE_FILTER_PASS; sc.add_child(inner)
		host = inner; y = 10.0; x = pad
	var nt := 0
	for it in c.get("items", []): if String(it.get("k", "")) == "tile": nt += 1
	if nt: _tile_h = (r.size.y - 14 * (nt - 1)) / nt
	if c.has("title"):
		GuiKit.text_at(host, String(c.title), x, y, w, 22, GuiKit.hexc(c.get("tc", ""), GuiKit.ACC), 900, true); y += 38
	for it in c.get("items", []):
		y = _item(host, it, x, y, w, want)
	if host.get_parent() is ScrollContainer: host.custom_minimum_size.y = y + 10

func _item(h: Control, it: Dictionary, x: float, y: float, w: float, want: String) -> float:
	var k := String(it.get("k", "txt")); var col := GuiKit.hexc(it.get("c", ""), GuiKit.INK)
	match k:
		"lab":
			GuiKit.text_at(h, String(it.s), x, y, w, 14, GuiKit.DIM, 800); return y + 22
		"big":
			var z := int(it.get("z", 46)); GuiKit.fit_at(h, String(it.s), x, y, w, z, col, 900, true); return y + z * 1.25
		"txt":
			var z := int(it.get("z", 17)); var al := HORIZONTAL_ALIGNMENT_CENTER if String(it.get("al", "")) == "c" else HORIZONTAL_ALIGNMENT_LEFT
			GuiKit.fit_at(h, String(it.s), x, y, w, z, GuiKit.hexc(it.get("c", ""), Color("#cbd5e1")), int(it.get("wt", 700)), bool(it.get("it", false)), al); return y + z * 1.45
		"para":
			var z := int(it.get("z", 16)); var n := int(it.get("n", 3)); GuiKit.para_at(h, String(it.s), x, y, w, z, n, GuiKit.hexc(it.get("c", ""), Color("#cbd5e1")))
			var f := GuiKit.font(600); var lines := mini(n, int(ceil(f.get_string_size(String(it.s), HORIZONTAL_ALIGNMENT_LEFT, -1, z).x / maxf(1, w))) + 1)
			return y + z * 1.3 * maxi(1, lines) + 6
		"kv":
			GuiKit.fit_at(h, String(it.get("a", "")), x, y, w * 0.62, 17, Color.WHITE, 800)
			GuiKit.text_at(h, String(it.get("b", "")), x + w * 0.4, y - 2, w * 0.6, 20, col if it.has("c") else GuiKit.GOLD, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
			if it.has("sub"): GuiKit.fit_at(h, String(it.sub), x, y + 24, w, 14, GuiKit.DIM, 600); return y + 50
			return y + 32
		"bar":
			GuiKit.fit_at(h, String(it.get("a", "")), x, y, w * 0.7, 17, Color.WHITE, 800)
			GuiKit.text_at(h, String(it.get("b", "")), x + w * 0.5, y - 2, w * 0.5, 20, col, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)
			var yy := y + 26.0
			if it.has("why"): GuiKit.fit_at(h, String(it.why), x, yy, w, 14, GuiKit.DIM, 600); yy += 22
			var bg := ColorRect.new(); bg.color = Color(0.58, 0.64, 0.72, 0.2); bg.position = Vector2(x, yy); bg.size = Vector2(w, 6); h.add_child(bg)
			var fg := ColorRect.new(); fg.color = col; fg.position = Vector2(x, yy); fg.size = Vector2(w * clampf(float(it.get("f", 0)), 0, 1), 6); h.add_child(fg)
			if it.has("f2"):   # (what it'll be: a lighter stretch past it)
				var f2 := ColorRect.new(); f2.color = Color(col.r, col.g, col.b, 0.35); f2.position = Vector2(x + fg.size.x, yy); f2.size = Vector2(w * clampf(float(it.f2) - float(it.get("f", 0)), 0, 1), 6); h.add_child(f2)
			return yy + 20
		"btn":
			var bh := float(it.get("h", 60 if it.has("sub") else 48)); var on := bool(it.get("on", true))
			var t := GuiKit.tile(h, Rect2(x, y, w, bh), String(it.id), GuiKit.hexc(it.get("c", ""), GuiKit.ACC), on, Color(0.06, 0.12, 0.22, 0.88) if bool(it.get("hi", false)) else GuiKit.GLASS)
			t.tapped.connect(tap); _anim.append(t)
			if not first and on: first = t
			if String(it.id) == want and on: first = t
			GuiKit.fit_at(t, String(it.get("n", "")), 16, 9 if it.has("sub") else (bh - 26) / 2, w * 0.64, 19, Color.WHITE if on else GuiKit.DIM, 900, true)
			if it.has("tag"): GuiKit.text_at(t, String(it.tag), w * 0.5, 10 if it.has("sub") else (bh - 24) / 2, w * 0.5 - 16, 17, GuiKit.hexc(it.get("tc", ""), GuiKit.GOLD), 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
			if it.has("sub"): GuiKit.fit_at(t, String(it.sub), 16, 36, w - 32, 14, GuiKit.hexc(it.get("sc", ""), Color("#cbd5e1")), 600)
			return y + bh + 8
		"row":
			var hd := bool(it.get("hd", false)); var rh := 30.0 if hd else float(it.get("h", 34))
			var host := h
			if it.has("id"):
				var t := GuiKit.tile(h, Rect2(x - 6, y, w + 12, rh), String(it.id), GuiKit.hexc(it.get("ac", ""), GuiKit.ACC), true, Color(0.06, 0.12, 0.22, 0.6) if bool(it.get("hi", false)) else Color(0, 0, 0, 0))
				t.tapped.connect(tap); _anim.append(t); host = t
				if String(it.id) == want or (not first): first = t
			elif bool(it.get("hi", false)):
				var hl := ColorRect.new(); hl.color = Color(0.22, 0.74, 0.97, 0.14); hl.position = Vector2(x - 6, y); hl.size = Vector2(w + 12, rh); h.add_child(hl)
			var cx := 6.0 if host != h else x
			for cell in it.get("cells", []):
				var cw: float = float(cell.get("w", 0.1)) * w; var al := HORIZONTAL_ALIGNMENT_RIGHT if String(cell.get("al", "")) == "r" else (HORIZONTAL_ALIGNMENT_CENTER if String(cell.get("al", "")) == "c" else HORIZONTAL_ALIGNMENT_LEFT)
				if cell.has("ab"): GuiKit.team_chip(host, Rect2(cx, (rh - 22) / 2 + (0.0 if host != h else y), cw - 6, 22), String(cell.ab), GuiKit.hexc(cell.get("c0", "")), GuiKit.hexc(cell.get("c1", "#ffffff"), Color.WHITE), 12)
				else: GuiKit.fit_at(host, String(cell.get("s", "")), cx, (rh - 15 * 1.35) / 2 + (0.0 if host != h else y), cw - 4, 13 if hd else 15, GuiKit.hexc(cell.get("c", ""), GuiKit.DIM if hd else Color.WHITE), 800 if hd else int(cell.get("wt", 700)), false, al)
				cx += cw
			if hd: var ln := ColorRect.new(); ln.color = Color(1, 1, 1, 0.12); ln.position = Vector2(x, y + rh - 2); ln.size = Vector2(w, 1); h.add_child(ln)
			return y + rh + (2.0 if hd else 3.0)
		"chip":
			GuiKit.team_chip(h, Rect2(x, y, 96, 52), String(it.get("ab", "")), GuiKit.hexc(it.get("c0", "")), GuiKit.hexc(it.get("c1", "#ffffff"), Color.WHITE), 24)
			GuiKit.fit_at(h, String(it.get("s", "")), x + 110, y + 4, w - 110, 22, Color.WHITE, 900, true)
			if it.has("sub"): GuiKit.fit_at(h, String(it.sub), x + 110, y + 32, w - 110, 15, GuiKit.DIM, 700)
			return y + 64
		"gap":
			return y + float(it.get("h", 12))
		"card":   # a panel: a disc or a big number at the left, its name and lines, buttons at the right
			var ch := float(it.get("h", 76)); var hi := bool(it.get("hi", false))
			var p := GuiKit.panel(h, Rect2(x, y, w, ch), Color(0.05, 0.13, 0.24, 0.9) if hi else Color(0.03, 0.05, 0.11, 0.72), 10); _anim.append(p)
			if hi: var hb := ColorRect.new(); hb.color = Color("#38bdf8"); hb.position = Vector2(0, 8); hb.size = Vector2(4, ch - 16); p.add_child(hb)
			var lx := 16.0
			if it.has("disc"):
				var dc: Dictionary = it.disc; var r := ch * 0.36
				var o := GuiKit.panel(p, Rect2(lx, ch / 2 - r, r * 2, r * 2), GuiKit.hexc(dc.get("c1", "#94a3b8")), int(r))
				var inn := GuiKit.panel(o, Rect2(r * 0.2, r * 0.2, r * 1.6, r * 1.6), GuiKit.hexc(dc.get("c0", "#334155")), int(r * 0.8))
				GuiKit.text_at(inn, String(dc.get("ab", "")), 0, r * 0.8 - 10, r * 1.6, 15, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER); lx += r * 2 + 14
			var bts: Array = it.get("btns", []); var bw := float(it.get("bw", 150)); var rw := bts.size() * (bw + 8)
			var cw := w - lx - rw - 12
			if it.has("v"):
				GuiKit.fit_at(p, String(it.get("n", "")), lx, 8, cw, 16, Color("#cbd5e1"), 800)
				GuiKit.text_at(p, String(it.v), lx, 28, 90, 32, GuiKit.hexc(it.get("vc", "#ffffff")), 900, true)
				if it.has("note"): GuiKit.text_at(p, String(it.note), lx + 64, 40, cw - 64, 13, GuiKit.hexc(it.get("nc", "#7dd3fc")), 800)
				if it.has("f"):
					var bg := ColorRect.new(); bg.color = Color(0.58, 0.64, 0.72, 0.25); bg.position = Vector2(lx, ch - 12); bg.size = Vector2(cw * 0.7, 4); p.add_child(bg)
					var fg := ColorRect.new(); fg.color = Color("#ffd54a"); fg.position = bg.position; fg.size = Vector2(cw * 0.7 * clampf(float(it.f), 0, 1), 4); p.add_child(fg)
			else:
				GuiKit.fit_at(p, String(it.get("n", "")), lx, 8, cw, 19, Color.WHITE, 900, true)
				var yy := 34.0
				if it.has("d"): GuiKit.fit_at(p, String(it.d), lx, yy, cw, 14, Color("#e2e8f0"), 600); yy += 20
				if it.has("sub"): GuiKit.fit_at(p, String(it.sub), lx, yy, cw, 13, GuiKit.hexc(it.get("sc", "#94a3b8")), 700)
			var bx := w - rw - 4
			for b in bts:
				var on := bool(b.get("on", true))
				var t := GuiKit.button(p, Rect2(bx, (ch - 44) / 2, bw, 44), String(b.id), String(b.n), GuiKit.hexc(b.get("c", "#16a34a")), on, 15)
				t.tapped.connect(tap); _anim.append(t)
				if on and (not first or String(b.id) == want): first = t
				bx += bw + 8
			return y + ch + 8
		"score":   # a final: both teams in their colours, the score between them, the shots under it
			for side in 2:
				var hm := side == 0; var cx := x if hm else x + w - 84
				GuiKit.team_chip(h, Rect2(cx, y + 4, 84, 48), String(it.get("hab" if hm else "aab", "")), GuiKit.hexc(it.get("hc0" if hm else "ac0", "")), GuiKit.hexc(it.get("hc1" if hm else "ac1", "#ffffff"), Color.WHITE), 22)
				GuiKit.fit_at(h, String(it.get("hn" if hm else "an", "")), cx if hm else x + w - 220, y + 58, 220, 16, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_LEFT if hm else HORIZONTAL_ALIGNMENT_RIGHT)
			GuiKit.text_at(h, "%d  -  %d" % [int(it.get("hs", 0)), int(it.get("as", 0))], x, y, w, 52, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
			GuiKit.text_at(h, String(it.get("sh", "")), x, y + 72, w, 14, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
			return y + 104
		"bracket":
			var b := Bracket.new(); b.rounds = it.get("rounds", []); b.final = String(it.get("final", "")); b.champ = String(it.get("champ", ""))
			b.position = Vector2(x, y); b.size = Vector2(w, h.size.y - y if h != self else GuiKit.H - 112 - y); b.mouse_filter = Control.MOUSE_FILTER_IGNORE; h.add_child(b); _anim.append(b)
			return y + b.size.y
		"tile":   # a stat in its own panel: what, how many, a line under it, where it ranks along the foot
			var th := _tile_h; var p := GuiKit.panel(h, Rect2(x, y, w, th), Color(0.03, 0.05, 0.11, 0.8), 12); _anim.append(p)
			var bar := ColorRect.new(); bar.color = col; bar.position = Vector2(0, 12); bar.size = Vector2(5, th - 24); p.add_child(bar)
			GuiKit.fit_at(p, String(it.get("t", "")), 20, th * 0.12, w - 34, 15, GuiKit.DIM, 800)
			GuiKit.fit_at(p, String(it.get("v", "")), 20, th * 0.3, w - 34, 52, col, 900, true)
			GuiKit.fit_at(p, String(it.get("sub", "")), 20, th * 0.58, w - 34, 14, GuiKit.DIM, 700)
			if it.has("rank"):
				var rc := GuiKit.hexc(it.get("rc", "#cbd5e1")); var ch := GuiKit.panel(p, Rect2(14, th - 46, w - 28, 32), Color(rc.r, rc.g, rc.b, 0.16), 16)
				GuiKit.fit_at(ch, String(it.rank), 8, 6, w - 44, 15, rc, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
			return y + th + 14
		"bub":
			var me := bool(it.get("me", false)); var s := String(it.get("s", "")); var f := GuiKit.font(600); var bw := minf(w * 0.78, f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, 16).x + 32)
			var lines := int(ceil((f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, 16).x + 32) / maxf(1, w * 0.78))); var bh := 16 * 1.3 * lines + 20
			var b := GuiKit.panel(h, Rect2(x + (w - bw if me else 0.0), y, bw, bh), Color("#2563eb") if me else Color(0.2, 0.25, 0.33, 0.9), 14)
			GuiKit.para_at(b, s, 16, 10, bw - 32, 16, lines, Color.WHITE)
			return y + bh + 10
		"pill":
			var opts: Array = it.get("opts", []); var n := maxi(1, opts.size()); var g := 8.0; var pw := (w - g * (n - 1)) / n; var xx := x
			for o in opts:
				var on := bool(o.get("on", false))
				var t := GuiKit.tile(h, Rect2(xx, y, pw, 40), String(o.id), GuiKit.ACC, true, Color(0.95, 0.42, 0.36, 0.32) if on else GuiKit.GLASS)
				t.tapped.connect(tap); _anim.append(t); t.flat_foot = on
				GuiKit.fit_at(t, String(o.n), 6, 8, pw - 12, 16, Color.WHITE if on else GuiKit.DIM, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
				if on and String(want) == "": first = t
				if String(o.id) == want: first = t
				xx += pw + g
			return y + 50
	return y
