# A Be a Pro app's icon (the phone's home screen): a rounded square in the app's colours with a simple white picture
# of what it is - k is the app (pro_draw.cpp APPS: schedule, health, upgrades, training, GM connect, gear shop,
# performance, league, news, goals, messages, settings, my team, hockeymon, casino, exit).
extends Control
class_name GuiIcon

var k := 0
var c0 := Color.WHITE
var c1 := Color.GRAY

func _ready() -> void: mouse_filter = Control.MOUSE_FILTER_IGNORE

func _draw() -> void:
	var s := size.x; var r := Rect2(Vector2.ZERO, size); GuiKit.draw_grad(self, r, s * 0.24, c0, c1)
	var u := s / 10.0; var w := Color(1, 1, 1, 0.95); var ink := c1.darkened(0.25); var c := size / 2
	match k:
		0:   # a calendar
			draw_rect(Rect2(u * 2, u * 2.6, u * 6, u * 5.2), w); draw_rect(Rect2(u * 2, u * 2.6, u * 6, u * 1.4), Color("#ef4444"))
			for i in 3:
				for j in 2: draw_rect(Rect2(u * (2.6 + i * 1.8), u * (4.6 + j * 1.5), u * 1.1, u * 0.9), ink)
		1:   # a heart
			draw_circle(Vector2(u * 3.8, u * 4.2), u * 1.6, w); draw_circle(Vector2(u * 6.2, u * 4.2), u * 1.6, w)
			draw_colored_polygon(PackedVector2Array([Vector2(u * 2.3, u * 4.8), Vector2(u * 7.7, u * 4.8), Vector2(u * 5, u * 8)]), w)
		2:   # an arrow up
			draw_colored_polygon(PackedVector2Array([Vector2(u * 5, u * 1.8), Vector2(u * 8, u * 5), Vector2(u * 6.1, u * 5), Vector2(u * 6.1, u * 8.2), Vector2(u * 3.9, u * 8.2), Vector2(u * 3.9, u * 5), Vector2(u * 2, u * 5)]), w)
		3:   # a dumbbell
			draw_rect(Rect2(u * 2.8, u * 4.6, u * 4.4, u * 0.8), w)
			for x in [1.8, 2.6, 6.6, 7.4]: draw_rect(Rect2(u * x, u * (3.2 if x == 2.6 or x == 6.6 else 3.8), u * 0.8, u * (3.6 if x == 2.6 or x == 6.6 else 2.4)), w)
		4:   # a briefcase
			draw_rect(Rect2(u * 2, u * 3.6, u * 6, u * 4.4), w); draw_rect(Rect2(u * 3.8, u * 2.4, u * 2.4, u * 1.2), Color(0, 0, 0, 0)); draw_rect(Rect2(u * 3.8, u * 2.4, u * 2.4, u * 1.2), w, false, u * 0.5)
			draw_rect(Rect2(u * 2, u * 5.3, u * 6, u * 0.5), ink)
		5:   # a shopping bag
			draw_colored_polygon(PackedVector2Array([Vector2(u * 2.4, u * 3.8), Vector2(u * 7.6, u * 3.8), Vector2(u * 8, u * 8.2), Vector2(u * 2, u * 8.2)]), w)
			draw_arc(Vector2(u * 5, u * 3.8), u * 1.5, PI, TAU, 16, w, u * 0.5, true)
		6:   # a bar chart
			for i in 4: var h: float = [2.0, 3.4, 2.6, 4.6][i]; draw_rect(Rect2(u * (2.2 + i * 1.5), u * (8 - h), u * 1.0, u * h), w)
		7:   # a trophy
			draw_colored_polygon(PackedVector2Array([Vector2(u * 3, u * 2.2), Vector2(u * 7, u * 2.2), Vector2(u * 6.4, u * 5.2), Vector2(u * 3.6, u * 5.2)]), w)
			draw_rect(Rect2(u * 4.6, u * 5.2, u * 0.8, u * 1.6), w); draw_rect(Rect2(u * 3.4, u * 6.8, u * 3.2, u * 1.0), w)
		8:   # a newspaper
			draw_rect(Rect2(u * 2, u * 2.2, u * 6, u * 5.6), w); draw_rect(Rect2(u * 2.7, u * 2.9, u * 4.6, u * 1.3), ink)
			for i in 3: draw_rect(Rect2(u * 2.7, u * (4.8 + i * 0.9), u * (2.8 if i == 2 else 4.6), u * 0.45), ink)
		9:   # a target
			for i in 3: draw_circle(c, u * (3.4 - i * 1.1), w if i % 2 == 0 else c1)
			draw_circle(c, u * 0.45, w)
		10:  # a chat bubble
			draw_style_box(GuiKit.box(w, int(u * 1.4), w, 0), Rect2(u * 1.8, u * 2.2, u * 6.4, u * 4.4))
			draw_colored_polygon(PackedVector2Array([Vector2(u * 3, u * 6.4), Vector2(u * 4.6, u * 6.4), Vector2(u * 2.6, u * 8)]), w)
		11:  # a gear
			draw_circle(c, u * 2.6, w)
			for i in 8: var a := i * TAU / 8; draw_rect(Rect2(c + Vector2(cos(a), sin(a)) * u * 2.9 - Vector2(u * 0.6, u * 0.6), Vector2(u * 1.2, u * 1.2)), w)
			draw_circle(c, u * 1.0, c1)
		12:  # a sweater
			draw_colored_polygon(PackedVector2Array([Vector2(u * 3.4, u * 2.2), Vector2(u * 6.6, u * 2.2), Vector2(u * 8.4, u * 3.6), Vector2(u * 7.6, u * 5), Vector2(u * 6.8, u * 4.6), Vector2(u * 6.8, u * 8), Vector2(u * 3.2, u * 8), Vector2(u * 3.2, u * 4.6), Vector2(u * 2.4, u * 5), Vector2(u * 1.6, u * 3.6)]), w)
		13:  # two cards
			draw_set_transform(c, -0.25, Vector2.ONE); draw_rect(Rect2(-u * 2.2, -u * 3, u * 3.6, u * 5), Color(1, 1, 1, 0.6)); draw_set_transform(c, 0.15, Vector2.ONE)
			draw_rect(Rect2(-u * 1.4, -u * 2.8, u * 3.6, u * 5), w); draw_set_transform(Vector2.ZERO, 0, Vector2.ONE)
		14:  # a die
			draw_style_box(GuiKit.box(w, int(u), w, 0), Rect2(u * 2.4, u * 2.4, u * 5.2, u * 5.2))
			for p in [Vector2(3.8, 3.8), Vector2(6.2, 6.2), Vector2(5, 5), Vector2(6.2, 3.8), Vector2(3.8, 6.2)]: draw_circle(p * u, u * 0.5, ink)
		_:   # out: a door with an arrow
			draw_rect(Rect2(u * 2.4, u * 2, u * 3.6, u * 6), Color(1, 1, 1, 0.55))
			draw_line(Vector2(u * 4.6, u * 5), Vector2(u * 8, u * 5), w, u * 0.8); draw_colored_polygon(PackedVector2Array([Vector2(u * 8.4, u * 5), Vector2(u * 6.8, u * 3.6), Vector2(u * 6.8, u * 6.4)]), w)
