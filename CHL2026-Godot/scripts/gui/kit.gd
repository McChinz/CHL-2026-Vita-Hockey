# The menus' look (gui.gd, the screens in scripts/gui/): a modern NHL broadcast's - near-black panels with square-cut
# corners and a hairline of light along their tops over the blurred arena, a bar across the top with where you are
# and the title in tall condensed capitals (Anton), a legend bar across the foot with the buttons, the club's colour
# as the accent, the tile with focus stepping toward you in a crisp white frame with light sweeping over it. Sizes
# are for a 1280 x 720 screen (gui.gd scales the lot to the real one). Roboto (assets/fonts, the SIL Open Font
# License) at its condensed widths for words, Anton (OFL) for titles.
extends RefCounted
class_name GuiKit

const W := 1280.0
const H := 720.0
const M := 48.0                      # (the screen's margin)
const INK := Color("#f1f5f9")
const DIM := Color("#94a3b8")
const FAINT := Color("#64748b")
const GOLD := Color("#fde68a")
const GLASS := Color(0.045, 0.06, 0.095, 0.88)
const EDGE := Color(1, 1, 1, 0.07)
const ACC := Color("#f26b5b")        # (the game's own accent)
const RAD := 3                       # (corners: square-cut, barely rounded)
const TOP := 112.0                   # (the bar across the top)

static var _fonts := {}
static var crumb := ""               # (where you are, over the title: the mode - gui.gd sets it for each screen)

# the titles' face: Anton, tall and condensed
static func display() -> Font:
	if not _fonts.has("anton"): _fonts["anton"] = load("res://assets/fonts/Anton-Regular.ttf")
	return _fonts["anton"]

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
	var big := wght >= 900 and italic and size >= 20   # (a title: Anton, upright; the rest Roboto condensed)
	l.add_theme_font_override("font", display() if big else font(wght, 75 if wght >= 800 else 78, italic)); l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", col); l.mouse_filter = Control.MOUSE_FILTER_IGNORE; l.clip_text = true
	l.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	return l

# a label placed at (x, y), w wide (its height from the size); fit: smaller until it fits on one line
static func fit_at(parent: Control, text: String, x: float, y: float, w: float, size: int, col := INK, wght := 800, italic := false, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var f := display() if wght >= 900 and italic and size >= 20 else font(wght, 75 if wght >= 800 else 78, italic); var s := size
	while s > 9 and f.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, s).x > w: s -= 1
	var l := text_at(parent, text, x, y + (size - s) * 0.5, w, s, col, wght, italic, align); return l

# words over a few lines, w wide (lines: how many at most)
static func para_at(parent: Control, text: String, x: float, y: float, w: float, size: int, lines := 2, col := DIM, wght := 600) -> Label:
	var l := text_at(parent, text, x, y, w, size, col, wght); l.clip_text = false; l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART; l.text_overrun_behavior = TextServer.OVERRUN_NO_TRIMMING
	l.vertical_alignment = VERTICAL_ALIGNMENT_TOP; l.max_lines_visible = lines; l.size.y = size * 1.3 * lines; return l

# a label placed at (x, y), w wide (its height from the size)
static func text_at(parent: Control, text: String, x: float, y: float, w: float, size: int, col := INK, wght := 800, italic := false, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var l := label(text, size, col, wght, italic, align); l.position = Vector2(x, y); l.size = Vector2(w, size * 1.35); parent.add_child(l); return l

# a box's style: square-cut (radius is how round it was asked for: shown much tighter - the look's corners), its
# edge; a panel's glass gets a hairline of light along its top instead of an edge all round
static func box(bg: Color, radius := 10, edge := EDGE, edge_w := 1) -> StyleBoxFlat:
	var s := StyleBoxFlat.new(); s.bg_color = bg; s.set_corner_radius_all(_r(radius)); s.border_color = edge; s.set_border_width_all(edge_w)
	s.anti_aliasing = true; return s

# the look's corners for a radius asked for (pills - big radii on small things - keep a little more round)
static func _r(radius: int) -> int: return 0 if radius <= 0 else (RAD if radius < 18 else mini(radius, 8))

static func glass_box(bg := GLASS) -> StyleBoxFlat:
	var s := StyleBoxFlat.new(); s.bg_color = bg; s.set_corner_radius_all(RAD); s.anti_aliasing = true
	s.border_color = Color(1, 1, 1, 0.09); s.border_width_top = 1; return s

static func hexc(s: String, fallback := Color("#475569")) -> Color:
	return Color.from_string(s, fallback) if s != "" else fallback

# a rounded panel (not pressable): glass by default
static func panel(parent: Control, r: Rect2, bg := GLASS, radius := 10) -> Panel:
	var p := Panel.new(); p.position = r.position; p.size = r.size; p.mouse_filter = Control.MOUSE_FILTER_IGNORE
	p.add_theme_stylebox_override("panel", glass_box(bg) if bg.a > 0.3 and bg.get_luminance() < 0.25 else box(bg, radius, Color(0, 0, 0, 0), 0))
	parent.add_child(p); return p

# a tile: pressable, focusable (pad and touch). Its look - the glass, the accent along its foot, the edge and lift
# when it has focus - is GuiTile's; what's on it the screen adds as children (in its own coordinates)
static func tile(parent: Control, r: Rect2, id: String, accent := ACC, enabled := true, bg := GLASS) -> GuiTile:
	var t := GuiTile.new(); t.position = r.position; t.size = r.size; t.id = id; t.accent = accent; t.bg = bg; t.disabled = not enabled
	parent.add_child(t); t.setup(); return t

# a plain button: words in a pill (BACK, DELETE ...)
static func button(parent: Control, r: Rect2, id: String, text: String, accent := Color("#475569"), enabled := true, size := 20) -> GuiTile:
	var neutral := accent.s < 0.3   # (a plain grey button: the panels' dark; a coloured one: its colour, deep)
	var bg := Color(0.1, 0.125, 0.17, 0.92) if neutral else Color(accent.r * 0.42, accent.g * 0.42, accent.b * 0.42, 0.94)
	var t := tile(parent, r, id, accent if not neutral else Color("#cbd5e1"), enabled, bg if enabled else Color(0.12, 0.14, 0.18, 0.5))
	t.flat_foot = true
	fit_at(t, text.to_upper(), 10, (r.size.y - size * 1.35) / 2, r.size.x - 20, size, INK if enabled else FAINT, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	return t

# the screen's head: a bar across the top - where you are (the mode) small over the title in tall capitals, the
# line under it, the money at the right in its own block
static func header(parent: Control, title: String, sub := "", money_label := "", money := "", accent := ACC) -> void:
	var g := Gradient.new(); g.set_color(0, Color(0.01, 0.015, 0.03, 0.92)); g.set_color(1, Color(0.01, 0.015, 0.03, 0.0))
	var gt := GradientTexture2D.new(); gt.gradient = g; gt.fill_from = Vector2(0, 0); gt.fill_to = Vector2(0, 1); gt.width = 4; gt.height = 64
	var bar := TextureRect.new(); bar.texture = gt; bar.size = Vector2(W, TOP + 18); bar.stretch_mode = TextureRect.STRETCH_SCALE; bar.mouse_filter = Control.MOUSE_FILTER_IGNORE; parent.add_child(bar)
	var x := M
	if crumb != "" and crumb != title:
		text_at(parent, crumb, x, 16, W * 0.5, 13, Color(0.8, 0.84, 0.9, 0.7), 800)
	var tk := ColorRect.new(); tk.color = accent; tk.position = Vector2(x, 38); tk.size = Vector2(5, 42); tk.mouse_filter = Control.MOUSE_FILTER_IGNORE; parent.add_child(tk)
	fit_at(parent, title.to_upper(), x + 16, 30, W * 0.6, 46, INK, 900, true)
	if sub != "": fit_at(parent, sub, x + 18, 86, W * 0.66, 15, Color(0.86, 0.89, 0.93, 0.85), 700)
	if money != "":
		var w := 230.0; var p := Panel.new(); p.position = Vector2(W - M - w, 30); p.size = Vector2(w, 54); p.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var sb := glass_box(Color(0.03, 0.04, 0.07, 0.9)); sb.border_color = Color(GOLD.r, GOLD.g, GOLD.b, 0.5); sb.border_width_top = 0; sb.border_width_left = 3; p.add_theme_stylebox_override("panel", sb); parent.add_child(p)
		text_at(p, money_label.to_upper(), 16, 6, w - 30, 12, DIM, 800)
		fit_at(p, money, 16, 20, w - 30, 26, GOLD, 900, true, HORIZONTAL_ALIGNMENT_RIGHT)

# the legend bar across the foot: [[button letter, what it does] ...] at its right (A select, B back... - the
# Nintendo layout's letters)
static func prompts(parent: Control, items: Array) -> void:
	_legend_bar(parent)
	var x := W - M; var y := H - 35.0
	for i in range(items.size() - 1, -1, -1):
		var it: Array = items[i]; var s := String(it[1]).to_upper(); var tw := font(800, 75).get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x + 4
		x -= tw; text_at(parent, s, x, y + 1, tw, 14, Color(0.88, 0.91, 0.95), 800)
		var bw := 22.0 if String(it[0]).length() == 1 else String(it[0]).length() * 10.0 + 10
		x -= bw + 8; var c := GuiBadge.new(); c.letter = it[0]; c.position = Vector2(x, y); c.size = Vector2(22, 22); parent.add_child(c)
		x -= 22

static func _legend_bar(parent: Control) -> void:
	if parent.has_node("legend"): return
	var b := ColorRect.new(); b.name = "legend"; b.color = Color(0.01, 0.015, 0.03, 0.78); b.position = Vector2(0, H - 46); b.size = Vector2(W, 46); b.mouse_filter = Control.MOUSE_FILTER_IGNORE; parent.add_child(b)
	var ln := ColorRect.new(); ln.color = Color(1, 1, 1, 0.07); ln.position = Vector2(0, 0); ln.size = Vector2(W, 1); ln.mouse_filter = Control.MOUSE_FILTER_IGNORE; b.add_child(ln)

# the dark wash over the arena behind a screen: deep navy, heavier at the left and the foot where the words sit, two
# faint shafts of light falling across it from the top right, the corners darker
static func wash(parent: Control) -> void:
	var g := Gradient.new(); g.set_color(0, Color(0.012, 0.018, 0.04, 0.9)); g.set_color(1, Color(0.012, 0.018, 0.04, 0.5))
	var gt := GradientTexture2D.new(); gt.gradient = g; gt.fill_from = Vector2(0, 0.3); gt.fill_to = Vector2(1, 0.7); gt.width = 256; gt.height = 256
	var r := TextureRect.new(); r.texture = gt; r.position = Vector2.ZERO; r.size = Vector2(W, H); r.stretch_mode = TextureRect.STRETCH_SCALE; r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	parent.add_child(r)
	for k in 2:
		var sh := Polygon2D.new(); var x0 := W * (0.62 + 0.16 * k)
		sh.polygon = PackedVector2Array([Vector2(x0, 0), Vector2(x0 + 90 + 60 * k, 0), Vector2(x0 - 260 + 60 * k, H), Vector2(x0 - 420, H)])
		sh.vertex_colors = PackedColorArray([Color(0.75, 0.85, 1, 0.05), Color(0.75, 0.85, 1, 0.05), Color(0.75, 0.85, 1, 0.0), Color(0.75, 0.85, 1, 0.0)]); parent.add_child(sh)
	var vg := Gradient.new(); vg.set_color(0, Color(0, 0, 0, 0)); vg.set_color(1, Color(0, 0, 0, 0.45))
	var vt := GradientTexture2D.new(); vt.gradient = vg; vt.fill = GradientTexture2D.FILL_RADIAL; vt.fill_from = Vector2(0.5, 0.45); vt.fill_to = Vector2(1.05, 1.05); vt.width = 128; vt.height = 128
	var v := TextureRect.new(); v.texture = vt; v.size = Vector2(W, H); v.stretch_mode = TextureRect.STRETCH_SCALE; v.mouse_filter = Control.MOUSE_FILTER_IGNORE; parent.add_child(v)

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
	var p := panel(parent, r, c0, 6); var sb := box(c0, 2, c1, 0); sb.border_width_bottom = 3; p.add_theme_stylebox_override("panel", sb)
	text_at(p, ab, 0, (r.size.y - size * 1.35) / 2, r.size.x, size, c1, 900, true, HORIZONTAL_ALIGNMENT_CENTER); return p

# the prompts laid out from the left (x, y): [[letter, what it does] ...] (on the legend bar when they're at the foot)
static func prompts_left(parent: Control, items: Array, x := M, y := H - 35.0) -> void:
	if y >= H - 50: _legend_bar(parent)
	for it in items:
		var c := GuiBadge.new(); c.letter = it[0]; c.position = Vector2(x, y); c.size = Vector2(22, 22); parent.add_child(c)
		var bw := 22.0 if String(it[0]).length() == 1 else String(it[0]).length() * 10.0 + 10
		x += bw + 8; var s := String(it[1]).to_upper(); var tw := font(800, 75).get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x + 4
		text_at(parent, s, x, y + 1, tw, 14, Color(0.88, 0.91, 0.95), 800); x += tw + 22
