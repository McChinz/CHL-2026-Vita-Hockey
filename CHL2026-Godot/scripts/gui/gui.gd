# The menus the Godot app draws itself (the game's gui.h): each frame the game says which screen is up - one of these,
# described as JSON - or nothing (it drew the screen itself). This shows the matching screen (scripts/gui/screens/),
# over the live arena (menu_stage.gd), scaled from GuiKit's 1280 x 720 to the window; what's pressed goes back to the
# game as the same ids its own buttons send. The pad: the D-pad / stick move the focus, A presses, B backs out, X does
# the focused tile's extra (delete a save file); touch taps the tiles. The game's YES / NO questions and its toasts
# are drawn here too.
extends Control

const SCREENS := {
	"ut|utslots": preload("res://scripts/gui/screens/files.gd"),
	"pro|proslots": preload("res://scripts/gui/screens/files.gd"),
	"pro|main": preload("res://scripts/gui/screens/pro_phone.gd"),
	"pro|sched": preload("res://scripts/gui/screens/pro_sched.gd"),
	"pro|health": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|perf": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|news": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|goals": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|myteam": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|msgs": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|stand": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|shop": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|office": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|neg": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|ntc": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|treq": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|toff": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|trade": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|presult": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|retired": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|draft": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|casino": preload("res://scripts/gui/screens/pro_casino.gd"),
	"pro|upg": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|train": preload("res://scripts/gui/screens/pro_app.gd"),
	"pro|main|apt": preload("res://scripts/gui/screens/pro_apt.gd"),
	"pro|main|door": preload("res://scripts/gui/screens/pro_door.gd"),
	"pro|main|pc": preload("res://scripts/gui/screens/pro_pc.gd"),
	"pro|main|call": preload("res://scripts/gui/screens/pro_call.gd"),
	"pro|main|store": preload("res://scripts/gui/screens/pro_store.gd"),
	"pro|main|ctr": preload("res://scripts/gui/screens/pro_store.gd"),
	"pro|main|pick": preload("res://scripts/gui/screens/pro_pick.gd"),
	"ut|main": preload("res://scripts/gui/screens/ut_hub.gd"),
	"ut|utopp": preload("res://scripts/gui/screens/ut_opp.gd"),
	"ut|utpacks": preload("res://scripts/gui/screens/ut_shop.gd"),
	"ut|utinv": preload("res://scripts/gui/screens/ut_inv.gd"),
	"ut|utcamp": preload("res://scripts/gui/screens/ut_camp.gd"),
	"ut|utcup": preload("res://scripts/gui/screens/ut_cup.gd"),
	"ut|utopen": preload("res://scripts/gui/screens/ut_open.gd"),
	"ut|utroster": preload("res://scripts/gui/screens/ut_roster.gd"),
	"game|pause": preload("res://scripts/gui/screens/pause.gd"),
	"menu|modes": preload("res://scripts/gui/screens/menu_modes.gd"),
	"menu|quick": preload("res://scripts/gui/screens/menu_quick.gd"),
	"menu|soon": preload("res://scripts/gui/screens/menu_quick.gd"),
	"menu|settings": preload("res://scripts/gui/screens/menu_settings.gd"),
	"menu|name": preload("res://scripts/gui/screens/menu_name.gd"),
	"menu|result": preload("res://scripts/gui/screens/menu_result.gd"),
}

var game: Object
var root: Control               # (1280 x 720, scaled to the window)
var screen: GuiScreen
var modal: Control
var toast: Control
var _json := ""
var _key := ""
var _body := ""                 # (the description without its toast and question: a change there rebuilds the screen)
var _toastT := -1.0
var on := false                 # a screen of ours is up (game.gd: the arena goes behind it)
var bg := ""                    # what's behind it: "" the arena, "apt" the game's own 3D (the Be a Pro apartment), "game" the game held
var soft := true                # (and whether it goes soft behind: not while you walk round the apartment)

func _ready() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE; set_anchors_preset(Control.PRESET_FULL_RECT)
	root = Control.new(); root.size = Vector2(GuiKit.W, GuiKit.H); root.mouse_filter = Control.MOUSE_FILTER_IGNORE; add_child(root)
	get_viewport().size_changed.connect(_fit); _fit(); visible = false

# (the 1280 x 720 layout scaled to fill the window's height, centred across it)
func _fit() -> void:
	var vs := get_viewport_rect().size; var k := vs.y / GuiKit.H
	if vs.x / k < GuiKit.W: k = vs.x / GuiKit.W
	root.scale = Vector2(k, k); root.position = Vector2((vs.x - GuiKit.W * k) / 2, (vs.y - GuiKit.H * k) / 2)

func tap(id: String) -> void:
	if game and id != "": game.gui_tap(_key, id)

# each frame: the game's description of its screen ("" none of ours)
func frame(s: String) -> void:
	if s == "":
		if on: _close()
		return
	if s == _json: return
	_json = s; var p: Variant = JSON.parse_string(s)
	if typeof(p) != TYPE_DICTIONARY:
		push_warning("GUI: the game's screen didn't parse: " + s.left(400)); return
	var d: Dictionary = p; var key := String(d.get("key", "")); bg = String(d.get("bg", "")); soft = int(d.get("soft", 1)) != 0
	if not SCREENS.has(key): if on: _close(); return
	var body := d.duplicate(); body.erase("toast"); body.erase("toastT"); body.erase("modal"); body.erase("live"); var bs := JSON.stringify(body)   # (live: what changes every frame - the screen follows it, no rebuild)
	if key != _key or bs != _body:
		var keep := screen.focused_id() if screen and key == _key else ""
		_open(key, d, key != _key, keep)
	_body = bs
	if screen and d.has("live") and screen.has_method("live"): screen.live(d.live)
	_overlays(d)

# a screen: fresh (just come to it: it settles in) or the same one with its details changed (rebuilt as it is, the
# focus kept where it was)
func _open(key: String, d: Dictionary, fresh: bool, keep := "") -> void:
	if screen:   # (out of the tree now - its focus let go first - and freed after: nothing of it lingers this frame)
		var f := get_viewport().gui_get_focus_owner()
		if f and screen.is_ancestor_of(f): f.release_focus()
		root.remove_child(screen); screen.queue_free()
	_key = key; on = true; visible = true
	var md := key.get_slice("|", 0); GuiKit.crumb = {"pro": "CHL 2026  /  BE A PRO", "ut": "CHL 2026  /  ULTIMATE FRANCHISE", "menu": "CHL 2026", "game": "CHL 2026  /  IN GAME"}.get(md, "CHL 2026")
	screen = SCREENS[key].new(); screen.gui = self; screen.animate = fresh; root.add_child(screen); root.move_child(screen, 0)
	screen.build(d)
	if OS.get_environment("GUI_DBG") != "": print("GUI open ", key, " nodes ", screen.get_child_count(), " fresh ", fresh)
	if modal: return
	if keep != "" and screen.focus_id(keep): return
	if screen.first: screen.first.call_deferred("grab_focus")

func _close() -> void:
	on = false; visible = false; _key = ""; _json = ""; _body = ""
	if screen:
		var f := get_viewport().gui_get_focus_owner()
		if f and screen.is_ancestor_of(f): f.release_focus()
		root.remove_child(screen); screen.queue_free(); screen = null
	if modal: modal.queue_free(); modal = null

# the game's question (YES / NO) and its toast
func _overlays(d: Dictionary) -> void:
	var m: Variant = d.get("modal", null)
	if m is Dictionary and not modal: _ask(m)
	elif not (m is Dictionary) and modal:
		modal.queue_free(); modal = null
		if screen and screen.first: screen.first.grab_focus()
	var tt := float(d.get("toastT", -1.0))
	if d.has("toast") and tt != _toastT: _toastT = tt; _toast(String(d.toast))

func _ask(m: Dictionary) -> void:
	modal = Control.new(); modal.size = Vector2(GuiKit.W, GuiKit.H); modal.mouse_filter = Control.MOUSE_FILTER_STOP; root.add_child(modal)
	var dim := ColorRect.new(); dim.color = Color(0.0, 0.01, 0.04, 0.72); dim.size = modal.size; dim.mouse_filter = Control.MOUSE_FILTER_IGNORE; modal.add_child(dim)
	var w := 620.0; var h := 270.0; var p := GuiKit.panel(modal, Rect2((GuiKit.W - w) / 2, (GuiKit.H - h) / 2, w, h), Color(0.04, 0.055, 0.09, 0.97), 3)
	var bar := ColorRect.new(); bar.color = GuiKit.ACC; bar.size = Vector2(w, 4); bar.mouse_filter = Control.MOUSE_FILTER_IGNORE; p.add_child(bar)
	GuiKit.fit_at(p, String(m.get("t", "")).to_upper(), 32, 26, w - 64, 34, Color.WHITE, 900, true)
	var s := GuiKit.text_at(p, String(m.get("s", "")), 32, 80, w - 64, 17, Color("#cbd5e1"), 600); s.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART; s.size.y = 80
	var yes := GuiKit.button(p, Rect2(32, h - 76, (w - 80) / 2, 48), "mdl:yes", "YES", Color("#b91c1c")); var no := GuiKit.button(p, Rect2(48 + (w - 80) / 2, h - 76, (w - 80) / 2, 48), "mdl:no", "NO")
	yes.tapped.connect(tap); no.tapped.connect(tap)
	yes.focus_neighbor_right = no.get_path(); no.focus_neighbor_left = yes.get_path()
	GuiKit.intro([p]); no.call_deferred("grab_focus")

func _toast(s: String) -> void:
	if toast: toast.queue_free()
	var f := GuiKit.font(800, 82); var w := minf(GuiKit.W - 120, f.get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, 19).x + 64)
	toast = GuiKit.panel(root, Rect2((GuiKit.W - w) / 2, -60, w, 46), Color(0.04, 0.055, 0.09, 0.96), 3)
	var sb := GuiKit.box(Color(0.04, 0.055, 0.09, 0.96), 3, GuiKit.GOLD, 0); sb.border_width_left = 4; (toast as Panel).add_theme_stylebox_override("panel", sb)
	GuiKit.text_at(toast, s, 0, 10, w, 19, Color.WHITE, 800, false, HORIZONTAL_ALIGNMENT_CENTER)
	var tw := toast.create_tween(); tw.tween_property(toast, "position:y", 18.0, 0.25).set_ease(Tween.EASE_OUT).set_trans(Tween.TRANS_CUBIC)
	tw.tween_interval(2.0); tw.tween_property(toast, "modulate:a", 0.0, 0.35); tw.tween_callback(toast.queue_free)

# the pad's B and X (the D-pad and A are Godot's own focus and press); Escape / Backspace and Delete on a keyboard
func _input(e: InputEvent) -> void:
	if not on or not screen or (screen.passive and not modal): return
	if e is InputEventJoypadButton and e.pressed and e.button_index == JOY_BUTTON_START and screen.start_id != "" and not modal:
		get_viewport().set_input_as_handled(); tap(screen.start_id); return
	var back: bool = e.is_action_pressed("ui_cancel") or (e is InputEventJoypadButton and e.pressed and e.button_index == JOY_BUTTON_B)
	var xk: bool = (e is InputEventJoypadButton and e.pressed and e.button_index == JOY_BUTTON_X) or (e is InputEventKey and e.pressed and not e.echo and e.keycode == KEY_DELETE)
	if back:
		get_viewport().set_input_as_handled()
		if modal: tap("mdl:no")
		else: tap(screen.back_id)
	elif e is InputEventJoypadButton and e.pressed and not modal and (e.button_index == JOY_BUTTON_LEFT_SHOULDER or e.button_index == JOY_BUTTON_RIGHT_SHOULDER):
		var lr := screen.l_id if e.button_index == JOY_BUTTON_LEFT_SHOULDER else screen.r_id
		if lr != "": get_viewport().set_input_as_handled(); tap(lr)
	elif xk and not modal:
		var id := screen.focused_id(); if screen.x_for.has(id): get_viewport().set_input_as_handled(); tap(String(screen.x_for[id]))
