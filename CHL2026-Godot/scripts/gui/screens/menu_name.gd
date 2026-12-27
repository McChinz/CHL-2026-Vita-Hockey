# Naming your player or your team (gui.h: "menu|name"): the box (or the first and last name boxes - tap one to type
# in it), the keyboard - SHIFT for one capital, twice for CAPS LOCK, < to rub out - SPACE (or on to the next box),
# a random name, NEXT / CREATE when there's a name, CANCEL.
extends GuiScreen

const ROWS := ["qwertyuiop", "asdfghjkl", "^zxcvbnm<"]

func build(dd: Dictionary) -> void:
	d = dd; back_id = "namecancel"
	GuiKit.wash(self)
	var two := bool(d.get("two", false)); var up := bool(d.get("shift", false)) or bool(d.get("caps", false))
	GuiKit.header(self, "NAME YOUR PLAYER" if two else "NAME YOUR TEAM")
	var M := GuiKit.M; var W := GuiKit.W - 2 * M
	if two:
		var hw := (W - 20) / 2
		for f in 2:
			var on := int(d.get("field", 0)) == f; var t := tile(Rect2(M + f * (hw + 20), 104, hw, 84), "nf:%d" % f, Color("#ffd54a") if on else Color("#475569"))
			GuiKit.text_at(t, "LAST NAME" if f else "FIRST NAME", 18, 8, hw - 36, 14, Color("#ffd54a") if on else GuiKit.DIM, 800)
			GuiKit.fit_at(t, String(d.get("last" if f else "first", "")) + ("_" if on else ""), 18, 30, hw - 36, 36, Color.WHITE if on else Color("#cbd5e1"), 900, true)
	else:
		var p := GuiKit.panel(self, Rect2(M, 104, W, 84), Color(0.03, 0.05, 0.1, 0.8), 10); _anim.append(p)
		GuiKit.fit_at(p, String(d.get("name", "")) + "_", 0, 16, W, 40, Color("#ffd54a"), 900, true, HORIZONTAL_ALIGNMENT_CENTER)
	var kw := 92.0; var kh := 70.0; var gp := 10.0; var y0 := 212.0; var keyFirst: Control = null
	for ri in 3:
		var r: String = ROWS[ri]; var tot := r.length() * (kw + gp) - gp; var sx := (GuiKit.W - tot) / 2
		for ci in r.length():
			var c := r[ci]; var lb := ("CAPS" if bool(d.get("caps", false)) else "SHIFT") if c == "^" else ("<" if c == "<" else (c.to_upper() if up else c))
			var acc := Color("#b45309") if c == "<" else (Color("#2563eb") if c == "^" and up else Color("#334155"))
			var t := tile(Rect2(sx + ci * (kw + gp), y0 + ri * (kh + gp), kw, kh), "key:" + c, acc)
			GuiKit.text_at(t, lb, 0, kh / 2 - 17 if lb.length() == 1 else kh / 2 - 10, kw, 26 if lb.length() == 1 else 15, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
			if not keyFirst: keyFirst = t
	var by := y0 + 3 * (kh + gp); var sw := 10 * (kw + gp) - gp; var bx := (GuiKit.W - sw) / 2
	var sp := tile(Rect2(bx, by, sw * 0.62, kh), "key:_", Color("#334155")); GuiKit.text_at(sp, "SPACE / NEXT BOX" if two else "SPACE", 0, kh / 2 - 11, sw * 0.62, 17, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	var rn := tile(Rect2(bx + sw * 0.64, by, sw * 0.36, kh), "rand", Color("#7c3aed")); GuiKit.text_at(rn, "RANDOM", 0, kh / 2 - 11, sw * 0.36, 17, Color.WHITE, 900, false, HORIZONTAL_ALIGNMENT_CENTER)
	var b2 := 320.0; var by2 := by + kh + 22
	button(Rect2(GuiKit.W / 2 - b2 - 10, by2, b2, 56), "namego", String(d.get("go", "NEXT")), Color("#16a34a"), bool(d.get("ok", false)))
	button(Rect2(GuiKit.W / 2 + 10, by2, b2, 56), "namecancel", "CANCEL")
	if keyFirst: first = keyFirst
	GuiKit.prompts(self, [["A", "TYPE"], ["B", "CANCEL"]])
	settle()
