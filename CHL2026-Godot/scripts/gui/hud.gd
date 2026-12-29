# A game's HUD, drawn by Godot (game.gd hands it ChlGame.hud_state() each frame: hud.cpp hudGui, sk_draw.cpp hudTags -
# what the game used to draw as its own 2D, as words and numbers). The broadcast's look: the score bug (each team's
# crest - the picture its sweaters wear - its letters and score, the period and the clock, the shots under them), the
# power play, the banner (GOAL! sweeping in across a slab of the team's colour), the stamina bar and your perks, the
# faceoff prompt, Be a Pro's ticker of tonight's other games, the line that just came out, the event feed; and over
# the players: the names (you, the man with the puck), the perks' pop-ups, the pass buttons, a call for it, the check
# meter, an arrow to you off the picture, the bench door. Then the matchup screen before the opening skate.
# Laid out in GuiKit's 1280 x 720 (scaled to the window like the menus); what's over the players placed from the
# game's own picture (960 x 544, as large as the window allows: game.gd).
extends Control
class_name GuiHud

const NatSkater := preload("res://scripts/nat_skater.gd")
const W := 1280.0
const H := 720.0
const INK := Color("#f8fafc")
const GLASS := Color(0.03, 0.05, 0.1, 0.84)

var d := {}
var on := false
var t := 0.0
var _json := ""
var _anton: FontFile
var _k := 1.0
var _org := Vector2.ZERO
var _ban := ""                 # (the banner on now, and when it came)
var _ban_t := 0.0
var _crests := [null, null]
var replay := {}               # (the instant replay's on: replay.gd hud() - its stage, the stinger's progress, slow motion)
var _rp_col := Color("#38bdf8")   # (the stinger's colour: the team that scored)

func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE; set_anchors_preset(Control.PRESET_FULL_RECT)
	_anton = load("res://assets/fonts/Anton-Regular.ttf"); visible = false

# each frame: the game's HUD ("" none: not in a game, or the game drew it)
func frame(s: String, dt: float) -> void:
	t += dt
	if s == "":
		if on: on = false; visible = false
		return
	if s != _json:
		if OS.get_environment("HUD_DBG") != "": var fo := FileAccess.open("/tmp/hud.json", FileAccess.WRITE); fo.store_string(s); fo.close()   # (tests)
		_json = s; var p: Variant = JSON.parse_string(s)
		if typeof(p) == TYPE_DICTIONARY: d = p
	on = not bool(d.get("paused", false)); visible = on
	if NatSkater.crests.size() == 2: _crests = NatSkater.crests
	var b: Dictionary = d.get("ban", {}); var bt := String(b.get("t", ""))
	if bt != _ban: _ban = bt; _ban_t = t
	queue_redraw()

# ---------------------------------------------------------------- drawing helpers (in 1280 x 720)
func _f(w := 800, italic := false) -> Font: return GuiKit.font(w, 78, italic)

# words: x the left (align 0), the middle (1) or the right (2); cy their middle
func _tx(s: String, x: float, cy: float, sz: float, c: Color, f: Font = null, al := 0, maxw := -1.0, outline := 0.0, oc := Color(0, 0, 0, 0.6)) -> float:
	if f == null: f = _f()
	var fs := int(sz); var w := f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	if maxw > 0 and w > maxw: fs = maxi(8, int(fs * maxw / w)); w = f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var px := x - (w * 0.5 if al == 1 else (w if al == 2 else 0.0)); var by := cy + fs * 0.36
	if outline > 0.0: draw_string_outline(f, Vector2(px, by), s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, int(outline), oc)
	draw_string(f, Vector2(px, by), s, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, c)
	return w

func _tw(s: String, sz: float, f: Font = null) -> float:
	if f == null: f = _f()
	return f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, int(sz)).x

func _rr(r: Rect2, rad: float, c: Color) -> void:
	if rad <= 0.5: draw_rect(r, c); return
	draw_colored_polygon(GuiKit.rrect(r, minf(rad, minf(r.size.x, r.size.y) * 0.5)), c)

func _grad(r: Rect2, rad: float, c0: Color, c1: Color) -> void: GuiKit.draw_grad(self, r, rad, c0, c1)

static func _c(s: Variant, fb := Color.WHITE) -> Color: return Color.from_string(String(s), fb) if s != null else fb

# the pad's words as the Retroid's buttons are labelled (the game names the Vita's)
static func pad_words(s: String) -> String:
	var r := RegEx.create_from_string("\\bX\\b"); s = r.sub(s, "A", true)
	s = s.replace("SQUARE", "X").replace("TRIANGLE", "Y").replace("CIRCLE", "B")
	return s

# a point of the game's picture (0..1 across and down it) in this layout
func _gp(p: Variant) -> Vector2:
	var a: Array = p if p is Array else [0.5, 0.5]
	var vs := get_viewport_rect().size; var s := minf(vs.x / 960.0, vs.y / 544.0); var ox := (vs.x - 960.0 * s) * 0.5; var oy := (vs.y - 544.0 * s) * 0.5
	var wp := Vector2(ox + float(a[0]) * 960.0 * s, oy + float(a[1]) * 544.0 * s)
	return (wp - _org) / _k

func _draw() -> void:
	if not on: return
	var vs := get_viewport_rect().size; _k = minf(vs.y / H, vs.x / W); _org = Vector2((vs.x - W * _k) / 2, (vs.y - H * _k) / 2)
	draw_set_transform(_org, 0.0, Vector2(_k, _k))
	if d.has("pv"): _preview(d.pv); return
	if not replay.is_empty(): _replay(); return
	if d.has("goal"): _rp_col = _c(d.goal.get("c"), _rp_col)
	if d.has("goal"): _goal(d.goal)
	_over_players()
	if d.has("bug"): _bug(d.bug)
	if d.has("pp"): _pp(d.pp)
	if d.has("dl"): _delayed(d.dl)
	if d.has("ln"): _line(d.ln)
	if d.has("feed"): _feed(d.feed)
	if d.has("fo"): _fo(d.fo)
	if d.has("ub"): _ubench(d.ub)
	elif d.has("st"): _stamina(d.st)
	if d.has("tk"): _ticker(d.tk)
	if d.has("ban"): _banner(d.ban)
	if d.has("fade"): draw_rect(Rect2(-_org / _k, vs / _k), Color(0.016, 0.027, 0.055, float(d.fade)))

# ---------------------------------------------------------------- the score bug
func _bug(b: Dictionary) -> void:
	var x := 26.0; var y := 20.0; var h := 48.0; var tw := 168.0; var cw := 124.0; var lw := 64.0
	var teams: Array = b.get("t", [])
	if teams.size() < 2: return
	# its shadow, the league's tile, the two teams, the clock
	_rr(Rect2(x - 2, y + 4, lw + 2 * tw + cw + 4, h + 26), 10, Color(0, 0, 0, 0.28))
	_grad(Rect2(x, y, lw, h + 22), 8, Color("#ffffff"), Color("#dfe6ef"))
	_tx("CHL", x + lw / 2, y + 26, 27, Color("#c8102e"), _anton, 1)
	_tx("2026", x + lw / 2, y + 52, 13, Color("#0b1d3a"), _f(900), 1)
	for i in 2:
		var e: Dictionary = teams[i]; var cx := x + lw + i * tw; var c := _c(e.get("c"), Color("#334155")); var st := _c(e.get("s"), Color.WHITE)
		var lt := c.get_luminance() > 0.62; var fg := Color("#0b1d3a") if lt else Color.WHITE
		draw_rect(Rect2(cx, y, tw, h), c.lightened(0.08))
		_grad(Rect2(cx, y, tw, h), 0, Color(1, 1, 1, 0.16), Color(0, 0, 0, 0.18))
		draw_rect(Rect2(cx, y + h - 3, tw, 3), st)   # (its stripe along the foot)
		var cr: Texture2D = _crests[i] if i < _crests.size() else null
		if cr: draw_texture_rect(cr, Rect2(cx + 6, y + 5, h - 10, h - 10), false)
		_tx(String(e.get("ab", "---")), cx + h - 0, y + h / 2, 26, fg, _anton, 0, 62)
		draw_rect(Rect2(cx + tw - 50, y, 50, h), Color(0, 0, 0, 0.24))
		_tx(str(int(e.get("sc", 0))), cx + tw - 25, y + h / 2, 32, fg, _anton, 1)
	var kx := x + lw + 2 * tw
	_grad(Rect2(kx, y, cw, h), 0, Color("#141c2e"), Color("#0a1020"))
	draw_rect(Rect2(kx, y, 3, h), Color("#c8102e"))
	_tx(String(b.get("clk", "")), kx + cw / 2 + 8, y + h / 2 - 1, 30, INK, _anton, 1)
	_tx(String(b.get("per", "")), kx + 20, y + h / 2, 14, Color("#94a3b8"), _f(900), 1)
	# the strip under it: each team's shots
	var sy := y + h; var sw := 2 * tw + cw
	_grad(Rect2(x + lw, sy, sw, 22), 0, Color(0.06, 0.09, 0.16, 0.94), Color(0.03, 0.05, 0.1, 0.94))
	for i in 2:
		var e: Dictionary = teams[i]; var cx := x + lw + i * tw
		var lw2 := _tw("SHOTS ", 11, _f(800)); var nw := _tw(str(int(e.get("sog", 0))), 15, _f(900))
		_tx("SHOTS", cx + tw / 2 - (lw2 + nw) / 2, sy + 11, 11, Color("#94a3b8"), _f(800))
		_tx(str(int(e.get("sog", 0))), cx + tw / 2 - (lw2 + nw) / 2 + lw2, sy + 11, 15, INK, _f(900))
	draw_rect(Rect2(x + lw + tw - 0.5, sy + 4, 1, 14), Color(1, 1, 1, 0.12))
	# you, tonight
	var me := String(b.get("me", ""))
	if me != "":
		var my := sy + 28.0; var w := _tw(me, 14, _f(800)) + 70
		_rr(Rect2(x, my, w, 26), 13, GLASS); _rr(Rect2(x + 3, my + 3, 40, 20), 10, Color("#ffd54a"))
		_tx("YOU", x + 23, my + 13, 13, Color("#0b1220"), _f(900), 1)
		_tx(me, x + 52, my + 13, 14, Color("#e2e8f0"), _f(800))

func _pp(p: Dictionary) -> void:
	var x := 26.0; var y := 20.0 + 48 + 22 + 6 + (32.0 if d.get("bug", {}).has("me") else 0.0)
	var txt := String(p.get("t", "")); var c := _c(p.get("c"), Color.WHITE); var w := maxf(220.0, _tw(txt, 17, _f(900)) + 90)
	_rr(Rect2(x, y, w, 34), 8, GLASS); draw_rect(Rect2(x, y + 4, 4, 26), c)
	_tx(txt, x + 16, y + 15, 17, c, _f(900, true))
	_tx("%d" % int(p.get("s", 0)), x + w - 14, y + 15, 19, INK, _anton, 2)
	_rr(Rect2(x + 16, y + 27, w - 32, 3), 1.5, Color(1, 1, 1, 0.12)); _rr(Rect2(x + 16, y + 27, (w - 32) * float(p.get("f", 0)), 3), 1.5, c)
	if d.has("boxSim"): _tx(pad_words("TRIANGLE: SIM"), x + w + 12, y + 17, 14, Color("#93c5fd"), _f(800))

# the referee's arm is up: a delayed penalty (and on whom) or a delayed offside, under the bug (or the power play's box)
func _delayed(q: Dictionary) -> void:
	var x := 26.0; var y := 20.0 + 48 + 22 + 6 + (32.0 if d.get("bug", {}).has("me") else 0.0) + (40.0 if d.has("pp") else 0.0)
	var c := _c(q.get("c"), Color.WHITE); var txt := String(q.get("t", "")); var sub := "%s  %s" % [String(q.get("w", "")), String(q.get("k", ""))]
	var w := maxf(_tw(txt, 15, _f(900)), _tw(sub, 12, _f(800))) + 40
	var pulse := 0.55 + 0.45 * absf(sin(t * 4.0))
	_rr(Rect2(x, y, w, 38), 8, GLASS); draw_rect(Rect2(x, y + 4, 4, 30), Color(c.r, c.g, c.b, pulse))
	_tx(txt, x + 16, y + 13, 15, c, _f(900, true)); _tx(sub, x + 16, y + 28, 12, Color(0.85, 0.89, 0.95), _f(800))

# ---------------------------------------------------------------- the instant replay
# while it's on: the score bug, the replay's own bug (and SLOW MOTION, and A to skip) while its picture's up, and the
# stinger - the scoring team's colour sweeping across the whole screen - each way in and out
func _replay() -> void:
	var st := String(replay.get("stage", "")); var k := float(replay.get("k", 0.0))
	var up := st == "play" or (st == "in" and k >= 0.5) or (st == "out" and k < 0.5)
	if d.has("bug"): _bug(d.bug)
	if up:
		var w := 214.0; var x := W - 26.0 - w; var y := 20.0
		_rr(Rect2(x, y, w, 48), 10, GLASS); draw_rect(Rect2(x, y + 44, w, 4), _rp_col)
		var pulse := 0.55 + 0.45 * absf(sin(t * 3.2))
		draw_circle(Vector2(x + 26, y + 22), 8.0, Color(0.94, 0.27, 0.27, pulse))
		_tx("REPLAY", x + 44, y + 22, 26, INK, _anton)
		if bool(replay.get("slow", false)): _tx("SLOW MOTION", x + w - 14, y + 22, 13, Color("#93c5fd"), _f(800), 2)
		var hint := "A  SKIP"; var hw := _tw(hint, 15, _f(900)) + 28
		_rr(Rect2(W - 26.0 - hw, H - 64.0, hw, 34), 17, GLASS); _tx(hint, W - 26.0 - hw / 2, H - 47.0, 15, INK, _f(900), 1)
	if st == "in" or st == "out": _stinger(k)

func _stinger(k: float) -> void:
	var vs := get_viewport_rect().size; var x0 := -_org.x / _k; var sw := vs.x / _k; var y0 := -_org.y / _k; var sh := vs.y / _k
	var sl := sh * 0.36; var e := k * k * (3.0 - 2.0 * k)
	var R := lerpf(x0 - sl, x0 + 2.0 * sw + 3.0 * sl, e); var L := R - (sw + 2.0 * sl)
	var c := _rp_col; var dk := c.darkened(0.45)
	draw_colored_polygon(PackedVector2Array([Vector2(L, y0 + sh), Vector2(R, y0 + sh), Vector2(R + sl, y0), Vector2(L + sl, y0)]), dk)
	var m := L + (R - L) * 0.18
	draw_colored_polygon(PackedVector2Array([Vector2(m, y0 + sh), Vector2(R, y0 + sh), Vector2(R + sl, y0), Vector2(m + sl, y0)]), c)
	draw_colored_polygon(PackedVector2Array([Vector2(R, y0 + sh), Vector2(R + 22, y0 + sh), Vector2(R + 22 + sl, y0), Vector2(R + sl, y0)]), Color(1, 1, 1, 0.9))
	var cx := (L + R) / 2 + sl / 2; var cy := y0 + sh / 2
	_tx("REPLAY", cx, cy, 120, Color(1, 1, 1, 0.95), _anton, 1, -1, 6, Color(0, 0, 0, 0.35))

# ---------------------------------------------------------------- the banner: GOAL! and the like
func _banner(b: Dictionary) -> void:
	var a := float(b.get("a", 1.0)); var goal := bool(b.get("goal", false)); var c := _c(b.get("c"), Color.WHITE)
	var txt := pad_words(String(b.get("t", ""))); var sub := pad_words(String(b.get("s", "")))
	var cy := H * (0.72 if goal else 0.48); var k := clampf((t - _ban_t) / 0.28, 0.0, 1.0); var e := 1.0 - pow(1.0 - k, 3.0)
	var sz := 104.0 if goal else 64.0; var tw := minf(W * 0.9, _tw(txt, sz, _anton)); if tw >= W * 0.9: sz *= W * 0.9 / _tw(txt, sz, _anton)
	# the slab behind it: the team's colour sweeping in from the left, slanted, a bright edge along it
	var sh := sz * 1.15; var sw := (tw + 180) * e; var x0 := W / 2 - (tw + 180) / 2
	var slab := c if goal else Color(0.03, 0.05, 0.1)
	var pts := PackedVector2Array([Vector2(x0 + 30, cy - sh / 2), Vector2(x0 + sw + 30, cy - sh / 2), Vector2(x0 + sw - 30, cy + sh / 2), Vector2(x0 - 30, cy + sh / 2)])
	draw_colored_polygon(pts, Color(slab.r * 0.55, slab.g * 0.55, slab.b * 0.6, 0.82 * a))
	draw_line(pts[0], pts[1], Color(1, 1, 1, 0.55 * a), 3.0); draw_line(pts[3], pts[2], Color(slab.r, slab.g, slab.b, 0.9 * a), 3.0)
	var sc := 1.0 + (1.0 - e) * 0.35   # (and the words land: a little big, settling)
	draw_set_transform(_org + Vector2(W / 2, cy) * _k, 0.0, Vector2(_k, _k) * sc)
	var col := Color(1, 1, 1, a) if goal else Color(c.r, c.g, c.b, a)
	_tx(txt, 0, 0, sz, col, _anton, 1, -1, 10.0, Color(0, 0, 0, 0.55 * a))
	draw_set_transform(_org, 0.0, Vector2(_k, _k))
	if sub != "":
		var w2 := minf(W * 0.9, _tw(sub, 22, _f(800)) + 44); var y2 := cy + sh / 2 + 22
		_rr(Rect2(W / 2 - w2 / 2, y2 - 17, w2, 34), 17, Color(0.03, 0.05, 0.1, 0.8 * a))
		_tx(sub, W / 2, y2, 22, Color(1, 1, 1, a), _f(800), 1, W * 0.86)

# a goal: the screen washed in the scorer's colour, and confetti in their colours falling
func _goal(g: Dictionary) -> void:
	var c := _c(g.get("c"), Color.WHITE); var k := 0.5 + 0.5 * sin(t * 14.0)
	draw_rect(Rect2(-_org / _k, get_viewport_rect().size / _k), Color(c.r, c.g, c.b, 0.05 + 0.07 * k))
	var a := float(g.get("a", 0.0))
	if a <= 0.0: return
	var ct := float(g.get("t", 0.0)); var c1 := _c(g.get("c1"), Color.WHITE); var c2 := _c(g.get("c2"), Color.WHITE)
	for j in 46:
		var sp := 120.0 + fmod(j * 37.0, 90.0); var x := fmod(j * 97.3, W) + sin(ct * 2.2 + j) * 26.0; var y := fmod(j * 53.1 * 3.7 + ct * sp, H + 40.0) - 20.0
		var sz := 6.0 + (j % 3) * 3.0; var rot := ct * (2.0 + (j % 4)) + j
		var col: Color = Color.WHITE if j % 3 == 2 else (c1 if j % 2 else c2); col.a = a
		draw_set_transform(_org + Vector2(x, y) * _k, rot, Vector2(_k, _k * (0.35 + 0.65 * absf(sin(ct * 5.0 + j)))))
		draw_rect(Rect2(-sz / 2, -sz * 0.3, sz, sz * 0.6), col)
	draw_set_transform(_org, 0.0, Vector2(_k, _k))

# ---------------------------------------------------------------- along the foot
func _stamina(s: Dictionary) -> void:
	var bw := 560.0; var bh := 26.0; var bx := (W - bw) / 2; var by := H - bh - 34.0; var f := float(s.get("f", 1.0)); var c := _c(s.get("c"), Color("#38bdf8"))
	_rr(Rect2(bx - 3, by - 3, bw + 6, bh + 6), (bh + 6) / 2, Color(0, 0, 0, 0.35))
	_rr(Rect2(bx, by, bw, bh), bh / 2, GLASS)
	if f > 0.0:
		var fw := maxf(bh, bw * f); _grad(Rect2(bx, by, fw, bh), bh / 2, c.lightened(0.25), c.darkened(0.15))
		_rr(Rect2(bx + 6, by + 3, fw - 12, 5), 2.5, Color(1, 1, 1, 0.22))   # (its gloss)
	for q in [0.25, 0.5, 0.75]: draw_rect(Rect2(bx + bw * q - 1, by + 5, 2, bh - 10), Color(0, 0, 0, 0.25))
	_tx(pad_words(String(s.get("l", ""))), bx + 16, by + bh / 2, 15, Color.WHITE, _f(900), 0, bw - 30, 4.0, Color(0, 0, 0, 0.45))
	if s.has("lc"):   # (the bench door's open: the reminder over the bar)
		var k := 0.5 + 0.5 * sin(t * 7.0); var tw := 330.0; var ty := by - 44
		_rr(Rect2(W / 2 - tw / 2, ty, tw, 32), 16, Color(0.86, 0.15, 0.15, 0.75 + 0.2 * k))
		_tx("D-PAD RIGHT  >  LINE CHANGE", W / 2, ty + 16, 15, Color.WHITE, _f(900), 1)
	if d.has("xh"):   # (a power pass loading)
		var w := float(d.xh); var px := bx + bw * 0.25; var pw := bw * 0.5; var py := by - 40
		_rr(Rect2(px, py, pw, 22), 11, GLASS); _grad(Rect2(px, py, maxf(22.0, pw * w), 22), 11, Color("#bfdbfe"), Color("#60a5fa"))
		_tx("POWER PASS", W / 2, py + 11, 14, Color.WHITE, _f(900), 1, -1, 4.0)
	if d.has("pk"): _perks(d.pk, bx + bw + 20, by + bh / 2)

func _perks(pk: Array, x: float, cy: float) -> void:
	var r := 15.0; var step := r * 2 + 44; var w := step * pk.size() + 8
	_rr(Rect2(x - 6, cy - r - 6, w, r * 2 + 12), r + 6, GLASS)
	for e in pk:
		var q: Dictionary = e; var out := bool(q.get("out", false)); var al := 0.35 if out else 1.0
		var tc := _c(q.get("tc")); tc.a = al; var pc := _c(q.get("c")); pc.a = al
		draw_circle(Vector2(x + r, cy), r + 2, Color(0, 0, 0, 0.6 * al)); draw_circle(Vector2(x + r, cy), r, tc); draw_circle(Vector2(x + r, cy), r * 0.78, pc)
		_tx(String(q.get("ab", "")), x + r, cy, 12, Color(0.04, 0.07, 0.13, al), _f(900), 1, r * 1.5)
		_tx(String(q.get("n", "")), x + r * 2 + 6, cy, 14, Color(1, 1, 1, al) if not out else Color("#64748b"), _f(900))
		x += step

func _ubench(u: Dictionary) -> void:
	var pw := 640.0; var ph := 74.0; var px := (W - pw) / 2; var py := H - ph - 28
	_rr(Rect2(px, py, pw, ph), 14, GLASS); draw_rect(Rect2(px, py + 10, 5, ph - 20), GuiKit.ACC)
	_tx("ON THE BENCH  -  LINE %d IS ON THE ICE" % int(u.get("li", 1)), px + 22, py + 20, 17, Color.WHITE, _f(900))
	var bx := px + 22; var bw := pw * 0.5; var by := py + 40; var bh := 18.0; var f := float(u.get("f", 0))
	_rr(Rect2(bx, by, bw, bh), 9, Color(0.2, 0.25, 0.33, 0.9)); _grad(Rect2(bx, by, maxf(bh, bw * f), bh), 9, Color("#4ade80"), Color("#16a34a"))
	_tx("CATCHING YOUR BREATH", bx + 10, by + bh / 2, 12, Color.WHITE, _f(800))
	_tx(pad_words("TRIANGLE: SIM TO YOUR NEXT SHIFT"), px + pw - 22, by + bh / 2, 14, Color("#93c5fd"), _f(800), 2)

func _fo(f: Dictionary) -> void:
	var txt := pad_words(String(f.get("t", ""))); var mine := bool(f.get("mine", false)); var y := H - 150.0
	var w := _tw(txt, 22, _f(900, true)) + 56
	_rr(Rect2(W / 2 - w / 2, y - 22, w, 44), 22, Color(0.03, 0.05, 0.1, 0.8))
	if mine: _rr(Rect2(W / 2 - w / 2, y + 18, w, 4), 2, Color("#ffd54a"))
	_tx(txt, W / 2, y, 22, Color("#ffd54a") if mine else Color.WHITE, _f(900, true), 1)

# Be a Pro: tonight's other games in your league, scrolling along the foot as each period starts
func _ticker(k: Dictionary) -> void:
	var segs: Array = k.get("segs", []); var tt := float(k.get("t", 0)); var bh := 40.0; var sp := 190.0; var lab := 250.0; var gap := 60.0
	var ws := []; var tot := 0.0
	for s in segs: var w := _tw(String(s), 17, _f(800)); ws.append(w); tot += w + gap
	var dur := 0.5 + (W - lab + tot) / sp + 0.5
	if tt >= dur: return
	var kk := minf(clampf(tt / 0.45, 0.0, 1.0), clampf((dur - tt) / 0.45, 0.0, 1.0)); kk = kk * kk * (3.0 - 2.0 * kk)
	var y := H - bh * kk
	_grad(Rect2(0, y, W, bh), 0, Color(0.04, 0.07, 0.13, 0.94), Color(0.02, 0.03, 0.07, 0.94)); draw_rect(Rect2(0, y, W, 3), Color("#38bdf8"))
	var x := W + 10 - maxf(0.0, tt - 0.5) * sp; var cy := y + bh / 2 + 1
	for i in segs.size():
		var s := String(segs[i]); var w: float = ws[i]
		if x + w > lab and x < W: _tx(s, x, cy, 17, Color("#94a3b8") if s.find("FINAL") >= 0 else Color.WHITE, _f(800))
		x += w + gap
		if i + 1 < segs.size(): draw_rect(Rect2(x - gap / 2 - 3, cy - 3, 6, 6), Color("#38bdf8"))
	_grad(Rect2(0, y, lab, bh), 0, Color("#12305a"), Color("#0b1a33")); draw_rect(Rect2(0, y, lab, 3), Color("#38bdf8")); draw_rect(Rect2(lab - 3, y, 3, bh), Color("#38bdf8"))
	_tx("AROUND THE LEAGUE", lab / 2, cy, 16, Color("#38bdf8"), _f(900, true), 1, lab - 24)

# the line that just came out (right), the event feed (right, newest at the bottom)
func _line(n: Dictionary) -> void:
	var nm: Array = n.get("nm", []); var a := float(n.get("a", 1)); var w := 300.0; var h := 44.0 + nm.size() * 26.0; var x := W - w - 26; var y := H * 0.34
	_rr(Rect2(x, y, w, h), 10, Color(0.03, 0.05, 0.1, 0.84 * a)); draw_rect(Rect2(x, y + 8, 5, h - 16), Color(0.95, 0.42, 0.36, a))
	_tx("LINE %d OUT" % int(n.get("li", 1)), x + 20, y + 20, 17, Color(1, 1, 1, a), _f(900, true))
	for i in nm.size(): _tx(String(nm[i]), x + 20, y + 46 + i * 26, 15, Color(0.8, 0.84, 0.88, a), _f(700), 0, w - 30)

func _feed(f: Array) -> void:
	var n := f.size()
	for i in n:
		var e: Dictionary = f[i]; var k := float(e.get("k", 0)); var al := k / 0.15 if k < 0.15 else ((1.0 - k) / 0.3 if k > 0.7 else 1.0)
		var y := H * 0.5 - (n - 1 - i) * 36.0 - k * 26.0; var c := _c(e.get("c")); c.a = clampf(al, 0, 1)
		_tx(String(e.get("t", "")), W - 28, y, 22, c, _f(900, true), 2, -1, 6.0, Color(0, 0, 0, 0.7 * c.a))

# ---------------------------------------------------------------- over the players
func _over_players() -> void:
	for e in d.get("tags", []):   # (the names: you, the man with the puck)
		var q: Dictionary = e; var p := _gp(q.p) - Vector2(0, 8); var s := String(q.get("t", "")); var c := _c(q.get("c"))
		var w := _tw(s, 17, _f(900)) + 24
		_rr(Rect2(p.x - w / 2, p.y - 15, w, 28), 14, Color(0.03, 0.05, 0.1, 0.78))
		draw_colored_polygon(PackedVector2Array([Vector2(p.x - 6, p.y + 13), Vector2(p.x + 6, p.y + 13), Vector2(p.x, p.y + 20)]), Color(0.03, 0.05, 0.1, 0.78))
		draw_rect(Rect2(p.x - w / 2 + 10, p.y + 10, w - 20, 2), c)
		_tx(s, p.x, p.y - 1, 17, c, _f(900), 1)
	for e in d.get("pkl", []):   # (a perk going off: its name in a pill, rising)
		var q: Dictionary = e; var lt := float(q.get("t", 0)); var hi := bool(q.get("hi", false)); var al := clampf(lt / 0.25, 0.0, 1.0)
		var p := _gp(q.p) - Vector2(0, (64.0 if hi else 36.0) + (1.1 - lt) * 30.0); var s := String(q.get("n", "")); var w := _tw(s, 15, _f(900)) + 40
		var c := _c(q.get("c")); c.a = al; var pc := _c(q.get("pc")); pc.a = al
		_rr(Rect2(p.x - w / 2 - 3, p.y - 15, w + 6, 30), 15, c); _rr(Rect2(p.x - w / 2, p.y - 12, w, 24), 12, Color(1, 1, 1, 0.95 * al))
		_rr(Rect2(p.x - w / 2, p.y - 12, 12, 24), 6, pc); _tx(s, p.x + 5, p.y, 15, Color(0.06, 0.09, 0.16, al), _f(900), 1)
	for e in d.get("pb", []):   # (L held with the puck: the button to pass to each mate; "!" over one calling for it)
		var q: Dictionary = e; var p := _gp(q.p) - Vector2(0, 30.0 + (34.0 if bool(q.get("own", false)) else 0.0)); var b := int(q.get("b", -1))
		if b >= 0:
			var L: String = ["X", "Y", "B"][b]; var col: Color = GuiBadge.COLS.get(L, Color.GRAY)
			draw_circle(p, 18, Color(0.03, 0.05, 0.1, 0.9)); draw_arc(p, 18, 0, TAU, 32, Color(1, 1, 1, 0.85), 2.0, true); draw_circle(p, 14, col)
			_tx(L, p.x, p.y, 17, Color.WHITE, _f(900), 1); p.y -= 40
		if bool(q.get("call", false)):
			var bob := absf(sin(t * 7.0)) * 5.0; draw_circle(p - Vector2(0, bob), 15, Color("#facc15")); draw_arc(p - Vector2(0, bob), 15, 0, TAU, 28, Color("#0f172a"), 2.0, true)
			_tx("!", p.x, p.y - bob, 20, Color("#0f172a"), _anton, 1)
	if d.has("ck"):   # (a check loading)
		var q: Dictionary = d.ck; var p := _gp(q.p) + Vector2(0, 26); var k := float(q.get("k", 0)); var bw := 96.0
		_rr(Rect2(p.x - bw / 2 - 3, p.y - 3, bw + 6, 16), 8, Color(0.03, 0.05, 0.1, 0.85))
		var c := Color("#ff5252") if k >= 1.0 else (Color("#cbd5e1") if bool(q.get("early", false)) else Color("#ff9800"))
		_rr(Rect2(p.x - bw / 2, p.y, bw * maxf(0.08, k), 10), 5, c)
	if d.has("arw"): _edge_arrow(_gp(d.arw), Color("#ffd54a"), "YOU")
	if d.has("bt"):
		var q: Dictionary = d.bt; var p := _gp(q.p)
		if bool(q.get("on", false)):
			var w := 150.0; _rr(Rect2(p.x - w / 2, p.y - 16, w, 32), 16, Color(0.03, 0.05, 0.1, 0.85)); draw_arc(p + Vector2(-w / 2 + 16, 0), 6, 0, TAU, 16, Color("#22c55e"), 3.0, true)
			_tx("LINE CHANGE", p.x + 8, p.y, 15, Color("#22c55e"), _f(900), 1)
		else: _edge_arrow(p, Color("#22c55e"), "")

func _edge_arrow(p: Vector2, c: Color, s: String) -> void:
	var m := 40.0; var e := Vector2(clampf(p.x, m, W - m), clampf(p.y, m, H - m)); var a := (p - e).angle() if p.distance_to(e) > 1.0 else 0.0
	var k := 0.75 + 0.25 * sin(t * 6.0)
	var pts := PackedVector2Array([e + Vector2.from_angle(a) * 26, e + Vector2.from_angle(a + 2.5) * 18, e + Vector2.from_angle(a - 2.5) * 18])
	draw_colored_polygon(pts, Color(c.r, c.g, c.b, k)); draw_polyline(pts + PackedVector2Array([pts[0]]), Color(0, 0, 0, 0.5), 2.0, true)
	if s != "": _tx(s, e.x - Vector2.from_angle(a).x * 30, e.y - Vector2.from_angle(a).y * 30, 14, c, _f(900), 1, -1, 4.0)

# ---------------------------------------------------------------- the matchup screen
func _preview(p: Dictionary) -> void:
	var vs := get_viewport_rect().size; var tt := float(p.get("t", 0)); var teams: Array = p.get("teams", [])
	draw_rect(Rect2(-_org / _k, vs / _k), Color("#060a16"))
	if teams.size() < 2: return
	var e := func(x: float) -> float: return 1.0 - pow(1.0 - clampf(x, 0.0, 1.0), 3.0)
	# the two teams' colours bleeding in from each side
	for i in 2:
		var c := _c((teams[i] as Dictionary).get("c")); var x0 := 0.0 if i == 0 else W * 0.5
		var g0 := Color(c.r, c.g, c.b, 0.34) if i == 0 else Color(c.r, c.g, c.b, 0.0); var g1 := Color(c.r, c.g, c.b, 0.0) if i == 0 else Color(c.r, c.g, c.b, 0.34)
		draw_polygon(PackedVector2Array([Vector2(x0, 0), Vector2(x0 + W * 0.5, 0), Vector2(x0 + W * 0.5, H), Vector2(x0, H)]), PackedColorArray([g0, g1, g1, g0]))
	_tx("TONIGHT'S MATCHUP", W / 2, 40, 22, GuiKit.ACC, _f(900, true), 1)
	_tx(String(p.get("sub", "")), W / 2, 68, 15, Color("#94a3b8"), _f(700), 1)
	var m := 40.0; var pw := (W - 2 * m - 150) / 2; var top := 100.0; var ph := H - top - 70
	for i in 2:
		var q: Dictionary = teams[i]; var sl: float = (1.0 - float(e.call(tt / 0.4))) * W * 0.5 * (1.0 if i else -1.0); var x0: float = m + i * (pw + 150) + sl
		var c := _c(q.get("c")); var st := _c(q.get("s")); var lt := c.get_luminance() > 0.6; var hc := Color("#0f172a") if lt else Color.WHITE
		_rr(Rect2(x0 + 4, top + 8, pw, ph), 16, Color(0, 0, 0, 0.35)); _rr(Rect2(x0, top, pw, ph), 16, Color(0.06, 0.09, 0.16, 0.96))
		_grad(Rect2(x0, top, pw, 120), 16, c.lightened(0.1), c.darkened(0.15)); draw_rect(Rect2(x0, top + 104, pw, 16), c.darkened(0.15)); draw_rect(Rect2(x0, top + 120, pw, 5), st)
		var cr: Texture2D = _crests[i] if i < _crests.size() else null
		if cr: draw_texture_rect(cr, Rect2(x0 + pw - 112, top + 10, 100, 100), false)
		_tx(String(q.get("nm", "")), x0 + 24, top + 42, 34, hc if lt else (st if st.get_luminance() > 0.25 else Color.WHITE), _anton, 0, pw - 150)
		_tx(String(q.get("recL", "")) + "  " + String(q.get("rec", "")), x0 + 24, top + 84, 17, hc, _f(800), 0, pw - 150)
		_tx("HOME" if int(p.get("home", 0)) == i else "ROAD", x0 + pw - 124, top + 92, 14, hc, _f(900), 2)
		_tx("STARTING LINEUP", x0 + 24, top + 150, 14, Color("#94a3b8"), _f(900))
		var rows: Array = q.get("sk", []); var rh := 50.0; var y := top + 168
		for k in rows.size():
			var r: Dictionary = rows[k]; _rr(Rect2(x0 + 14, y, pw - 28, rh - 6), 8, Color(0.12, 0.16, 0.23, 0.85 if k % 2 == 0 else 0.5))
			_tx(String(r.get("pos", "")), x0 + 30, y + rh / 2 - 3, 15, Color("#7aa7ff"), _f(900))
			_tx(String(r.get("nm", "")), x0 + 74, y + rh / 2 - 3, 18, Color.WHITE, _f(800), 0, pw * 0.5)
			_badges(r.get("pk", []), x0 + pw * 0.66, y + rh / 2 - 3)
			_tx("%d G" % int(r.get("g", 0)), x0 + pw - 30, y + rh / 2 - 3, 18, Color("#fbbf24"), _f(900), 2)
			y += rh
		if q.has("gk"):
			var g: Dictionary = q.gk; _rr(Rect2(x0 + 14, y, pw - 28, rh - 6), 8, Color(0.12, 0.16, 0.23, 0.85))
			_tx("G", x0 + 30, y + rh / 2 - 3, 15, Color("#93c5fd"), _f(900)); _tx(String(g.get("nm", "")), x0 + 74, y + rh / 2 - 3, 18, Color.WHITE, _f(800), 0, pw * 0.38)
			_badges(g.get("pk", []), x0 + pw * 0.5, y + rh / 2 - 3)
			_tx(String(g.get("sv", "")) + "  |  " + String(g.get("sub", "")), x0 + pw - 30, y + rh / 2 - 3, 15, Color("#7CFC9A"), _f(800), 2, pw * 0.3)
	var va: float = e.call((tt - 0.25) / 0.3)
	_tx("VS", W / 2, top + ph * 0.45, 64, Color(1, 1, 1, va), _anton, 1, -1, 8.0, Color(0, 0, 0, 0.5 * va))
	if tt > 0.7:
		draw_circle(Vector2(W / 2 - 50, H - 34), 13, GuiBadge.COLS["A"]); _tx("A", W / 2 - 50, H - 34, 15, Color.WHITE, _f(900), 1)
		_tx("CONTINUE", W / 2 - 28, H - 34, 17, Color("#cbd5e1"), _f(800))

func _badges(pk: Array, x: float, cy: float) -> void:
	for e in pk:
		var q: Dictionary = e; var r := 13.0
		draw_circle(Vector2(x, cy), r + 2, Color(0, 0, 0, 0.6)); draw_circle(Vector2(x, cy), r, _c(q.get("tc"))); draw_circle(Vector2(x, cy), r * 0.78, _c(q.get("c")))
		_tx(String(q.get("ab", "")), x, cy, 10, Color("#0b1220"), _f(900), 1, r * 1.5); x += r * 2.5
