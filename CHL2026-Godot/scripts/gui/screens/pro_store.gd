# Be a Pro's home stores (gui.h): "pro|main|store" - what you can put in a spot of the apartment you looked at in
# build mode (a couch, a TV, the floor, the paint, the drywall...) - and "pro|main|ctr", the kitchen counter's small
# appliances (four out at most). Each as a row: its name, what it is, what it does for you, what it costs or that you
# own it, the one in use lit (and its colour). A buys or swaps in (some ask for a colour first: pro_pick.gd); B closes.
extends GuiScreen

const Preview := preload("res://scripts/apt/preview.gd")
var _pv: Control
var _fid := "-"
var _rows := {}

func build(dd: Dictionary) -> void:
	d = dd; back_id = "ph:close"; start_id = "ph:exit"
	var ctr := String(d.get("sub", "")) == "ctr"
	var pw := 330.0   # (the 3D look at what's focused: a panel on the right)
	GuiKit.wash(self)
	if ctr: GuiKit.header(self, "THE COUNTER", String(d.get("out", "")), "CASH", String(d.get("cash", "")), Color("#38bdf8"))
	else: GuiKit.header(self, String(d.get("title", "HOME STORE")), "HOME STORE" + ("   |   FIX THE DRYWALL FIRST" if bool(d.get("wall", false)) else ""), "CASH", String(d.get("cash", "")), Color("#fca5a5") if bool(d.get("wall", false)) else Color("#38bdf8"))
	var rows: Array = d.get("rows", []); var n := rows.size()
	var two := n > 6; var cols := 2 if two else 1; var gap := 14.0
	var cw := (GuiKit.W - 2 * GuiKit.M - pw - gap - gap * (cols - 1)) / cols if two else minf(860.0, GuiKit.W - 2 * GuiKit.M - pw - gap)
	var per := int(ceil(n / float(cols))); var top := 126.0
	var rh := minf(96.0, (GuiKit.H - top - 96 - gap * (per - 1)) / maxf(1, per))
	var want := String(d.get("first", ""))
	for i in n:
		var q: Dictionary = rows[i]; var c := i / per if two else 0; var r := i % per if two else i
		var lit := bool(q.get("eq", false)) or bool(q.get("on", false)); var ok := bool(q.get("ok", false))
		var t := tile(Rect2(GuiKit.M + c * (cw + gap), top + r * (rh + gap * 0.6), cw, rh), String(q.id), Color("#38bdf8") if lit else Color("#64748b"), ok, Color(0.05, 0.12, 0.22, 0.88) if lit else GuiKit.GLASS)
		if lit:
			var bar := ColorRect.new(); bar.color = Color("#38bdf8"); bar.position = Vector2(0, 10); bar.size = Vector2(4, rh - 20); t.add_child(bar)
		var tag := String(q.get("tag", "")); var tc := GuiKit.hexc(q.get("tc", "#ffd54a"))
		GuiKit.fit_at(t, String(q.n), 20, 10, cw * 0.6, 21, Color.WHITE if ok else GuiKit.DIM, 900, true)
		GuiKit.text_at(t, tag, cw * 0.6, 12, cw * 0.4 - 20, 17, tc, 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
		if q.has("col"):
			var sw := GuiKit.panel(t, Rect2(cw - 20 - GuiKit.font(900).get_string_size(tag, HORIZONTAL_ALIGNMENT_LEFT, -1, 17).x - 34, 14, 22, 22), GuiKit.hexc(q.col), 11)
			sw.add_theme_stylebox_override("panel", GuiKit.box(GuiKit.hexc(q.col), 11, Color(1, 1, 1, 0.6), 2))
		var yy := 40.0
		var ds := String(q.get("d", ""))
		if ds != "" and rh > 70: GuiKit.fit_at(t, ds, 20, yy, cw - 40, 15, Color("#cbd5e1"), 600); yy += 22
		var fx := String(q.get("fx", ""))
		if fx != "": GuiKit.fit_at(t, fx, 20, yy, cw - 40, 14, Color("#7CFC9A"), 800)
		if String(q.id) == want and ok: first = t
		_rows[String(q.id)] = q
	GuiKit.prompts(self, [["A", "BUY / PUT OUT / AWAY" if ctr else "BUY / USE"], ["B", "CLOSE"]])
	var px := GuiKit.W - GuiKit.M - pw
	var bg := GuiKit.panel(self, Rect2(px, top, pw, GuiKit.H - top - 104), GuiKit.GLASS, 14); bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_pv = Preview.new(); _pv.position = Vector2(px + 6, top + 6); _pv.size = Vector2(pw - 12, GuiKit.H - top - 116); add_child(_pv)
	settle()

# the piece the focus is on, in 3D (apt_world builds it as it would stand in your place)
func _process(_dt: float) -> void:
	if _pv == null: return
	var f := focused_id()
	if f == _fid: return
	_fid = f
	var aw: Object = Engine.get_meta("apt_world", null)
	if aw == null or f == "": return
	var q: Dictionary = _rows.get(f, {}); var col := String(q.get("col", ""))
	var r: Array = []
	if f.begins_with("hb:"):
		var k := f.split(":"); r = aw.preview(int(k[1]), int(k[2]), col)
	elif f.begins_with("hc:"): r = aw.preview(-1, int(f.substr(3)), col, true)
	(_pv as Object).call("show_piece", f + col, r[0] if r.size() > 0 else null, r[1] if r.size() > 1 else Vector2(-1, 0))
