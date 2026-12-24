# Be a Pro's casino app (gui.h: "pro|casino"): blackjack and the slots, for your player's real cash. The felt, the
# bet chips (L / R or tap one), the dealer's hand and yours (his second card face down till you stand), or three reels
# spinning and landing one after another. The game deals, draws, lands and pays; this shows it.
extends GuiScreen

const SUITS := ["♠", "♥", "♦", "♣"]
const RANKS := ["A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"]

class Card extends Control:
	var c := 0
	var down := false
	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		draw_style_box(GuiKit.box(Color(0, 0, 0, 0.3), 10), Rect2(3, 4, size.x, size.y))
		if down:
			draw_style_box(GuiKit.box(Color("#1d4ed8"), 10, Color(1, 1, 1, 0.8), 3), r)
			for k in 6: draw_line(Vector2(8, 10 + k * size.y / 6), Vector2(size.x - 8, 10 + k * size.y / 6 + 14), Color(1, 1, 1, 0.18), 3)
			return
		draw_style_box(GuiKit.box(Color("#f8fafc"), 10, Color(0, 0, 0, 0.15), 1), r)
		var su := (c / 13) % 4; var red := su == 1 or su == 2; var col := Color("#dc2626") if red else Color("#111827")
		var f := GuiKit.font(900, 78); var rk: String = RANKS[c % 13]; var sy: String = SUITS[su]
		draw_string(f, Vector2(10, 30), rk, HORIZONTAL_ALIGNMENT_LEFT, -1, 26, col)
		var f2 := ThemeDB.fallback_font
		draw_string(f2, Vector2(10, 56), sy, HORIZONTAL_ALIGNMENT_LEFT, -1, 22, col)
		var bw := f2.get_string_size(sy, HORIZONTAL_ALIGNMENT_LEFT, -1, 58).x
		draw_string(f2, Vector2((size.x - bw) / 2, size.y * 0.72), sy, HORIZONTAL_ALIGNMENT_LEFT, -1, 58, col)

class Reel extends Control:
	var k := 0
	var roll := false
	var t := 0.0
	func _process(dt: float) -> void: if roll: t += dt; queue_redraw()
	func _sym(s: int, c: Vector2, z: float) -> void:
		match s:
			0:   # cherries
				draw_line(c + Vector2(-0.15, 0.05) * z, c + Vector2(0.05, -0.3) * z, Color("#15803d"), z * 0.05); draw_line(c + Vector2(0.17, 0.08) * z, c + Vector2(0.05, -0.3) * z, Color("#15803d"), z * 0.05)
				draw_circle(c + Vector2(-0.17, 0.12) * z, z * 0.15, Color("#dc2626")); draw_circle(c + Vector2(0.17, 0.15) * z, z * 0.15, Color("#dc2626"))
			1:   # a lemon
				draw_set_transform(c, 0, Vector2(1.0, 0.7)); draw_circle(Vector2.ZERO, z * 0.3, Color("#facc15")); draw_set_transform(Vector2.ZERO)
			2:   # a bell
				draw_colored_polygon(PackedVector2Array([c + Vector2(-0.26, 0.18) * z, c + Vector2(-0.18, -0.12) * z, c + Vector2(0, -0.3) * z, c + Vector2(0.18, -0.12) * z, c + Vector2(0.26, 0.18) * z]), Color("#f59e0b"))
				draw_circle(c + Vector2(0, 0.24) * z, z * 0.06, Color("#b45309"))
			3:   # a puck
				draw_rect(Rect2(c + Vector2(-0.3, -0.05) * z, Vector2(0.6, 0.14) * z), Color("#111827")); draw_set_transform(c + Vector2(0, -0.05) * z, 0, Vector2(1.0, 0.33)); draw_circle(Vector2.ZERO, z * 0.3, Color("#334155")); draw_set_transform(Vector2.ZERO)
			4:   # BAR
				draw_style_box(GuiKit.box(Color("#111827"), 6), Rect2(c + Vector2(-0.32, -0.13) * z, Vector2(0.64, 0.26) * z))
				var f := GuiKit.font(900, 78); var w := f.get_string_size("BAR", HORIZONTAL_ALIGNMENT_LEFT, -1, int(z * 0.2)).x; draw_string(f, c + Vector2(-w / 2, z * 0.07), "BAR", HORIZONTAL_ALIGNMENT_LEFT, -1, int(z * 0.2), Color.WHITE)
			_:   # 7
				var f := GuiKit.font(900, 78, true); var w := f.get_string_size("7", HORIZONTAL_ALIGNMENT_LEFT, -1, int(z * 0.7)).x; draw_string(f, c + Vector2(-w / 2, z * 0.25), "7", HORIZONTAL_ALIGNMENT_LEFT, -1, int(z * 0.7), Color("#dc2626"))
	func _draw() -> void:
		draw_style_box(GuiKit.box(Color("#f8fafc"), 12), Rect2(Vector2.ZERO, size))
		if roll:
			var off := fmod(t * 14.0, 1.0); var s0 := int(t * 14.0) % 6
			_sym(s0, Vector2(size.x / 2, size.y * (0.5 + off * 0.5) - size.y * 0.25), size.y * 0.5); _sym((s0 + 1) % 6, Vector2(size.x / 2, size.y * (off * 0.5) - size.y * 0.25), size.y * 0.5)
		else: _sym(k, size / 2, size.y * 0.8)
		draw_rect(Rect2(0, 0, size.x, size.y * 0.12), Color(0, 0, 0, 0.12)); draw_rect(Rect2(0, size.y * 0.88, size.x, size.y * 0.12), Color(0, 0, 0, 0.12))

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ph:close"; start_id = "ph:exit"
	GuiKit.wash(self)
	GuiKit.header(self, "CASINO", String(d.get("sub", "")), "CASH", String(d.get("cash", "")), Color("#fb7185"))
	var tab := int(d.get("tab", 0)); l_id = "cas:tab:%d" % (1 - tab); r_id = l_id
	for i in 2: button(Rect2(GuiKit.M + i * 196, 118, 184, 42), "cas:tab:%d" % i, ["BLACKJACK", "SLOTS"][i], Color("#be123c") if tab == i else Color("#334155"), true, 18)
	var bets: Array = d.get("bets", []); var bx := GuiKit.W - GuiKit.M - bets.size() * 64.0
	GuiKit.text_at(self, "BET", bx - 60, 128, 50, 16, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
	for b in bets:
		var t := tile(Rect2(bx, 116, 52, 52), String(b.id), Color("#ffd54a"), bool(b.get("ok", true)), GuiKit.hexc(b.get("c", "#2563eb")))
		if bool(b.get("on", false)): var ring := Panel.new(); ring.position = Vector2(-4, -4); ring.size = Vector2(60, 60); ring.mouse_filter = Control.MOUSE_FILTER_IGNORE; ring.add_theme_stylebox_override("panel", GuiKit.box(Color(0, 0, 0, 0), 30, Color("#ffd54a"), 3)); t.add_child(ring)
		GuiKit.text_at(t, String(b.n), 0, 14, 52, 17, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
		bx += 64
	var felt := GuiKit.panel(self, Rect2(GuiKit.M, 180, GuiKit.W - 2 * GuiKit.M, 470), Color(0.08, 0.4, 0.2, 0.55), 26); _anim.append(felt)
	var fw := GuiKit.W - 2 * GuiKit.M
	var msg := String(d.get("msg", ""))
	if tab == 0:
		GuiKit.text_at(felt, "DEALER STANDS ON 17  |  BLACKJACK PAYS 3 TO 2", 0, 14, fw, 14, Color("#bbf7d0"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		for side in 2:
			var cards: Array = d.get("dh" if side == 0 else "ph", []); var yy := 50.0 if side == 0 else 236.0
			var v := String(d.get("dv" if side == 0 else "pv", ""))
			GuiKit.text_at(felt, ("DEALER" if side == 0 else "YOU") + ("  " + v if v != "" else ""), 30, yy + 60, 200, 22, Color.WHITE, 900, true)
			for i in cards.size():
				var cd := Card.new(); cd.c = int(cards[i]); cd.down = side == 0 and i == 1 and bool(d.get("hide", false)); cd.position = Vector2(300 + i * 92, yy); cd.size = Vector2(118, 168); cd.mouse_filter = Control.MOUSE_FILTER_IGNORE; felt.add_child(cd)
		if msg != "": GuiKit.text_at(felt, msg, fw * 0.6, 200, fw * 0.38, 28, GuiKit.hexc(d.get("mc", "#fca5a5")), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		var by := 180 + 470 - 70.0
		if int(d.get("st", 0)) == 1:
			first = button(Rect2(GuiKit.W / 2 - 330, by, 200, 50), "cas:hit", "HIT", Color("#16a34a"), true, 20)
			button(Rect2(GuiKit.W / 2 - 100, by, 200, 50), "cas:stand", "STAND", Color("#b91c1c"), true, 20)
			button(Rect2(GuiKit.W / 2 + 130, by, 200, 50), "cas:dbl", "DOUBLE", Color("#7c3aed"), bool(d.get("canD", false)), 20)
		else: first = button(Rect2(GuiKit.W / 2 - 170, by, 340, 50), "cas:deal", String(d.get("deal", "DEAL")), Color("#16a34a"), bool(d.get("ok", false)), 20)
	else:
		var rs: Array = d.get("r", [5, 4, 3]); var rl: Array = d.get("roll", [false, false, false]); var rw := 190.0; var x0 := (fw - 3 * rw - 40) / 2
		var frame := GuiKit.panel(felt, Rect2(x0 - 24, 34, 3 * rw + 40 + 48, 250 + 48), Color("#7f1d1d"), 22)
		for i in 3:
			var r := Reel.new(); r.k = int(rs[i]); r.roll = bool(rl[i]); r.position = Vector2(24 + i * (rw + 20), 24); r.size = Vector2(rw, 250); r.mouse_filter = Control.MOUSE_FILTER_IGNORE; frame.add_child(r)
		GuiKit.fit_at(felt, "3 x 7: 50x   3 BARS: 20x   3 PUCKS: 15x   3 BELLS: 10x   3 CHERRIES: 8x   3 LEMONS: 5x   CHERRY, CHERRY FIRST: 4x   CHERRY FIRST: 2x", 20, 346, fw - 40, 14, Color("#bbf7d0"), 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		if msg != "": GuiKit.text_at(felt, msg, 0, 368, fw, 26, Color("#fca5a5") if msg.begins_with("N") else Color("#7CFC9A"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
		first = button(Rect2(GuiKit.W / 2 - 170, 180 + 470 - 70, 340, 50), "cas:spin", String(d.get("spin", "SPIN")), Color("#be123c"), bool(d.get("ok", false)), 20)
	GuiKit.text_at(self, "Just for fun - it's only your player's money. Know when to walk away.", GuiKit.M, GuiKit.H - 40, 600, 14, GuiKit.FAINT, 700)
	GuiKit.prompts(self, [["L", "TABLE"], ["A", "PLAY"], ["B", "BACK"]])
	settle()
