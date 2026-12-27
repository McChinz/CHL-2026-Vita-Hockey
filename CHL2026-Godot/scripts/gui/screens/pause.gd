# A game, paused (gui.h: "game|pause" - ui.cpp pauseGui): over the game held behind it, soft. The score at the top,
# the four tabs (L / R move along them), RESUME big at the left with QUIT MATCH under it; at the right the tab's page:
# HOME the two teams' numbers side by side (a bar for who's ahead), GAME STATS your game and the goalies', CONTROLS,
# SETTINGS (each changed with A, saved with the main menu's). B resumes.
extends GuiScreen

const Hud := preload("res://scripts/gui/hud.gd")
const TABS := ["HOME", "GAME STATS", "CONTROLS", "SETTINGS"]

func build(dd: Dictionary) -> void:
	d = dd; back_id = "resume"; l_id = String(d.get("prev", "")); r_id = String(d.get("next", ""))
	var dim := ColorRect.new(); dim.color = Color(0.01, 0.02, 0.05, 0.4); dim.size = size; dim.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(dim)
	GuiKit.wash(self)
	var teams: Array = d.get("teams", []); var tab := int(d.get("tab", 0)); var M := GuiKit.M
	# the top: PAUSED, the score, the clock and period
	GuiKit.text_at(self, "PAUSED", M, 22, 300, 40, Color.WHITE, 900, true)
	if teams.size() == 2:
		var a: Dictionary = teams[0]; var b: Dictionary = teams[1]
		GuiKit.text_at(self, "%s %d  -  %d %s" % [a.get("ab", ""), int(a.get("sc", 0)), int(b.get("sc", 0)), b.get("ab", "")], M + 220, 32, 420, 26, GuiKit.INK, 900)
		GuiKit.text_at(self, String(d.get("clk", "")) + "   |   " + String(d.get("per", "")), M + 560, 36, 360, 20, GuiKit.DIM, 800)
	var acc := ColorRect.new(); acc.color = GuiKit.ACC; acc.position = Vector2(M, 76); acc.size = Vector2(80, 4); add_child(acc)
	# the tabs
	var tw := (GuiKit.W - 2 * M - 3 * 12.0) / 4
	for k in 4:
		var t := tile(Rect2(M + k * (tw + 12), 96, tw, 46), "ptab:%d" % k, GuiKit.ACC, true, Color(1, 1, 1, 0.92) if k == tab else GuiKit.GLASS)
		GuiKit.text_at(t, TABS[k], 0, 11, tw, 18, Color("#0b1220") if k == tab else GuiKit.INK, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	# the left: resume, quit
	var lx := M; var lw := 420.0; var by := 168.0
	var res := tile(Rect2(lx, by, lw, 230), "resume", GuiKit.ACC)
	GuiKit.text_at(res, "RESUME", 0, 74, lw, 64, Color.WHITE, 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	GuiKit.text_at(res, "B", 0, 160, lw, 18, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	first = res
	var q := tile(Rect2(lx, by + 248, lw, 70), "quit", Color("#ef4444"))
	GuiKit.text_at(q, "QUIT MATCH", 0, 20, lw, 26, Color("#fca5a5"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	if d.has("note"): GuiKit.para_at(self, String(d.note), lx, by + 330, lw, 15, 2, GuiKit.DIM, 600)
	# the right: the tab's page
	var rx := M + lw + 40; var rw := GuiKit.W - M - rx; var ry := by
	var pg := GuiKit.panel(self, Rect2(rx, ry, rw, 448), Color(0.03, 0.05, 0.1, 0.78), 14)
	_anim.append(pg)
	if tab == 3: _opts(rx, ry, rw)
	elif tab == 0: _home(pg, rw, teams)
	else: _lines(pg, rw)
	GuiKit.prompts(self, [["A", "SELECT"], ["B", "RESUME"], ["L", "PREVIOUS"], ["R", "NEXT"]])
	settle()

# HOME: the two teams' numbers
func _home(pg: Control, rw: float, teams: Array) -> void:
	if teams.size() == 2:
		for i in 2:
			var e: Dictionary = teams[i]; var c := GuiKit.hexc(String(e.get("c", "")))
			var chip := GuiKit.team_chip(pg, Rect2(24 if i == 0 else rw - 24 - 92, 16, 92, 40), String(e.get("ab", "")), c, GuiKit.hexc(String(e.get("s", "")), Color.WHITE), 22)
			chip.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var sc := GuiKit.panel(pg, Rect2(rw / 2 - 70, 18, 140, 36), Color("#e2e8f0"), 18)
		GuiKit.text_at(sc, "%d - %d" % [int((teams[0] as Dictionary).get("sc", 0)), int((teams[1] as Dictionary).get("sc", 0))], 0, 4, 140, 24, Color("#0f172a"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	var rows: Array = d.get("rows", []); var rh := minf(38.0, 370.0 / maxf(1, rows.size())); var y := 70.0
	for r in rows:
		var q: Dictionary = r
		GuiKit.text_at(pg, String(q.get("n", "")), 0, y, rw, 13, GuiKit.DIM, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
		GuiKit.text_at(pg, String(q.get("a", "")), 24, y + 4, 140, 22, GuiKit.INK, 900)
		GuiKit.text_at(pg, String(q.get("b", "")), rw - 164, y + 4, 140, 22, GuiKit.INK, 900, false, HORIZONTAL_ALIGNMENT_RIGHT)
		var f := float(q.get("f", -1.0)); var bw := rw * 0.5; var bx := rw / 2 - bw / 2
		var bar := ColorRect.new(); bar.color = Color(0.58, 0.64, 0.72, 0.25); bar.position = Vector2(bx, y + 24); bar.size = Vector2(bw, 3); pg.add_child(bar)
		if f >= 0.0:
			var fb := ColorRect.new(); fb.color = Color("#60a5fa"); fb.position = Vector2(bx, y + 24); fb.size = Vector2(bw * f, 3); pg.add_child(fb)
		y += rh

# GAME STATS, CONTROLS: headed lines, the what at the left and its value at the right
func _lines(pg: Control, rw: float) -> void:
	var lines: Array = d.get("lines", []); var lh := minf(30.0, 420.0 / maxf(1, lines.size())); var y := 14.0
	for l in lines:
		var q: Array = l; var hd := bool(q[2]); var a := Hud.pad_words(String(q[0])); var b := Hud.pad_words(String(q[1]))
		if hd: GuiKit.text_at(pg, a, 24, y + 2, rw - 48, 17, GuiKit.ACC, 900, true)
		else:
			var aw := GuiKit.font(700, 78).get_string_size(a, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x + 18
			GuiKit.text_at(pg, a, 24, y + 4, aw, 14, Color("#cbd5e1"), 700)
			GuiKit.fit_at(pg, b, 24 + aw, y + 4, rw - 48 - aw, 15, Color.WHITE, 800, false, HORIZONTAL_ALIGNMENT_RIGHT)
			var ln := ColorRect.new(); ln.color = Color(0.58, 0.64, 0.72, 0.16); ln.position = Vector2(24, y + lh - 2); ln.size = Vector2(rw - 48, 1); pg.add_child(ln)
		y += lh

# SETTINGS: each a tile (A changes it)
func _opts(rx: float, ry: float, rw: float) -> void:
	var opts: Array = d.get("opts", []); var rh := 448.0 / maxf(1, opts.size())
	for i in opts.size():
		var q: Dictionary = opts[i]; var on := bool(q.get("on", false))
		var t := tile(Rect2(rx, ry + i * rh + 3, rw, rh - 6), String(q.get("id", "")), Color("#14b8a6") if on else Color("#475569"))
		GuiKit.text_at(t, String(q.get("lb", "")), 20, 10, rw * 0.55, 18, Color.WHITE, 900)
		GuiKit.fit_at(t, Hud.pad_words(String(q.get("d", ""))), 20, rh * 0.5 - 2, rw * 0.58, 13, GuiKit.DIM, 600)
		var pw := rw * 0.34; var pill := GuiKit.panel(t, Rect2(rw - pw - 16, (rh - 6) / 2 - 18, pw, 36), Color(0.08, 0.72, 0.65, 0.9) if on else Color(0.28, 0.33, 0.41, 0.75), 18)
		GuiKit.fit_at(pill, String(q.get("v", "")), 8, 8, pw - 16, 16, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
