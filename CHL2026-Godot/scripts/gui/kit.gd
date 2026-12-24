# The menus' look (gui.gd, the screens in scripts/gui/): EA NHL's - dark glass tiles over the arena, condensed
# capitals, the club's colour as the accent, the one with focus lifting toward you with a bright edge. Sizes are for a
# 1280 x 720 screen (gui.gd scales the lot to the real one). Roboto (assets/fonts, the SIL Open Font License) at its
# condensed widths.
extends RefCounted
class_name GuiKit

const W := 1280.0
const H := 720.0
const M := 48.0                      # (the screen's margin)
const INK := Color("#f1f5f9")
const DIM := Color("#94a3b8")
const FAINT := Color("#64748b")
const GOLD := Color("#fde68a")
const GLASS := Color(0.035, 0.06, 0.12, 0.8)
const EDGE := Color(1, 1, 1, 0.09)
const ACC := Color("#f26b5b")        # (the game's own accent)

static var _fonts := {}

# Roboto at a weight (100-900), its width (75 condensed - 100), upright or italic
static func font(wght := 800, wdth := 78, italic := false) -> Font:
	var k := "%d|%d|%s" % [wght, wdth, italic]
	if _fonts.has(k): return _fonts[k]
	var base: FontFile = load("res://assets/fonts/Roboto-Italic-Variable.ttf" if italic else "res://assets/fonts/Roboto-Variable.ttf")
	var ts := TextServerManager.get_primary_interface(); var fv := FontVariation.new(); fv.base_font = base
	fv.variation_opentype = {ts.name_to_tag("wght"): wght, ts.name_to_tag("wdth"): wdth}
	_fonts[k] = fv; return fv

static func label(text: String, size: int, col := INK, wght := 800, italic := false, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var l := Label.new(); l.text = text; l.horizontal_alignment = align; l.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	l.add_theme_font_override("font", font(wght, 78, italic)); l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", col); l.mouse_filter = Control.MOUSE_FILTER_IGNORE; l.clip_text = true
	l.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	return l

# a label placed at (x, y), w wide (its height from the size); fit: smaller until it fits on one line
static func fit_at(parent: Control, text: String, x: float, y: float, w: float, size: int, col := INK, wght := 800, italic := false, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var f := font(wght, 78, italic); var s := size
	while s > 9 and f.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, s).x > w: s -= 1
	var l := text_at(parent, text, x, y + (size - s) * 0.5, w, s, col, wght, italic, align); return l

# words over a few lines, w wide (lines: how many at most)
static func para_at(parent: Control, text: String, x: float, y: float, w: float, size: int, lines := 2, col := DIM, wght := 600) -> Label:
	var l := text_at(parent, text, x, y, w, size, col, wght); l.clip_text = false; l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART; l.text_overrun_behavior = TextServer.OVERRUN_NO_TRIMMING
	l.vertical_alignment = VERTICAL_ALIGNMENT_TOP; l.max_lines_visible = lines; l.size.y = size * 1.3 * lines; return l

# a label placed at (x, y), w wide (its height from the size)
static func text_at(parent: Control, text: String, x: float, y: float, w: float, size: int, col := INK, wght := 800, italic := false, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var l := label(text, size, col, wght, italic, align); l.position = Vector2(x, y); l.size = Vector2(w, size * 1.35); parent.add_child(l); return l

static func box(bg: Color, radius := 10, edge := EDGE, edge_w := 1) -> StyleBoxFlat:
	var s := StyleBoxFlat.new(); s.bg_color = bg; s.set_corner_radius_all(radius); s.border_color = edge; s.set_border_width_all(edge_w)
	s.anti_aliasing = true; return s

static func hexc(s: String, fallback := Color("#475569")) -> Color:
	return Color.from_string(s, fallback) if s != "" else fallback

# a rounded panel (not pressable): glass by default
static func panel(parent: Control, r: Rect2, bg := GLASS, radius := 10) -> Panel:
	var p := Panel.new(); p.position = r.position; p.size = r.size; p.add_theme_stylebox_override("panel", box(bg, radius)); p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(p); return p

# a tile: pressable, focusable (pad and touch). Its look - the glass, the accent along its foot, the edge and lift
# when it has focus - is GuiTile's; what's on it the screen adds as children (in its own coordinates)
static func tile(parent: Control, r: Rect2, id: String, accent := ACC, enabled := true, bg := GLASS) -> GuiTile:
	var t := GuiTile.new(); t.position = r.position; t.size = r.size; t.id = id; t.accent = accent; t.bg = bg; t.disabled = not enabled
	parent.add_child(t); t.setup(); return t

# a plain button: words in a pill (BACK, DELETE ...)
static func button(parent: Control, r: Rect2, id: String, text: String, accent := Color("#475569"), enabled := true, size := 20) -> GuiTile:
	var t := tile(parent, r, id, accent, enabled, Color(accent.r, accent.g, accent.b, 0.28) if enabled else Color(0.2, 0.24, 0.3, 0.4))
	t.flat_foot = true
	text_at(t, text, 0, (r.size.y - size * 1.35) / 2, r.size.x, size, INK if enabled else FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	return t

# the screen's head: its title (big italic capitals), the line under it in the accent, the money at the right
static func header(parent: Control, title: String, sub := "", money_label := "", money := "", accent := ACC) -> void:
	text_at(parent, title, M, 26, W * 0.62, 46, INK, 900, true)
	if sub != "": text_at(parent, sub, M + 2, 86, W * 0.66, 17, accent, 700)
	if money != "":
		var w := 220.0; var p := panel(parent, Rect2(W - M - w, 32, w, 50), Color(0.02, 0.04, 0.09, 0.72), 25)
		text_at(p, money_label, 18, 4, w - 36, 13, DIM, 700)
		text_at(p, money, 18, 18, w - 36, 25, GOLD, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)

# the prompts at the foot: [[button letter, what it does] ...] (A select, B back... - the Nintendo layout's letters)
static func prompts(parent: Control, items: Array) -> void:
	var x := W - M; var y := H - 40.0
	for i in range(items.size() - 1, -1, -1):
		var it: Array = items[i]; var tw := float(String(it[1]).length()) * 9.6 + 14
		x -= tw; text_at(parent, it[1], x, y - 2, tw, 16, DIM, 700)
		x -= 30; var c := GuiBadge.new(); c.letter = it[0]; c.position = Vector2(x, y); c.size = Vector2(24, 24); parent.add_child(c)
		x -= 18

# the dark wash over the arena behind a screen: heavier at the left and the foot, where the words sit
static func wash(parent: Control) -> void:
	var g := Gradient.new(); g.set_color(0, Color(0.01, 0.02, 0.05, 0.86)); g.set_color(1, Color(0.01, 0.02, 0.05, 0.38))
	var gt := GradientTexture2D.new(); gt.gradient = g; gt.fill_from = Vector2(0, 0.2); gt.fill_to = Vector2(1, 0.8); gt.width = 256; gt.height = 256
	var r := TextureRect.new(); r.texture = gt; r.position = Vector2.ZERO; r.size = Vector2(W, H); r.stretch_mode = TextureRect.STRETCH_SCALE; r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(r)

# a rounded box's outline as points (for gradients drawn by hand: GuiCard, packs)
static func rrect(r: Rect2, rad: float, seg := 5) -> PackedVector2Array:
	var p := PackedVector2Array(); var cs := [r.position + Vector2(r.size.x - rad, rad), r.position + Vector2(r.size.x - rad, r.size.y - rad), r.position + Vector2(rad, r.size.y - rad), r.position + Vector2(rad, rad)]
	for k in 4:
		for s in seg + 1:
			var a := -PI / 2 + (k + float(s) / seg) * PI / 2; p.append(cs[k] + Vector2(cos(a), sin(a)) * rad)
	return p

# a vertical gradient fill of a rounded box (c0 at the top, c1 at the foot)
static func draw_grad(ci: CanvasItem, r: Rect2, rad: float, c0: Color, c1: Color) -> void:
	var p := rrect(r, rad); var cols := PackedColorArray()
	for q in p: cols.append(c0.lerp(c1, clampf((q.y - r.position.y) / r.size.y, 0, 1)))
	ci.draw_polygon(p, cols)

# things settle in: each slides up a little and fades in, one after another
static func intro(nodes: Array, delay := 0.03) -> void:
	for i in nodes.size():
		var n: CanvasItem = nodes[i]; if not is_instance_valid(n): continue
		var c := n as Control; var p0 := c.position if c else Vector2.ZERO
		n.modulate.a = 0.0
		if c: c.position = p0 + Vector2(0, 18)
		var tw := n.create_tween().set_parallel(true).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
		tw.tween_property(n, "modulate:a", 1.0, 0.28).set_delay(i * delay)
		if c: tw.tween_property(c, "position", p0, 0.34).set_delay(i * delay)

# a team in a chip: its abbreviation in its colours (c0 the fill, c1 the letters)
static func team_chip(parent: Control, r: Rect2, ab: String, c0: Color, c1: Color, size := 15) -> Panel:
	var p := panel(parent, r, c0, 6); p.add_theme_stylebox_override("panel", box(c0, 6, c1.darkened(0.2), 2))
	text_at(p, ab, 0, (r.size.y - size * 1.35) / 2, r.size.x, size, c1, 900, true, HORIZONTAL_ALIGNMENT_CENTER); return p

# the prompts laid out from the left (x, y): [[letter, what it does] ...]
static func prompts_left(parent: Control, items: Array, x := M, y := H - 40.0) -> void:
	for it in items:
		var c := GuiBadge.new(); c.letter = it[0]; c.position = Vector2(x, y); c.size = Vector2(24, 24); parent.add_child(c)
		var bw := 24.0 if String(it[0]).length() == 1 else String(it[0]).length() * 10.0 + 10
		x += bw + 6; var tw := float(String(it[1]).length()) * 9.6 + 14
		text_at(parent, it[1], x, y - 2, tw, 16, Color(0.9, 0.93, 0.97, 0.85), 700); x += tw + 14
