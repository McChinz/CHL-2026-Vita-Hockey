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

## What's next

1. Goalies (body, pads, blocker, trapper, mask) and the save animations.
2. The game itself: the C++ simulation, AI, rules, modes and menus moved over to GDScript.
3. Numbers and crests on the sweaters, faces with eyes and ears, richer animation.

## For changes

- Models: `python3 GoalieSimVita/tools/export_godot.py <pack folder> CHL2026-Godot` (the data pack's `.bin` files →
  `assets/models/*.glb` and `data/skater_rig.json`).
- Ice pictures: `python3 GoalieSimVita/tools/godot_textures.py CHL2026-Godot`.
- Pictures without a phone: `godot --path CHL2026-Godot -- shot=/tmp/a.png frames=60 cam=0 seed=3 skip=600`
  (`cam` 0–3, `skip` plays that many frames before the first picture).
