# Be a Pro's colour picker (gui.h: "pro|main|pick"), before you buy or recolour something for the apartment: a big
# chip of the colour you've picked (a grey check: as it comes), the swatches (ORIGINAL first), then BUY / USE IT.
# B goes back to the store.
extends GuiScreen

class Chip extends Control:
	var col := Color.TRANSPARENT
	var orig := true
	func _draw() -> void:
		var r := Rect2(Vector2.ZERO, size)
		if orig:
			for i in 16: draw_rect(Rect2(size.x * i / 16.0, 0, size.x / 16.0 + 1, size.y), Color("#475569") if i % 2 else Color("#334155"))
		else:
			GuiKit.draw_grad(self, r, 14, col.lightened(0.12), col.darkened(0.12))
			draw_rect(Rect2(0, 0, size.x, size.y * 0.3), Color(1, 1, 1, 0.08))

const Preview := preload("res://scripts/apt/preview.gd")
var _pv: Control
var _fid := "-"

func build(dd: Dictionary) -> void:
	d = dd; back_id = "hpick:no"; start_id = "ph:exit"
	GuiKit.wash(self)
	GuiKit.header(self, String(d.get("n", "")), "PICK A COLOUR   |   " + String(d.get("what", "")), "CASH", String(d.get("cash", "")), Color("#38bdf8"))
	var sw: Array = d.get("sw", []); var sel := int(d.get("sel", -1))
	var pw := 360.0; var x := GuiKit.M; var w := GuiKit.W - 2 * GuiKit.M - pw - 16   # (the piece in 3D on the right)
	var ch := Chip.new(); ch.position = Vector2(x, 124); ch.size = Vector2(w, 110); ch.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if sel >= 0 and sel < sw.size(): ch.orig = false; ch.col = GuiKit.hexc(sw[sel].c)
	add_child(ch); _anim.append(ch)
	var nm := "AS IT COMES" if ch.orig else String(sw[sel].n); var lum := ch.col.r * 0.3 + ch.col.g * 0.59 + ch.col.b * 0.11
	GuiKit.text_at(ch, nm, 0, 36, w, 30, Color("#0f172a") if not ch.orig and lum > 0.62 else Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	var all := [{"id": "hcol:-1", "n": "ORIGINAL", "c": ""}] + sw
	var cols := 6; var gap := 12.0; var sz := (w - gap * (cols - 1)) / cols; var rows := int(ceil(all.size() / float(cols)))
	var sh := minf(74.0, (GuiKit.H - 260 - 120 - gap * (rows - 1)) / maxf(1, rows))
	for i in all.size():
		var q: Dictionary = all[i]; var c := i % cols; var r := i / cols; var on := i - 1 == sel
		var col := GuiKit.hexc(String(q.c), Color("#334155"))
		var t := tile(Rect2(x + c * (sz + gap), 256 + r * (sh + gap), sz, sh), String(q.id), Color("#ffd54a") if on else col.lightened(0.3), true, Color(col.r, col.g, col.b, 0.95))
		if i == 0: GuiKit.text_at(t, "ORIGINAL", 0, (sh - 20) / 2, sz, 14, Color("#cbd5e1"), 900, false, HORIZONTAL_ALIGNMENT_CENTER)
		if on:
			var ring := Panel.new(); ring.position = Vector2(-4, -4); ring.size = Vector2(sz + 8, sh + 8); ring.mouse_filter = Control.MOUSE_FILTER_IGNORE
			ring.add_theme_stylebox_override("panel", GuiKit.box(Color(0, 0, 0, 0), 12, Color("#ffd54a"), 3)); t.add_child(ring); first = t
	var by := 256 + rows * (sh + gap) + 12
	var ok := bool(d.get("ok", false))
	var b := button(Rect2(x, by, 380, 54), "hpick:ok", String(d.get("lb", "")), Color("#16a34a") if ok else Color("#475569"), ok, 22)
	button(Rect2(x + 396, by, 200, 54), "hpick:no", "BACK")
	if first == null or sel < 0: first = b if ok else first
	GuiKit.prompts(self, [["A", "PICK / BUY"], ["B", "BACK"]])
	var px := GuiKit.W - GuiKit.M - pw
	var bg := GuiKit.panel(self, Rect2(px, 124, pw, GuiKit.H - 124 - 104), GuiKit.GLASS, 14); bg.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_pv = Preview.new(); _pv.position = Vector2(px + 6, 130); _pv.size = Vector2(pw - 12, GuiKit.H - 124 - 116); add_child(_pv)
	settle()

# the piece in the colour the focus is on (or the one picked), in 3D
func _process(_dt: float) -> void:
	if _pv == null or not d.has("opt"): return
	var f := focused_id(); var sw: Array = d.get("sw", [])
	var k := int(f.substr(5)) if f.begins_with("hcol:") else int(d.get("sel", -1))
	var col := String(sw[k].c) if k >= 0 and k < sw.size() else ""
	var key := "%d:%d:%s" % [int(d.get("slot", -1)), int(d.get("opt", 0)), col]
	if key == _fid: return
	_fid = key
	var aw: Object = Engine.get_meta("apt_world", null)
	if aw == null: return
	var r: Array = aw.preview(int(d.get("slot", -1)), int(d.get("opt", 0)), col, bool(d.get("ctr", false)))
	(_pv as Object).call("show_piece", key, r[0] if r.size() > 0 else null, r[1] if r.size() > 1 else Vector2(-1, 0))
