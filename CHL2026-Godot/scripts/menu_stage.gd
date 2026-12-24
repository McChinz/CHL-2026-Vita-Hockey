# The live arena behind the Godot app's menus (gui.gd; game.gd runs it when one of those screens is up and no game is
# on): the rink and its crowd from a camera drifting slowly round the ice, the boards running their ads, the crowd at
# rest in your club's colours. The broadcast look (broadcast.gd) puts it out of focus, so the tiles stand off it.
extends Node

var arena: Node3D
var on := false
var home := Color("#2563eb")
var _t := 0.0

func frame(want: bool, dt: float) -> void:
	if not arena: return
	if not want:
		if on:
			on = false; arena.set_meta("menu", false); arena.shown(false)
		return
	if not on: on = true; arena.set_meta("menu", true); _t = randf() * 60.0
	_t += dt
	# (round the rink once every few minutes, up in the stands' height, looking across at the far boards)
	var a := _t * 0.022; var eye := Vector3(100 + 78 * cos(a), 42.5 + 64 * sin(a), 24 + 4 * sin(_t * 0.13))
	var tgt := Vector3(100 + 26 * cos(a + 2.4), 42.5 + 14 * sin(a + 2.4), 4)
	var M := _clip(eye, tgt); RenderingServer.global_shader_parameter_set("chl_m", M)
	var hs := Color("#f8fafc"); var aw := Color("#c8102e")
	var w := PackedFloat32Array([eye.x, eye.y, eye.z, 100, 42.5, -40, home.r, home.g, home.b, hs.r, hs.g, hs.b, aw.r, aw.g, aw.b, hs.r, hs.g, hs.b, 3, -1, 0, 0, 0, 0])
	w.append_array([0, 0, 0, 0, 0, 0, 0, 0]); w.append_array([0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
	for nm in ["CHL 2026", "CHL 2026"]:
		for k in 16: w.append(nm.unicode_at(k) if k < nm.length() else 0)
	w.append_array([0, 0, 0, 0, 0, 0])
	arena.update(w, 0, M, dt)

# the game's own camera matrix (as the game builds it, for its 960 x 544 picture: chl_vs fits that to the window)
func _clip(eye: Vector3, tgt: Vector3) -> Projection:
	const W := 960.0; const H := 544.0
	var F := W * 0.9; var sx := W / 2; var sy := H * 0.5
	var f := (tgt - eye).normalized(); var r := Vector3(0, 0, 1).cross(f).normalized(); var u := f.cross(r)
	var n := 4.0; var fa := 500.0; var A := 2 * F / W; var B := 2 * sx / W - 1; var C := 2 * F / H; var D := 1 - 2 * sy / H
	var E := (fa + n) / (fa - n); var G := -2 * fa * n / (fa - n)
	var rows := [[A * r.x + B * f.x, A * r.y + B * f.y, A * r.z + B * f.z, -A * r.dot(eye) - B * f.dot(eye)],
		[C * u.x + D * f.x, C * u.y + D * f.y, C * u.z + D * f.z, -C * u.dot(eye) - D * f.dot(eye)],
		[E * f.x, E * f.y, E * f.z, -E * f.dot(eye) + G], [f.x, f.y, f.z, -f.dot(eye)]]
	var cols := []
	for c in 4: cols.append(Vector4(rows[0][c], rows[1][c], rows[2][c], rows[3][c]))
	RenderingServer.global_shader_parameter_set("chl_f", f)
	RenderingServer.global_shader_parameter_set("chl_half", (Vector3(-0.35, 0.45, 1).normalized() - f).normalized())
	return Projection(cols[0], cols[1], cols[2], cols[3])
