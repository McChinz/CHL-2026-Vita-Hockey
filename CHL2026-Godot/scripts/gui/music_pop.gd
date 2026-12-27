# The music's now-playing pop-up (game.gd hands it ChlGame.music_state() each frame: music.cpp): it rises from the
# foot at the left for a few seconds as a track starts - an equaliser dancing on the accent, NOW PLAYING, the title
# and artist, how far in. If the music can't play, why (for a few seconds).
extends Control

const W := 1280.0
const H := 720.0
var d := {}
var _json := ""
var t := 0.0
var _err_t := -1.0

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE; set_anchors_preset(Control.PRESET_FULL_RECT)

func frame(s: String, dt: float) -> void:
	t += dt
	if s != _json:
		_json = s; var p: Variant = JSON.parse_string(s) if s != "" else {}
		d = p if typeof(p) == TYPE_DICTIONARY else {}
	var err := String(d.get("err", "")) != ""
	if err and _err_t < 0.0: _err_t = t
	if not err: _err_t = -1.0
	visible = not d.is_empty() and (not err or t - _err_t < 6.0)
	if visible: queue_redraw()

func _draw() -> void:
	var vs := get_viewport_rect().size; var k := minf(vs.y / H, vs.x / W); var org := Vector2((vs.x - W * k) / 2, (vs.y - H * k) / 2)
	draw_set_transform(org, 0.0, Vector2(k, k))
	var sl := float(d.get("k", 1.0)); var err := String(d.get("err", "")) != ""
	if err: sl = clampf(minf((t - _err_t) / 0.4, (6.0 - (t - _err_t)) / 0.4), 0.0, 1.0)
	var w := 440.0; var h := 92.0; var x := 28.0; var y := H - (h + 26.0) * sl
	draw_colored_polygon(GuiKit.rrect(Rect2(x + 3, y + 5, w, h), 14), Color(0, 0, 0, 0.35))
	draw_colored_polygon(GuiKit.rrect(Rect2(x, y, w, h), 14), Color(0.04, 0.055, 0.11, 0.95))
	draw_rect(Rect2(x + 16, y, w - 32, 1.5), Color(1, 1, 1, 0.08))
	var c := h - 18.0; var cx := x + 9; var cy := y + 9; var ac := GuiKit.ACC
	GuiKit.draw_grad(self, Rect2(cx, cy, c, c), 10, ac, Color("#7c2d12"))
	for i in 5:
		var ph := t * (3.1 + i * 1.7) + i * 1.3; var hh := c * (0.18 + 0.5 * (0.5 + 0.5 * sin(ph)) * (0.6 + 0.4 * sin(ph * 0.37 + i)))
		draw_rect(Rect2(cx + c * (0.17 + i * 0.14), cy + c * 0.82 - hh, c * 0.09, hh), Color(1, 1, 1, 0.92))
	var tx := cx + c + 14; var tw := x + w - tx - 14; var f := GuiKit.font(800, 78); var fb := GuiKit.font(900, 78)
	if err:
		draw_string(fb, Vector2(tx, y + 30), "MUSIC", HORIZONTAL_ALIGNMENT_LEFT, tw, 13, Color("#94a3b8"))
		draw_string(f, Vector2(tx, y + 58), String(d.get("err", "")), HORIZONTAL_ALIGNMENT_LEFT, tw, 15, Color("#fca5a5"))
		return
	draw_string(fb, Vector2(tx, y + 24), "NOW PLAYING", HORIZONTAL_ALIGNMENT_LEFT, tw, 11, ac)
	draw_string(fb, Vector2(tx, y + 48), String(d.get("t", "")), HORIZONTAL_ALIGNMENT_LEFT, tw, 20, Color.WHITE)
	draw_string(f, Vector2(tx, y + 68), String(d.get("a", "")), HORIZONTAL_ALIGNMENT_LEFT, tw, 14, Color("#cbd5e1"))
	var pos := float(d.get("pos", 0)); var ln := float(d.get("len", 0)); var fr := minf(1.0, pos / ln) if ln > 0 else 0.0
	draw_rect(Rect2(tx, y + 78, tw * 0.74, 3), Color(1, 1, 1, 0.15)); draw_rect(Rect2(tx, y + 78, tw * 0.74 * fr, 3), ac)
	var mm := func(s: float) -> String: return "%d:%02d" % [int(s) / 60, int(s) % 60]
	var ts: String = (mm.call(pos) + " / " + mm.call(ln)) if ln > 0 else mm.call(pos)
	draw_string(f, Vector2(tx, y + 84), ts, HORIZONTAL_ALIGNMENT_RIGHT, tw, 10, Color("#94a3b8"))
