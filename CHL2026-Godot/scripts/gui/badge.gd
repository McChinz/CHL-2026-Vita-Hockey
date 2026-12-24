# A pad button's letter in a disc (kit.gd prompts): A, B, X, Y in the Nintendo layout's colours, or L / R / + / -.
extends Control
class_name GuiBadge

var letter := "A"
const COLS := {"A": Color("#ef4444"), "B": Color("#f59e0b"), "X": Color("#3b82f6"), "Y": Color("#22c55e")}

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _draw() -> void:
	var c: Color = COLS.get(letter, Color("#475569")); var r := size.y / 2
	if letter.length() == 1 and COLS.has(letter): draw_circle(size / 2, r, c)
	else: draw_style_box(GuiKit.box(c, int(r)), Rect2(Vector2.ZERO, Vector2(maxf(size.x, letter.length() * 10.0 + 10), size.y)))
	var f := GuiKit.font(900, 78); var fs := int(size.y * 0.62); var tw := f.get_string_size(letter, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
	var w := size.x if COLS.has(letter) else maxf(size.x, letter.length() * 10.0 + 10)
	draw_string(f, Vector2((w - tw) / 2, size.y / 2 + fs * 0.36), letter, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color.WHITE)
