# Ultimate Franchise: a pack opening (gui.h: "ut|utopen" - ut_draw.cpp utGui; the game keeps the clock, live.t, so
# A or a tap reveals the lot at once). The foil pack shakes, a glow of the best card's rarity leaking out of it; the
# top tears off and spins away, beams of that colour pour out, the cards peek up; a flash, the pack drops away and
# the cards fly out face down to their places, then turn over one by one - the rare ones with a glow and their
# rarity's name bursting off them - each marked NEW or DUPLICATE. Then: open another, or done; a card to look closer.
extends GuiScreen

const SHK := 0.85
const TEAR := 0.4
const EX := SHK + TEAR + 0.5
const OUT := 0.55
const FL := 0.5
const FLIP0 := EX + OUT + 0.1

class Pack extends Control:   # the foil pack (part: 0 whole, 1 below the tear, 2 the strip above it)
	var col := Color("#475569"); var nm := ""; var lvl := 0; var part := 0; var t := 0.0
	const TEARY := 0.16
	func _draw() -> void:
		var w := size.x; var h := size.y; var ty := h * TEARY
		var pts := PackedVector2Array()
		var top := func(y0: float) -> void:
			for i in 11: pts.append(Vector2(w * i / 10.0, y0 + (0.0 if i % 2 else h * 0.03)))
		if part == 2:
			top.call(0.0)
			for i in range(14, -1, -1): pts.append(Vector2(w * i / 14.0, ty + (h * 0.012 if i % 2 else -h * 0.012)))
		else:
			if part == 1:
				for i in 15: pts.append(Vector2(w * i / 14.0, ty + (h * 0.012 if i % 2 else -h * 0.012)))
			else: top.call(0.0)
			for i in range(10, -1, -1): pts.append(Vector2(w * i / 10.0, h - (0.0 if i % 2 else h * 0.03)))
		var cols := PackedColorArray()
		var c0 := col.lightened(0.5 if lvl >= 4 else 0.3); var c1 := col.darkened(0.45)
		for p in pts: cols.append(c0.lerp(c1, clampf((p.x / w) * 0.35 + (p.y / h) * 0.65, 0.0, 1.0)))
		draw_polygon(pts, cols)
		# the foil's sheen sweeping across, and its ribs
		var k := fmod(t * (0.3 + lvl * 0.05), 1.0); var sx := -w * 0.6 + k * w * 2.4
		draw_colored_polygon(PackedVector2Array([Vector2(sx, 0), Vector2(sx + w * 0.22, 0), Vector2(sx - w * 0.2, h), Vector2(sx - w * 0.42, h)]).slice(0, 4), Color(1, 1, 1, 0.07 + 0.03 * lvl))
		if part != 2:
			var f := GuiKit.font(900, 75, true); var y := h * 0.42
			for s in [["CHL", int(w * 0.22)], [nm, int(w * 0.1)]]:
				var tw := f.get_string_size(String(s[0]), HORIZONTAL_ALIGNMENT_LEFT, -1, s[1]).x
				draw_string(f, Vector2((w - minf(tw, w * 0.9)) / 2, y), String(s[0]), HORIZONTAL_ALIGNMENT_LEFT, w * 0.9, s[1], Color(1, 1, 1, 0.92)); y += h * 0.14
			for i in lvl: draw_circle(Vector2(w / 2 + (i - (lvl - 1) / 2.0) * w * 0.09, h * 0.76), w * 0.025, Color("#fde68a"))
		draw_polyline(pts + PackedVector2Array([pts[0]]), Color(1, 1, 1, 0.25), 1.5, true)

class Back extends Control:   # a card face down
	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size); var rad := size.x * 0.07
		GuiKit.draw_grad(self, r, rad, Color("#1e3a8a"), Color("#0b1024"))
		GuiKit.draw_grad(self, r.grow(-size.x * 0.06), rad * 0.7, Color(1, 1, 1, 0.06), Color(1, 1, 1, 0.0))
		var f := GuiKit.font(900, 75, true); var fs := int(size.x * 0.26); var tw := f.get_string_size("CHL", HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		draw_string(f, Vector2((size.x - tw) / 2, size.y * 0.55), "CHL", HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, 0.85))
		draw_rect(Rect2(size.x * 0.25, size.y * 0.6, size.x * 0.5, size.y * 0.012), GuiKit.ACC)
		draw_polyline(GuiKit.rrect(r.grow(-1), rad), Color(1, 1, 1, 0.3), 2.0, true)

class Fx extends Control:   # light: the glow leaking out, the beams, the flash, the rare cards' glow and their rarity's name
	var s: Node
	func _draw() -> void: if s: s.draw_fx(self)

var _pk: Pack
var _pk_lo: Pack
var _pk_hi: Pack
var _fx: Fx
var _slots := []
var _tiles := []
var _cards := []
var _backs := []
var _tags := []
var _reveal: GuiTile
var _again: GuiTile
var _done: GuiTile
var _t := 0.0
var _last := 3.0
var _was := false
var _pr := Rect2()
var _cw := 200.0
var _best := Color.WHITE
var _bestr := 0

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ut:done"
	GuiKit.wash(self)
	var pack: Dictionary = d.get("pack", {}); var col := GuiKit.hexc(String(pack.get("c", "")))
	GuiKit.header(self, String(pack.get("n", "PACK")), "", "COINS", String(d.get("coins", "")))
	var cards: Array = d.get("cards", []); var n := cards.size(); _best = GuiKit.hexc(String(d.get("bestc", "#ffffff"))); _bestr = int(d.get("best", 0))
	_cw = minf(260.0 if n == 1 else (GuiKit.W - 120) / n - 30, (GuiKit.H - 260) / 1.4); var gap := 30.0; var tot := n * _cw + (n - 1) * gap
	var x0 := (GuiKit.W - tot) / 2; var y0 := 150.0 + maxf(0.0, (GuiKit.H - 290 - _cw * 1.4) / 2)
	var pw := minf(280.0, (GuiKit.H - 240) / 1.45); _pr = Rect2(GuiKit.W / 2 - pw / 2, GuiKit.H / 2 - pw * 1.45 / 2 + 20, pw, pw * 1.45)
	_fx = Fx.new(); _fx.s = self; _fx.size = size; _fx.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(_fx)
	for p in 3:
		var k := Pack.new(); k.col = col; k.nm = String(pack.get("n", "")); k.lvl = int(pack.get("lvl", 0)); k.part = p; k.size = _pr.size; k.position = _pr.position; k.pivot_offset = k.size / 2
		k.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(k)
		if p == 0: _pk = k
		elif p == 1: _pk_lo = k
		else: _pk_hi = k
	for i in n:
		var r := Rect2(x0 + i * (_cw + gap), y0, _cw, _cw * 1.4); _slots.append(r)
		var c: Dictionary = cards[i]; var rc := GuiKit.hexc(String(c.get("rc", "#ffffff")))
		var t := tile(r, "uoc:%d" % i, rc, true, Color(0, 0, 0, 0)); t.focus_mode = Control.FOCUS_NONE; t.pivot_offset = r.size / 2; t.flat_foot = true
		var gc := GuiCard.new(); gc.c = c; gc.size = r.size; t.add_child(gc)
		var bk := Back.new(); bk.size = r.size; bk.mouse_filter = Control.MOUSE_FILTER_IGNORE; t.add_child(bk)
		var nw := bool(c.get("new", false)); var tg := GuiKit.panel(self, Rect2(r.position.x + r.size.x / 2 - 60, r.end.y + 10, 120, 28), Color("#16a34a") if nw else Color("#475569"), 6)
		GuiKit.text_at(tg, "NEW" if nw else "DUPLICATE", 0, 4, 120, 15, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
		_tiles.append(t); _cards.append(gc); _backs.append(bk); _tags.append(tg)
	_anim.clear()   # (nothing settles in: the opening is its own show)
	_reveal = GuiKit.tile(self, Rect2(0, 0, GuiKit.W, GuiKit.H), "ut:reveal", GuiKit.ACC, true, Color(0, 0, 0, 0)); _reveal.tapped.connect(tap); _reveal.flat_foot = true
	_reveal.self_modulate = Color(1, 1, 1, 0); first = _reveal
	var bw := 470.0; var by := GuiKit.H - 86
	_again = button(Rect2(GuiKit.W / 2 - bw - 15, by, bw, 58), "ut:again", String(d.get("again", "")), col if bool(d.get("can", false)) else Color("#334155"), bool(d.get("can", false)), 19)
	_done = button(Rect2(GuiKit.W / 2 + 15, by, bw, 58), "ut:done", "DONE", Color("#475569"), true, 20)
	_again.visible = false; _done.visible = false
	live({"t": 0.0, "last": 2.4 + n * FL})

func live(l: Dictionary) -> void:
	_t = float(l.get("t", 0)); _last = float(l.get("last", 3.0)); var t := _t
	# the pack: whole while it shakes, torn after, falling away after the burst
	var k := clampf(t / SHK, 0.0, 1.0); var sh := sin(t * 60.0) * k * k * 14.0 if t < SHK else 0.0
	_pk.visible = t < SHK; _pk.position = _pr.position + Vector2(sh, 0); _pk.t = t; _pk.queue_redraw()
	var fall := clampf((t - EX) / 0.35, 0.0, 1.0)
	_pk_lo.visible = t >= SHK and t < EX + 0.35; _pk_lo.position = _pr.position + Vector2(0, fall * fall * 300.0); _pk_lo.modulate.a = 1.0 - fall; _pk_lo.t = t; _pk_lo.queue_redraw()
	var tk := clampf((t - SHK) / TEAR, 0.0, 1.0); var e := 1.0 - pow(1.0 - tk, 2.0)
	_pk_hi.visible = t >= SHK and tk < 1.0; _pk_hi.position = _pr.position + Vector2(e * _pr.size.x * 0.9, -e * 180.0 + tk * tk * 70.0); _pk_hi.rotation = e * 1.6; _pk_hi.modulate.a = 1.0 - tk * tk
	# the cards: out of the pack face down, to their places, turned over one by one
	for i in _tiles.size():
		var tl: GuiTile = _tiles[i]; var r: Rect2 = _slots[i]; var out := clampf((t - EX - i * 0.05) / OUT, 0.0, 1.0); var ft := t - FLIP0 - i * FL
		tl.visible = out > 0.0; (_tags[i] as Control).visible = ft >= FL * 0.7
		if out <= 0.0: continue
		var eb := 1.0 if out >= 1.0 else 1.0 + 2.2 * pow(out - 1.0, 3.0) + 1.2 * pow(out - 1.0, 2.0)
		var from := _pr.position + _pr.size / 2 - r.size / 2 - Vector2(0, _cw * 0.3)
		tl.position = from.lerp(r.position, eb) - Vector2(0, sin(PI * out) * 90.0)
		var sc := 0.35 + 0.65 * minf(1.0, out * 1.6)
		if out < 1.0:
			tl.rotation = ((i - (_tiles.size() - 1) / 2.0) * 0.7 + (1.1 if i % 2 else -1.1)) * (1.0 - out) * 3.0; tl.scale = Vector2(sc, sc)
			(_backs[i] as Control).visible = true; (_cards[i] as Control).visible = false; continue
		tl.rotation = 0.0
		if ft >= FL * 0.7: tl.scale = Vector2.ONE; (_backs[i] as Control).visible = false; (_cards[i] as Control).visible = true
		elif ft > 0.0:
			var q := ft / (FL * 0.7); tl.scale = Vector2(maxf(0.02, absf(cos(q * PI))), 1.0); (_backs[i] as Control).visible = q < 0.5; (_cards[i] as Control).visible = q >= 0.5
		else: tl.scale = Vector2.ONE; (_backs[i] as Control).visible = true; (_cards[i] as Control).visible = false
	# done: the buttons, the cards to look closer at
	var dn := t >= _last
	if dn != _was:
		_was = dn; _reveal.visible = not dn; _again.visible = dn; _done.visible = dn
		for tl in _tiles: (tl as GuiTile).focus_mode = Control.FOCUS_ALL if dn else Control.FOCUS_NONE
		if dn: _done.call_deferred("grab_focus")
		else: _reveal.call_deferred("grab_focus")
	_fx.queue_redraw()

func draw_fx(c: Control) -> void:
	var t := _t; var cen := _pr.position + Vector2(_pr.size.x / 2, _pr.size.y * 0.16)
	if t < SHK:   # (the glow leaking out as it shakes)
		var k := clampf(t / SHK, 0.0, 1.0); var a := k * (0.1 + _bestr * 0.03)
		for i in 6: c.draw_circle(_pr.get_center(), _pr.size.x * (0.4 + k * 0.1) * (1.0 + i * 0.25), Color(_best.r, _best.g, _best.b, a * 0.35 / (i + 1)))
	elif t < EX + 0.35:   # (the beams pouring out of the tear)
		var b := clampf((t - SHK) / (TEAR + 0.2), 0.0, 1.0) * (1.0 - clampf((t - EX) / 0.35, 0.0, 1.0))
		for i in 12:
			var an := -PI / 2 + (i - 5.5) * 0.17 + sin(t * 3.0 + i) * 0.05; var ln := 520.0 + 80.0 * sin(t * 5.0 + i * 1.7)
			var d0 := Vector2.from_angle(an); var sd := Vector2(-d0.y, d0.x) * (18.0 + 10.0 * (i % 3))
			c.draw_colored_polygon(PackedVector2Array([cen, cen + d0 * ln + sd, cen + d0 * ln - sd]), Color(_best.r, _best.g, _best.b, 0.16 * b))
	if t >= EX and t < EX + 0.3:   # (the burst)
		var f := 1.0 - (t - EX) / 0.3; var fc := _best if _bestr >= 4 else Color.WHITE
		c.draw_rect(Rect2(Vector2(-200, -200), size + Vector2(400, 400)), Color(fc.r, fc.g, fc.b, f * (0.3 + _bestr * 0.08)))
	for i in _tiles.size():   # (the rare ones: a glow round them, their rarity's name bursting off)
		var ft := t - FLIP0 - i * FL; var cd: Dictionary = (_cards[i] as GuiCard).c; var rr := int(cd.get("r", 0)) if cd.has("r") else 0
		var rc := GuiKit.hexc(String(cd.get("rc", "#ffffff"))); var r: Rect2 = _slots[i]
		if ft < FL * 0.7: continue
		var rare := String(cd.get("rar", "")); var hi := rc.get_luminance() > 0.0 and (rare == "EPIC" or rare == "LEGENDARY" or rare == "ICON" or rare == "SECRET" or rr >= 4)
		if hi:
			var p := 0.5 + 0.5 * sin(t * 3.8 + i)
			for g in 4: c.draw_colored_polygon(GuiKit.rrect(r.grow(8.0 + g * 7.0), _cw * 0.1 + g * 6.0), Color(rc.r, rc.g, rc.b, (0.1 + 0.08 * p) / (g + 1)))
			if ft < FL * 0.7 + 0.5:
				var k := (ft - FL * 0.7) / 0.5; var f := GuiKit.font(900, 75, true); var fs := int(40 * (1.0 + k * 0.3)); var s := rare + "!"
				var tw := f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
				c.draw_string_outline(f, Vector2(r.get_center().x - tw / 2, r.position.y - 24 - k * 20), s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, 8, Color(0, 0, 0, 0.5 * (1.0 - k)))
				c.draw_string(f, Vector2(r.get_center().x - tw / 2, r.position.y - 24 - k * 20), s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(rc.r, rc.g, rc.b, 1.0 - k))
