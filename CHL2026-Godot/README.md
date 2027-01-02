# CHL 2026 – the Godot version (in progress)

The move of CHL 2026 from the C++ engine to Godot 4.3, for Android (Retroid Pocket 6). Godot draws the players on
the GPU – skinning, lighting, shadows – where the C++ game built every mesh on the CPU each frame, so the models can
be far more detailed and still run at 60.

## Getting it

Every push that changes this folder builds an APK (`.github/workflows/godot.yml`):

- **Releases** (the repo's front page, right side): *CHL 2026 Godot build N* → tap `CHL2026-Godot.apk`.
- Or the run's page in the Actions tab → *Artifacts* → `CHL2026-Godot-apk`.

It's its own app, **CHL 2026 (Godot)** (`com.chl2026.godot`), so it installs beside the C++ game, and each new build
installs over the last. No data pack: the models are inside the APK.

## Build 1: the models, the arena, the look

- **Skaters**: the pack's BaseHuman body (39k / 17k triangles), skinned to the game's 12 bones on the GPU, in every
  club's home and away kit (all 40 clubs, `data/kits.json`, written by the C++ game: `chl_host kitdump`). Gloves,
  skates, helmet and the sculpted head, the one-piece stick, the stride, crouch and carve of the C++ skater
  (`scripts/skater.gd` is a straight port of `drawSkater3` / `sk3Bones`).
- **Arena**: the ice (every line and circle, the CHL shield, snow along the boards, skate marks at two sizes, glossy
  where it's clean), boards with the yellow kick plate, glass on stanchions, both nets, three tiers of crowd in the
  home club's colours, the scoreboard over centre ice.
- **Light**: a key light with soft shadows (4 cascades), a cool fill, filmic tone mapping, a little glow and haze.
- **A demo game** so it all moves: five a side skate, carry, pass and shoot (no goalies yet). Take the home centre:
  left stick skate, **A** pass, **B** shoot / poke check, **Y** (or tap the screen) changes the camera – broadcast,
  behind your player, high, and a slow showcase turn round your player. Let go of the stick and he plays himself.

## Build 2: goalies

- **The goalie**: the pack's goalie body (the jersey over his chest protector, sleeves over the arm pads, his pants,
  in the club's goalie sweater) and all his gear exactly as the C++ game builds it - the pads (hollow shells with the
  knee block, straps and the leg in the channel, bending at the knee), goalie skates, the trapper with its pocket, T
  web and laces, the blocker, the one-piece stick, the neck guard, and the mask in one of the four paint designs in
  the club's home colours, with the head inside it. The gear was captured from the game's own drawing
  (`chl_host goaliedump`, `tools/export_godot_goalie.py`), so it's the same model.
- **The pose** is a straight port of the game's `gBody` (`scripts/goalie.gd`): the ready stance, the butterfly and
  half splits, reaching through his whole body (hips, spine, lean, shoulders turning, the balance arm, the overshoot),
  the stick turning in his blocker hand, sealing a post, the set when a shooter comes in, the bounce between saves,
  his head on the puck, the glove flourish after a catch, shuffles and pushes.
- **In the demo game**: each goalie plays his angle out of the crease, hugs the post when the puck's behind the net,
  reads each shot (mostly right) and goes for it; the puck hits his real shapes - the trapper catches it, the
  blocker, pads, stick and body stop it and it rebounds - and a frozen puck goes to a faceoff. The new camera (**Y** /
  tap, the fifth) is on the goalie you shoot at.

## Builds 4 to 6: the whole game

- **Everything from the C++ game**: Quick Play, Be a Pro, Ultimate Franchise, Practice, the league, the menus, the
  settings, the scorebug and HUD, saves, sound and the soundtrack. The C++ game is built into the app as a native
  library (`native/`: `ChlGame`, `platform_godot.cpp`) and runs on its own thread, exactly as on Android; Godot draws
  every frame it makes (its 2D and its 3D) and gives it the pad, the touch screen and the speakers (`scripts/game.gd`).
- **In a game, the players are Godot's models**: the game works out each skater's and goalie's pose as it always has
  and writes it down (`natworld.h`); Godot skins the pack's bodies and the gear on the GPU, placed with the game's own
  camera (`scripts/natives.gd`, `nat_skater.gd`, `goalie.gd`, `shaders/kit_native.gdshader`). The centre-ice logo, the
  rings, the puck, the benches, the referees and the HUD are still the game's.
- **The arena is Godot's too** (build 6, `scripts/nat_arena.gd`): the ice with every line and circle worked out for each
  pixel (sharp however close the camera comes), the sponsors and skate cuts, snow along the boards and the roof's lights
  in the polish (`shaders/ice_nat.gdshader`); the boards, kick plate, rail, ads, glass and stanchions; and everything
  that stands on the ice mirrored under it, the players included.
- **LED boards** (build 9, `shaders/led_nat.gdshader`): one LED band all the way round the rink, the way NHL arenas'
  digital dasher boards run - the sponsors a panel each with a new line-up every few seconds, a ticker scrolling them
  round, big dot-matrix messages over the teams' colours (CHL 2026, GO <home team> GO), WELCOME TO CHL 2026 while the
  teams come out, and for a goal GOAL! and the scorer's name racing round, strobing in his colours. Every change runs
  round the rink as a wave from where the puck is; close up you can see the LEDs; it shows in the ice too.
- **NHL nets** (build 8): the posts and crossbar one bent steel tube in glossy red paint with the mesh laced round its
  back; a white steel base frame with the white pad inside it, the top shelf's frame and a padded centre post; flexible
  pegs; a white skirt inside along the bottom; and the mesh itself - white knotted cord, hanging with a sag and a bow
  (`shaders/net.gdshaderinc`: its cords worked out for each pixel, a white veil far away). A goal pushes the mesh out
  where the puck hit and sends a ripple across it, the net jiggles on its pegs, and the water bottle flies off the top
  and lands on the ice (the game's NetBulge and Bottle).
- **Lit as a TV arena lights them** (build 11, `shaders/kit_light.gdshaderinc`): the eight banks of lights over the
  ice, the ice's bounce from below, the dark stands round them, a rim along the outline - and each part answers as
  what it's made of: knit jersey with a sheen at a glancing angle, nylon pants, leather gloves, glossy helmets and
  masks with every light bank in them, steel blades, skin, satin sticks, the goalie's stitched pads.
- **Their shadows** (build 11): soft, from all eight banks at once, darker where skates and pads meet the ice. A camera
  straight down writes how high each part of each player is; `shaders/shadow_acc.gdshader` traces toward each light;
  the ice lays the result over itself.
- **Numbers, names and crests** (build 11, `shaders/kit_jersey.gdshaderinc`): painted onto the cloth itself, so they
  bend and move with it - the team's crest on the chest (the game sends each team's crest as a picture, your own logo
  if it has one), the number a foot tall on the back with the name across the shoulders (spaced letter by letter like
  real lettering, squeezed to fit a long name), the number on each shoulder, and the collar's laced V with the
  league's shield. The number is two-tone: its fill and an outline in the sweater's stripe or trim. Goalies too.
- **The broadcast look** (build 11, `scripts/broadcast.gd`): the LED boards glow (a small camera of their own sees
  only them, with the players in front blocking it, blurred and laid over the frame); depth of field on whatever's in
  the middle of the picture - strong on a close-up, so the boards and crowd behind a celebrating scorer go soft,
  barely at all on the wide shot (`shaders/dof.gdshader` writes how far back each point is into the frame's alpha,
  since this renderer can't read its depth); and a TV grade - a little more colour, a gentle contrast curve, crisp
  detail, a faint falloff to the corners (`shaders/post_tv.gdshader`). Menus are left as they are.
- **Menus drawn by Godot** (Dec 2026, `scripts/gui/`): screen by screen, the menus move to Godot in an EA NHL-style
  look - dark glass tiles over the live arena (out of focus, a slow camera round the rink: `scripts/menu_stage.gd`),
  condensed capitals (Roboto, `assets/fonts`), the club's colours as the accent, the focused tile lifting with a bright
  edge, A / B / X prompts. The game keeps every rule: each frame it describes the screen that's up (`gui.h`: JSON) and
  Godot sends back what was pressed, as the same ids the game's own buttons use. So far: Ultimate Franchise's save
  files, hub, opponents, shop, inventory, training camp and Road to the Cup (tables, bracket, next game); Be a Pro's
  career files, the phone's home screen (every app as a tile, over the apartment out of focus) and its schedule; the
  apartment's HUD as you walk round (passive: the game keeps the pad and touch), the front door (game day), the
  apartment finder on the office computer, an incoming call, the home store, the kitchen counter and the colour picker;
  the phone's apps - health, performance, news, goals, my team, messages, the league (standings, scorers, goalies, your
  roster and payroll, the playoff bracket), upgrades (ratings and perks), training, the gear shop, the GM's office,
  contract talks, trade requests and offers, the trade alert, the casino (blackjack, slots) - and draft night, the
  post-game result (the final, skill progress, goals) and the career-over screen. Most of the apps share one layout
  (`screens/pro_app.gd`: the game sends columns of items - labels, stat lines, bars, tiles, table rows, chat bubbles,
  a bracket). Still the game's own: creating your player (the look editor, name and number), Hockeymon, the Settings
  app, Pong on the console and the short loading screens; and every other mode's screens.
- **Be a Pro's apartment, built by Godot** (`scripts/apt/`): the game keeps the rules (`apt.cpp`: where the walls and
  furniture stand for walking into, what you're looking at, the doors and switches) and hands over a layout as JSON
  (`ChlGame.apt_layout`: the rooms and their walls, windows, floors, ceilings and paint, the holes in rooms you haven't
  fixed, the bulbs and switches, what you've bought for every slot and in which colour, the mess you haven't thrown
  out, your team) and each frame where you are and what's on (`apt_state`). Godot builds it all from that
  (`apt_world.gd`, only the pieces that changed): the shell (`arch.gd`: each wall face painted for the room it faces,
  the bathroom tiled to shoulder height, baseboards, crown moulding in the nicer places, casings, windows with frames,
  glass, blinds or curtains by the apartment and a radiator under the old ones, the city out past them, the front door
  with your jersey and crest on it, the hall doors swinging on their hinges, the switches' toggles, ceiling lights by
  the apartment: bare bulbs, glass domes, drum pendants) and every piece of furniture in every version (`furn.gd`,
  `furn2.gd`: rounded, cushioned shapes from `mk.gd` - couches, coffee tables, TVs with the game on them, the stands,
  recliners, beds, the whole kitchen with its range, fridge, sink, table and your counter appliances, the islands, the
  bathroom, the office, the trophy shelf with every cup you've won, the man cave's bar, game tables and seating, the
  mess). Materials are textures made offline (`tools/apt_textures.py` -> `assets/apt`: plaster, carpet, linoleum,
  vinyl and oak planks, marble, tile, wood, fabric, boucle, corduroy, leather, brushed metal, stone, felt, butcher
  block - colour, roughness and a normal map each - plus the skyline, the broadcast on the TVs, book spines and the
  marks on the walls) tinted with the colours you pick (`mats.gd`, `shaders/apt*.gdshader`). Lit by Godot: a bulb in
  each room on its switch (fading on and off; the one in your room casts shadows), the late afternoon sun through the
  windows with its shadows, lamps, the TV's glow, under-cabinet lights, pendants and neon; soft shade where furniture
  meets the floor and walls meet (a blurred floor plan). What glows blooms (the glow camera gets its own copy). In
  build mode what you're looking at shines; the home store and the colour picker show the piece you're on in 3D, in
  the colour you're on (`preview.gd`). (Tests: `CHL_APTVIEW="x y yaw pitch"` puts you somewhere, `APT_VIEWS` saves
  several views, `CHL_APTHOME="lvl|sel,...|junk|col,...|ctr,...|titles,calder"` furnishes the place.)
- **A 3D crowd**: two bowls of stepped rows with aisles, a walkway, the ribbon board, the suites, the roof's lights and a
  scoreboard, and a few thousand fans in the seats - each its own look (skin, hair, caps, home and road sweaters,
  T-shirts, hoodies) and its own mind (`shaders/fan_nat.gdshader`, posed on the GPU): they follow the puck, clap, lean
  in and take a drink; a goal brings the scoring side's fans up out of their seats one after another, arms up and
  jumping, while the other side's slump; everyone stands for the teams coming out. The visitors have their own block up
  in a corner. A practice is played in an empty arena. Only the stands the camera sees are drawn, the near fans finer.
- **A second visuals pass** (Dec 2026):
  - *The officials*: four of them, as an NHL crew works - the linesman who drops the puck, the second linesman on the
    blue line of the puck's half, the front referee down at the goal line ahead of the play and the back referee
    trailing near the red line (`sk_core.cpp offiUpdate`: they only skate to where they'd stand - nothing hits them);
    the referees with the orange band round each arm (NatSk kind 4), every official his own number, and real bare
    hands (`nat_skater.gd hand_mesh`).
  - *The crowd*: a new fan - a shaped torso with broad shoulders and a waist, shoulders, elbows and knees, hands with
    thumbs, a jaw, brows, the sweaters' hem and sleeve stripes, shoes with soles - and no two the same: long hair, beards,
    hoodies with their hoods, a belly on some, worn and new clothes; dressed as a hockey crowd in winter is (mostly dark
    and plain, a lot of home sweaters, a bright top now and then); lit from the rafters, laps in the shade of the row in
    front; padded seats with rolled fronts, curved backs and arms.
  - *The players*: a visor on most (clear, with its clip, its edges catching the light and the arena in it:
    `shaders/visor_nat.gdshader`); the stick's blade curved toward the toe, its toe rounded, taped heel to toe in
    overlapping turns (white, or black on a few).
  - *The arena*: the ice whiter, its cuts softer, and what stands on it mirrored sharp only where it meets the ice,
    fading the higher it goes (`chl_refl_h`); the glass in its panes, each throwing back its own band of the rafters'
    light, the ice's white in its foot, smudges low down; a modern centre-hung scoreboard - four big screens leaning out
    over the ice, LED rings above and below, a lower tier, the housing and its speakers on four cables - showing the
    real score, period and clock in the teams' colours with their crests, GOAL! for a goal, the welcome for the intro
    (`scripts/nat_board.gd`, `shaders/board_nat.gdshader`: the game now sends the score, the clock and the period);
    championship banners and retired numbers in the rafters over each end; steel trusses under the roof.
- **Faces and bodies** (Dec 2026, toward EA's NHL look):
  - *Every player his own face*, as the game's own sculpted head draws it (`head3d.inc headHQ`): the head's 31 offsets
    are blend shapes in `head.glb` (`export_godot.py head_glb`), weighted per player by his build and expression
    (`sk_draw3d.cpp natFace` sends them in NatSk, with his eyes' shape, face, brows, irises and hair) - leaner than the
    game's own, as athletes are; his eyes opened to their shape (the lids roll in behind real eyeballs, his irises'
    colour), lashes and lids drawn exactly where they fall, his brows grown over each eye by style, his skin's own tone
    with a mottle, a flush, pores and the shadow of his beard, his stubble, beard or freckles, the helmet's brim shading
    his forehead (`shaders/head_nat.gdshader`); and his hair where it shows under the helmet, cut along its own hairline,
    FLOW and LONG down over the collar (`nat_skater.gd hair_mesh`).
  - *A modern helmet* (`make_heads.py sd_helmet`): a broad, low two-piece shell with its seam, ribs and slotted vents
    over the crown, a brim over the visor, the ledge and adjuster at the back, black ear covers and a chin strap.
  - *Bigger in his gear* (`make_skater.py`): the pads square his shoulders well out past his own, the sweater hangs from
    them roomy and straight, fuller sleeves and elbow pads, bigger breezers; the cloth folds - long soft folds from the
    chest to the hem, bunched round his middle, crumpled a little everywhere, the breezers' broad creases
    (`kit_light.gdshaderinc folds`).
- **Every player his own build**: drawn to his own height from the roster (5'7" to 6'7", a little exaggerated so it
  shows on a broadcast: the game poses him to it, `sk_draw3d.cpp drawSkater3_` - his blade stays on the puck), his
  body filled out by his weight for that height and his own frame - heavy through the middle and the thighs, broad and
  square at the shoulder pads, or lean all over (`kit_native.gdshader build`, `nat_skater.gd _build`); his head a
  little less different than his height; his own stance, some low and bent over, some up tall. A lean or narrow
  player's kit is a size smaller: each part (sweater, shoulder pads, sleeves, breezers) taken in by a share of its own
  thickness so it keeps its shape (`skater.glb` COLOR_0: each point's distance from its bone, `kit_native.gdshader slim`)
  - never shrink-wrapped.
- **Faces built on their own bones**: every player has a heritage (`sk_draw3d.cpp herProf` / `herDials`): European
  (the league's majority, each a mix of the northern, eastern, southern and western families by his own number),
  northern, eastern or southern European, Middle Eastern, African, East Asian, Southeast Asian, South Asian, Indigenous,
  or a mix of one with European. Each is a set of nudges on the face's dials: how high the nose's bridge stands, how
  broad its base and tip, how flat or deep the face is side on, how far the mouth and chin come forward, how wide the
  cheekbones sit, how full or deep-set the lids are, the fold at the eye's inner corner and a low crease
  (`head_nat.gdshader lid_edges`), the eyes' tilt. His own number still spreads round it: within a family faces differ
  more than between them. The head has eight new blend shapes for these (`human_head.py` 31-38); his weight for his
  height shows in his face too (fuller, or leaner under the cheekbones). Players listed in `sk_core.cpp KNOWN_LOOK`
  have their own; the creator has a HERITAGE row; `looks.txt` takes `heritage=` and `blend=` (0-100).
- Colours: the game's own (Godot's Compatibility renderer works in the screen's colours, as the game's GL always did),
  so the picture matches the C++ app.
- `tests/arena_test.tscn` draws the arena on its own from any camera (see the script for its options); with
  `world=PATH` (a frame saved by the game with `dump=PATH`) it replays that frame's players from any camera, and with
  `post=1` through the broadcast look.
- **Your saves**: with "All files access" allowed (asked the first time), the app uses `/storage/emulated/0/CHL2026/` -
  the same folder as the C++ app, so careers carry over. Without it, the app keeps its own.
- The soundtrack, looks and the data pack are inside the APK (`chl/game.pak`, unpacked on the first start).

## Build 35: playing like an NHL game

Still 3 on 3 and 2-minute periods (penalties 20 s), now called and played the way the NHL does it:

- **The rules**:
  - *Delayed penalties*: the arm goes up and play goes on until the guilty team touches the puck. The other team pulls
    its goalie for an extra skater once it has the puck out of its own end. If it scores, the penalty's wiped out. The
    score bug shows DELAYED PENALTY, the team and the call.
  - *Delayed offside*: the puck dumped or passed in with a man still offside: the attackers tag up (DELAYED OFFSIDE on
    the bug). It's whistled if one of them touches the puck first. Carried in offside, it's whistled at once.
  - *Hybrid icing*: the race to the faceoff dots decides it, and an attacker who wins it waves it off. The team that
    iced it can't change lines. Shorthanded, icing is allowed.
  - *Out of play*: a puck over the glass is out of play. From behind your own blue line, with nothing touching it on
    the way, it's delay of game.
  - *Penalties*: tripping, hooking (chasing a man from behind), slashing (a missed poke), holding (losing a board
    battle), cross-checking at the net front, high-sticking, interference and roughing.
- **The plays**: one-timers off a quick pass (harder, a little less accurate, harder for the goalie to read) and stick
  lifts from behind, for you and the CPU. Hits work by momentum, from each man's weight and speed: a small man running
  at a big one can bounce off him. Men in front of the goalie screen him.
- **Skating by weight**: a lighter man gets going quicker, a heavier one glides further and wins the collisions. The
  controls don't change.
- **The CPU plays positions**:
  - *Attacking*: spots in the zone by where the puck is (low, half wall, point). Support skates hard on the rush. The
    carrier waits at the line for an offside mate.
  - *Defending*: each defender takes a man and stays goal side of him.
  - *Getting it out*: under pressure in their own end they clear it - off the boards, glass and out, or the flip.
  - *Changes*: a dump-in when the defence is set or a shift's run long.
  - *The power play*: always keeps a man up top.
  - *The penalty kill*: waits at the blue line instead of chasing into the corners.
- **The goalies**: pad saves kicked out to the side, not back into the slot. He covers when there's pressure and
  dives on a loose puck at the crease.
- **Lines change on the fly** (about 30 s shifts).
- **Goalies who play like NHL goalies** (build 36, `sk_play.cpp skGoalie` / `skGoalieRest`, `sk_draw3d.cpp gBody` - one
  body for the picture and for what the puck hits):
  - *Holding his feet*: on a shot from out there he stays up and set, eyes on it, and moves into the save just in time,
    not the moment it's released.
  - *Into the butterfly*: the knees land and he settles.
  - *Wide high saves*: he drives off the far skate, that leg pushing out along the ice.
  - *Blocker saves*: punched out toward the corner.
  - *Rebounds*: a beat after the save (his recovery rating) he lets the save pose go and plays the rebound. With a
    low save and the puck loose in front of him, he stays down and pushes across on his knees to stay square to it.
  - *Back up*: one leg at a time, the knee on the puck's side first, then the other.
  - *Butterfly slides*: the paddle goes down along the ice.
  - *Screens*: he leans to look round the man in front of him.
  - *At a stoppage*: he stands up out of his crouch for a stick tap, a stretch or a fix of the glove. After a goal
    against, his head goes down.
- **The puck stays live** (build 37, `sk_play.cpp skCover` / `skHoldTick` / `skGoalieSave`):
  - Only two things freeze it: a catch in the glove, or a slow puck trapped under a pad (or under him) while he's
    down. Off the chest, the arms or the legs it drops at his feet, deader with a good chest.
  - To freeze a loose puck he has to get it. He goes down onto it with his glove (quicker with good hands and
    recovery) or throws himself on it (the sprawl). If it's moved when he gets there, he's missed it.
  - The referee's whistle comes about a second after he has it, and play goes on round him until then. A cover that
    isn't all there can squirt out, a stick jabbing at it can knock it loose, and a glove save he can play himself
    goes out to a teammate in the clear.
- **The hitbox**:
  - The puck is tested against his body as drawn: pads, glove, blocker, the stick's blade, paddle and shaft, arms,
    body and mask.
  - It's stepped every 0.15 ft, so it can't jump through anything.
  - `chl_host gholes` maps where a shot from 30 ft gets past him in his stance and his butterfly. About a fifth of
    the net is open either way, and none of the misses are tunnelling.
- **His ratings against the shooter's decide it** (build 39, `sk_play.cpp skGoalieReact`, `sk_core.cpp skAIShot`):
  - Each part of his game has its own rating: glove high/low, blocker high/low, pads, chest. That rating sets how
    quickly the save gets there, how close he is, and how big a misread's hole is.
  - Whether he reads a shot is that rating against the shooter's shooting for that kind of shot (accuracy and power,
    on the card scale; 63 is a league-average shooter). Close matchups read about the same. Once the goalie is
    clearly the better of the two (10+ points), he reads more and more of them.
  - Where the shot goes is the shooter's: a sniper picks the corner just inside the post, an average shooter aims
    well inside it, a poor one hits the middle of the goalie.
  - His footwork and eyes are curved (build 40): from 50 to 75 he gets a little quicker and sharper, from 75 up a
    lot (`gCurve`: agility and reading the play).
  - Test runs (40-80 games each, build 41), every goalie at one rating against league-average shooters:
    50 → .79, 75 → .87, 95 → .94.
  - Even matchups come out alike: 50 v 50 → .85, 95 v 95 → .85.
  - Poor shooters make a poor goalie look good: a 50 against 35-rated shooters stops .867 (the AHL).
  - Shooters aim at his weak side. A goalie with a 95 glove and a 55 blocker gives up about 1.5 times as much on
    the blocker side.
  - Quick play's mixed goalies (each rating 55-85) now stop about .855, and games average about 6 goals.
  - `chl_host flow` takes `CHL_GOVR=v` (every goalie at v) and `CHL_SSET=v` (every skater's shooting at v), and
    prints save % by the goalie's read chance and by kind of misread.
- **The butterfly, the way today's goalies play it** (build 40, `sk_draw3d.cpp gBody`, `sk_play.cpp skGoalie`):
  - The pads are one stiff piece strapped to his shins, not his thighs. Above the knee the thigh rise carries on
    along the shin. Standing, it breaks back a little and sits in front of his lower thigh. Down in the butterfly the
    whole pad lies flat on the ice, face to the shooter, and the two rises cross in front of his knees (the glove
    side's in front). His thighs, in his padded pants, show above them.
  - He drops for any shot below his shoulders, and stays up only for one at the top of the net.
  - The blocking butterfly: a shooter walking in on him inside 9 ft, or a loose puck in the crease, and he drops
    early. He pushes side to side on his knees to stay square to it.
  - Shooters go upstairs when he's down, and a high shot is harder to stop from his knees: he has to get the glove
    or blocker up from low, a beat later.
  - How early he goes down is his OVR (`goalieEager`, build 41). A weak goalie drops early and often: a shooter
    walking in from 18 ft (a 95 waits till 6 ft), a loose puck nearer the hash marks, and he guesses low on most
    wind-ups and fakes. A good one stays patient on his feet, and on a shot at the top of the net he stays up where a
    weak one goes down with it.
  - Test runs (40 games each) against league-average shooters: high shots score 24% of the time on a 50 and 9% on a
    95 (low ones 12-15% and 2-3%). The 50 goes down early on 85% of wind-ups, a 75 on 15%, a 95 on none.
  - Test runs: about 70% of his saves are made in the butterfly (54% before).
  - `chl_host` now works out his body every tick, drawn or not, as the game does. How low he is decides the rebound
    crouch, covers and his legs coming up, so the tests play like the game.
  - `CHL_GPOSE=l` (or `s`, `k`, `p`) holds every goalie in one pose, in the Godot game too. It's for pictures.
- **More saves**:
  - The two-pad stack, the paddle down across the crease, the diving glove or blocker on a late one wide of him.
  - Standing stick saves on long low shots, the blade put on the puck's line (fewer since build 40: most go down).
  - Post to post: down in the seal, he pushes across behind the net to the other post.
- **The instant replay** after every goal, a few seconds into the celebration:
  - A stinger in the scoring team's colour wipes the screen to the replay, then wipes it back.
  - It shows the last seconds before the goal again, the end of it in slow motion, from up in the corner behind the
    net.
  - The bug shows REPLAY (and SLOW MOTION while it's slowed). A skips it.
  - `scripts/replay.gd` keeps the game's own frames and draws them from its own camera. `ChlGame.mix_world` blends
    between frames for the slow motion. `ChlGame.replay_hold` makes the celebration wait for it.
- **Checking it**: `chl_host flow 100` plays 100 CPU-vs-CPU games and prints the game's flow: whistles and why,
  shots by distance, save %, rebounds, how goals are scored, power plays and penalty kills, icings, offsides, delayed
  calls, changes, penalties by kind. Last run:

  | | per game |
  |---|---|
  | Goals | 4.4 |
  | Shots | 48 |
  | Save % | .910 (NHL 2025-26: .896) |
  | Power play | 20% (NHL 2025-26: 21%) |
  | Penalties | 1.0 |
  | Offsides | 1.0 |
  | Icings | 0.15 |
  | Delayed penalties | 1.1 |
  | Changes on the fly | 21 |

  `chl_host trace OUT.csv [SEED] [FRAMES]` writes every frame's positions (for a picture of a game from above).

## What's next

1. A real stick model (curved blade, tape), faces with each player's own look, richer animation.
2. The referees, the puck and the benches drawn by Godot.

## For changes

- Models: `python3 GoalieSimVita/tools/export_godot.py <pack folder> CHL2026-Godot` (the data pack's `.bin` files →
  `assets/models/*.glb` and `data/skater_rig.json`; the sweaters' marks → `shaders/kit_decals.gdshaderinc`, the
  number and letter sheet → `assets/textures/kit_glyphs.png`).
- Ice pictures: `python3 GoalieSimVita/tools/godot_textures.py CHL2026-Godot`.
- Goalie: `chl_host goaliedump /tmp/goalie.bin` (in a folder with the data pack), then
  `python3 GoalieSimVita/tools/export_godot_goalie.py <pack folder> /tmp/goalie.bin CHL2026-Godot`. Sweater and goalie
  colours: `chl_host kitdump CHL2026-Godot/data/kits.json`.
- Pictures without a phone: `godot --path CHL2026-Godot -- shot=/tmp/a.png frames=60 cam=0 seed=3 skip=600`
  (`cam` 0–4, `skip` plays that many frames before the first picture; with `cam=4`, `gcam=0..2` moves the goalie
  camera and `gpose=OFF,HEIGHT,T` holds him in a save).
