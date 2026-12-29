# The instant replay after a goal, as the broadcasts do it: a few seconds into the celebration the picture wipes to the
# play again - the last seconds before the puck went in, the last of them in slow motion - from a camera up in the
# corner behind the net it went into, the lens tightening as the play comes in; then it wipes back for the end of the
# celebration and the faceoff. A (or a tap) skips it.
# What it shows is the game's own frames as they were drawn (ChlGame.world(), kept while the play's on), blended
# between for the slow motion (ChlGame.mix_world), with this camera written over the game's. While it plays the
# game's celebration waits for it (ChlGame.replay_hold) and the HUD shows the replay's bug instead (scripts/gui/hud.gd).
extends RefCounted

const SKF := 408
const GKF := 324
const PH_PLAY := 3
const PH_GOAL := 5
const KEEP := 7.0        # seconds of play kept
const LEAD := 4.2        # how far back before the goal it starts
const SLOW_AT := 1.7     # the last this-many seconds before the goal: in slow motion
const SLOW := 0.45       # (how slow)
const POST := 0.9        # and after it: the puck in the twine, the lamp, the first of the celebration
const START_AT := 2.4    # how far into the celebration it starts (the game's goalT)
const WIPE := 0.42       # the stinger across the screen, each way
const W := 960.0
const H := 544.0

var game: Object
var on := false          # the replay's showing (or wiping in or out)
var stage := ""          # "in", "play", "out"
var wipe_k := 0.0        # the stinger's progress (0..1), while wiping
var slow := false        # in slow motion now
var _buf: Array = []     # [[clock, world], ...] the play so far
var _t := 0.0            # the clock the frames were kept on
var _tg := -1.0          # when the puck went in, on that clock (-1: no goal yet)
var _done := false       # this goal's replay has been shown
var _rt := 0.0           # where the replay is, on that clock
var _r0 := 0.0
var _r1 := 0.0
var _st := 0.0           # how long the current stage has been on
var _gx := 0.0           # the goal line of the net it went into
var _out := 1.0          # which way is behind that net (-1: toward x = 0)
var _side := 1.0         # which corner the camera's in
var _tgt := Vector3.ZERO
var _eye := Vector3.ZERO
var _lens := 0.0
var _cam_ok := false
var _last: PackedFloat32Array
var _held_a := false     # A held from the skip: kept from the game till it's let go

func _init(g: Object) -> void: game = g

static func _arena(w: PackedFloat32Array) -> int:
	if w.size() < 25 or w[0] < 0.5: return -1
	var o := 25 + int(w[1]) * SKF + int(w[2]) * GKF
	return o if w.size() >= o + 80 else -1

# each new frame of the game: what to show this frame (the live frame, or the replay's). paused: the pause menu's up
# (the replay waits where it is); skip: A or a tap this frame
func feed(w: PackedFloat32Array, dt: float, paused: bool, skip: bool) -> PackedFloat32Array:
	var ao := _arena(w)
	if ao < 0 or w[ao + 22] > 0.5:   # (not a game - the menus - or a drill: nothing kept, nothing shown)
		_reset(); return w
	var ph := int(w[ao + 18])
	if on:
		if not paused: _advance(dt, skip)
		if ph != PH_GOAL and stage != "out": _finish()   # (the game moved on without it: the period's over, say)
		if not on: return w
		return _view() if (stage == "play" or (stage == "in" and wipe_k >= 0.5) or (stage == "out" and wipe_k < 0.5)) else w
	if paused: return w
	if ph == PH_PLAY:
		if _tg >= 0.0: _tg = -1.0; _buf.clear()
		_done = false
		_keep(w, dt)
	elif ph == PH_GOAL:
		if _tg < 0.0 and not _done and not _buf.is_empty(): _tg = _t + dt * 0.5; _aim(w, ao)
		if _tg >= 0.0 and _t < _tg + POST: _keep(w, dt)
		if _tg >= 0.0 and not _done and w[ao + 20] >= START_AT and _tg - _buf[0][0] >= 0.6: _begin()
	else:
		_buf.clear(); _tg = -1.0; _done = false
	return w

func _keep(w: PackedFloat32Array, dt: float) -> void:
	_t += clampf(dt, 0.0, 0.05); _buf.append([_t, w])
	while _buf.size() > 2 and _buf[0][0] < _t - KEEP: _buf.pop_front()

# the goal: which net, and which corner to watch it from (across from where the shot came)
func _aim(w: PackedFloat32Array, ao: int) -> void:
	var px := w[ao + 3]
	_gx = 11.0 if px < 100.0 else 189.0; _out = -1.0 if px < 100.0 else 1.0
	var sy := 42.5; var k := _buf.size() - 1
	while k > 0 and _buf[k][0] > _t - 0.8: k -= 1   # (where the puck was just before)
	var a2 := _arena(_buf[k][1])
	if a2 >= 0: sy = _buf[k][1][a2 + 4]
	_side = -1.0 if sy > 42.5 else 1.0

func _begin() -> void:
	on = true; _done = true; stage = "in"; _st = 0.0; wipe_k = 0.0; slow = false; _cam_ok = false; _lens = 0.0
	_r0 = maxf(_buf[0][0], _tg - LEAD); _r1 = minf(_buf[_buf.size() - 1][0], _tg + POST); _rt = _r0
	if game: game.replay_hold(true)
	if OS.get_environment("CHL_RPDBG") != "": print("replay: %.2f s of play kept, from %.2f to %.2f (goal at %.2f)" % [_buf[_buf.size() - 1][0] - _buf[0][0], _r0, _r1, _tg])   # (tests)

func _advance(dt: float, skip: bool) -> void:
	_st += dt
	match stage:
		"in":
			wipe_k = clampf(_st / WIPE, 0.0, 1.0)
			if wipe_k >= 0.5: _step(dt)
			if wipe_k >= 1.0: stage = "play"; _st = 0.0
		"play":
			_step(dt)
			if _rt >= _r1 or (skip and _rt > _r0 + 0.25): stage = "out"; _st = 0.0; wipe_k = 0.0
		"out":
			wipe_k = clampf(_st / WIPE, 0.0, 1.0)
			if wipe_k < 0.5: _step(dt)
			if wipe_k >= 1.0: _finish()

func _step(dt: float) -> void:
	slow = _rt >= _tg - SLOW_AT
	_rt = minf(_r1, _rt + dt * (SLOW if slow else 1.0))

func _finish() -> void:
	if game: game.replay_hold(false)
	if OS.get_environment("CHL_RPDBG") != "": print("replay: over (", stage, ")")
	on = false; stage = ""; wipe_k = 0.0; slow = false; _buf.clear()

func _reset() -> void:
	if on: _finish()
	_buf.clear(); _tg = -1.0; _done = false; _t = 0.0

# the frame at the replay's clock (between the two kept either side of it), seen from the replay's camera
func _view() -> PackedFloat32Array:
	var n := _buf.size(); if n == 0: return _last
	var lo := 0; var hi := n - 1
	while hi - lo > 1:   # (the last frame at or before it)
		var m := (lo + hi) >> 1
		if _buf[m][0] <= _rt: lo = m
		else: hi = m
	var a: PackedFloat32Array = _buf[lo][1]; var w := a; var own := false   # (own: a frame of its own, not one kept)
	if lo + 1 < n and _buf[lo][0] < _rt and game:
		var t0: float = _buf[lo][0]; var t1: float = _buf[lo + 1][0]
		if t1 > t0: w = game.mix_world(a, _buf[lo + 1][1], (_rt - t0) / (t1 - t0)); own = w.size() > 0 and not is_same(w, a) and not is_same(w, _buf[lo + 1][1])
	var ao := _arena(w); if ao < 0: return w
	var puck := Vector3(w[ao + 3], w[ao + 4], w[ao + 5])
	# the camera: above the glass, on the far side of the slot from the shot, out in front of the play coming up the
	# ice toward it - till it reaches the corner behind the net, where it waits for the puck to go in. On the puck (as
	# it gets near, a little toward the net, so that's in the picture too); the lens tighter the further away it is
	var corner := _gx + _out * 7.0; var ex := puck.x + _out * 40.0
	if (ex - corner) * _out > 0.0: ex = corner
	var eye_w := Vector3(ex, 42.5 + _side * 13.0, 13.5)
	var net := Vector3(_gx - _out * 6.0, 42.5, 2.0)
	var want := puck.lerp(net, 0.3 * clampf(1.0 - puck.distance_to(net) / 45.0, 0.0, 1.0)); want.z = 2.2
	if not _cam_ok: _eye = eye_w; _tgt = want; _cam_ok = true
	else: _eye = _eye.lerp(eye_w, 0.07); _tgt = _tgt.lerp(want, 0.16)
	var tg := _tgt; var flat := Vector2(tg.x - _eye.x, tg.y - _eye.y)
	if flat.length() < 12.0: var dirn := flat.normalized() if flat.length() > 0.01 else Vector2(-_out, 0); tg = Vector3(_eye.x + dirn.x * 12.0, _eye.y + dirn.y * 12.0, tg.z)
	var lens := clampf(0.82 + Vector2(puck.x - _eye.x, puck.y - _eye.y).length() / 62.0, 0.95, 1.75)
	_lens = lens if _lens <= 0.0 else lerpf(_lens, lens, 0.05)
	if not own: w = w.duplicate()   # (packed arrays are shared: the kept frame stays as it was)
	_write_cam(w, ao, _eye, tg, W * 0.9 * _lens)
	_clean(w, ao)
	_last = w
	return w

# what's painted on the ice for the one playing (the rings under the players, the faceoff rings, the shot's target and
# aim cone) isn't in the broadcast's replay: the rings moved off the ice, the rest turned off
static func _clean(w: PackedFloat32Array, ao: int) -> void:
	var o := ao + 80; if w.size() < o + 40: return
	var nr := int(w[o])
	for i in nr:
		var q := o + 40 + i * 14
		if q + 1 < w.size(): w[q] = -1000.0; w[q + 1] = -1000.0
	w[o + 2] = 0.0; w[o + 9] = 0.0; w[o + 15] = 0.0

# the camera into the frame, as the game's own: its clip matrix (sk_draw3d.cpp clipMatrix, for its 960 x 544 picture),
# which way it looks, the light's half vector, where it is
static func _write_cam(w: PackedFloat32Array, ao: int, eye: Vector3, tgt: Vector3, F: float) -> void:
	var sx := W / 2; var sy := H * 0.5
	var f := (tgt - eye).normalized(); var r := Vector3(0, 0, 1).cross(f).normalized(); var u := f.cross(r)
	var n := 4.0; var fa := 500.0; var A := 2 * F / W; var B := 2 * sx / W - 1; var C := 2 * F / H; var D := 1 - 2 * sy / H
	var E := (fa + n) / (fa - n); var G := -2 * fa * n / (fa - n)
	var rows := [[A * r.x + B * f.x, A * r.y + B * f.y, A * r.z + B * f.z, -A * r.dot(eye) - B * f.dot(eye)],
		[C * u.x + D * f.x, C * u.y + D * f.y, C * u.z + D * f.z, -C * u.dot(eye) - D * f.dot(eye)],
		[E * f.x, E * f.y, E * f.z, -E * f.dot(eye) + G], [f.x, f.y, f.z, -f.dot(eye)]]
	for c in 4:
		for rr in 4: w[3 + c * 4 + rr] = rows[rr][c]
	var hv := (Vector3(-0.35, 0.45, 1).normalized() - f).normalized()
	w[19] = f.x; w[20] = f.y; w[21] = f.z; w[22] = hv.x; w[23] = hv.y; w[24] = hv.z
	w[ao] = eye.x; w[ao + 1] = eye.y; w[ao + 2] = eye.z

# for the HUD: the replay's bug and the stinger
func hud() -> Dictionary:
	if not on: return {}
	return {"stage": stage, "k": wipe_k, "slow": slow and stage == "play"}
