# The centre-hung scoreboard's pictures (nat_arena.gd _roof builds the board round them): a small 2D picture, redrawn
# a dozen times a second, that its four big screens, the lower tier and the two LED rings all show (board_nat.gdshader).
#   the screens   the score as a broadcast shows it: each team's panel in its colours with its crest and its goals, the
#                 period and the clock between them, a ticker along the foot (GO <home> GO, the sponsors)
#   a goal        GOAL! over the scorer's colours, stripes racing across, the team's name under it
#   the intro     WELCOME TO CHL 2026, the visitors at the home side
#   the menus     (no game: period 0) CHL 2026 and the crowd's chants, in your club's colours
#   the rings     a ticker round the board (strip A: the chants, strip B: the sponsors), GOAL round it for a goal
# And the banners in the rafters (a second picture, drawn once for each home side): the home club's championships and
# its retired numbers.
extends Node
class_name NatBoard

const PW := 1024
const PH := 512
const MAIN_H := 400.0               # the screens' part of the picture (then strip A, 400-456, and strip B, 456-512)
const SPONSORS := ["POLAR ENERGY", "KESTREL", "IRONLINE", "NORTHWIND", "GLACIER BANK", "TUNDRA TIRE", "BOREAL AIR"]

var vp: SubViewport
var pic: Control
var bvp: SubViewport
var bpic: Control
var st := {"hn": "HOME", "an": "AWAY", "hs": 0, "as": 0, "clock": 0.0, "per": 0, "phase": 3, "cel": -1, "goalT": 0.0,
	"hc": Color("#2563eb"), "hsc": Color("#f8fafc"), "ac": Color("#c8102e"), "asc": Color("#f8fafc")}
var crests: Array = [null, null]    # (the home side's, the visitors': natives.gd)
var t := 0.0
var _acc := 0.0
var _bkey := ""

func _ready() -> void:
	vp = _vp(Vector2i(PW, PH)); pic = Pic.new(); pic.b = self; pic.size = Vector2(PW, PH); vp.add_child(pic)
	bvp = _vp(Vector2i(512, 512)); bpic = Banners.new(); bpic.b = self; bpic.size = Vector2(512, 512); bvp.add_child(bpic)

func _vp(sz: Vector2i) -> SubViewport:
	var v := SubViewport.new(); v.size = sz; v.disable_3d = true; v.transparent_bg = false
	v.render_target_update_mode = SubViewport.UPDATE_ONCE; add_child(v); return v

func texture() -> Texture2D: return vp.get_texture()
func banners() -> Texture2D: return bvp.get_texture()

# a frame of the arena's record (nat_arena.gd update: a, from o)
func update(a: PackedFloat32Array, o: int, dt: float) -> void:
	t += dt; _acc += dt
	if a.size() >= o + 24:
		st.hc = Color(a[o + 6], a[o + 7], a[o + 8]); st.hsc = Color(a[o + 9], a[o + 10], a[o + 11]); st.ac = Color(a[o + 12], a[o + 13], a[o + 14]); st.asc = Color(a[o + 15], a[o + 16], a[o + 17])
		st.phase = int(a[o + 18]); st.cel = int(a[o + 19]); st.goalT = a[o + 20]
	if a.size() >= o + 74:
		for k in 2:
			var nm := ""
			for i in 16:
				var c := int(a[o + 42 + k * 16 + i])
				if c <= 0: break
				nm += char(c)
			if nm != "": st["hn" if k == 0 else "an"] = nm
	if a.size() >= o + 80:
		st.hs = int(a[o + 76]); st["as"] = int(a[o + 77]); st.clock = a[o + 78]; st.per = int(a[o + 79])
	else: st.per = 0
	if _acc >= 1.0 / 12.0:
		_acc = 0.0; pic.queue_redraw(); vp.render_target_update_mode = SubViewport.UPDATE_ONCE
	var bk := "%s|%s|%s|%s" % [st.hn, st.hc.to_html(), st.hsc.to_html(), crests[0] != null]
	if bk != _bkey:
		_bkey = bk; bpic.queue_redraw(); bvp.render_target_update_mode = SubViewport.UPDATE_ONCE

static func abbr(n: String) -> String:
	var w := n.strip_edges().split(" ", false)
	if w.size() >= 2: return (w[0].substr(0, 1) + w[w.size() - 1].substr(0, 2)).to_upper()
	return n.substr(0, 3).to_upper()

static func clock_s(sec: float) -> String:
	var s := maxi(0, int(ceil(sec)))
	if sec < 60.0 and sec > 0.0: return "%d.%d" % [int(sec), int(fmod(sec, 1.0) * 10.0)]
	return "%d:%02d" % [s / 60, s % 60]

static func per_s(p: int) -> String:
	return ["", "1ST", "2ND", "3RD"][p] if p >= 1 and p <= 3 else ("OT" if p == 4 else ("SO" if p >= 5 else ""))

# ---------------------------------------------------------------- the picture
class Pic extends Control:
	var b: Node
	var anton: Font
	var rob: Font
	var robl: Font

	func _ready() -> void:
		anton = GuiKit.display(); rob = GuiKit.font(800, 82); robl = GuiKit.font(600, 85)

	func grad(r: Rect2, top: Color, bot: Color) -> void:
		draw_polygon(PackedVector2Array([r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)]), PackedColorArray([top, top, bot, bot]))

	func text_c(s: String, f: Font, sz: int, c: Vector2, col: Color, maxw := 0.0) -> void:   # (centred on c: its middle, on the baseline)
		var w := f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, sz).x
		var sc := 1.0 if maxw <= 0.0 or w <= maxw else maxw / w
		draw_set_transform(c - Vector2(w * sc * 0.5, 0), 0.0, Vector2(sc, 1.0))
		draw_string(f, Vector2.ZERO, s, HORIZONTAL_ALIGNMENT_LEFT, -1, sz, col)
		draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)

	func text_at(s: String, f: Font, sz: int, p: Vector2, col: Color, right := false, maxw := 0.0) -> void:
		var w := f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, sz).x
		var sc := 1.0 if maxw <= 0.0 or w <= maxw else maxw / w
		draw_set_transform(p - Vector2(w * sc if right else 0.0, 0), 0.0, Vector2(sc, 1.0))
		draw_string(f, Vector2.ZERO, s, HORIZONTAL_ALIGNMENT_LEFT, -1, sz, col)
		draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)

	func _draw() -> void:
		var s: Dictionary = b.st; var tm: float = b.t
		var hc: Color = s.hc; var ac: Color = s.ac
		var goal: bool = s.cel >= 0 and s.goalT < 9.0
		if goal: _goal(s, tm)
		elif s.per == 0: _idle(s, tm)
		elif s.phase <= 1: _intro(s, tm)
		else: _score(s, tm)
		_strip(Rect2(0, 400, 1024, 56), s, tm, true, goal)
		_strip(Rect2(0, 456, 1024, 56), s, tm, false, goal)

	# the score, as a broadcast's bug shows it, a screen tall
	func _score(s: Dictionary, tm: float) -> void:
		grad(Rect2(0, 0, 1024, 400), Color(0.03, 0.04, 0.075), Color(0.06, 0.08, 0.13))
		for k in 2:
			var home := k == 0; var c: Color = s.hc if home else s.ac; var sc: Color = s.hsc if home else s.asc
			var r := Rect2(18 if home else 626, 18, 380, 282)
			grad(r, c.lightened(0.12), c.darkened(0.45))
			draw_rect(Rect2(r.position.x if home else r.end.x - 10, r.position.y, 10, r.size.y), sc)
			draw_rect(Rect2(r.position.x, r.position.y, r.size.x, 4), Color(1, 1, 1, 0.25))
			var nm: String = s.hn if home else s.an
			var tex: Texture2D = b.crests[k]
			var cx := r.position.x + (100.0 if home else r.size.x - 100.0)
			if tex: draw_texture_rect(tex, Rect2(cx - 72, 84, 144, 144), false)
			else:
				draw_circle(Vector2(cx, 156), 70, c.darkened(0.3)); draw_arc(Vector2(cx, 156), 70, 0, TAU, 48, sc, 5.0, true)
				text_c(NatBoard.abbr(nm), anton, 58, Vector2(cx, 178), sc)
			text_c(nm, anton, 40, Vector2(r.position.x + r.size.x * 0.5, 66), Color.WHITE, r.size.x - 40)
			var gs := str(s.hs if home else s["as"])
			text_c(gs, anton, 200, Vector2(r.position.x + (r.size.x - 95.0 if home else 95.0), 282), Color.WHITE)
		# the period and the clock between them
		draw_rect(Rect2(406, 18, 212, 282), Color(0.02, 0.025, 0.045))
		draw_rect(Rect2(406, 18, 212, 4), Color(1, 1, 1, 0.18))
		text_c("PERIOD", rob, 24, Vector2(512, 66), Color(0.62, 0.68, 0.76))
		text_c(NatBoard.per_s(s.per), anton, 72, Vector2(512, 146), Color.WHITE)
		var low: bool = s.clock < 60.0 and s.clock > 0.0
		text_c(NatBoard.clock_s(s.clock), anton, 84, Vector2(512, 262), Color(1.0, 0.36, 0.3) if low else Color(1.0, 0.86, 0.3), 196)
		# the ticker along the foot
		var band := Rect2(18, 312, 988, 72)
		draw_rect(band, Color(0.015, 0.02, 0.035))
		draw_rect(Rect2(18, 312, 988, 3), s.hc)
		var msgs := ["GO " + str(s.hn) + " GO", "MAKE SOME NOISE"]
		for sp in NatBoard.SPONSORS: msgs.append(sp)
		var line := "   /   ".join(msgs) + "   /   "
		var w := anton.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1, 46).x
		var x := 18.0 - fmod(tm * 110.0, w)
		while x < 1006.0:
			draw_string(anton, Vector2(x, 366), line, HORIZONTAL_ALIGNMENT_LEFT, -1, 46, Color(0.95, 0.97, 1.0))
			x += w
		draw_rect(Rect2(0, 312, 18, 72), Color(0.04, 0.055, 0.095)); draw_rect(Rect2(1006, 312, 18, 72), Color(0.05, 0.065, 0.11))

	# GOAL! over the scorer's colours
	func _goal(s: Dictionary, tm: float) -> void:
		var home: bool = s.cel == 0; var c: Color = s.hc if home else s.ac; var sc: Color = s.hsc if home else s.asc
		var fl := 0.82 + 0.18 * (1.0 if fmod(tm, 0.3) < 0.15 or s.goalT > 3.0 else 0.0)
		grad(Rect2(0, 0, 1024, 400), c.lightened(0.1) * fl, c.darkened(0.5) * fl)
		var off := fmod(tm * 420.0, 160.0)
		for i in range(-2, 9):
			var x0 := i * 160.0 + off
			draw_polygon(PackedVector2Array([Vector2(x0, 0), Vector2(x0 + 60, 0), Vector2(x0 - 60, 400), Vector2(x0 - 120, 400)]), PackedColorArray([Color(1, 1, 1, 0.1)]))
		draw_rect(Rect2(0, 0, 1024, 10), sc); draw_rect(Rect2(0, 390, 1024, 10), sc)
		var pulse := 1.0 + 0.06 * sin(tm * 9.0)
		draw_set_transform(Vector2(512, 262), 0.0, Vector2(pulse, pulse))
		var w := anton.get_string_size("GOAL!", HORIZONTAL_ALIGNMENT_LEFT, -1, 250).x
		draw_string(anton, Vector2(-w * 0.5 + 8, 8), "GOAL!", HORIZONTAL_ALIGNMENT_LEFT, -1, 250, Color(0, 0, 0, 0.35))
		draw_string(anton, Vector2(-w * 0.5, 0), "GOAL!", HORIZONTAL_ALIGNMENT_LEFT, -1, 250, Color.WHITE)
		draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
		text_c(str(s.hn if home else s.an), anton, 54, Vector2(512, 352), sc, 900)

	func _intro(s: Dictionary, tm: float) -> void:
		grad(Rect2(0, 0, 1024, 400), Color(0.02, 0.03, 0.06), s.hc.darkened(0.55))
		text_c("WELCOME TO", rob, 36, Vector2(512, 100), Color(0.8, 0.85, 0.92))
		text_c("CHL 2026", anton, 150, Vector2(512, 262), Color.WHITE)
		text_c(str(s.an) + "  AT  " + str(s.hn), anton, 44, Vector2(512, 350), Color(1.0, 0.86, 0.3), 940)

	func _idle(s: Dictionary, tm: float) -> void:
		grad(Rect2(0, 0, 1024, 400), Color(0.02, 0.03, 0.06), s.hc.darkened(0.5))
		var k := int(tm / 6.0) % 3
		if k == 0:
			text_c("CHL", anton, 190, Vector2(512, 250), Color.WHITE); text_c("2026", anton, 60, Vector2(512, 330), Color(1.0, 0.86, 0.3))
		elif k == 1: text_c("MAKE SOME NOISE", anton, 120, Vector2(512, 250), Color.WHITE, 960)
		else: text_c("GO  " + str(s.hn) + "  GO", anton, 120, Vector2(512, 250), Color.WHITE, 960)

	# a ring's ticker: the same every 512 px, so it runs on round the board's corners with no seam
	func _strip(r: Rect2, s: Dictionary, tm: float, chant: bool, goal: bool) -> void:
		var home: bool = s.cel != 1; var c: Color = s.hc if home else s.ac
		if goal:
			var on := fmod(tm, 0.4) < 0.2
			draw_rect(r, c if on else c.darkened(0.6))
			for i in 4: text_c("GOAL", anton, 44, Vector2(r.position.x + 128 + i * 256, r.end.y - 9), Color.WHITE if on else (s.hsc if home else s.asc))
			return
		grad(r, Color(0.02, 0.025, 0.04), Color(0.04, 0.05, 0.08))
		draw_rect(Rect2(r.position.x, r.position.y, r.size.x, 3), c)
		var off := fmod(tm * (60.0 if chant else -45.0), 512.0)
		for i in range(-1, 3):
			var x := r.position.x + 256.0 + i * 512.0 + off
			if chant:
				text_c("GO " + str(s.hn) + " GO", anton, 40, Vector2(x, r.end.y - 11), Color.WHITE, 470)
			else:
				var sp: String = NatBoard.SPONSORS[int(tm / 9.0) % NatBoard.SPONSORS.size()]   # (one at a time: every copy the same, so no seam)
				text_c(sp, anton, 40, Vector2(x, r.end.y - 11), c.lightened(0.35), 470)

# ---------------------------------------------------------------- the banners
class Banners extends Control:
	var b: Node
	func _draw() -> void:
		var s: Dictionary = b.st; var anton := GuiKit.display(); var rob := GuiKit.font(800, 82)
		var c: Color = s.hc; var sc: Color = s.hsc
		var years := ["1998", "2004", "2011", "2019"]
		var nums := [["9", "BOUCHARD"], ["22", "KOWALSKI"], ["4", "LINDQVIST"], ["31", "MERCIER"]]
		for i in 8:
			var r := Rect2((i % 4) * 128 + 4, (i / 4) * 256 + 4, 120, 248)
			draw_rect(r, c.darkened(0.15)); draw_rect(Rect2(r.position.x + 6, r.position.y + 6, r.size.x - 12, r.size.y - 12), sc, false, 3.0)
			draw_polygon(PackedVector2Array([Vector2(r.position.x, r.end.y - 22), Vector2(r.end.x, r.end.y - 22), Vector2(r.position.x + r.size.x * 0.5, r.end.y)]), PackedColorArray([c.darkened(0.15)]))
			var cx := r.position.x + r.size.x * 0.5
			if i < 4:
				var tex: Texture2D = b.crests[0]
				if tex: draw_texture_rect(tex, Rect2(cx - 40, r.position.y + 22, 80, 80), false)
				else: draw_circle(Vector2(cx, r.position.y + 62), 36, sc)
				_c(anton, str(s.hn), 22, Vector2(cx, r.position.y + 132), sc, 100)
				_c(rob, "CHL CHAMPIONS", 15, Vector2(cx, r.position.y + 160), Color.WHITE, 104)
				_c(anton, years[i], 46, Vector2(cx, r.position.y + 214), Color.WHITE, 104)
			else:
				var nn: Array = nums[i - 4]
				_c(anton, nn[0], 110, Vector2(cx, r.position.y + 140), Color.WHITE, 104)
				_c(anton, nn[1], 22, Vector2(cx, r.position.y + 182), sc, 100)
				_c(rob, str(s.hn), 13, Vector2(cx, r.position.y + 206), Color.WHITE, 100)

	func _c(f: Font, txt: String, sz: int, c: Vector2, col: Color, maxw: float) -> void:
		var w := f.get_string_size(txt, HORIZONTAL_ALIGNMENT_LEFT, -1, sz).x; var k := 1.0 if w <= maxw else maxw / w
		draw_set_transform(c - Vector2(w * k * 0.5, 0), 0.0, Vector2(k, 1.0)); draw_string(f, Vector2.ZERO, txt, HORIZONTAL_ALIGNMENT_LEFT, -1, sz, col); draw_set_transform(Vector2.ZERO, 0.0, Vector2.ONE)
