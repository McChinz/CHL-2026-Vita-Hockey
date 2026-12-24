# A menu screen the Godot app draws (gui.gd picks one by the game's mode and screen): build() lays it out from the
# game's description (d: gui.h's JSON), its tiles send their ids through tap(). B goes back (back_id), X is for the
# focused tile's extra (x_for: delete on a save file...). Everything is in GuiKit's 1280 x 720.
extends Control
class_name GuiScreen

var gui: Node                 # (gui.gd: sends what's pressed to the game)
var d := {}
var back_id := ""
var l_id := ""                # (what L and R send: turning a page)
var r_id := ""
var x_for := {}               # tile id -> the id X sends for it
var start_id := ""            # (what START sends: puts the phone away)
var passive := false          # (the game keeps the pad and touch - a HUD over it, nothing to press: gui.gd lets them through)
var first: Control            # (where the focus starts)
var _anim := []               # (what settles in, in order)
var animate := true           # (gui.gd: false when it's rebuilt in place)

func _init() -> void: size = Vector2(GuiKit.W, GuiKit.H); mouse_filter = Control.MOUSE_FILTER_IGNORE

func build(_d: Dictionary) -> void: pass

func tap(id: String) -> void: if gui and id != "": gui.tap(id)

# a tile wired to send its id; added to what settles in
func tile(r: Rect2, id: String, accent := GuiKit.ACC, enabled := true, bg := GuiKit.GLASS) -> GuiTile:
	var t := GuiKit.tile(self, r, id, accent, enabled, bg); t.tapped.connect(tap); _anim.append(t)
	if not first and enabled: first = t
	return t

func button(r: Rect2, id: String, text: String, accent := Color("#475569"), enabled := true, sz := 20) -> GuiTile:
	var t := GuiKit.button(self, r, id, text, accent, enabled, sz); t.tapped.connect(tap); _anim.append(t)
	if not first and enabled: first = t
	return t

func settle() -> void: if animate: GuiKit.intro(_anim)

# the id of the tile with focus ("" none)
func focused_id() -> String:
	var f := get_viewport().gui_get_focus_owner() if is_inside_tree() else null
	return (f as GuiTile).id if f is GuiTile and is_ancestor_of(f) else ""

func focus_id(id: String) -> bool:
	for n in find_children("*", "", true, false):
		if n is GuiTile and (n as GuiTile).id == id and not (n as GuiTile).disabled: (n as GuiTile).call_deferred("grab_focus"); return true
	return false
