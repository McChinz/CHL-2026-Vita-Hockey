# CHL 2026 - the whole game, running inside Godot.
#
# The game itself is the same C++ as the Android app (GoalieSimVita/cpp/src: Quick Play, Be a Pro, Ultimate
# Franchise, the league, the menus, the settings, the HUD), built into this app as a native library (native/,
# ChlGame). It runs on its own thread; this script gives it a place to draw (the 2D layers and a 3D world), its pad,
# touch screen and speakers, and its folders:
#   your data folder  saves, your logos and music, the log: /storage/emulated/0/CHL2026/ when the app may use it (the
#                     same folder as the C++ app, so the two share your careers), else the app's own
#   its assets        the soundtrack, logos, looks and the data pack, unpacked from the app (chl/game.pak) the first
#                     time and after each update
extends Node

const PAK := "res://chl/game.pak"
const SHARED := "/storage/emulated/0/CHL2026/"
const B_L := 1; const B_R := 2; const B_START := 4; const B_SELECT := 8; const B_CROSS := 16; const B_CIRCLE := 32
const B_SQUARE := 64; const B_TRIANGLE := 128; const B_UP := 256; const B_DOWN := 512; const B_LEFT := 1024; const B_RIGHT := 2048

const Natives := preload("res://scripts/natives.gd")
const NatArena := preload("res://scripts/nat_arena.gd")
const Broadcast := preload("res://scripts/broadcast.gd")
const Gui := preload("res://scripts/gui/gui.gd")
const MenuStage := preload("res://scripts/menu_stage.gd")
const AptWorld := preload("res://scripts/apt/apt_world.gd")
const Replay := preload("res://scripts/replay.gd")
var game: Object
var natives: Node3D
var sv: SubViewport
var back2d: Node2D
var front2d: Node2D
var view3d: TextureRect
var look: Node            # (the broadcast look over the 3D in a game: broadcast.gd)
var gui: Control          # (the menus Godot draws itself: scripts/gui/gui.gd)
var hud: Control          # (a game's HUD: scripts/gui/hud.gd)
var music: Control        # (the music's now-playing pop-up: scripts/gui/music_pop.gd)
var wipe: Control         # (the wipe between modes: scripts/gui/wipe.gd)
var studio: Node          # (the cards' portraits: scripts/gui/studio.gd)
var stage: Node           # (the live arena behind them: menu_stage.gd)
var apt3d: Node3D         # (Be a Pro's apartment: apt/apt_world.gd)
var audio: AudioStreamPlayer
var touches := {}
var back_pulse := 0
var data_dir := ""
var asset_dir := ""
var _shot := ""
var _dump := ""
var _world := PackedFloat32Array()
var replay: RefCounted    # (the instant replay after a goal: replay.gd)
var _a_prev := false      # (A or a touch last frame: the replay's skip is a fresh press)
var _skip := false
var _a_mask := false      # (the skip's press kept from the game till it's let go)
var _gcam := OS.get_environment("CHL_GOALIECAM") != ""   # (tests: the camera in front of whichever goalie the play's coming at)
var _gc_eye := Vector3.ZERO
var _frames := 0
var _keys := {}
var _script := []
var _tick := 0

# (tests: CHL_GOALIECAM - the picture from out in front of the goalie nearest the puck, for recordings of his saves)
func _goalie_cam(w: PackedFloat32Array) -> PackedFloat32Array:
	var ao := Replay._arena(w); if ao < 0: return w
	var nsk := int(w[1]); var ngk := int(w[2]); if ngk < 1: return w
	var puck := Vector3(w[ao + 3], w[ao + 4], w[ao + 5]); var bd := 1e9; var gp := Vector3.ZERO
	for i in ngk:
		var o := 25 + nsk * 408 + i * 324; var p := Vector3(w[o], w[o + 1], w[o + 2]); var dd := Vector2(p.x - puck.x, p.y - puck.y).length()
		if dd < bd: bd = dd; gp = p
	if bd > 70: return w
	var out := 1.0 if gp.x < 100.0 else -1.0
	var eye := Vector3(gp.x + out * 21.0, gp.y - clampf((puck.y - gp.y) * 0.45, -9.0, 9.0), 6.0)
	_gc_eye = eye if _gc_eye == Vector3.ZERO or _gc_eye.distance_to(eye) > 30.0 else _gc_eye.lerp(eye, 0.1)
	var tgt := Vector3(gp.x + out * 1.5, gp.y + (puck.y - gp.y) * 0.2, 2.6)
	var c := w.duplicate(); Replay._write_cam(c, ao, _gc_eye, tgt, 960.0 * 0.9 * 1.15); Replay._clean(c, ao)
	return c

func _scripted() -> int:
	_tick += 1; var b := 0
	var names := {"CROSS": B_CROSS, "CIRCLE": B_CIRCLE, "SQUARE": B_SQUARE, "TRIANGLE": B_TRIANGLE, "START": B_START, "SELECT": B_SELECT, "L": B_L, "R": B_R, "UP": B_UP, "DOWN": B_DOWN, "LEFT": B_LEFT, "RIGHT": B_RIGHT}
	touches.erase(99)
	for e in _script:
		if e[1] == "GUI" or e[1] == "PAD":
			if _tick == e[0] and e[1] == "GUI" and gui: gui.tap(String(e[2]))
			elif _tick == e[0]: _pad_event(String(e[2]))
			continue
		if _tick >= e[0] and _tick < e[0] + 2:
			if e[1] == "TAP": touches[99] = _from_game(Vector2(e[2], e[3]))   # (a tap on the game's own coordinates)
			else: b |= names.get(e[1], 0)
	return b

func _pad_event(k: String) -> void:   # (tests: a pad press as Godot sees one - the menus it draws read these)
	var m := {"A": JOY_BUTTON_A, "B": JOY_BUTTON_B, "X": JOY_BUTTON_X, "Y": JOY_BUTTON_Y, "UP": JOY_BUTTON_DPAD_UP, "DOWN": JOY_BUTTON_DPAD_DOWN, "LEFT": JOY_BUTTON_DPAD_LEFT, "RIGHT": JOY_BUTTON_DPAD_RIGHT, "START": JOY_BUTTON_START}
	if not m.has(k): return
	for down in [true, false]:
		var e := InputEventJoypadButton.new(); e.button_index = m[k]; e.pressed = down; e.device = 0; Input.parse_input_event(e)

func _from_game(p: Vector2) -> Vector2:
	var sz := get_viewport().get_visible_rect().size; var s := minf(sz.x / 960.0, sz.y / 544.0)
	return Vector2((sz.x - 960.0 * s) * 0.5, (sz.y - 544.0 * s) * 0.5) + p * s

func _ready() -> void:
	get_tree().set_quit_on_go_back(false)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("shot="): _shot = a.substr(5)
		elif a.begins_with("dump="): _dump = a.substr(5)   # (tests: dump=PATH - the last frame's world (natives.gd) saved with the shot: tests/arena_test.gd replays it)
		elif a.begins_with("frames="): _frames = int(a.substr(7))
		elif a.begins_with("press="):   # (tests: press=FRAME:BUTTON,... - CROSS CIRCLE SQUARE TRIANGLE START SELECT L R UP DOWN LEFT RIGHT, held 5 frames;
			# FRAME:GUI:id presses a tile of the Godot app's menus (gui.gd); FRAME:PAD:A|B|X|UP|DOWN|LEFT|RIGHT sends Godot a pad press)
			for q in a.substr(6).split(","):
				var kv := q.split(":")
				if kv[1] == "GUI" or kv[1] == "PAD": _script.append([int(kv[0]), kv[1], ":".join(kv.slice(2)), 0.0])
				else: _script.append([int(kv[0]), kv[1], float(kv[2]) if kv.size() > 3 else 0.0, float(kv[3]) if kv.size() > 3 else 0.0])
	if not ClassDB.class_exists("ChlGame"):
		push_error("CHL 2026: the game's native library didn't load"); _fail("The game's native library didn't load on this device."); return
	_pick_dirs()
	var err := _unpack()
	if err != "": _fail(err); return
	# the layers: the game's 2D under its 3D (backgrounds), the 3D world, the game's 2D over it (HUD, menus)
	var lb := CanvasLayer.new(); lb.layer = 0; add_child(lb); back2d = Node2D.new(); lb.add_child(back2d)
	sv = SubViewport.new(); sv.transparent_bg = true; sv.msaa_3d = Viewport.MSAA_4X; sv.own_world_3d = true
	sv.render_target_update_mode = SubViewport.UPDATE_ALWAYS; add_child(sv)
	var cam := Camera3D.new(); sv.add_child(cam); cam.current = true
	natives = Natives.new(); sv.add_child(natives)   # (the players in a game: Godot's own models on the game's poses)
	apt3d = AptWorld.new(); sv.add_child(apt3d)        # (and Be a Pro's apartment)
	natives.crest_src = func(t: int) -> PackedByteArray: return game.crest(t)
	var arena: Node3D = NatArena.new(); arena.data_dir = data_dir; arena.visible = false; sv.add_child(arena); natives.arena = arena
	arena.build()                                     # (the rink and the crowd round them: built now, shown in a game)
	var lm := CanvasLayer.new(); lm.layer = 1; add_child(lm); view3d = TextureRect.new(); view3d.texture = sv.get_texture(); lm.add_child(view3d)
	look = Broadcast.new(); add_child(look); look.setup(sv, view3d, self); apt3d.glow_cam = look.glow_vp.get_child(0)
	hud = load("res://scripts/gui/hud.gd").new(); lm.add_child(hud)   # (a game's HUD: over the 3D, under the menus)
	studio = load("res://scripts/gui/studio.gd").new(); add_child(studio)   # (the cards' portraits: the real models, photographed)
	gui = Gui.new(); lm.add_child(gui)   # (over the 3D, under the game's own 2D: its pop-ups and wipes)
	stage = MenuStage.new(); add_child(stage)
	var lf := CanvasLayer.new(); lf.layer = 2; add_child(lf); front2d = Node2D.new(); lf.add_child(front2d)
	wipe = load("res://scripts/gui/wipe.gd").new(); lf.add_child(wipe)          # (the wipe between modes, over everything)
	music = load("res://scripts/gui/music_pop.gd").new(); lf.add_child(music)   # (the now-playing pop-up, over that)
	game = ClassDB.instantiate("ChlGame"); add_child(game); gui.game = game; apt3d.game = game
	game.setup(back2d.get_canvas_item(), front2d.get_canvas_item(), sv.find_world_3d().scenario)
	replay = Replay.new(game)
	studio.game = game; studio.main_vp = sv; studio.look = look
	_resize(); get_viewport().size_changed.connect(_resize)
	audio = AudioStreamPlayer.new(); var gen := AudioStreamGenerator.new(); gen.mix_rate = 48000; gen.buffer_length = 0.12; audio.stream = gen; add_child(audio); audio.play()
	game.start(data_dir, asset_dir)

func _fail(msg: String) -> void:
	var l := Label.new(); l.text = "CHL 2026\n\n" + msg; l.add_theme_font_size_override("font_size", 32); l.position = Vector2(60, 60); add_child(l)

# ---- folders
func _writable(dir: String) -> bool:
	if DirAccess.make_dir_recursive_absolute(dir) != OK and not DirAccess.dir_exists_absolute(dir): return false
	var f := FileAccess.open(dir + ".chl_probe", FileAccess.WRITE)
	if f == null: return false
	f.close(); DirAccess.remove_absolute(dir + ".chl_probe"); return true

func _pick_dirs() -> void:
	var own := OS.get_user_data_dir() + "/"
	asset_dir = own + "chl_assets/"
	data_dir = own + "data/"
	if OS.get_name() == "Android":
		if _writable(SHARED):
			# the first time the shared folder works, what was saved in the app's own folder goes over (never over a file that's there)
			if not FileAccess.file_exists(SHARED + ".moved_godot"):
				_copy_dir(data_dir, SHARED); var m := FileAccess.open(SHARED + ".moved_godot", FileAccess.WRITE)
				if m: m.close()
			data_dir = SHARED
		else: OS.request_permissions()   # ("All files access": from the next start, your careers are the C++ app's too)
	DirAccess.make_dir_recursive_absolute(data_dir); DirAccess.make_dir_recursive_absolute(asset_dir)

func _copy_dir(from: String, to: String) -> void:
	var d := DirAccess.open(from)
	if d == null: return
	DirAccess.make_dir_recursive_absolute(to)
	for f in d.get_files():
		if not FileAccess.file_exists(to + f): DirAccess.copy_absolute(from + f, to + f)
	for sub in d.get_directories(): _copy_dir(from + sub + "/", to + sub + "/")

# the assets and the data pack: unpacked from the app when they're new (chl/game.pak: "CHLPAK1", its stamp, then
# each file - name, size, bytes; names under pack/ go to the data folder's pack/, the rest to the assets folder)
func _unpack() -> String:
	var f := FileAccess.open(PAK, FileAccess.READ)
	if f == null: return "The game's files (chl/game.pak) are missing from this build."
	if f.get_buffer(8).get_string_from_ascii() != "CHLPAK1\n": return "The game's files (chl/game.pak) aren't recognised."
	var stamp := f.get_buffer(f.get_32()).get_string_from_utf8()
	var have := FileAccess.get_file_as_string(asset_dir + ".stamp")
	if have == stamp and FileAccess.file_exists(data_dir + "pack/pack.txt"): return ""
	while f.get_position() < f.get_length():
		var name := f.get_buffer(f.get_32()).get_string_from_utf8(); var n := f.get_64()
		var out := (data_dir if name.begins_with("pack/") else asset_dir) + name
		DirAccess.make_dir_recursive_absolute(out.get_base_dir())
		var o := FileAccess.open(out, FileAccess.WRITE)
		if o == null: return "Couldn't write " + out
		var left := n
		while left > 0:
			var k := mini(left, 1 << 22); o.store_buffer(f.get_buffer(k)); left -= k
		o.close()
	var s := FileAccess.open(asset_dir + ".stamp", FileAccess.WRITE); s.store_string(stamp); s.close()
	return ""

# ---- the picture: the game's 960 x 544 layout, as large as the screen allows, centred
func _resize() -> void:
	var sz := get_viewport().get_visible_rect().size
	var s := minf(sz.x / 960.0, sz.y / 544.0); var ox := (sz.x - 960.0 * s) * 0.5; var oy := (sz.y - 544.0 * s) * 0.5
	sv.size = Vector2i(sz); view3d.position = Vector2.ZERO; view3d.size = sz
	if look: look.resize(sv.size)
	game.set_view(s, ox, oy, sz.x, sz.y)
	var gw := 960.0 * s; var gh := 544.0 * s
	RenderingServer.global_shader_parameter_set("chl_vs", Vector4(gw / sz.x, gh / sz.y, (2.0 * ox + gw) / sz.x - 1.0, 1.0 - (2.0 * oy + gh) / sz.y))

# ---- the pad, the keyboard (on a PC) and the touch screen
func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventKey: _keys[e.physical_keycode] = e.pressed
	elif e is InputEventScreenTouch:
		if e.pressed: touches[e.index] = e.position
		else: touches.erase(e.index)
	elif e is InputEventScreenDrag: touches[e.index] = e.position

func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_GO_BACK_REQUEST: back_pulse = 4   # (Android's back: the same as O)

func _k(code: int) -> bool: return _keys.get(code, false)
func _stick(v: float) -> int: return clampi(int(round(128.0 + (0.0 if absf(v) < 0.08 else v) * 127.0)), 0, 255)

func _process(_dt: float) -> void:
	if game == null: return
	var btn := 0
	for d in Input.get_connected_joypads():
		var map := {JOY_BUTTON_A: B_CROSS, JOY_BUTTON_B: B_CIRCLE, JOY_BUTTON_X: B_SQUARE, JOY_BUTTON_Y: B_TRIANGLE, JOY_BUTTON_LEFT_SHOULDER: B_L, JOY_BUTTON_RIGHT_SHOULDER: B_R,
			JOY_BUTTON_START: B_START, JOY_BUTTON_BACK: B_SELECT, JOY_BUTTON_DPAD_UP: B_UP, JOY_BUTTON_DPAD_DOWN: B_DOWN, JOY_BUTTON_DPAD_LEFT: B_LEFT, JOY_BUTTON_DPAD_RIGHT: B_RIGHT}
		for b in map:
			if Input.is_joy_button_pressed(d, b): btn |= map[b]
		if Input.get_joy_axis(d, JOY_AXIS_TRIGGER_LEFT) > 0.5: btn |= B_L
		if Input.get_joy_axis(d, JOY_AXIS_TRIGGER_RIGHT) > 0.5: btn |= B_R
	var keymap := {KEY_ENTER: B_CROSS, KEY_Z: B_CROSS, KEY_ESCAPE: B_CIRCLE, KEY_X: B_CIRCLE, KEY_A: B_SQUARE, KEY_S: B_TRIANGLE, KEY_Q: B_L, KEY_W: B_R,
		KEY_SPACE: B_START, KEY_TAB: B_SELECT, KEY_UP: B_UP, KEY_DOWN: B_DOWN, KEY_LEFT: B_LEFT, KEY_RIGHT: B_RIGHT}
	for k in keymap:
		if _k(k): btn |= keymap[k]
	btn |= _scripted()
	if back_pulse > 0: btn |= B_CIRCLE; back_pulse -= 1
	# the replay: A (or a tap) skips it - that press, and A held on from it, never reach the game
	var a_now := (btn & B_CROSS) != 0 or not touches.is_empty()
	if a_now and not _a_prev and replay and replay.on: _skip = true
	_a_prev = a_now
	if replay and replay.on: _a_mask = true
	elif _a_mask and not a_now: _a_mask = false
	if _a_mask: btn &= ~B_CROSS
	var j := Input.get_connected_joypads(); var d0: int = j[0] if j.size() > 0 else 0
	var lx := Input.get_joy_axis(d0, JOY_AXIS_LEFT_X); var ly := Input.get_joy_axis(d0, JOY_AXIS_LEFT_Y)
	if _k(KEY_J) or _k(KEY_L) or _k(KEY_I) or _k(KEY_K): lx = float(_k(KEY_L)) - float(_k(KEY_J)); ly = float(_k(KEY_K)) - float(_k(KEY_I))
	var sz := get_viewport().get_visible_rect().size; var s := minf(sz.x / 960.0, sz.y / 544.0); var ox := (sz.x - 960.0 * s) * 0.5; var oy := (sz.y - 544.0 * s) * 0.5
	var tp := PackedVector3Array()
	for i in touches:
		if _a_mask: break
		var p: Vector2 = touches[i]; tp.append(Vector3(i, (p.x - ox) / s, (p.y - oy) / s))
	game.set_input(btn, _stick(lx), _stick(ly), _stick(Input.get_joy_axis(d0, JOY_AXIS_RIGHT_X)), _stick(Input.get_joy_axis(d0, JOY_AXIS_RIGHT_Y)), tp)
	if game.draw_frame():
		_world = game.world(); var shown: PackedFloat32Array = replay.feed(_world, _dt, gui.on, _skip); _skip = false
		if _gcam: shown = _goalie_cam(shown)
		natives.update(shown)
		var apt_on: bool = apt3d.frame(game.apt_state(), _dt)
		gui.frame(game.gui_state()); hud.replay = replay.hud(); hud.frame(game.hud_state(), _dt); music.frame(game.music_state(), _dt); wipe.frame(game.wipe_state())
		stage.arena = natives.arena; stage.frame(gui.on and gui.bg == "" and not natives.visible, _dt)
		# (the broadcast look: in a game, on what the camera's on; behind the menus, everything soft - the arena, or the
		# game's own 3D behind its phone)
		var apt: bool = gui.on and gui.bg == "apt"; var held: bool = gui.on and gui.bg == "game"   # (a game paused: soft behind its screen)
		look.frame((natives.visible and natives.arena.visible) or stage.on or apt or apt_on, natives.focus if natives.visible else (-1.0 if apt or apt_on else 3.0), _dt, 1.0 if (apt and gui.soft) or held else 0.0)
		studio.frame()   # (last: it may hold the game's 3D this frame for a portrait, with its own camera)
	if audio: game.fill_audio(audio.get_stream_playback(), 48000)
	if game.quit_asked(): game.stop(); get_tree().quit()
	if _shot != "":
		_frames -= 1
		if _frames == 0: _save_shot()

func _save_shot() -> void:
	await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(_shot); print("CHL: ", game.stats())
	if OS.has_environment("SHOT_TREE"):   # (tests: what's showing in the 3D)
		var im := sv.get_texture().get_image(); print("  3D alpha at the middle: ", im.get_pixel(im.get_width() / 2, im.get_height() / 2), " ", im.get_pixel(20, 20))
		for n in sv.find_children("*", "VisualInstance3D", true, false):
			if (n as VisualInstance3D).is_visible_in_tree(): print("  3D: ", n.get_path(), " ", n.get_class())
	if _dump != "":
		var f := FileAccess.open(_dump, FileAccess.WRITE); f.store_buffer(_world.to_byte_array()); f.close()
		for t in 2:   # (and the teams' crests beside it: PATH.crest0, PATH.crest1)
			var cf := FileAccess.open(_dump + ".crest%d" % t, FileAccess.WRITE); cf.store_buffer(game.crest(t)); cf.close()
	game.stop(); get_tree().quit()

func _exit_tree() -> void:
	if game != null: game.stop()
