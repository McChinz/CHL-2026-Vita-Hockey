# CHL 2026 - v0.1 (PS Vita build)

This folder turns the web game into a PS Vita homebrew app (`CHL2026.vpk`).

**The game itself is not rewritten.** `web/goalie.html` is the same file as the browser
version and is the only place gameplay lives. At build time its `<script>` is extracted and run on
the Vita by the QuickJS JavaScript engine. A small compatibility layer draws everything with vita2d.
So any change you make to the web version (or ask Claude to make) carries over: replace
`web/goalie.html`, rebuild, reinstall.

```
web/goalie.html            the game (edit this)
vita/src/main.c            native host: QuickJS + vita2d + touch/buttons + save files
vita/js/vita_shim.js       browser layer: Canvas 2D, pointer events, localStorage, rear touch
vita/js/font_metrics.js    generated with the font atlas
vita/assets/font.png       text atlas (DejaVu Sans Bold)
vita/sce_sys/              home-screen icon and LiveArea art
vita/CMakeLists.txt        build script; produces build/CHL2026.vpk
tools/                     font/LiveArea generators and a desktop preview
.github/workflows/         cloud build (no local SDK needed)
```

## Getting the .vpk

### Option A – build in the cloud (nothing to install)
1. Create a GitHub repository and upload this whole folder (keep the `.github` folder).
2. Open the **Actions** tab. The "Build VPK" workflow runs on every push (or press *Run workflow*).
3. When it finishes, download **CHL2026-vpk** from the run's *Artifacts* section and unzip it.

### Option B – build on your computer
1. Install VitaSDK (Linux, macOS, or Windows via WSL): https://vitasdk.org
   `export VITASDK=/usr/local/vitasdk` and `export PATH=$VITASDK/bin:$PATH`
2. Make sure the libraries are present: `vdpm libvita2d freetype libpng zlib libjpeg-turbo`
3. From this folder:
   ```
   cmake -S vita -B build
   cmake --build build -j4
   ```
   The first configure downloads QuickJS (`quickjs-2024-01-13`). Offline? Download it once and pass
   `-DQUICKJS_DIR=/path/to/quickjs-2024-01-13`.
4. Result: `build/CHL2026.vpk`

### Installing on the Vita
Requires a Vita running HENkaku/Ensō with VitaShell. Copy the `.vpk` to `ux0:` (USB or FTP in
VitaShell), select it in VitaShell, and install. The bubble is called **CHL 2026** (title ID `GOAL00001`).

## Native C++ build (CHL 2026 NATIVE) - in progress
The game is being moved off the browser layer (JavaScript in QuickJS) to plain C++, one mode at a time. The
JS build above is untouched and keeps every mode; the native build is a **separate app** next to it:
bubble **CHL 2026 NATIVE**, title ID `GOAL00002`, its own folder `ux0:data/GoalieSimNative`.

**Done so far:**
- **The legacy main menu**, 1:1: the key-art CONTINUE panel, BE A PRO / ULTIMATE FRANCHISE / QUICK PLAY /
  PRACTICE / SETTINGS, the settings screen, the name keyboard, the result screen, the YES / NO box, the mode
  transitions, D-pad / stick navigation with the legacy focus marker (touch works on every menu).
- **Ultimate Franchise**, 1:1 with the legacy build: every NHL roster (skaters and goalies), the legends, and
  the **2026 draft class** (McKenna, Stenberg, Malhotra... as cards of the clubs that drafted them). Packs,
  the shop, inventory and pack opening; the roster with the card menu (add / swap / examine / upgrade / quick
  sell), sell duplicates, auto lineup, the salary cap and cap raises; **EXAMINE** (the card flips to every
  rating, its perks, height / weight, salary and his line with your team); CPU opponents (EASY / EVEN / HARD);
  Road to the Cup; coins, records and card stats. Card ratings and CPU teams come out exactly as in the
  legacy build (checked card by card), and **legacy Ultimate Franchise saves are imported** on the first run
  (from `ux0:data/GoalieSim/`, left untouched).
- **Quick Play as a forward**, with everything from the legacy forward game (stick shooting, dekes, toe drags,
  saucer and power passes, hits, pokes, blocks, board battles, bouncing pucks and chop-downs, rebounds, tips,
  deflections, perks, penalties, icing, goalie pulls, line changes, stamina, overtime and the shootout...).
- **New controls (every mode):** hold **L** with the puck and a Square / Triangle / Circle icon appears over
  each teammate - press one to pass to him. The **spin** is a quick 360 on the left stick. A yellow **!** over
  a teammate means he's calling for it (open net, or a better look than yours). L without the puck still
  blocks shots. On the ice the game is pad-only; touch is for the menus.

- **3D view (first pass):** a perspective broadcast camera behind the play, with low-poly lit models for the
  skaters (stride, lean, wind-up, pokes, spins, falls, blocks), goalies (stance, butterfly, dives, glove and
  blocker), the ref, the puck, both nets and the arena (ice markings, boards, glass, stands). Same game
  underneath. **SELECT** switches between 3D and the classic view (remembered).
- **vitaGL renderer:** the GPU draws the 3D view with a real depth buffer (no more draw-order glitches), 4x
  anti-aliasing on everything, and polished ice that reflects the players, nets and boards. Needs
  `ur0:data/libshacccg.suprx` on the Vita (vitaGL's shader compiler - install it once with ShaRKF00D; if it's
  missing the game writes `ux0:data/GoalieSimNative/README_libshacccg.txt`). The build also makes
  `CHL2026Native-vita2d.vpk`, the same game on the old vita2d renderer, as a fallback.
- **Physical saves (every mode, Ultimate Franchise included):** the puck is a real (small, NHL-sized) object and
  the goalie's body is solid - pads, glove, blocker, stick, arms, chest and mask are the same shapes the 3D view
  draws. A shot only goes in if it finds a real hole: the five-hole, over a shoulder, past a glove that went to
  the wrong spot. Pucks flutter (they wobble and dip a little in the air) and soft ones can trickle off a pad.
- **Goalie ratings split high / low:** every goalie now has **GLOVE HIGH, GLOVE LOW, BLOCKER HIGH and BLOCKER
  LOW** (shown on his card; GLOVE and BLOCKER are their averages, so overalls didn't change). A shot's height and
  side decide which one he needs: the better it is, the more often he reads the shot and gets there. The
  **glove catches** (no rebound - a faceoff; a weak glove bobbles it); the **blocker steers** it into the corner
  or onto a teammate's stick (a weak one leaves a rebound in the slot, or lets one squeak in behind him).
  Low shots drop him into the butterfly; low and wide kicks a pad out along the ice.
- **Camera HIGH / LOW (skaters, 3D view):** HIGH is the NHL-style overhead camera (straight down, tipped a little
  toward the attack, which runs up the screen); LOW is the broadcast camera. Switch it in **Settings** or mid-game
  on the pause screen (**CAMERA: HIGH / LOW**); it's remembered.
- **Polish pass:** full NHL ice (crease outlines, hash marks and L's at the circles, the trapezoid behind each net,
  the referee's crease, the home team's logo at centre ice); slimmer, more athletic skaters with carbon sticks who
  lean into their turns; goalies seal the post (reverse-VH, pad flat along the goal line) when the puck is down low
  at a sharp angle or behind the net, and butterfly-slide when they push across the crease - with their real body,
  so those positions really cover the ice.
- **NHL-style shooting:** the shot is on the **right stick** again, so you can aim while you skate. Hold it **up**
  to prime a wrist shot, hold it **back** to wind up a slap shot, and **let go** to shoot. Once it's primed the whole
  half circle counts - slide the stick left / right while holding to aim across the net (a loaded slapper pushed
  all the way up is a fake). While you hold it, an **aim cone** runs from the puck to the net, as wide as your
  accuracy: **blue** where it would find open net, **pink** where the goalie's body is in the way (traced against
  his real body). A target ring stands in the net mouth where you're aiming - if the goalie's body hides it, he's
  covering it.
  The cone and ring only show while you're holding a shot.
- **Shot controls TYPE A / TYPE B (Settings):** TYPE A is the right-stick shot above. TYPE B: the right stick only
  aims (tilt it and the cone shows); **tap R** for a wrist shot, **hold R** to wind up a slap shot and let go to
  fire. With the puck in TYPE B, **tap X to pass, hold X to sprint** (R still sprints without the puck).
- **Hot (and cold) goalies:** about one night in eight a goalie is HOT - he reads almost everything, reacts sooner,
  holds his angle and catches more cleanly (roughly a third fewer goals against); one in eight he's off. Every save
  builds his confidence and every goal knocks it back, so a goalie can get hot during a game too ("THEIR GOALIE IS
  FEELING IT"). Ratings all count: shooters' accuracy and power, poise (shooting with a man on you), deking and hands
  (dekes, and goalies biting on them), and the AI shoots at each goalie's weaker high / low spot on each side.
- **Goalie angles:** goalies play the angle - on the line from the puck to the middle of the net. Against a shooter
  far out they skate up to the top of the crease and take the net away (long shots rarely go in); as a skater
  comes in they skate backward into the net to stay square; at a sharp angle they stay on the post. How well they
  hold that line is their **SHOT READ**: a poor reader drifts off it, and a quick pass across leaves anyone a step
  behind - open net you'll see in the aim cone.
- **Performance / looks pass:** the ice, its markings and the crowd are built once per game and handed to the GPU
  as-is each frame; the crowd is now tiered rows of individual fans (many in the home colours) instead of flat
  colour blocks. Players far from the camera are drawn with fewer polygons (and no reflection); the goalie's body is
  worked out once a frame for both the picture and the physics. Big draws go to the GPU in pieces (vitaGL draws are
  16-bit indexed, so one huge draw dropped the players drawn last), and kept geometry is cut at the camera's near
  plane every frame (otherwise it smeared into strips). The net's strands and the goalie's cage are a touch thicker so they don't crawl, and the picture
  flips on the vertical blank (no tearing).
- **Benches, ice lights, cameras:** both team benches sit behind the far boards either side of centre with the
  players who are off the ice on them - swaying, fidgeting, leaning toward the play, and up on their feet with their
  arms in the air when their team scores. The arena lights reflect in the ice as soft glows that slide across it as
  the camera moves. CAMERA HIGH is now straight overhead with the full width of the ice in view; CAMERA LOW sits up
  over the end at about 40 degrees; both run right to each end, so your own net shows at the bottom of the screen in
  your zone and theirs at the top. Goalies skate to their creases before a faceoff (the puck waits for them), and sit
  back in the crease when the play is up the ice.

Coming next: Be a Pro (1:1, careers carry over), then goalie mode, practice and the rest.

How it's built (`cpp/`):
```
cpp/src/canvas.*        the drawing model the game was written against, now in C++ (paths, gradients,
                        text, the replay cache) - turns everything into triangles and font glyphs
cpp/src/platform_vitagl.cpp the vitaGL renderer (main build); platform_vita.cpp: the vita2d one (fallback)
cpp/src/vita_sys.cpp    the rest of the Vita side: pad + touch, the audio thread, files, 30 FPS pacing
cpp/src/audio.*         the synthesized sounds and the mixer
cpp/src/sk_draw3d.cpp   the 3D view: camera, projection, low-poly models, back-to-front triangles
cpp/src/sk_*.cpp        the forward game: setup and physics (core), controls / AI / goalies (play),
                        update loop / puck / goals / lines (flow), drawing (draw)
cpp/src/hud.cpp, ui.cpp the HUD and matchup screen; pause screen, transitions
cpp/src/menu.cpp        the legacy menus, pad navigation, the router
cpp/src/league.*, data.* players and ratings (all modes), the 32 teams, legends, the 2026 draft
cpp/src/ut*.cpp         Ultimate Franchise (logic + saves, screens); save.cpp: settings, imports
cpp/src/platform_host.cpp, test_main.cpp   a PC test build: software renderer, scripted input
```
Build it with the cloud workflow (it now builds both apps; the native one is the **GoalieSim-native-vpk**
artifact, with `native-build.log` if anything fails) or locally: `cmake -S cpp -B build-native && cmake --build build-native`.
PC test build: `cmake -S cpp -B build-host -DHOST=ON && cmake --build build-host`, then
`build-host/chl_host games 100` plays 100 CPU-vs-CPU games and prints the averages
(`human 5` plays with a scripted pad, `shots DIR 300 900` saves frames; run it from a folder with `font.rgba`,
made by `python3 tools/font_rgba.py`).
Quit the native app with START + SELECT.

## Be a Pro career
- **32 real teams** in four divisions (Atlantic, Metropolitan, Central, Pacific) with their real
  colours. Each team carries its 9 best skaters and 2 goalies from the 2026-27 rosters (summer
  2026 trades and signings included). Salaries are random on every new save; draft classes are
  always made-up players.
- **80-game season**, then a **16-team bracket**: top 3 in each division + 2 wild cards per
  conference, East on the left and West on the right, best of 3 every round.
- **Three lines of three.** Lines change every other faceoff and every period (and on the fly
  after a long shift). As a forward you center every line and your wingers rotate.
- **Two goalies per team** split the starts. As a goalie you can be the backup some nights:
  sim the game or train first, then watch from the bench.
- **Office** (hub menu): contract and pay, extensions in the final year, no-trade clause
  requests, trade requests (pick up to 10 teams, you move in a week if one can fit you under the
  cap), and trade offers you can accept or reject when you have a no-trade clause. When your
  contract expires you must sign before your next game, or walk into free agency. Bigger
  contracts pay more cash per game.
- **Injuries**: rare for skaters (you included as a forward), with a minor-league call-up filling
  in. A very rare broken back ends a career for good.
- **20 seasons** (age 20 to 40).
- **Gear shop**: stick curve and length, helmets and skates for forwards; pads, masks, skates
  and gloves for goalies. Every piece costs cash and moves your ratings up and down.
- Saves from the old 24-team version carry over: your player, ratings, cash, age and titles move
  into the new league.

## Ultimate Franchise
A second mode on the main menu with three save files of its own.
- **Start**: name your team. You get the benchwarmer set (the 9 lowest-rated skaters and the 2 lowest-rated
  goalies in the league, all WORN) and 500 coins.
- **Cards**: every player from all 32 teams plus 16 retired legends and 4 legend goalies. Every card has
  the same ratings as the career modes (12 skater ratings or 7 goalie ratings), built from that player's
  own strengths and weaknesses. Rarity shifts every rating a little: WORN -4, COMMON +0, UNCOMMON +1, RARE +2,
  EPIC +4, LEGENDARY +6, full-art SECRET +10 (max 99) - big jumps come from lucky pulls of star players, and higher rarities also stretch the player's
  strengths further. Legends only show up at EPIC and above, or in the Legends pack.
- **Upgrade**: 3 spare copies of the same player at the same rarity raise a card one rarity (WORN to
  COMMON and so on). The card keeps its lineup spot. Pick the card in the roster, then UPGRADE.
- **Examine**: tap and hold any card (roster, hub, a freshly opened pack) to flip it over and see every
  rating. The card menus have EXAMINE too, and TRIANGLE examines the highlighted card on the Vita.
- **Lineup slots**: picking a filled slot on the left opens SWAP PLAYER / EXAMINE / UPGRADE / QUICK SELL.
  SWAP jumps to the cards on the right and keeps the slot highlighted (REPLACING) so you can see who goes
  out; pick the new card and it goes straight in. O (or CANCEL) backs out. Quick-selling a lineup card leaves
  its slot empty; an empty slot goes straight to picking a card.
- **Salary cap**: every card has a salary (higher OVR and rarity cost a lot more) and your 11-man lineup has
  to fit under your cap ($24M to start). Buy more cap space in the SHOP (+$2M each, every raise dearer).
  The payroll shows in the TEAM box on MY ROSTER; salaries show on every card.
- **Shop**: Entry 400 coins / 6 cards (mostly WORN, nothing above RARE), Standard 1,000 / 5, Premium 2,500 / 4
  (one RARE+), Elite 6,000 / 3 (one EPIC+), Legends 14,000 / 1 legend. Higher tiers give fewer cards but better
  odds at rare cards and star players. Bought packs go to your INVENTORY; open them there whenever you like.
- **Roster**: 11 slots, three lines of LW-C-RW plus a starting and backup goalie. You play the center
  of whichever line is on the ice. AUTO BEST fills it, SELL DUPLICATES quick-sells spare copies. Your
  own players' goals and your goalies' save % and record are tracked (Road to the Cup keeps its own numbers per run).
- **Games**: pick an EASY / EVEN / HARD CPU team. EASY is never rated above you, EVEN is within 2 OVR,
  HARD is always above you (by a little or a lot). Teams, names and colours are random. Win the reward
  (140 / 220 / 360), a quarter of it for a loss, plus 10 coins a goal. Quitting pays nothing.
- **Road to the Cup**: a short season from the Ultimate Franchise menu. 16 teams in two divisions of 8,
  20 games (division rivals twice, 6 from the other division), the top 4 of each division play single-game
  quarterfinals, semifinals and a Cup Final. Your lineup locks when the run starts and stays locked until it
  ends (roster edits in the meantime only count for PLAY GAME). Win it and 3 Standard packs go to your INVENTORY, where you
  open them for free.
- **Continue**: the big panel on the main menu loads the save you played last (career or Ultimate Franchise).

## Matchup screen
Every game opens with both teams, their records and the starting lineups: goals for each skater, save % and
record (or games played) for each goalie. Be a Pro uses the real league numbers, Ultimate Franchise tracks your
own players (the CPU side is made up for one-off games and comes from the standings in Road to the Cup).
X or a tap continues to the walk-out. There is a short pause between the transition and the opening faceoff,
and the referee is always set at the dot before the puck drops.

## Goals
In every mode the puck carries into the net, the mesh bulges and the puck slides around in there, the
scoring team celebrates (confetti in their colours), then a short GOAL screen with the new score covers
the reset to the faceoff. A goal up high knocks the water bottle off the top of the net and onto the ice;
the trainer puts it back before the next faceoff.

## Stability
- A frame whose script runs for more than 2 s is stopped by a watchdog: the game carries on, and the spot it was stuck
  in is written to `ux0:data/GoalieSim/log.txt` - send that file if a freeze ever comes back.
- The drawing cache holds up to 3000 blocks and drops ones not drawn lately without sorting (no stall when it trims).
- Player poses are recorded on a time budget (no burst at a faceoff), and the sound mixer can't race the game.

## Sound
Every sound is synthesized by the game itself - no sample files. On the Vita the native layer (vita/src/main.c)
builds them in C on its own audio thread at start-up and mixes up to 24 at once; in a browser they're built in
JavaScript and play through WebAudio after your first tap.
- **Puck**: slap shots crack, wrist shots snap, passes and catches tock, saves thud, posts ring.
- **Skates**: a stride sound for you and the skaters near the camera, a spray of ice on hard stops.
- **Hits**: a body / board thud and a grunt from the player who gets hit (three different voices).
- **Crowd**: a murmur under every game that swells when the home team presses; a cheer when the home team
  scores, boos when it gets scored on.
- SETTINGS > SOUND turns it all off.

## Perks
Every player has two perk slots: slot 1 opens at **78 OVR**, slot 2 at **89 OVR**. Each perk has three tiers -
**BRONZE / SILVER / GOLD** - set by one rating (the numbers below are B / S / G); a higher tier does much more.
- **Not everyone carries one.** CPU players and cards get perks by a fixed roll per player (elite players are
  likelier to fill both slots), then the perks they lean toward among the ones their ratings reach. Cards roll per
  rarity, so two versions of a player can differ. In a fresh league roughly a third of skaters carry a perk.
- **Over the seasons** (Be a Pro) the whole league develops or declines with age and potential, and perks follow the
  ratings: players earn perks, move up a tier, or lose them. The biggest changes make the headlines (your team first).
- **Skater perks have a few uses a game** - 3 at Bronze, 4 at Silver, 5 at Gold (Freight Train: once a game) - and
  only fire when they matter: a long pass or a feed into the slot, a wrister in the zone, a one-timer in range, a
  poke the perk actually won, a hit that would have flattened him. **Goalie perks recharge** on a cooldown (shorter
  at higher tiers). A few perks are always on.
- When a perk fires, the player flashes white and its name pops up over his head, edged in its tier colour. Your
  perks sit beside your stamina bar with their uses left. Cards show a badge per perk (ringed in its tier colour),
  the card back names them with their tier, and the pre-game lineup shows everyone's badges.
- Be a Pro: buy perks with XP (UPGRADES > PERKS) - a new perk is BRONZE. **UPGRADE** it one tier at a time, each
  costing 1.5x the last (SILVER 1.5x the perk's price, GOLD 2.25x), and only once your rating reaches that tier. Your
  tier is the lower of what you've bought and what your rating supports. The ladder shows tiers you own (filled),
  tiers your rating reaches (outlined) and tiers still out of reach (grey).

| Skater perk | Rating (B/S/G) | Uses | Effect by tier |
|---|---|---|---|
| ONE TOUCH WONDER | PASSING 80/88/95 | 3/4/5 | long passes, passes through traffic, feeds to the slot: 60% tighter -> perfect, bent onto the stick |
| ONE TIMER KING | SLAP POWER 80/88/95 | 3/4/5 | one-timer in range +15/25/35% power; 40/70/100% of saves kick to a teammate |
| SPEED DEMON | SPEED 82/89/96 | 3/4/5 | holding sprint with (or chasing) the puck builds to +10/16/22% |
| FLICK OF THE WRIST | WRIST POWER 84/90/96 | 3/4/5 | wristers in the zone +15/25/35% speed and harder to read |
| EYES ON THE PRIZE | STICKHANDLING 80/88/95 | 3/4/5 | poke checks +15/25/35% (a use counts only when it wins the puck) |
| FREIGHT TRAIN | CHECKING 82/89/96 | 1 | 6/10/15% of hits on the carrier knock him out (3 on 2 for 30s) |
| IMMOVABLE | POISE 82/89/96 | 3/4/5 | 50/75/100% chance to stay up on a big hit; holds the puck more |
| IRON LUNGS | STAMINA 82/89/96 | always on | drain -15/23/30%, bench rest +10/20/30% |
| DANGLER | DEKING 82/89/96 | 3/4/5 | 60/80/100% of mid-deke pokes miss; dekes recharge faster |

| Goalie perk | Rating (B/S/G) | Recharge | Effect by tier |
|---|---|---|---|
| FLASH OF LEATHER | GLOVE 84/90/96 | 75/55/40s | glove saves held 60/80/100% (always on); steals a glove-side goal 40/55/70% |
| ROBBERY | REFLEXES 84/90/96 | 90/65/45s | robs a goal with a desperation save 35/50/65% |
| WALL OF ST. PAUL | CHEST 82/89/95 | always on | chest saves +3/5/8%, smothered 70/85/100% |
| QUICK RESET | RECOVERY 82/89/95 | always on | slow-down between saves -40/70/100% |
| IRON MAN | STAMINA 82/89/95 | always on | tires 20/35/50% slower |
| FIVE-HOLE LOCK | LEG PADS 82/89/95 | always on | five-hole shut 50/75/100% more; low shots +2/3.5/5% |
| CROSSHAIR | - | - | yours only: 35% of shots show where they will cross your crease |

## On the ice
- Poke checks and body checks knock the puck loose and send it a good way off. A big hit puts a player
  down on the ice for a second or two before he gets back up. Rammed into the boards, now and then he goes
  right over them (out 9 seconds) or through the glass (out 14 seconds) and his team plays a man down.
- **Shots** are on the right stick only: a quick flick up is a wrist shot, pull back then push up is a slap shot,
  easing back to centre is a fake. The left stick aims; the height comes from the shooter's accuracy.
- **Deke (SQUARE)**: a tap pulls the puck out wide (toward the left stick, or away from the nearest defender) and back.
  Hold it for a toe drag: the puck is drawn back in across your body and stays there while you hold, and for a
  second after you let go so you can get your thumb to the shooting stick. Poke checks mostly miss a deked puck, a
  goalie close by may follow it out wide, and a shot off a toe drag is harder to read. Good CPU stickhandlers deke too.
- **Saucer pass (TRIANGLE)**: lifted over the sticks in the lane and landing about on the tape (a little less
  accurate than a flat pass). CPU passers lift it when a stick is in the lane.
- **Boards and glass**: a puck rimmed in flat keeps its pace around the corner; one that hits square comes back
  out; the boards are a little live. A puck that hits the glass comes off at an odd angle and drops. The glass is
  taller now and sways when a player is hit into it (or a high puck hits it).
- **Rebounds**: a goalie's rating for the part that stopped it is his control. Weak or tired goalies leave it in
  the slot; sharp ones steer it away to the corner.
- **Game feel**: a big hit holds the game for a split second and shakes the screen; posts shake it a little.
  Hard stops throw up a spray of snow (hits don't). The puck always casts a shadow, which drifts and spreads as it
  rises. Goals: the goal light flashes, camera flashes go off in the stands, the home crowd jumps section by
  section, and the scorer bangs the glass.
- **Pressure ring**: a ring under each goalie (your own goalie's ring shows your stamina when you're in the net), green for what's left and black for what's been
  drained. Every shot drains it, it refills while the puck is out of his end. Under a quarter it flashes softly
  red; when it empties the whole ring pulses red and he moves and reacts slower until it refills.
- A poke check on a player winding up a slap shot almost always strips the puck.
- **CPU skaters** read the ice before they shoot or pass: shot quality (distance, angle, bodies in the lane,
  where the goalie is), passing lanes (never through a man, never to a covered man, no soft passes across
  their own slot), and who's in the better spot. They one-time passes in the slot, aim for the bigger gap
  high or low depending on the goalie's weak spot, and only wind up a slap shot with room around them.
- **Ice tilt**: a team that's behind digs in - a step quicker, shooting a bit more, and its goalie a little
  sharper when it's 2-3 down. Blowouts still happen.
- **Pulling the goalie**: late in the 3rd, a team down one (or down two, if the coach likes its chances) pulls
  its goalie for a 4th skater - usually on the fly once it has the puck past centre. Yours too, as a forward.
- **Puck physics**: shots fly a real arc under gravity (low shots skim the ice, high ones lift over the pads),
  saucer passes sail over sticks, and the puck hops off the boards, posts, pads and shin pads, and wobbles on its edge for a
  moment afterwards (it snakes a little and dies faster). A puck in the air can't be picked up until it lands.
- **Scoring**: about 6 goals a game on average; 2-3 against great goalies, 7-9 against weak ones.
- **Poise** (PHYSICAL): how well a skater takes a hit. Hits weigh the checker's CHECKING against the target's
  POISE. Every skater has a height and weight; big men check harder and have more poise.
- **Skate marks**: skaters carve the ice as they go (hard stops spray a wider mark); the ice is fresh again at
  every faceoff.
- **Shot controls**: the shooting stick is the only shot control (no setting). Auto aim (in the attacking zone only) keeps stick shots between
  the posts; outside the zone you can clear it wherever you point. The crosshair shows where it's going (bigger =
  less accurate), green when there's lots of net, red when it's into the goalie. A wild high shot can go over the net.
  No sprinting or spin dekes while a shot is loaded, and loading a slap shot you just glide.
- **Shot fakes**: ease the stick back instead of snapping it - goalies with a low SHOT READ bite and leave the net
  open for a moment. Goalies also need a moment between saves (RECOVERY): low recovery can't chain saves, and a
  diving save costs them more.
- **Goal coins** (Ultimate Franchise): each goal against takes back one goal's coins (never the win / game pay,
  never below zero).
- **Loading screens** between menus and games hold a moment and clear out the section you left.
- **Energy and line changes**: every skater has a ring under him - green is energy left, black is spent, and it
  flashes red when he's done. A shift drains it (sprinting much faster; a higher STAMINA rating drains slower) and it
  does NOT come back on the ice - only on the bench, slowly, after a short wait (a line that stays out gets a small
  breath at the faceoff). Lines change by themselves at stoppages, 1 > 2 > 3, and line 1 only comes back once it is
  fully rested; a small note on the right shows which line came out. Your stamina bar works the same way.
- **Checking**: CIRCLE - tap for a bump, hold and let go for a big hit (the longer the hold, the harder). Bumps cost
  less energy and rarely draw a penalty on a man without the puck; a player who passed or lost the puck in the last
  0.8s can't draw an interference call.
- **Handedness and backhands**: every skater shoots left or right (real stars as they do, everyone else ~60 / 40) and
  is drawn that way. A shot across to your backhand side (more than ~30 degrees off your forehand) is a BACKHAND -
  slower and less accurate, using BACKHAND POWER / BACKHAND ACCURACY (new ratings on every player and card, trained in
  Be a Pro under SHOOTING; not part of overall). Square up to the net and it's a normal shot.
- **Loose pucks**: a bouncing puck (rebounds, off the boards, hops) can jump a player's stick; good hands chop it down
  to the ice (a quick stick slam - no shot or pass until it's down). A hard hop can stand a puck on its edge (it arcs and
  is harder to gather); a pass through someone's feet can kick off his skates.
- **Board battles**: a loose puck on the boards and two players arriving together - they pin each other. Wiggle the
  left stick side to side to push the meter your way (CHECKING and STICKHANDLING help); the winner skates off with it.
  A hidden cooldown keeps them occasional.
- **Energy**: shots cost much less (two shots won't empty you; low STAMINA still pays more), cruising without sprinting
  slowly refills, and the bench refills sooner and faster.
- **Be a Pro - the bench**: skating into the LINE CHANGE circle sits you out a shift: a CPU center from your roster takes
  your place and you watch from the bench in first person (right stick: look left and right) while the clock runs (a
  period can end while you sit). TRIANGLE sims the rest of the shift (the score can change) and you're back out at the
  faceoff with full energy; otherwise you come back at the next whistle.
- **Be a Pro - quitting a game**: the rest of it is simulated (score, time left, rosters, goalies, hot streaks) and you
  get the normal result screen with a line saying what was simmed. What your player does in the sim is worth half XP.
- **Ultimate Franchise - card stats**: every card keeps a line WITH YOUR TEAM (skaters GP / G / A / PTS / +- / P-GP,
  goalies GP / W-L / SV% / GAA / SAVES / SO) - shown when you examine the card, kept through rarity upgrades (it's per
  player), every game counts (cup too), and it's cleared when you sell your last copy of him.
- **Bench changes**: when your energy drops low (any skater mode) a pulsing green LINE CHANGE circle appears on the
  ice by your bench (an arrow at the screen edge points to it when it's out of view). Skate into it and the next line
  comes over the boards on the fly - in Ultimate Franchise you take over the new center; in Be a Pro your wingers change
  and you get a real breather. A teammate carrying the puck hands it to the man replacing him.
- **Faceoffs**: every stoppage has the draw mini game. There's always at least a second of GET READY before the ring
  appears, presses before it shows are ignored (so mashing X through a save or goal can't lose the draw), and if
  you're on the ice you take the draw.
- **Penalty kills**: shorthanded teams clear the puck down the ice and only attack on a clean break.
- **Hot starts**: now and then a CPU goalie is simply on that night and stops more.
- **One-timers**: CPU skaters fire a pass straight away when they catch it in a good spot.
- **Stop on a dime** is a hard slow-down; only elite skaters come to a full stop.
- **Practice**: GOALIE (as before), SKATING (timed gates and cones), SHOOTING (from centre ice at a goalie; rebounds
  count; a goal or a cover resets you), AIM (four corner targets, low and high). Skater drills use a 50, 70 or 99 OVR
  skater; best times / scores are kept while the game is running.
- Goalies reset fully at every faceoff.
- **CPU goalies** get set when the puck is in their end, shuffle side to side, and go for every shot: glove
  or blocker flashes, butterfly (knees together, pads flat out, like yours), kick saves, body saves, a sprawling dive when it's past them, poke checks on
  a man cutting in alone, and covering the puck.
- **Faceoff transition**: after every goal and every whistle (saves, icing, penalties, period breaks) a
  FACEOFF transition covers the reset, then a short beat before the draw. The referee is always set at the dot.
- A referee drops the puck, follows the play along the boards and raises his arm on penalties.
- Soft mirrored reflections under the skaters and the referee, carved skate lines, soft pools of light from the arena lights, sponsor ads along the end and side boards.

## Settings
- **Goalie assist**: your goalie squares up to the puck when the left stick is centred.
- **Auto aim (shots)**: ON keeps stick shots in the attacking zone between the posts. OFF sends them exactly
  where the left stick points.

## Positions
Be a Pro asks for a position after you name your player. Both play the same top-down 3v3 game
(three 2-minute periods, overtime, shootout) with the same league, contracts, Office and upgrades.
- **Forward**: you center every line. Ratings: speed, edge work, shooting, passing, stickhandling,
  deking, faceoffs, checking, stamina.
- **Goalie**: you are in the net for your team (drafted into one of its two goalie spots). When
  the other team crosses centre ice the camera cuts to a goalie cam behind your net and you and the
  net turn see-through so you can read the shot. Ratings: reflexes (how fast pads drop and hands
  get out), strafing (side to side, auto-lock speed), stamina, pressure (less stamina lost per shot),
  recovery (pad to pad, back up), glove, leg pads, chest, blocker (fewer pucks slipping past, better
  rebounds). Every shot that hits you costs stamina and you only get it back once the puck leaves your end. What you see is your hitbox: the glove, blocker, pads and body drawn on
  screen are exactly what stops the puck.

### Forward controls
| | Vita | Phone (touch) |
|---|---|---|
| Skate | left stick | drag left thumb |
| Shots | RIGHT STICK: quick flick up = wrist shot (no wind-up); pull back, then push up = slap shot (ease back to centre = fake). LEFT STICK aims. Height comes from the shooter's ratings | right-thumb drag, same motions |
| Checks | no puck - RIGHT STICK: quick flick up = bump; pull back (you can keep skating), then push up = big hit | right-thumb drag |
| Deke | SQUARE: tap = pull it wide, hold = toe drag (holds 1s after release) | DEKE button |
| Saucer pass | TRIANGLE | SAUCER button |
| Stop on a dime | flick the left stick against the way you're skating | - |
| Block shots (no puck) | L | BLOCK button |
| Spin deke (with the puck) | L | SPIN button |
| Pass (with puck) | X (aims toward your left-stick direction) | tap right side |
| Call for the puck | X while a teammate has it | tap right side |
| Poke check | X next to the puck carrier | tap right side |
| Pause | START | pause button |

### Goalie controls
| | Vita | Phone (touch) |
|---|---|---|
| Slide left / right | left stick | drag left thumb |
| Glove out (top / middle, glove side) | hold L | hold GLOVE button |
| Blocker out (top / middle, blocker side) | hold R | hold BLOCKER button |
| Drop the left / right pad (REFLEXES set how fast) | right stick left / right | drag right thumb left / right |
| Butterfly | right stick down | drag right thumb down |
| Get back up | let go of the right stick (RECOVERY sets the speed) | let go |
| Goalie cam / rink view | D-pad UP (any time) | CAM button |
| Puck in the glove: pass | X (left stick picks the teammate) | PASS button |
| Puck in the glove: cover | O or SQUARE (or wait 3 seconds: faceoff) | COVER button |
| Pause | START | pause button |

GOALIE ASSIST (Settings, on by default) squares you up to the puck when the left stick is centred
on Casual and Standard.

### Menus
- D-pad or left stick moves, X selects, O goes back.
- L / R switch tabs on Upgrades and the Gear Shop.
- SQUARE deletes the highlighted save file (asks first).
- Ultimate Franchise roster: L / R flip pages, SQUARE quick-sells the highlighted card (asks first).

### Other buttons
- **Hold SELECT**: performance readout (FPS and script time per frame).
- **SELECT + START**: quit the app.

Stick dead zone: `STICK_DEAD` at the top of `vita/js/vita_shim.js`.

## Performance
The shim caches layers that don't change from frame to frame (rink, net, skaters waiting for the
puck, glove/blocker shapes, scoreboard, stamina bar) and replays them instead of rebuilding them.
Game code marks those layers with `cached(key, fn)`. On the web it just calls `fn()`.

## Memory
The game runs QuickJS's garbage collector itself at whistles and in menus (`__gc()` in `main.c`), so
collection pauses don't land in the middle of play.

## Saves and logs
Saves live in `ux0:data/GoalieSim/goalie4.json` (careers) and `chl_ut.json` (Ultimate Franchise), the same data
the browser keeps in localStorage.
If the game ever hits a script error it shows the message on screen and writes it to
`ux0:data/GoalieSim/log.txt`. Send that text back and it can be fixed quickly.

## Making changes
- **Gameplay, UI, balance**: edit `web/goalie.html` (or drop in a new version), then rebuild.
- **App name, title ID, version**: top of `vita/CMakeLists.txt`.
- **Icon / LiveArea art**: replace the PNGs in `vita/sce_sys/`. Keep the sizes (128×128,
  840×500, 280×158) and save them as 8-bit indexed PNGs. `tools/make_livearea.py` regenerates the defaults.
- **New characters in text** (accents, symbols): add them to `CHARS` in `tools/make_font.py` and run it.
- **Preview without a Vita**: `node tools/preview_vita.js && python3 tools/render_frames.py`
  runs the Vita JavaScript layer on your computer and saves screenshots to `preview_out/`.

## Notes
- Built for the 960×544 screen. The game lays itself out for that size automatically.
- CPU is set to 444 MHz while running.
- Text uses a bundled DejaVu Sans Bold atlas (license in `tools/DejaVu-LICENSE.txt`). Font
  weights from the web version all render in this one weight.

## Flicker and speed pass
- Board flicker fixed: the yellow kick plate sat exactly on the boards (two surfaces fighting for the same pixels); it now sits slightly off them. The depth range was also tightened (near 4 ft, far 500 ft) so distant surfaces stay stable.
- Faster on the Vita: all 3D maths now in single precision (the Vita's CPU is much slower with doubles), built with -O3, NEON and Cortex-A9 tuning, and the shot-lane check only samples near the goalie.
- Pause screen: SHOW FPS toggle. Shows frames per second plus how long the game logic, the drawing, and the GPU/vsync wait take each frame.
- SELECT still swaps between the 3D and the classic 2D view (intentional).

## 20 FPS cap fix
- The Vita build was locked to 20 FPS no matter how fast a frame was: the game waited two screen refreshes and then the buffer swap waited for a third. Pacing now waits one refresh before the vsynced swap, so frames that finish in time run at 30 (or better).
- Goalies at the opening faceoff: their bodies now follow them to the crease (the body was cached on the game clock, which stands still before the puck drops, so only the shadow moved).

## Skating stride and Type B sprint
- New skating stride, matched to broadcast skating: chest well over the knees (more lean the faster he goes), hips low and back, head up. Each leg pushes out to the side and back until it's nearly straight, the toe turns out, then the foot comes back in under him. Knees are placed by two-bone IK. The stride is slower and longer (about two strides a second at full speed) instead of a fast forward kick.
- Shot type B: hold X to sprint at all times (with or without the puck). Tap X = pass / call for it / poke. R is only the shot. Hold time is measured in real time, so it feels the same at any frame rate.

## Model pass (PS2-era players)
- Skaters and goalies rebuilt from smooth lofted surfaces instead of boxes and balls. Skaters: hockey pants, socks with stripe bands over shin pads, skates with holder and steel, jersey with hem band, sleeve bands, collar, chest crest, the player's number on the back, cuffed gloves, helmet with ear pieces, brow and a clear visor. Goalies: flat-faced leg pads with knee rolls, boot break, outer roll and thigh rise, wide chest-protector jersey with crest, open trapper with binding and pocket, blocker with border and stripes, painted mask with cage and throat guard, taped stick.
- Goalie ready stance matched to the reference: feet wide, knees in (pads in a V), glove out and open, blocker out with the stick across the five-hole. Same body is used for saves, so what you see still stops the puck. Scoring re-checked over 80 simulated games (about 4.8 goals per game, same as the old stance in the same test).
- Lighting: key light, camera fill, bounce light off the ice, rim light on silhouettes, gloss per material (helmets and masks shine, cloth does not), darkened creases and hems. All in vertex colours: no textures.
- Soft shadows under players (fade out at the edge).
- Goal camera: on a goal the camera comes down and in on the scorer, then eases back for the faceoff.
- Speed: every vertex is lit once instead of once per triangle corner, players outside the picture are skipped, and limbs no longer allocate memory each frame. In the PC test build the players and goalies together cost about 20% less time than before, with more detail.

## Texture pass (toward a broadcast look)
- The 3D view is now textured. Two 1024x1024 texture sheets are drawn by code (`tools/make_textures.py`, no outside images or real brands) and built into the app: one for people, one for the arena. Every vertex carries a texture coordinate; plain shapes point at a white patch, so everything still draws in a few batches.
- Players: realistic (slimmer) proportions, cloth folds and weave on jerseys, pants and socks, real digits for the number, the player's last name across the shoulders, a team crest, a face, helmet vents. Goalies: stitched pads with straps, a trapper and blocker with their own art, a cage, name and number on the back. The referee wears stripes.
- Arena: a packed crowd in a lower and an upper bowl that run unbroken round the corners and right up to the benches, a lit ribbon board, sponsor boards (invented names), ice scratches, on-ice logos and a centre-ice logo.
- The people's sheet is kept at three sizes and the one that suits the camera is used (stops distant players shimmering).
- Pause screen: TEXTURES ON/OFF. OFF gives the plain shaded look, as a fallback if a Vita shows textures wrongly.
- Cost in the PC test build: the textured arena draws about 3,500 fewer triangles per frame than the old crowd of individual fans, and total draw time went down.

## Heads, helmets and cast shadows
- One human head for every skater, goalie and official: a sculpted head (jaw, cheeks, brow, cranium, nose, ears) with a single face texture wrapped right round it (eyes, brows, nose, mouth, stubble, ears, short hair), on a human-sized neck. Same head size for everyone. Darker skin tones tint the same texture.
- Skater helmet: sits on the skull down to the brows, ear guards with ear openings, brim, vents, chin strap and cup, clear visor from the brim to the nose. Officials wear it without the visor.
- Goalie mask: one shell from over the crown to below the chin, open at the face behind a bowed wire cage, team colour over the top and on the chin, painted stripes and vent holes.
- Cast shadows: every body part throws a soft-edged shadow on the ice. They are drawn with a "keep the darker pixel" blend (plat_draw3d mode 3, glBlendEquation(GL_MIN) on the Vita) so overlapping shadows never add up; if a machine lacks that blend they fall back to ordinary see-through shadows.
- The goalie's head hit area is unchanged for now (still the old, larger head), so scoring is unchanged: 4.83 goals per game over 80 simulated games. It will be matched to the new head when the bodies are redone.

## Goalie body: real proportions
- The goalie's body is now sized to the human head (it was about a third larger than life): overall scale 1.75 -> 1.3, shoulders about two and a half mask-widths across, a chest that tapers to the waist, slimmer arms, eleven-inch pads, glove and blocker at real size. Crest, number and name re-seated on the new chest and back.
- What stops the puck follows the new shapes (body, arms, pads and the mask-sized head).
- A real-sized goalie covers a real goalie's share of the net, so two things changed to keep the game balanced: on a shot going wider than he can reach he now pushes across toward it (a butterfly slide when it is quick), and he misreads shots half as often (ratings, perks and hot/cold form still scale his misses the same way). Scoring: 4.85 goals per game over 160 simulated games.
- Note: the game stretches heights by 1.7 (puck flight and the net), so the net is taller than life next to a real-sized goalie.

## Goalie size: larger, same proportions
- The goalie (head included) is scaled up about a third from the previous build (scale 1.3 -> 1.72), keeping the human proportions: in his stance his mask is at the crossbar and he fills the net like a real goalie does.
- Bigger leg pads: wider, with a taller thigh rise and a longer boot. What stops the puck matches.
- Balance: the misread halving and the hard lateral push added for the small goalie are gone; agile goalies keep a slight push toward wide shots. Scoring: 4.86 goals per game over 200 simulated games.

## Goalie head and shoulders
- Head and mask about 18% larger, with a fuller mask shell; shoulders narrower and sloping, slimmer upper arms. The mask is now about a third of the shoulder width, as on a real goalie, and sits down on the collar. What stops the puck matches. Scoring: 5.03 goals per game over 160 simulated games.
- Shoulders and torso widened slightly again (about 6%): a goalie's chest protector is bulkier than a skater's pads. What stops the puck matches. Scoring: 4.91 goals per game over 160 simulated games.

## Smaller net and goalie-rating balance
- The net is 12% smaller (width, height and depth, in both the 3D and 2D views): next to the goalie the crossbar now meets his chest with his whole mask above it, as in real photos.
- Save tuning by goalie rating (both goalies at that rating, simulated games): a 90 goalie 2.35 goals per game total, a 78 goalie 3.04, a 60 goalie 6.79; quick-play's mixed goalies 4.28. Below 72 a goalie's misses climb quickly.
- Nothing is guaranteed: a team is shut out in 15-35% of games depending on the goalie (8% even against a 60 goalie), and a 60 goalie gives up 6+ to one team about 17% of the time.
- A goal rattles a goalie more than before (confidence drops further and can sink lower), so a team that keeps coming can chase even a good goalie; a cold night hurts a little more too.
- Test build: CHL_GOVR=N puts every goalie at rating N; `games` now prints the spread of game totals and how often a team is shut out or scores 6+.

## Crease and the goalie's depth
- The goal crease now ends at the posts: straight out from each post for 4.5 ft, then a flat arc 6 ft out (the NHL shape, net-wide). Same in the 3D and 2D views.
- The goalie's depth by puck distance: in the middle of his crease (3 ft out) with the play up the ice; moving up as the play comes over the blue line; holding the top of his crease (5.7 ft) from the blue line to the slot; then skating backward with a shooter inside 28 ft, to about 1.5 ft out at the doorstep; deeper still from sharp angles, then sealing the post from the goal line. Measured in simulated games: about 5 ft out with the puck 30-60 ft away, 2.5 ft at 10-20 ft, under 2 ft in tight.
- Scoring with the new depth (160 games each): 90 goalie 2.16, 78 goalie 3.05, 60 goalie 6.87, quick-play mix 4.42.
- Test build: CHL_DEPTHLOG prints puck distance, target depth and actual depth; script tokens `waitdistN` and `waitgtop`, and CHL_CAMG aims a camera at a goalie.

## Goalie, net and crease sized to the skaters
- The goalie is now just a little bigger than a skater (a 6'2"+ player in his gear): body scale 1.72 -> 1.38, head and mask with him. He was about a third bigger than the skaters.
- The net and crease are sized with him, so the goalie still fills the net the way he does in real photos: the net is 8.2 ft wide and 5.3 tall on screen (was 10.2 x 6.6), 2.6 deep; the crease ends at the posts, 3.6 ft straight then a flat arc 4.8 ft out. The 2D view matches.
- His top-of-crease depth follows the crease (about 4.7 ft out), backing in to about a foot out at the doorstep.
- Scoring (200 simulated games each): 90 goalie 2.00 goals per game, 78 goalie 2.81, 60 goalie 5.89, quick-play mix 4.01.

## Goalie squares up to the shooter
- The goalie turns square to the puck (up to 60 degrees off straight out; back along the goal line when sealing a post) and sets up on the shooter's side of the crease, out to just inside the post. His whole body turns, so what stops the puck turns with him, and which side a shot is on (glove or blocker, and where his glove reaches) is measured across his turned body.
- He follows the puck a beat behind it: about .05 s for a quick goalie (high Shot Read and agility) up to about .19 s for a slow one, and he turns at a pace set by his agility. So a quick pass across the crease leaves a slow goalie turning and pushing late. In simulated games, goals off a pass in the last second rose about 50% against a 60-rated goalie.
- Rebalanced: the weak-goalie misread penalty is gone (a weak goalie now pays through his slow eyes and feet). Scoring (200 games each): 90 goalie 2.42 goals per game, 78 goalie 3.53, 60 goalie 6.63, quick-play mix 4.67.
- Test build: script tokens `waitsideL` / `waitsideR` (puck carried on one side of the away net); GOAL debug lines now show how long since the last pass.

## Be a Pro (skater careers) and Practice
- BE A PRO is back for forwards, with the legacy career rules ported to native code (new files: src/pro.h, pro.cpp, pro_draw.cpp, prac.cpp). Goalie careers are marked COMING SOON on the new-career screen.
- New career: name, jersey number, position, difficulty (Casual / Standard / Hardcore set the game difficulty). Then draft night: the 32 picks come in until your team takes you.
- The league: the 32 real teams and rosters, with random contracts on every save, a $70M cap (rises 2.5% a year), 9 skaters + 2 goalies per team.
- The season: 80 games on a calendar (October to April) with off days. On off days you can rest or train ($ for points toward 2-4 ratings). There are three weekly goals a week (XP + cash), and the hub shows headlines, the matchup, your last results and the next five games.
- Games: PLAY puts you on the ice with your real teammates against the opponent's real roster and goalies. CPU skaters are scaled to the league level. XP comes from goals (+30), assists (+10), shots on goal, hits, blocks, passes, faceoffs, pokes and wins.
- Your ratings also grow as you play: shooting builds shot power and accuracy, skating builds speed and edges, hitting builds checking, getting hit builds poise. Quitting a game simulates the rest of it (your part counts at half XP).
- SIM GAME / SIM 10 / SIM SERIES use the legacy sim formulas, including your scoring share and rating growth.
- Upgrades: buy rating points with XP (+1 / +5) and buy, upgrade (bronze / silver / gold) and equip the 9 skater perks. Perk slots open at 78 and 89 OVR, and equipped perks work in games.
- Gear shop: stick curve, stick length, helmet (injury risk) and skates. Each piece has rating trade-offs that apply in Be a Pro games.
- Injuries for everyone: call-ups fill in, a rare career-ending injury happens, and your own injuries cost games and a point in two ratings (SIM UNTIL HEALTHY).
- League activity: AI trades that have to fit under the cap, stars rising and falling, and perks earned or lost over the summer.
- Office: contract card, performance and loyalty, contract negotiation (term, ask for more, the no-trade clause, walk away to free agency), extensions in your final year, requesting a no-trade clause (one ask a season), trade requests (pick up to 10 teams), and trade offers (with a no-trade clause you decide). The trade deadline is game 60, and the trade alert screen shows when you move.
- Playoffs: top 3 per division + 2 wild cards per conference, best-of-3 every round, with a full bracket screen.
- League screen: four divisions (with x / w playoff spots), top scorers, goalies (SV%), news, your team (roster, injuries, call-ups, payroll) and the playoffs.
- Off-season: aging and development, retirements, contracts expiring (raises, sign-and-trades, free agents), the draft (top picks develop fast), free agency, and trades. Your contract can expire (sign before your next game, or walk away) or you can be moved.
- Retirement at 40 (or a broken back): the career summary (seasons, games, goals, assists, titles) and a Hall of Fame count.
- Saves start fresh: chl_pro.json (index + Hall of Fame) and chl_pro1-3.json (one per career). The legacy goalie4.json careers are left untouched. CONTINUE on the main menu picks up your last Be a Pro career.
- PRACTICE (skaters): skating gates (best time), shooting on a goalie (goals / shots) and aim training (all four corners in the fewest shots), each with a 50, 70 or 99 OVR skater. Best scores are saved in chl_prac.json.
- Speed: a sim day takes about 3 ms on a PC (roughly 30-50 ms on the Vita), and the off-season about 45 ms (well under a second on the Vita).
- Live CPU-played career games averaged 4.1-4.9 total goals per game.
- Test build: `chl_host pro SEASONS [LIVE_EVERY] [SEED]` simulates a career. It checks every roster (9 + 2), does a save/load round trip each season and times the off-season. `chl_host proshots DIR` renders every career and practice screen, and `chl_host proflow` walks the menus by button. A 20-season career ran to retirement, and the memory-error and 32-bit checks are clean.

## NHL-like career scoring, the career bench, line changes, in-game settings, faceoff ring, performance
- Simulated scoring follows your overall, like an NHL career. A season on an average team works out to about:

  | Overall | Goals per season |
  |---|---|
  | 70 | 18 |
  | 80 | 30 |
  | 90 | 46 |
  | 99 | 60 |

  Assists run about 1.25 per goal. Each season has its own form, so a hot year runs about 25% over (an elite 99 can approach 90 in a career year), and a better team helps a little. Quitting a game uses the same rates. Across the league, every goal now gets a primary and usually a secondary assist.
- Be a Pro lines: you center the top line with your two best wingers, and lines 2 and 3 take their shifts while you're on the bench. The bench view shows the line on the ice and your stamina refilling, and TRIANGLE sims to your next shift. That stretch of time is played out by the numbers (lines, goalies), you return fresh, and play restarts with a faceoff.
- Shift lengths (game time): the top line about 38 s, the second 28 s, the third 20 s. The other team now changes on the fly when a shift runs long (not with the puck deep in their own end). At a whistle you come off if you're spent.
- D-PAD RIGHT when you're tired: a flashing reminder sits above the stamina bar, and the CPU skates you to the bench circle (passing the puck off first if you have it). The fresh line steps on and you get control back: in quick play you take the breather, in Ultimate Franchise you take over the new center, and in Be a Pro you go to the bench. Press RIGHT again to stay on. While you head to the bench (or skate there tired) the camera eases toward the bench and lifts a little, then eases back.
- Pause menu SETTINGS tab: frame rate (30 FPS cap or unlocked up to 60), show FPS, 3D / classic 2D view, camera low / high, textures, shot assist (auto aim) and shot controls (type A / B), all saved. SELECT no longer switches the view in a game.
- Faceoff: the timing rings lie on the ice at the size of the centre-ice logo (round in perspective, like the logo) at whichever dot the draw is on, painted under the players. They show a red face, a blue ring to hit and a green ring closing in from the edge.
- Performance (frame CPU work down about 45% in the 3D view):
  - The rink, crowd, nets, boards, ads and glass are built once and sent to the GPU from their caches. There is no per-frame copy or CPU clipping, and on the Vita their GPU arrays are converted once.
  - Players away from the play are rebuilt every third frame and re-sent moved to their new spot in between. You, the puck carrier, players near the puck or the camera, and anyone deking, spinning or stunned are rebuilt every frame.
  - Goalies are rebuilt every other frame except during saves. The bench crowd is rebuilt 12 times a second.
  - Heads use fewer segments at broadcast distance, and reflections are colored with integer math.
- Render caches are tied to a per-game serial number, so a new game never reuses the last game's meshes.
- Test build: `chl_host benchrun` (D-pad RIGHT in quick play and Be a Pro), `probench` (line rotation, bench time and the shift sim; SIMSHIFT=1) and `gshots DIR` (faceoff, tired, run to the bench, settings tab, career bench).

## Build fix: "segment 1 overlaps"
- vita-elf-create appends its module tables (a few KB) right after the code segment, and VitaSDK starts the data segment at the next 64 KB boundary. When the code ends just short of a boundary the conversion fails ("Cannot allocate N bytes for SCE data at end of segment 0; segment 1 overlaps"). It comes and goes as the code grows.
- The Vita build now compiles the game once (an object library) and links it twice:
  - The probe link measures the room after the code with arm-vita-eabi-readelf (tools/sce_pad.cmake).
  - If there is less than 12 KB, the real link adds a read-only pad (src/sce_pad.cpp) that pushes the end of the code just past the boundary, which leaves about 60 KB of room.
- With enough room, the pad is 4 bytes. The build log shows the measurement ("SCE room after the code: ...").

## Freeze fix (after ~18 minutes)
- Frame pacing waited until the vblank counter was n past the last swap. If the counter wraps (at 16 bits that is 65,536 vblanks, about 18 minutes at 60 Hz), the difference went hugely negative and the wait would never end: a hard freeze about two matches in, in a game or in the menus. The difference is now taken mod 65,536, and the wait is bounded (never more than n vblanks; a long frame or a reset means no wait).
- Hardening:
  - The GPU copies of the static geometry are keyed on their cache (not the data address), and any not drawn for ~10 s are freed.
  - Replayed player meshes for skaters who left the ice are freed every second.

## Be a Pro: AHL career (Nov 2026)

- **Real rosters, 2026-27.** All 32 NHL rosters are updated to the 2026-27 season. Gavin McKenna is on Toronto and Ivar Stenberg is on San Jose. Offseason moves are in too, for example Hellebuyck to New Jersey, Quinn Hughes to Minnesota, Marner to Vegas and Marchenko to Toronto.
- **The AHL.** Every club has its real AHL affiliate (Providence, Rochester, Grand Rapids and so on, 32 teams) with real players from the 2026-27 rosters. Ages and overall ratings are estimates; AHL overalls run about 60-71. The AHL uses its own divisions: Atlantic, North, Central and Pacific.
- **Your career starts at 18.** The NHL club that drafts you sends you to its farm team. You still retire at 40.
- **Proving yourself.** The front office compares you with the weakest regular on the NHL club. It weighs three things: your overall, your production against what that overall should give, and your age. Young kids get a look, and long-time pros get a chance in their late 20s.
  - The hub shows CALL-UP (your rating / the bar) and a front-office note.
  - Good play gets you called up at 19-20. Average play takes until about 23-25. Poor play can keep you down for close to a decade.
- **Moves.**
  - Weekly reviews in the season can call you up. At training camp you either make the team or start in the AHL.
  - Young players (25 and under) can be sent down when someone on the farm is clearly better.
  - If the club gives up on you (age 21+, far below the bar), it can trade your rights to another AHL club. That club's NHL team becomes your organization.
  - Trade requests made from the AHL send you to the chosen club's farm team.
  - In free agency, if you are below a club's bar you sign with its farm team.
- **Injuries.**
  - An NHL injury calls up the farm team's best healthy player. That can be you, if you are close to the bar. Play well and you stay when the regular returns; otherwise you go back down.
  - An AHL injury brings up a randomly generated ECHL call-up.
- **A full AHL season.** Both leagues play every game day over 80 games, with separate standings, scoring and goalie leaders, and news.
  - The Calder Cup playoffs run alongside the Stanley Cup playoffs. Whichever league you are not in is simulated when your playoffs start.
  - The LEAGUE screen has NHL / AHL buttons for standings, leaders and both brackets.
- **Organizations.** Draft picks start on the farm, and young NHL cuts go down instead of to free agency. Teams promote AHL players who pass an NHL regular.
- **Stats.** Career NHL and AHL totals are kept separately. The retired screen shows Calder Cups and your NHL debut age. AHL games pay half (two-way deal).
- **Old saves** load fine: the AHL is added around your career and you stay with your NHL club.
- Tests: `chl_host pro N [LIVE_EVERY] [SEED]` prints league, readiness, bar and every call-up or send-down. `chl_host proload SLOT N` loads a save and sims on.

## Ultimate Franchise: AHL cards and Training Camp (Nov 2026)

- **AHL cards.** All 32 AHL rosters (2026-27) are in the card pool. They have the same 7 rarity tiers, upgrades and perks as NHL cards. Cards show the club abbreviation with an AHL tag.
- **New files** start with 11 random AHL depth players, all WORN, about 56-60 OVR (team OVR ~59).
- **Pack odds.** The percentages below are the chance that a card is an NHL player. The rest are AHL players, and AHL stars (67+) show up in about 8-9% of cards in the cheap packs.

  | Pack | NHL players | NHL stars (85+) |
  |------|-------------|-----------------|
  | Entry | ~1% | Almost never |
  | Standard | ~5% | At most one per pack, about 1 pack in 200 |
  | Premium | ~30% | |
  | Elite | ~65% | |

  The shop shows the NHL odds under each pack.
- **CUP pack.** Winning Road to the Cup now pays 3 CUP packs. Each has 4 cards (UNCOMMON+ guaranteed), one NHL player guaranteed, and about 65% NHL overall. CUP packs are never sold in the shop.
- **Training Camp** (hub menu, or a card's menu > TRAINING CAMP):
  - Send one card at a time for 3 games. It can't dress while it's there; the lineup refills itself.
  - Pick a stat group. Skaters: Skating, Shooting, Playmaking, Two-Way. Goalies: Reflexes, Positioning, Endurance.
  - When camp ends, every stat in the group gains +4 (WORN) up to +16 (SECRET), depending on the card's rarity.
  - Each player can train once per rarity. Gains belong to the player, so they carry through upgrades.
  - You need a spare player at the same position to send someone to camp.
- **Old saves** keep working. Cards of players who changed teams are moved to their new club.
- Test: `chl_host utsim [DIR]` prints a new file's OVR, pack odds over thousands of packs, a full camp run, and optional screenshots.

## Pack opening and foil packs (Nov 2026)

- **Opening animation**, in order:
  1. The pack shakes, glowing in the colour of the best card inside.
  2. The top strip tears off along a jagged line and spins away.
  3. Light pours out of the opening. The beams are coloured and sized by the best rarity in the pack: a few dim rays for WORN, up to a wide fan with sparkles for LEGENDARY. SECRET beams cycle rainbow.
  4. The cards peek out, a flash goes off (tinted for EPIC and up), and the cards burst out spinning along arcs into their slots.
  5. The cards flip one by one, as before.
  - X / tap still reveals everything at once.
- **Foil packs.** Each tier gets fancier:

  | Pack | Foil |
  |------|------|
  | Entry | Brushed metal |
  | Standard | Plus silver diagonal foil |
  | Premium | Plus a diamond lattice |
  | Elite and Cup | Plus prismatic rainbow bands and sparkles |
  | Legends | Plus a gold sunburst, extra sparkles and gold edges |

  Every pack except Entry gets a moving shine; on Elite and up it is rainbow.
- The pack art is drawn in two parts (body and tear-off strip) so the rip lines up. The art is cached; only the shine and the light beams are drawn each frame.
- Test: `chl_host utopen DIR` renders frames of the animation for several packs and rarities, plus the shop and inventory.

## 3D card viewer (Nov 2026)

- **Opening it:**
  - X (or a tap) on a card in MY ROSTER opens it big in the 3D viewer.
  - After a pack opening, select a revealed card and press X, or tap it.
  - TRIANGLE in the viewer (or the OPTIONS button) opens the old card menu: add to lineup, upgrade, training camp, sell.
- **Controls:**
  - Right stick: tilt the card in 3D (perspective, with a visible card edge).
  - Hold the right stick hard left or right: flip to the stats on the back, and back again.
  - L / R: flip.
  - O, or a tap off the card: close.
  - Touch: drag on the card to tilt it; tap or swipe to flip.
- **Foil effects** react to the tilt and get more elaborate by rarity:

  | Rarity | Foil |
  |--------|------|
  | All | Moving glare |
  | Rare | Holographic rainbow bands |
  | Epic | Plus sparkles that glint as the angle changes |
  | Legendary | Plus gold light rays |
  | Secret | Full prism: more bands, rainbow rays, lots of sparkles |

  The back has a subtle sheen.
- **How it works:** the canvas has a projective warp mode (`ctx.setWarp`). Triangles map through it exactly, and cached blocks (the card faces) replay through it, so the card art isn't redrawn. Text becomes warped textured quads (`plat_glyph_quads`, on all three platforms).
- Test: `chl_host utview DIR` renders the viewer at several tilts, rarities and both sides.

## Be a Pro: the apartment hub
- **The place:** Be a Pro's hub is now a first-person apartment (`apt.cpp`), about 34 x 26 ft with 9 ft ceilings.
  - Living room with an open kitchen, a hall, a bedroom and an office.
  - It starts rundown: worn carpet, holes in the drywall, water-stained ceiling, bare bulbs, pizza boxes, trash bags, a mattress on the floor.
  - Lighting is baked into the vertex colours. The whole place (~5,000 triangles) is one static GPU batch, rebuilt only when something changes.
- **Controls:**
  - Left stick walks, right stick looks. D-pad up/down walk, and D-pad right strafes.
  - Touch: left half of the screen is a stick, drag the right half to look, tap the phone in the corner to open it.
  - X uses what the crosshair is on. SELECT opens and closes the phone.
- **Build mode:** D-pad LEFT turns it on and off. Upgrade prompts only show in build mode.
  - Look at the couch, the TV, the TV stand or the floor and press X. The phone opens the home store for that item.
  - Each item has its original junk plus 3 to buy:

    | Item | Options |
    |---|---|
    | Flooring | vinyl $600, oak $2,000, marble $6,000 |
    | Couch | thrift sofa $250, leather sectional $1,400, designer modular $5,000 |
    | TV | 40" $300, 65" $1,100, 85" OLED $4,000 |
    | Entertainment center | particle board $150, oak console $800, floating walnut $3,000 |

  - Owned items can be swapped back in for free.
- **One apartment per save file:** what's in it is saved inside that career's save, so file 1 and file 2 have their own places. A new career starts in the junk apartment.
  - The trophy shelf shows that career's titles: a miniature Stanley Cup or Calder Cup for each one.
- **Loading:** the apartment is only in memory while you're home.
  - Coming home (continuing a file, after draft night, after a game) shows a short "HEADING HOME" loading screen while it's built.
  - Starting a game or leaving Be a Pro frees all of it, including the GPU copy (`aptUnload`, `plat_draw3d_free`), so it costs nothing in game.
  - Buying furniture rebuilds it in place, with no loading screen.
- **Hallway doors:** the bedroom and office doors are solid. Look at one (within about 6 ft) and press X to open it.
  - The door swings into the room, then closes on its own after about 4.5 seconds, but only once you're out of its way. X also closes it early.
  - A shut door blocks you, and blocks the crosshair from things on the other side.
- **Junk:** the moving boxes in the living room, the trash bags by the kitchen and the boxes in the office can be thrown out. Look at one, press X and confirm. You don't need build mode, it's free, and it's saved with the career.
- **Interaction range:** the front door prompt only shows within about 4.5 ft. Prompts never show through walls.
- **The front door:** this is where games start. O backs out of the door panel to the apartment. Play, sim, sim 10 or series, rest or train on off days, sign an expired contract, next season, main menu.
- **The phone (SELECT):** it slides up bottom right. Move between apps with the left stick or D-pad, or tap them. Apps open sideways on a big phone screen. BACK or O returns to the phone's home screen, and SELECT puts the phone away.
  - **Schedule:** the season schedule.
  - **My Health:** injury status, risk per game and per season, and the breakdown by age, contact (hits a game over your last 10 games) and gear. The game now uses this for your injury rolls.
  - **Upgrades:** ratings and perks.
  - **Training:** has an iOS-style update ring that's only full and lit on off days.
  - **GM Connect:** the office, with contract talks, no-trade clause, trade requests, offers and trade alerts.
  - **Gear Shop.**
  - **Performance:** the league screens, opening on My Team.
  - **Messages:** a placeholder for now.
- **Test file:** the first time Be a Pro opens, file 3 is created as "TEST" with $100,000 (only if file 3 is empty). A flag in `chl_home.json` records that it was made, so deleting it leaves an ordinary empty slot. Its apartment goes with it.
- Test: `chl_host apt DIR` (with `CHL_GPU3D=1` for the GPU path).

## Music and sound effect folders
- `assets/music/` and `assets/sfx/` sit at the top of the project. Each folder's README says which formats and names to use.
- Every file in them, including files in subfolders, is packed into the native VPK as `music/...` and `sfx/...` (read in the game as `app0:music/...`). The READMEs themselves are not packed.
- The build picks up new files automatically, so no list needs editing.
- **Soundtrack:** 10 songs in `assets/music/soundtrack/`, listed in `tracks.txt` (see `assets/music/README.md`).
  - The songs play shuffled through every menu and the apartment, fading out when a game starts and back in afterwards.
  - Each new song brings up a now-playing card in the bottom left: an animated equaliser, the title and artist, and the time. It shows for about 5 seconds, then lowers out of the screen.
  - Settings > SOUND & MUSIC has separate SFX and MUSIC switches.
- **How playback works:**
  - On the Vita, the songs are decoded by the system's own MP3 decoder (SceAudiodec, in `mus_vita.cpp`) on a separate decoder thread, through a 1.5-second ring buffer.
  - The mixer now outputs stereo at 48 kHz.
  - If the decoder can't start, the card shows the error code instead of the song.
  - Test on PC with `CHL_ASSETS=../assets chl_host music out.wav [shots dir]`, which uses ffmpeg in place of the Vita decoder.

## Be a Pro: the apartment, round 3
- **The phone (START):** 13 apps.
  - **Schedule** and **My Health**.
  - **Upgrades:** ratings and perks.
  - **Training:** the update ring is only full on off days.
  - **GM Connect.**
  - **Gear Shop.**
  - **Performance:** shots taken, goals, assists, completed passes, checks, PIM, average TOI, shots blocked and shot accuracy for the season.
  - **League:** standings, scorers, goalies, my team and playoffs.
  - **News:** shows a "!" badge when there's news you haven't read; new items are marked.
  - **Goals:** this week's goals pay XP and cash. The season's goals pay a contract-style bonus (about 55-70 games of pay each, +50% with performance bonuses in your deal).
  - **Messages.**
  - **Settings:** the normal settings screen, inside the phone.
  - **Exit Be a Pro.**
  - O in any app returns to the phone's home screen; START closes the phone.
- **Incoming calls:** trades, call-ups and send-downs, an expired contract, and offers from other teams make the phone ring.
  - ANSWER opens GM Connect on that screen.
  - DECLINE leaves it waiting in GM Connect.
- **Rooms:** floor, drywall and paint are bought per room (living room with the hall, kitchen, bedroom, office).
  - Walls show holes and cracks until the room's drywall is fixed; then the wall prompt becomes PAINT.
  - Build mode: look down to see the floor prompt, look at a wall to see the drywall/paint prompt.
- **The counter (build mode):** 8 small appliances; up to 4 sit on the counter at once.
  - Owned items can be put out and put away for free.
- **The office computer:** the Apartment Finder.
  - THE CORNER UNIT ($15,000) is 40 x 30 ft with a deeper living room (a recliner slot beside the couch) and a bigger kitchen (an island slot).
  - You can move back and forth between places you own.
- **Rating nudges:** everything in use adds a small amount to one or two ratings (more for the expensive tiers, capped at +3 per rating).
  - The bonuses show in green in each store.
  - They're added the same way gear bonuses are (`homePts` in `gearPts`).
- **Front door:** your team's jersey hangs on it, in your team's colours with a crest and the team's letters. It changes when you're traded.
- **Hallway doors:** the bedroom and office doors open and close as before.
- **Fixes:**
  - **Door flicker:** the casings no longer share faces with the walls.
  - **Odd blocks on the floor:** the rectangular stains and laundry are now irregular stains and soft clothes piles. The laundry, pizza boxes and dirty dishes can be thrown out.
  - **Kitchen chairs:** they have legs.
- **After a game:**
  - Final score, goals and shots by period, and your line.
  - Then your skill bars fill up with what the game earned.
  - Then you're home, sitting on the couch facing the TV. X stands you up.
- **Contracts:**
  - The office shows ENTRY-LEVEL until your first real deal.
  - **Contract talks:** salary, term, a no-trade clause, a signing bonus (cash up front for less salary) and performance bonuses (season goals pay 50% more for less salary).
  - A no-trade clause now only comes with a new contract; it can't be requested mid-deal.
- **Pre-game lineup:** shows real records, real season goals and the real goalie SV% / games played from the career (it was showing made-up numbers).

## Gameplay changes
- **The rebound sprawl:** when a blocker or pad save leaves a rebound in the slot with a shooter right there and no defender closer, the goalie throws himself flat toward it, hands out front.
  - He first takes a beat to see it; a slower reader takes longer.
  - If he lands on the puck, it's covered and goes to a faceoff.
  - If he misses, he lies out of position, net open, until he gets up (about 0.6-1 s, faster with good recovery).
- **Passes at the net:** a pass or loose puck sliding at the goal mouth is played like a shot (he drops and seals the ice).
  - Fixed: a puck that had just touched the goalie could pass through him for a fraction of a second on its way into the net.
  - Pass goals are down by more than half.
- **Hits:** a hard hit knocks the player over the way he was hit, with a twist, flat on the ice, then he gets back up.
  - The puck is only knocked a few feet that way, not fired across the ice.
- **Goals per game (1,000 CPU-played games):** 4.70 at 50 OVR and 5.01 at 70 OVR (before: 4.79 and 5.15).

## Cards, positions, the coach and the rules (round 4)

**Ultimate Franchise cards.** Every card shows the real 3D player model, textured, with different poses and backdrops: arena lights, boards and spray, team stripes, spotlights, crowd and burst. The foil now sits over card-stock grain. Worn cards are yellowed and stained, with creases, scratches, chipped corners, and scuffed lettering.

**Card viewer.**
- A solid strip across the top hides the screen behind, so no line runs through OPTIONS.
- The prompt reads "PRESS TRIANGLE OR TAP THE CARD TO OPEN OPTIONS". A tap on the card opens the options and a swipe flips it.
- The card's perks are listed next to it: name, tier, what the perk does and what it does at that tier.

**Positions (C / LW / RW).**
- Every forward has his real NHL / AHL position, listed in `POS_TBL` in `data.cpp`. Defensemen who play forward here go on their shooting side's wing; I picked those, along with the 2026 draft class and the legends.
- Cards show C / LW / RW next to the overall. Any card can play any slot.
- Natural centers get a better faceoff rating, so they win more draws. CPU lines put their centers in the middle and their wingers on their own wing.

**Be a Pro creation.**
- First and last name in two boxes.
- The keyboard is lowercase. SHIFT gives one capital and a double tap turns on CAPS LOCK.
- New position pick (center / left wing / right wing) and a LEFT / RIGHT shot pick.

**The coach.**
- His view of you runs from 0 to 100 and starts at 55. Goals, assists, hits, poke checks, time in the attacking zone, plus/minus and blocked shots raise it. Penalties, offsides, a minus and quiet nights lower it.
- His view, together with your overall, sets your line (1st, 2nd or 3rd), with a little hysteresis so you don't bounce between lines.
- Lower lines get shorter shifts and fewer simmed points.
- The post-game screen shows his view, the change from tonight, your line, your role, +/-, faceoffs, zone time, poke checks and what he said.

**Faceoffs in Be a Pro.**
- A center takes most of his line's draws. When a linemate is winning more, the linemate takes some.
- A winger takes the occasional draw on the power play or penalty kill.
- A winger who wins draws (faceoff 70+, or 55%+) gets asked to move to center: MOVE TO CENTER or STAY ON THE WING.
- A center whose draws fall under 40% (or whose coach loses patience) for a few games goes back to the wing, and a linemate gets his shot.

**Skating.** Skating and edges level about half a point a game now, so four games land around 52-53.

**Gear shop.** There are now six categories:
- Curve: new WRIST curve (+wrist power, −slap) and PLAYMAKER curve (+passing, +deking, worse shooting).
- Shaft (new): HOLLOWED (+accuracy, −power) and REINFORCED (+power, −touch).
- Helmet: FIBERGLASS and NO VISOR.
- Skates: PADDED and LIGHT.
- Chest (new): LIGHTWEIGHT, ARMORED and HYBRID FLEX.

**Perk descriptions.** The Be a Pro perk list now says what each perk does, at your tier or at Bronze. The UT card viewer spells out each card's perks.

**Rules: offsides, icing, penalties.** All three can be switched on or off. The toggles are in Settings from the main menu, in Be a Pro's Settings app and in Ultimate Franchise's new SETTINGS item, never in the pause menu.
- Offsides is new. If an attacker is over the blue line before the puck, play stops and the faceoff is at the neutral-zone dot outside that line. The puck carrier is fine. If the puck pops out and straight back in within 2.5 seconds, play goes on.
- CPU skaters hold up at the line and tag up, and they don't pass to a man who's offside.
- About 1.8 offsides are called per game. Goals per game: 4.64 at 50 OVR, 5.01 at 70 OVR.

## Round 5: the penthouse, bathrooms, the radio, your own music

**Your own music, without rebuilding the VPK.**
- Copy MP3s to `ux0:data/GoalieSimNative/music/` on the memory card (VitaShell over USB or FTP). Create the `music` folder if it isn't there.
- Name each file `Artist - Title.mp3` and the popup shows the artist and title. Without the " - ", the file name is the title.
- The songs join the soundtrack's shuffle on the next launch. The popup shows elapsed time only, since their length isn't listed anywhere.
- The packed soundtrack (`assets/music/soundtrack`, `tracks.txt`) still works the same way.

**The radio.** A boombox sits on a stand inside the front door. X on it plays the next song; if music is off in Settings, X turns it on.

**Bathrooms.** Every apartment now has a bathroom at the end of the hall, behind its own door:
- Starter: yellowed tile, a tub with a shower curtain, a cracked mirror and mould.
- Corner unit: clean tile.
- Penthouse: marble, a walk-in shower behind frosted glass with a rain head, and a backlit mirror.
- The towel is in your team's colour.

The bedroom and office doors moved closer to the living room to make room.

**The Penthouse ($60,000).** 58 x 32 ft. A navy-and-quartz chef's kitchen, plus two more front windows. The man cave sits beyond an archway in the office, with framed jerseys and your number hanging from the ceiling as a retired banner. The big island has a prep sink, five stools and pendant lights. New buys for the man cave:
- **The bar:** bar cart → oak bar and stools → backlit sports bar with glowing shelves, taps, a beer fridge and neon.
- **Game table:** dartboard → air hockey → tournament pool table.
- **Cave seating:** gaming setup → theater recliners and a big screen → stadium suite with two tiers, a 120" screen and a popcorn machine.

**The bed** can be upgraded in every apartment: metal frame → oak platform bed → king upholstered bed.

**Fixes.**
- The office chair now faces the desk.
- Phone app text is about 10% bigger.
- The FPS box is as wide as its text.
- In a match, players near the puck are still redrawn every frame. The rest are rebuilt every 4th frame (was 3rd), and goalies every 3rd (was 2nd), when not busy.
- The Ultimate Franchise card viewer no longer draws the whole roster (every card and its 3D portrait) behind itself every frame. That was the frame-rate drop that didn't happen on the pack screen.

## Round 6: one build, colours everywhere, new sounds, one-of-a-kind cards

**One build.**
- The cloud build (`.github/workflows/build-vpk.yml`) now makes one VPK, `CHL2026Native.vpk`: the native C++ game on the vitaGL 3D renderer. It installs as "CHL 2026" (title ID GOAL00002, the same app as before).
- Gone: the old JavaScript build (`web/`, `vita/js`, `vita/src`, `vita/CMakeLists.txt`, `vita/cmake`), the vita2d fallback (`cpp/src/platform_vita.cpp`) and `tools/preview_vita.js`.
- `vita/sce_sys` (the LiveArea art) and `vita/assets/font.png` stay, because the build uses them.
- If you upload files to the repo instead of replacing it, delete those folders on GitHub too.

**Colours for everything in the apartment.** Buying (or re-picking) anything in the home store opens a colour picker:
- a row of swatches with a big preview;
- ORIGINAL keeps it as it comes;
- then BUY or USE IT;
- re-colouring something you own is free.

What can be coloured:
- couch, recliner, bed, man-cave seating: fabric;
- entertainment centre, bar: wood;
- TV frame: metal;
- kitchen island: cabinet colours;
- game table: felt or frame;
- every floor you've upgraded: wood or stone tones;
- every wall you've painted: 12 paint colours;
- the counter appliances.

The bathroom and the man cave can be painted too: build mode, look at a wall. Your colours are saved with the career.

**Moving keeps everything.** Furniture, colours, paint, floors, repaired walls, the counter and the junk you threw out all carry over between apartments. A bigger place only adds new things to buy.

**Sounds.**
- The post is a short bright TING.
- The goal horn (your goals) is a truck air horn: two long BRRRRRRRP blasts.
- A wrist shot is a quick SHHHT across the ice.
- A slap shot is a sharp CLAP.

**Cards: every copy is its own.**
- Each card copy has its own serial number ("No. 0347").
- Each copy also gets its own texture over the art (halftone, hatching, ripples or crackle) and its own finish in the frame (glitter, etched lines, a sheen or a pinstripe). Its holo bands sit and slope differently, and its backdrop lights fall differently.
- Worn copies are each worn their own way: different stains, creases, scratches, pin holes, chipped corners, a torn notch, faded ink.
- Wear, grain, stripes and sparkles are now clipped to the card and no longer spill past the border.

## Round 7: goals, bonuses, light switches, cleaner walls

**Be a Pro money.**
- **Performance bonus** every game, simmed or played:
  - AHL: $10 a goal and $5 an assist.
  - NHL: $25 a goal and $10 an assist.
- **All weekly goals done:** +$100 in the AHL or +$250 in the NHL, plus 60 XP.
- **All season goals done:** about 100 games' pay, plus 250 XP.
- Both completion bonuses are paid once per week or season and saved with the career.

**After a game: a GOALS page.** It comes after SKILL PROGRESS. Both columns, the week's goals and the season's, fill up from where they stood before the game. A goal that finishes says DONE!. Each column shows what clearing every goal is worth, and the bottom line lists the performance bonus and any completion bonuses.

**Light switches.** Every room has a plate by its door:
- living room (by the front door, it also runs the hall);
- kitchen (backsplash);
- bedroom;
- office;
- bathroom;
- man cave.

X flips it. Lights start on: with them off, the bulbs go dark, the walls dim and the room loses its lamp light.

**Build mode.** The things you can buy prompt when you're close to them (about two steps), the way the doors do. Walls for paint and drywall work the same. The floor still prompts when you look down at it.

**Walls, done properly.**
- Walls and ceilings are now one flat colour per face. No more blotchy light falloff or seams between wall pieces.
- Every surface is multiplied by a fine, tiling grain texture, so paint, wood and fabric read as real materials.
- Holes in unrepaired walls are irregular: flaking paint, bare drywall paper, a dark ragged hole and a hairline crack wandering off it. Scuffs are soft smudges.

**Other fixes.**
- Marble veins no longer make dark slivers.
- Windows have a wider view behind them, so there's no black gap at the edges when you look at an angle.
- The grime bars across the glass are gone.
- The kitchen's front-wall hole moved off the window frame.
- The wall-mounted TV sits on the wall.

## Build fix (round 7b)

The repo's own workflow still runs `cmake -S vita -B build`, which used to be the JavaScript build. `vita/CMakeLists.txt` is now a small shim that builds the native 3D game from `cpp/` and copies `CHL2026Native.vpk` into `build/`, so that step's artifact upload finds it. `cpp/CMakeLists.txt` now uses `CMAKE_CURRENT_SOURCE_DIR` and `CMAKE_CURRENT_BINARY_DIR`, so it builds both on its own and as part of the shim.

## Round 8: menus with polish, and a 3D hero

**Main menu.**
- The big panel shows a real 3D player model on a lit stage:
  - **Be a Pro:** your player, in your current team's jersey and number;
  - **Ultimate Franchise:** the best card on your roster;
  - **otherwise:** the best player of the quick-play team you played last as;
  - with no save at all, a generic CHL player.
- He turns slowly and cycles through poses (stride, slapshot wind-up, burst, poke, glide; goalies through their stances). Sweeping spotlights, out-of-focus arena lights, his giant number behind him and his reflection on the ice complete the stage.
- The menu rows are glass cards: a coloured edge, a line under each label, a sheen across the focused one and an animated chevron.
- A "CHL WIRE" ticker scrolls your saves' headlines and tips.
- A slow light sweeps the background.

**Ultimate Franchise hub.**
- The menu uses the same cards, with a line under each row.
- The top three cards stand on a lit stage in your club's colours, with gold dust rising.

**Settings.**
- A new header with a shimmering accent rule.
- Each setting is a glass card with a coloured icon badge.
- On/off settings are pill switches with sliding knobs. Shot controls (TYPE A / B) and the camera (LOW / HIGH) are two-way segmented choices.
- The focused row lights up.

`ProSlotInfo` now also saves the team's colours, your number and shooting side, so the menu can dress your player. An older save picks these up the next time it's loaded.

## Round 9: minimalist menus
- **Background:** the stripes are gone. A deep navy gradient carries big soft lights (blue, teal, lime, indigo) that drift and breathe, light beams sway in from the top right, and particles rise and twinkle, with the odd out-of-focus bokeh.
- **Main menu:** just words. The selected mode is big and white, with a line about it; the rest sit back in grey, and sizes glide as you move. The 3D player stands free on the right in a glow of his colours, with a pool of light at his feet. A band across the bottom right shows what you'd continue, with a white CONTINUE button. The ticker is gone.
- **Ultimate Franchise hub:** the same text list, and a glow in your club's colours behind the top three cards.
- **Settings:** no boxes, just hairlines between rows. Teal pill switches, and white segmented choices.
- **Buttons everywhere:** flat rounded buttons with a thin outline, and round X / O button hints.
- **Main menu panel:** a soft, semi-transparent rounded square frames the player and the continue band; the whole square is the tap target, and its outline brightens and pulses when it has pad focus.
- **Skater placement:** the menu's skater now stands with his skates on the ice like the goalie (he used to be lifted so his stick blade touched the floor line).
- **Main menu panel:** the small name / team line at the top of the panel is gone; the banner under the player already says it.
- **Volume sliders:** SFX and MUSIC in Settings (and the phone's Settings app) are 0-100 sliders now. With a slider selected:
  - L / R: 10 a press;
  - D-pad or left stick left / right: 1 a press; hold it and after a moment it runs, speeding up the longer you hold;
  - X: mute, and X again goes back to where it was;
  - touch: tap or drag along the track.
  SFX plays a tick as you slide so you can hear the level. 0 shows OFF. The change is saved shortly after you stop. Old saves keep their on/off (on = 100). Turning the radio on in the apartment sets music to 60 if it was off.

## Version 0.6
- The main menu's top right shows just the version, v0.6 (the VPK's version is 00.60 too).
- Be a Pro's line: "Live the life, become an NHL star".
- The highlighted menu option (main menu and the Ultimate Franchise hub) sits in a soft, semi-transparent rounded square whose edge gently pulses, on top of the grow-and-slide.
- Settings: no subtitle; SOUND EFFECTS and MUSIC are separate rows, each just a slider; OFFSIDES, ICING and PENALTIES are spread with equal gaps.

## The UI overhaul (rounded glass everywhere)
- **One look across every menu:** the old square panels and slanted boxes are now rounded, semi-transparent "glass" panels with a hairline edge. Colour edges became slim rounded bars and lines. This covers Ultimate Franchise (slots, hub, shop, inventory, opponents, Road to the Cup, roster, the card details), Be a Pro (slots, new career, draft, contract talks, trades, the post-game screens) and every phone app, plus Quick Play, Practice, naming and the pause screen.
- **Focus:** whatever the pad is on gets a soft rounded box whose edge pulses at the same brightness as the main menu's right panel. The old red rectangle and arrow are gone. The main menu and Ultimate Franchise lists use the same box.
- **Pause screen:** the menu background, white pill for the selected tab, and a rounded score chip.
- **Transitions:** the slanted wipe is now a fade to deep navy with a glow of the mode's colour.
- **Ultimate Franchise:** the toast is a floating pill. Opponent cards have a rounded block in the club's colours.
- **Main menu:** D-pad left from the right panel goes back to BE A PRO, at the top. ULTIMATE FRANCHISE shrinks to fit inside its box when selected.

## Plus / minus and the coach in the phone
- **Performance app:** the season's PLUS / MINUS, green when positive and red when negative, in a 5 x 2 grid of tiles. Live games count it at even strength (power-play goals don't). Simulated games give you a + for each of your own points, and the rest of the goals for and against by your share of the ice. It's saved with the season; older saves start it at 0.
- **GM Connect (Office):** a COACH'S APPRECIATION meter (0-100) under Performance and Loyalty. Under it are his mood (ON THIN ICE / WANTS MORE / LIKES WHAT HE SEES / TRUSTS YOU / LOVES YOUR GAME), how much it moved last game, your line and center or wing. His last word after a game shows in the Inbox.

## 3D everywhere, and league ranks
- **The last 2D players are gone.** The draft-night pick and the Career Over screen show your player in 3D, in your team's sweater and number, with a soft light on the ice. The old Be a Pro hub art and its head-and-shoulders avatar are 3D too, clipped to the frame (`model3D`, cached per look and pose). Ultimate Franchise card art and the main menu hero were already 3D.
- **In-game:** the "classic 2D" top-down view option is removed from the pause settings. Every game is in 3D, and old settings files are switched to 3D on load.
- **Performance app ranks:** each of the ten tiles has a chip with your rank in your league (e.g. "23RD IN AHL", "LEADS THE NHL"). It's gold in the top 10 and green in the top 50, ranked against every skater in your league. Goals and assists use the league's real tallies. The other stats aren't tracked for other players, so they're estimated from each player's goals, assists, quality and team record, with a fixed per-player variation.

## Teammates text you, My Team, and a clarity pass
- **Messages:** after a game you played, a teammate may text you:
  - **Praise** after a big night: two goals, a 3-point night, +2 or better, or a winning point. The odds are about 70% after a great game and 20% after a quiet win with a point.
  - **A scolding** after a rough one: lots of penalty minutes, -2 or worse, no shots, or a flat loss.
  - **Three answers:** humble, cocky or a joke (or own it, push back, or offer an extra skate). Each moves your chemistry with him (+5 to -6), and he answers back.
  - **Layout:** conversations are on the left with a green dot when one is waiting. The chat is on the right, with your chemistry with him. The app icon shows how many texts wait for an answer. Texts and chemistry are saved (the last 40 texts).
- **My Team (new phone app):**
  - **The coach:** his appreciation meter, his mood and last-game change, your line (and center or wing) and a **progress bar to the next line**. It also says roughly what coach appreciation gets you there at your overall, and quotes his last word.
  - **Team chemistry:** your average with the roster, plus every teammate (goalies too) with a bar and a number, best first. Answering texts builds it. There's more to come here.
  - The coach meter moved here from GM Connect.
- **Clarity pass:** the main menu player is now sized so his stick blade stays inside his frame too. It can't reach the CONTINUE band's text in any skater or goalie pose, and the faint ice reflection under him on the menu is gone. The draft and Career Over players were re-placed earlier so nothing touches the text. Every pose was checked on screen.
- **Greyed-out buttons no longer block the D-pad.** The Ultimate Franchise card options (from a tap, or from Triangle twice) and the Training Camp picker used to throw focus back to the top whenever it landed on a greyed-out button, such as UPGRADE without three spares. Now you move onto it and past it (to TRAINING CAMP, QUICK SELL, CANCEL). X on a greyed-out button just does nothing.

## Roster screen speed
The roster draws about 20 cards at once. Each one used to be about 2,000 triangles, roughly 44,000 a frame in all, and that is what pulled the Vita to about 20 FPS. Small cards (under 150 px wide: the roster, lists) now leave off what can't be seen at that size:
- the film grain and art texture;
- most of a worn card's ink specks and scratches, and some of the crowd dots;
- slimmer foil glitter and etching;
- coarser discs.

The 3D player keeps every triangle (culling its small ones took the heads off). That brings the roster to about 26,600 triangles a frame (-40%), and the cards look the same at that size. Big cards (pack opening, examine) keep every detail. The Vita's 2D colour conversion also uses a lookup table now instead of four divides per vertex. Test it with `chl_host utperf`.

## The goalie's trapper, modelled
The catch glove used to be a flat picture on a board. On the menu cards (which sample a picture only at its corners) it came out as a black square with a white mark, and so did the blocker and the chest crest. It's now built like the real glove:
- a squared **cuff** at the wrist with a binding and a stripe;
- the **palm**;
- the big rounded **finger side** with the maker's bars;
- the **thumb lobe** on the inside;
- between them, the **pocket**: dark laced net with the **T web** (a bar across the top, a stem down the middle).

It's the same in games and on the menu. On the menu cards the blocker and the crest use their modelled versions too, so there are no more black squares. `chl_host glovezoom OUT.ppm dx dy turn` shows it close up.
- **Trapper, second pass:** the pocket net now fills only the gap between the thumb and the finger side. The T web's strap runs from the thumb's tip across to the finger side, so nothing pokes out above the glove. The glove also **follows the forearm** (elbow to hand, cocked up a little at the wrist): out to the side in the ready stance, fingers up on a high save, tipped down on a dive. The catch area the puck checks against turns with it.

## Hockeymon and the CHL Station (Be a Pro)
**Hockeymon** is a new phone app, a card-collecting side game:
- **Shop.** Three packs: BOOSTER ($8, 5 cards, one rare or better), PREMIUM ($25, 5 cards, better odds) and COLLECTOR BOX ($100, 12 cards, two hit slots). They **ship to your door after your next game**. You get a toast when they land, and the app icon shows how many are waiting.
- **At your door.** Open a pack and the cards come face down, best last. X turns the next one (or SHOW ALL). Hits glow and are flagged HIT! or HUGE HIT!, and you see what the pack was worth against what you paid.
- **Collection.** All 60 monsters, 12 a page. Ones you haven't found show as numbered blanks. Duplicates show a count. Tap one for its card big, your copies (regular, holo, gold) with their values, and SELL ONE. **SELL DUPLICATES** keeps your best copy of each and sells the rest. Sales over $20 ask first. Selling pays into your cash (the cents carry over).
- **Values.** Commons $0.15, uncommons $0.50, rares $2, ultra rares $15, legends $50. A holo is worth x6 and a gold x20 (gold only on rare and up; a gold legend is $1,000).
- **Odds.** Packs were tuned by simulation (`chl_host hmsheet` prints them). On average they're worth about 72-77% of the price, about 1 in 7 (the box: 1 in 5) breaks even, and about 1 in 200 is worth 10x or more.
- **The 60 monsters.** There are 18 families of three that grow through two stages (commons, then uncommons, then rares), plus 4 ultra rares and 2 legends. There are nine types: ICE, FIRE, STEEL, SPARK, LEAF, WATER, STONE, SHADE and WIND. All are drawn from shapes in code: round, egg, wide, bird, serpent, four-legged, puck and ghost bodies, with ears, flames, leaves, fins, spikes, antennae, crests and horns. Each type adds a touch (frost spikes, rock plates, a steel sheen, wind swirls), and the faces vary. Holos get a sliding rainbow sheen and golds glint.
- Saved with the career. Trading comes later.

**CHL Station.** In build mode, look at the entertainment center and buy the GAME CONSOLE ($299, +0.1 hands). It sits right of the TV with a controller and a blue light. Walk up to it and press X to play **PONG** on the TV:
- you vs the CPU, first to 7;
- D-pad, left stick or drag a finger to move;
- the ball speeds up every hit, and where it hits the paddle sets the angle;
- O puts the controller down.

Test them with `chl_host hmshots DIR`.

## Version 0.7
- **Fresh start:** the first run of v0.7 wipes every save (Be a Pro careers, Ultimate Franchise, settings, practice records, the main menu's last-played). It writes `chl_ver.txt` in the data folder so this only happens once, and the old legacy import is stopped too. Your music folder is left alone. The menu shows v0.7 and the VPK version is 00.70.
- **Back button in the phone:** O (or a tap on the "O BACK" hint at the bottom) now always leaves an app, including Messages, My Team and Hockeymon. It does the screen's own BACK or CANCEL if there is one. Otherwise it goes back to the phone. Before, O did nothing on screens with no focusable buttons.
- **Goals app:** the training-cost line at the bottom is gone. There are now three columns: THIS WEEK, THIS SEASON and **TEAM GOALS**.
- **Team goals:** after some games (about 1 in 4 where nobody else texted), a teammate texts you a challenge in Messages: goals, points, shots, hits, blocks, plus/minus, or staying out of the box over 2-4 games. The bubble is purple.
  - "You're on." takes it (+2 chemistry with him). "Easy. Make it worth my while." takes it for 50% more cash. "Not this time." turns it down (-2 chemistry).
  - Finish it in time and you get XP, cash and +6 to +10 chemistry with him.
  - Miss it and you lose 3 chemistry. He texts you either way.
  - You can run up to 2 at once. Chemistry doesn't change anything else yet, but it's tracked per teammate and shown in Messages and My Team.
- **Create your pro:** the NEW CAREER screen now shows your player as a 3D bust (full face picture, hair, no helmet) turning on a stand. Below it you pick:
  - **SKIN:** 6 tones.
  - **FACE:** CLASSIC, RUGGED, YOUNG (clean-shaven) or BEARDED.
  - **HAIR:** SHORT, BUZZ, BALD, FLOW, CURLY or LONG.
  - **HAIR COLOUR:** black, dark brown, brown, dark blonde, blonde or red.
  
  The look is saved with the career and used on the ice, in the menus and on cards.
- **Every player has a look:** faces, hair and skin tones are spread across the whole league in Be a Pro and Ultimate Franchise. A list of real players gets the right skin tone: Darnell Nurse (now with San Jose, replacing Jacob Trouba on the Sharks' list), Quinton Byfield, Seth and Caleb Jones, Mathieu and Pierre-Olivier Joseph, Jordan Harris, Isaak Phillips, Jet Greaves and others. Everyone else is spread over the lighter tones.
  - Hair is real geometry now, in the player's own colour. Under a helmet, only what shows below it is drawn: flow and long hair hang out the back.
- **Textures:** the players' atlas is now 1024 x 2048, to hold the four faces. This also fixes a loader bug that would have left player textures blank with the bigger atlas.

## Version 0.7, second update (same version number, no new save wipe)
- **Settings menu (main menu and the phone):** a new DISPLAY row brings over the pause menu's 60 FPS, SHOW FPS and TEXTURES switches. They share the same saved settings as the pause menu.
- **Casino app (Be a Pro phone):** play blackjack and slots for your career cash. Bets are $10, $25, $100, $500 or $1K.
  - Blackjack: the dealer stands on 17 and a blackjack pays 3 to 2. You can hit, stand or double down. A four-deck shoe.
  - Slots: three reels. Paytable: 3 sevens 50x, 3 bars 20x, 3 pucks 15x, 3 bells 10x, 3 cherries 8x, 3 lemons 5x. A cherry on the first reel pays 2x, and cherries on the first two reels pay 4x. In the long run about 92% of what you bet comes back.
  - The header shows this visit's net.
- **Hair:** the hair is rebuilt so its thickness fades to nothing at the hairline. It now sits on the scalp, with a smooth hairline and no floating rim.
  - LONG reaches the shoulders, and FLOW hangs over the collar.
  - New styles: DREADS (locks hanging to the shoulders) and BRAIDS (cornrows with two braids down the back).
  - Fixed a near-white spot on the crown of bald and buzzed heads.
- **Team emblems:** every team has an original emblem: a badge (circle, shield, hexagon, diamond or square) with a symbol, in its colours.
  - These are original designs, not the clubs' real logos. Each NHL symbol was picked to stay clear of the club's real logo. Other clubs (AHL, Ultimate Franchise) get one picked from their letters.
  - Emblems are used in Be a Pro (every team badge, standings, schedule), the scorebug, the matchup screen, the pause menu and Ultimate Franchise opponent cards. They're also on the chest of every in-game jersey.
- **Home and road:** the road team now always wears its white sweater, striped and numbered in its darker colour.
  - In Be a Pro, about half your games are on the road. The hub says AT instead of VS, the matchup screen says HOME or ROAD, and your team wears white.
  - The crowd belongs to the home team: it cheers (with the horn) for home goals and boos road goals, including yours on the road.
- **The apartment:** the jersey on the back of the front door now shows your team's emblem instead of its letters. The two framed jerseys by the archway have it on the chest too. Both follow you if you're traded or called up.
- **Centre ice:** the home team's emblem is painted at centre ice in its colours, replacing the CHL disc. It reads up the ice for the broadcast camera. On a Be a Pro road game, that's your opponent's emblem. The CHL disc is still there outside a game. The apartment hub's "NEXT:" line says AT for road games.

## Version 0.7, skating and controls update
- **Hard stops:** a hard stop now needs a real snap: the left stick goes back through the middle and out the opposite way, within about a fifth of a second, at speed. Rolling the stick around the rim, even fast, is a normal turn: no stop, no spray, no stop sound. (`chl_host hstop` tests this.)
- **No more backhands on the catch:** if your right stick is already pushed when a pass reaches you (from a stick check, or a flick that was still out), it doesn't fire. Let the stick come back to the middle, then flick as usual.
- **Calling off a check:** while you hold O to load a check, tap X to call it off: you don't dash and you don't lose stamina. Let go of O before loading another.

## Version 0.7, poke check, injuries, teammates and a bug sweep
- **New poke check:** without the puck, hold L and sweep the right stick side to side. The stick blade follows the right stick on an arc about a stick's length in front of you.
  - Sweep it through the puck and you can knock it loose (it goes the way you swept). Your STICKHANDLING rating against his stickhandling and deking decides it: about 55% at a low rating, 65% in the middle and 85% at a high one, cleanly at the right distance. EYES ON THE PRIZE still helps, and DANGLE and a toe drag still protect the puck carrier.
  - Sweep it through his skates (too close to him) and it can be a trip: about 45% of the time with a low rating, 20% with a high one.
  - Hacking away costs you: every extra sweep within a couple of seconds is less likely to work and more likely to draw a tripping call.
  - X no longer pokes. It's pass and call for the puck. A quick **tap of L** is still the shot block; holding L doesn't block.
  - `chl_host poke` tests this.
- **Injuries come from being hit, not hitting:** in Be a Pro, your injury risk now follows the hits you take over your last 10 games and how hard they landed. Getting stunned, skating head-on into a hit, getting hit from behind, going over the boards or getting knocked out all count for more. Throwing hits costs you nothing. A normal night (2-3 hits taken) is about the same risk as before. The injury screen's line is now GETTING HIT.
- **Teammates text more, and like people:** a little more often after big or rough nights. The texts are shorter and more casual, and the answers vary.
  - New casual texts (grey bubble) on quieter nights: checking on you after you took some big hits, win and losing streaks, road trips, the off day, the tape roll in his bag.
  - Each casual text has its own three answers that move chemistry with him.
- **Bug sweep:** `chl_host sweep N` plays N quick-play and N Be a Pro games with a pad bot. The bot rolls the stick, shoots, dekes, passes, checks, sweep-pokes and taps L. Every frame it checks the game's rules: skater and puck positions and speeds, NaNs, who's on the ice and in the box, the puck carrier, stamina, the clock, the score and period. 10 full games came back clean, and every test mode was rerun under the address and undefined-behaviour checkers.

## Version 0.7, defensive controls
Without the puck:
- **R + right stick = poke check.** Hold R and sweep the right stick side to side. Everything about the sweep is the same as before: the arc, the skill rolls and the tripping calls. R with the right stick left alone is still your sprint (shot type A). As soon as the right stick moves, it's a poke and the sprint stops.
- **Hold L = back-check / skate backwards.** Your skater turns to face up ice (the far end) and keeps facing it whichever way you push the left stick, the way a defender gaps up on a rush. Your stick is out in front for the poke. Top speed going backwards is about 15 at low agility and 21 at high (no sprint), and there are no hard stops. Let go of L and he turns back to skate forwards. With the puck, holding L is still the pass picker.
- **Square = shot block** (it was a tap of L).

## Version 0.7, right-stick flicks with the puck
These are quick flicks (both ends inside about a third of a second) and they work with either shot type. They don't work while a shot is loaded.
- **Flick left-right outside the offensive zone: dribble.** The puck slides from forehand to backhand and back. For about a second after, poke checks (the CPU's and the sweep) are less likely to work. How much less depends on your stickhandling. In the tests at low, middle and high ratings, a CPU poke dropped from 40% to 31%, 33% to 21%, and 24% to 11%. Bad hands fumble it now and then: about 9 in 100 dribbles at a low rating, 1 in 100 at a high one.
- **Flick left-right in the offensive zone: shot fake.** The goalie may bite, just like the slap-shot fake. It costs 10 stamina and then goes on a 3-second cooldown, which the slap-shot fake shares. A flick while the fake is cooling down is a dribble.
- **Flick up-down from behind the net: lacrosse move.** You scoop it onto the blade, cradle it for a moment (you slow down and nothing else works) and try to tuck it under the bar. It's capped at 35%, even with 99 stickhandling against the weakest goalie.
  - Rates per attempt in the tests:

    | Your hands | Weak goalie | Elite goalie |
    |---|---|---|
    | Low | about 4% | about 3% |
    | Average | about 20% | about 12% |
    | 99 | about 34% | about 27% |

  - The rest get stopped (a shot on goal) or fall off the blade.
  - It costs 6 stamina and has a 4-second cooldown.
  - Behind the net, pushing the right stick up or down doesn't load a shot.
- A mostly sideways right stick no longer starts a wrist or slap shot, so a flick can't turn into a shot.
- `chl_host flick` tests all of this.

## Version 0.7, Around the League ticker
- **The on-ice control hints are gone.** The controls are still on the pause menu's controls screen.
- **Be a Pro: AROUND THE LEAGUE.** When each period starts (OT too), a bar slides up along the bottom of the screen and scrolls through every other game in your league tonight, with live scores like "TOR 2  MTL 1  2ND", then "FINAL" or "FINAL/OT". After one pass (about 25 seconds for a full league) it drops out of sight until the next period.
  - The night's other games are decided when your game starts, and their goals are spread through the game. Each game starts a little before or after yours, so the scores move along with your game.
  - When your game ends, those same results go into the standings and stats, so what the ticker showed is what happened.
  - Regular season only. During the playoffs the other series aren't shown.
- `chl_host ticker DIR` takes pictures of the ticker and checks the finals against the standings (15 of 15 matched).

## Version 0.7, a quieter right side
- **The right-side event feed now only shows plays that earn XP** (goals, assists, passes, shots on net, faceoffs won, poke checks, big hits and so on) and stat level-ups ("UP: STAMINA +1"). In Quick Play the same plays show, without the XP number.
- **Everything else is gone from the feed:** saves, posts, blocks, getting hit, deflections, goalie pulls and changes, perk triggers, "BACKHAND", and the notes about why something didn't work, like "WAIT FOR THE PENALTY TO END" or "NOT TIRED ENOUGH TO CHANGE YET".
- **"X: SKIP INTRO" is back** on the right side before the opening skate.
- **Be a Pro: you can sim during a power play or penalty kill** while you're on the bench (TRIANGLE). The sim runs at least until every penalty is over.
  - While a penalty lasts, the team with the extra man scores at 1.6x the normal rate (2.6x on a 5-on-3). That works out to roughly a 20-25% power play over a full minor. Shorthanded goals are rare.
  - Play restarts at full strength, with everyone out of the box.
  - `chl_host simpp` tests it: 17 sims through penalties, with the box always empty, both teams at full strength and you on the ice afterwards.
- **Be a Pro: you can sim from the penalty box too.** In the box, TRIANGLE (the banner reads "YOU ARE IN THE BOX 12s   TRIANGLE: SIM") sims until you're out: the penalty runs out, or, on a minor, the other team scores on the power play. Play restarts with a faceoff and you're on the ice.
  - Every other box clock runs down by the same time.
  - Your team can score shorthanded, rarely.
  - `chl_host simbox` tests it: in 60 sims you came out on the ice every time, 25% were ended by their power-play goal, and the average sim was 17 of the 20 seconds.

## Version 0.7, the check, skipping the intro, pause music, the fake
- **Checking is on the right stick now** (without the puck). Pull the right stick DOWN to load a check, and the longer you hold it, the bigger the hit. A meter under YOU fills grey, then orange, then red at full. Then FLICK IT UP to throw the hit.
  - If you let the stick come back without flicking it up, the check's called off: no hit and no stamina spent.
  - A quick down-up is a bump.
  - X still calls off a loading check.
  - Holding R makes the right stick the poke sweep instead.
  - O no longer checks.
- **Skipping the intro (X):**
  - The screen fades to black for a moment, and everyone, goalies included, is in position for the opening faceoff as it fades back in. The goalies used to skate to their creases through the faceoff, which gave up early goals.
  - The "X: SKIP INTRO" line goes away once you skip.
- **Music in the pause menu:** the menus' music plays while the game is paused, with the now-playing popup.
- **The zone fake (flick the right stick left-right in their zone):**
  - It now has a stick move: the stick comes up and back like a real shot, then stops.
  - When the goalie bites, you see "HE BIT ON THE FAKE!" (+1 XP in Be a Pro). The fake worked before, but its message was hidden with the non-XP feed lines.
  - It only fakes within 55 ft of the net, where the goalie cares. Farther out in the zone, the flick is a dribble and doesn't burn the fake's stamina or cooldown.
  - In the tests against a weak goalie from 28 ft, he bit 17 times out of 20.
- `chl_host v07d DIR` tests all of this.

## Version 0.7, goalies skate
- **Goalies visibly skate now.**
  - On a long trip, like the opening skate out to his crease, he turns the way he's going and skates forwards. He leans into it, with real strides: each leg drives back and out, then comes through lifted.
  - Around the crease in play he stays square to the puck and shuffles: the trailing pad pushes out to the side while the lead pad steps along, with a little bob on each push.
  - The faster he moves, the bigger the stride. Standing still he's in his stance as before.
- **The skating is part of his hitbox.** The body the puck is tested against every step (pads, glove, blocker, stick, arms, body, mask) is the same body you see, strides and shuffles included. Any gap his movement opens, between the pads, under an arm or the five-hole as a pad pushes out, is a gap the puck can go through. His arms swing with the stride on a real skate.
  - (The first version of this only drew the skating on the shot-aim preview, so it never showed on the goalie himself.)
  - Goals per game are still in range: 4.7 at 50 OVR, 4.6 at 70.
- `chl_host gskate DIR` takes pictures of it. Set CHL_CAMG for a close camera, and CHL_GSKD=1 for a picture every frame.

## Version 0.7, the puck in the net
- **After a goal, the puck keeps moving in the net.** It hits the back netting, which is soft and angled, so it soaks up the speed and sends the puck sideways along the back. It comes off the side netting, slides around and settles, instead of stopping dead.
  - A high shot hits the mesh and drops: there's gravity, a little hop when it lands, and the top netting slopes down to the back.
  - `chl_host netpuck DIR` traces it.

## Version 0.7, celebrations and the goalie's push
- **Goal celebrations:**
  - The scorer heads for the glass with his stick held up over his head, pumping it.
  - His teammates come flying in and crash into him against the boards. Each one that piles in bangs the glass, shoves the pile into the boards, thuds and shakes the camera a little.
  - Then they're all hugging with their sticks up. The goal break is 4 seconds (it was 3) so the pile has time to form.
- **A goalie who bites on a fake can push back across.** He pushes off his skate, square to the puck, to get back onto the puck's line.
  - It depends on his REFLEXES: about 8% of the time at 40 and up to 75% at 99, and the push comes sooner with quicker reflexes (about 0.3 s after the fake at 40, 0.2 s at 99).
  - A goalie who dove on the fake is too committed to push.
  - The push is part of his hitbox like all his movement, so if it gets him there, it covers the net.
- `chl_host celeb DIR 1` records the celebration and tests the push.

## Version 0.7, hitbox precision, shots, coffee tables, goalie interference
- **The pile at the glass:** the scorer and his teammates pump their sticks up in one hand. The other arm goes round the nearest teammate's shoulders (or a free fist goes up until someone arrives).
- **The goalie's hitbox matches what you see.** It was checked with a pixel audit: the goalie drawn straight on from the shooter's eye, against the puck physics fired along every pixel's line of sight, in 9 poses (`chl_host hitaudit DIR`).
  - **Leg pads:** they were one box. Now they're the drawn pad section by section: rounded-square cross-sections, narrower at the boot, wider at the knee block, tapering up the thigh rise. Plus the outer roll and the toe over the boot, which were drawn but not physical.
  - **Glove and blocker:** the trapper is its drawn pieces (finger side, thumb, palm, binding rim, cuff, the hand behind). The blocker is its board and binding, the finger wall and the glove behind it.
  - **Stick:** the paddle, blade and shaft are the boxes they're drawn as. The shaft above the paddle (drawn, but pucks used to pass through it) now deflects pucks.
  - **Mask:** the drawn shell, from the crown to below the chin with the cage out front. It used to be a sphere that missed the top of the helmet and stuck out at the sides.
  - **Arms:** they taper like the sleeves.
  - **No lag:** the goalie mesh is rebuilt every frame whenever his pose can change. It used to be reused for 2 of every 3 frames, so a skating goalie's drawn legs could trail his physics.
  - **Result:** overlap between drawn and physical is now 89-92% in every pose (it was about 86%). What's left is a thin edge rim, about half an inch, part of it the audit's own pixel threshold.
- **Shooting animations:**
  - A WRIST shot pulls the puck back along the ice beside the back foot, blade cupped over it. A SLAP shot is a big backswing, blade up past the shoulder. A BACKHAND sweeps across to the other side.
  - Every shot now follows through in 3D (before, the stick just snapped back to the ice). The blade sweeps through and finishes out front, pointing where the puck went: about waist high for a wrist shot, past the shoulders for a slap shot, high on the other side for a backhand. He leans into it.
  - `chl_host shotanim DIR` records them (CHL_CAMSK for a close camera).
- **Coffee tables (Be a Pro apartment):** walk up to the coffee table in front of the couch to upgrade it. PARTICLE BOARD (what the place came with, ring stain and all), RECLAIMED WOOD $350 (+poise), GLASS AND STEEL $1,300 (+poise, +passing), LIVE-EDGE WALNUT SLAB with a resin river $4,200 (+poise, +passing). The wood tables take the wood colours and the steel frame takes the metal colours. Whatever's lying on the table sits on the new top. `chl_host tables DIR`.
- **Goalie interference and the coach's challenge:**
  - **What counts:** an attacker bodily touching the goalie in his crease within about a second of a goal, or standing in the crease right on top of him when it goes in. A man knocked into him by a defender doesn't count, and neither does contact with a goalie who's out of his crease.
  - **The challenge:** the team scored on can challenge, once a game each. The goal plays out (the celebration and all), then it's held off the scoreboard: COACH'S CHALLENGE, GOALIE INTERFERENCE, UNDER REVIEW.
  - **NO GOAL:** play restarts with a faceoff in the neutral zone. The banner names the man, YOU if it was you.
  - **GOAL STANDS:** the challenging team takes a delay-of-game minor, and the goal counts then.
  - **How often:** clear contact is challenged most of the time, a man in the crease about half the time, and a borderline net-front scramble now and then. In simulated games about 4% of goals get overturned, a bit above the NHL's 1-2%, since computer players crash the net a lot.
  - `chl_host gi` tests it.
- **Fix: the coffee table can be picked in build mode.** It used to only register within 6.5 ft of your eyes, so from a normal spot at the edge of the rug you got the floor beside it. It also stole the couch's prompt when you looked across it.
  - Now it's picked when your look lands on its top (with a foot of slack round the edges), from anywhere in the room, and anything nearer in your line of sight wins.
  - Aiming at it from 96 spots round the room: the table every time, except from behind the couch, where the couch is in the way and gets picked. Looking across the table at the couch picks the couch.
  - `chl_host tablelook`.

## Six new practice drills, CPU players use the new moves, performance check

**Practice** now has nine drills in a 3 x 3 grid. Each card has a one-line how-to and your best at 50 / 70 / 99 OVR:
- **Poke Check:** a carrier weaves across in front of you. Hold R and sweep the right stick through his puck. Five pokes ends the set; a trip is called and counted on screen, but nobody goes to the box.
- **Dribbling:** get the puck past three defenders who reach in as you go by. Flicking left-right as one reaches in protects it. Best time counts.
- **Checking:** a carrier crosses back and forth. Pull the right stick down to load, flick up to hit. Land five; holding the load longer gives a BIG HIT, and those are counted too.
- **Fake and Shoot:** you against a goalie from the slot. Fake (flick left-right), make him bite, then shoot. The drill tracks goals, shots and how often he bit. Carrying it past the goal line resets the rep.
- **Lacrosse:** start behind the net and flick the right stick up-down. It goes in roughly one try in three at best. Tracks goals per try.
- **Back-Checking:** a carrier rushes your zone. Hold L to skate backwards, keep the gap and take it off him before the circles. Sets of 10; best is most stopped.

**CPU players use the new moves:**
- They dribble when pressured, fake before shooting (deke rating, with a cooldown), poke with sweeps, back-skate against a rush and load up charged checks.
- Now and then a skilled carrier takes it around the net and tries the lacrosse move. That happens about once every 7-8 games.
- Scoring stays on target: about 4.8 goals per game at 50 OVR and 4.9 at 70, averaged over 120 test games.

**Performance:**
- The game logic plus building every frame's 3D scene takes about 0.6 ms of CPU on a PC (about 20k triangles per frame), with a worst case of about 1.6 ms at goals. That leaves plenty of headroom on the Vita's CPU.
- If the game feels slow, the GPU side is the likely cause. Turn on *Show FPS* in Settings: it shows FPS plus the game, draw and gpu/wait times in ms.

## Goalie body rebuilt on a real skeleton, ready stance from a reference photo

- The goalie now has a 6'2" man's skeleton with fixed bone lengths: upper arm 13", forearm 14", thigh 18", shin 19", spine 22". Knees and elbows are solved from those lengths, so no pose (ready, butterfly, saves, skating) can stretch a limb.
- **Shoulders:** the torso narrows at the waist, fills out through the chest protector, and rounds over the shoulders into a sloped trapezius and the neck. Each arm grows out of a rounded shoulder cap in the jersey's yoke colour, instead of a tube poking out of a box.
- **Ready stance (from a reference photo):** toes out toward the posts and knee blocks together, so the pads make an upside-down V. Hips sit at about 2.7 ft, with the chest leaning over the knees and the shoulders at crossbar height. Both elbows are bent: the glove is out past the hip, and the blocker sits over the right pad at belly height. The paddle angles from the blocker down to a blade flat on the ice in front of the five-hole.
- **Pads:** now 34" with a ten-inch thigh rise, so his pants show above them.
- **Balance:** the puck hits this body, and the smaller frame covers less net, so his shot read was raised a touch (PSB .44 to .49). Scoring is about 4.7 goals per game at 50 and 70 OVR.
- `chl_host gstance OUT.ppm` renders him set in the stance (CHL_CAMG picks the camera; CHL_GPOSE / CHL_GAIM for save poses).

## Goalie: hunched stance, remodeled trapper, goalies of different sizes

**Stance:** his back rounds forward over his knees, while his head stays up with the chin tucked, sitting down between his shoulders to watch the puck. The blocker sits lower, about level with the pad tops.

**The trapper:** remodeled and repositioned.
- Like a real trapper it's taller than wide: a big finger stall on the outside curving over the top, the thumb lobe inside, and a pocket of the same leather between them. The laced T-web runs across the top, with stitching round the pocket. Below sits a rounded cuff with its binding and strap.
- In the ready stance it's held the way goalies hold it: out past the body above the left pad at belly height, fingers up and tilted slightly out, pocket square to the shooter.
- It only turns to follow the forearm when he's really reaching (high or wide saves).

**Goalie sizes, 5'10" to 6'7":**
- Each goalie's height comes from his name, or from his team for generic goalies, so he's always the same size. Most are 6'1" to 6'4", like the NHL.
- His whole body, the hitbox included, scales with height, so a big goalie fills more net just by standing there.
- Size also changes how fast he moves (crease skating, pushes, lateral reach, reactions, poke checks): about 2.7 agility points per inch away from 6'2". Smaller goalies are quicker, bigger ones slower. His read on the shot stays his rating.
- Tested balance: a league of all-5'10" goalies and one of all-6'7" goalies allow about the same number of goals, so size is a trade-off rather than a free win.
- Overall scoring is unchanged: about 4.7 goals per game at 50 OVR and 4.9 at 70.

## Glove and blocker at real NHL sizes

- **Blocker:** the board is now 8" wide by 15" tall, the NHL maximum. It was about 12" by 17".
- **Trapper:** scaled down to about 20" from cuff to fingertips and 11" across. It was about 25" by 14".
- **Hitboxes:** both were rebuilt piece by piece to match what's drawn. The old glove hitbox still matched the previous glove shape.
- **Balance:** scoring is unchanged, about 4.5 goals per game at 50 OVR and 5.05 at 70.

## Regulation pads, goalie skates, cuff at the wrist

- **Pads:** now 11" wide, the NHL maximum (they were 16.5"). His knees come in so the knee blocks still meet in his stance. In the butterfly they now drop together, so the narrower pads don't open a five-hole.
- **Pad sides:** clean leather now. The pad texture's straps wrap only behind the leg, so they no longer show through on the side walls (`tools/make_textures.py` was updated and the player atlas rebuilt). The separate "outer roll" piece, which stuck out past the pad edge like a fin, is gone; the face's piped edge marks it.
- **Skates:** the pads now sit on top of real goalie skates, with the pad's bottom edge about 2" up. Each skate has a steel blade, a white cowling, and a low black boot with its heel showing behind the pad. The skates stop pucks too (new hitbox).
- **Glove cuff:** now a sleeve round his wrist, along the forearm where it goes into the glove, with a binding at the arm end and a strap. Before, it hung below the glove. Its hitbox moved with it.
- **Balance:** real-size gear covers less net, so his base shot read went up (PSB .49 to .60). Scoring is about 4.6 goals per game at 50 OVR and 5.15 at 70.
- Tests: the games mode now also prints where goals went in (low/mid/high, and middle/between/posts).

## The goalie, remodelled from photos of NHL goalies

The goalie's body was rebuilt from scratch (`cpp/src/goalie3d.inc`, `cpp/src/gmesh.inc`). Nothing is a tube any more: every piece is a surface laid out on a grid, each point placed by a cross-section that can be flat-fronted, squared off, deeper behind than in front, hang lower on one side, and ripple with cloth folds.

**Neck and head**
- His neck now comes forward and up out of the collar, between the shoulders. His head sits on the end of it, held up so his face is square to the shooter.
- Before, the head sat sunk into the collar.
- A dark neck guard shows between the collar and the mask.

**Torso: chest protector under a goalie jersey**
- The torso is a boxy chest, about 22" across and 14" deep, with squared arm-floater shoulders about 27" across.
- The old ball-shaped shoulder pieces are gone.
- The loose jersey hangs straight down from the chest like a curtain, out in front of the pants and over the tops of the thighs. It has fold ripples, a three-stripe hem, the yoke over the shoulders, and a dark inside you can see up under the hem.
- The crest, number and name sit exactly on the cloth.

**Sleeves**
- The sleeves are cut big: the arm runs along the top of each sleeve and the fabric hangs below it.
- Each sleeve is one smooth surface over the floater, bicep pad and elbow cup down to the cuff, with the forearm stripes and folds.

**Pants:** wide over the hip pads, with baggy legs, a stripe and an open cuff above the knee.

**Mask**
- A moulded shell: the chin cup juts forward under the cage, and the jaw wings wrap forward around the sides of the cage, so the cage sits in the shell.
- The bottom edge climbs from the chin to the jaw line to behind the ears, with a separate curved back plate.
- Wire cat-eye cage up close; the textured cage at a distance.

**Pads (from photos of the backs of real pads)**
- Each pad is a hollow U shell: the face with its outer roll and binding, a deep outer side wall, a shallower inner wall, and the leg strapped into the channel behind.
- From behind you see the dark leg, the knee landing block along the inner edge, the calf and knee straps (with the knee strap's plate), and the thigh strap around the back of the pants.
- The goalie skate sits under the boot, its toe and blade out in front of the pad and the heel behind, with toe laces.

**Hitboxes:** the torso hitbox uses the jersey's own cross-sections, including the hanging front. The arm capsules match the sleeves, and the head box follows the mask on its new neck.

**Balance:** his base shot read went to PSB .625. Scoring is about 4.5 goals per game at 50 OVR and 5.2 at 70.

**Performance:** the shapes use precomputed superellipse and fold tables (no `pow` or `sin` per point) and drop detail with distance. Both goalies together cost about 0.26 ms of CPU per frame on a PC, and the whole scene is about 21.6k triangles per frame.

**Tests:** `chl_host gport OUT.ppm [pose turn]` renders the goalie as a menu-card portrait.

## Goalie jersey: cloth that drapes over his gear

The goalie's jersey and sleeves now act as cloth against his gear (`GColl` and `gClothSettle` in `cpp/src/goalie3d.inc`):

- **Gravity:** the loose bottom of the jersey falls until something stops it. Standing, the front hangs down onto the thigh rises of his pads; in the butterfly the hem rests on the pads.
- **Collision:** every jersey point is pushed out of the pads (up over the thigh rise or out over the face, never sideways into the five-hole), the thighs, the forearms, the trapper and the blocker. Each sleeve stays out of his chest and the pads, so an arm tucked in never sinks into his body.
- **Drape:** each push spreads into the cloth around it over a few smoothing passes, so the fabric lifts and lies over the gear instead of spiking. It's pushed out once more at the end, so nothing finishes inside.
- **Creases:** wherever the cloth is pushed it bunches into folds, deeper where it's pushed harder.
- **Cost:** quick bounding-ball checks skip gear that's far from the cloth, and only the rows near what was touched take part in the smoothing. Goalies far from the camera, too small for the drape to show, skip it entirely. It adds about 0.08 ms per frame on a PC.
- **Visual only:** puck collision uses the same hitboxes as before.

## Goalie jersey: full cloth physics

The goalie's whole jersey and both sleeves are now simulated cloth (`gClothSim` in `cpp/src/goalie3d.inc`), kept from frame to frame and stepped on the game clock.

- **The cloth:** particles carry their own momentum (verlet integration) and feel gravity.
  - Links to their neighbours never stretch but squeeze easily, so the fabric bunches.
  - Bending links two apart keep it curving smoothly instead of folding to a point.
  - A pull back toward how it's cut holds the shape: held at the collar and cuffs, strong over the shoulders, weak at the hem.
  - It swings and settles when he shuffles, pushes, drops into the butterfly or reaches, and stands still when the game is paused.
- **Collision with his whole body:**
  - The jersey can't pass into his chest protector, padded shorts, pant legs, pads, forearms, trapper or blocker. The sleeves also stay out of his arms, body and pads.
  - The pads push the cloth out over their face, never up over the thigh rise, so the jersey hangs in front of the pad tops like a real one.
  - Contact rubs speed off the cloth; pushes never add speed.
- **Cut:**
  - The hem sits a couple of inches higher than before, but flares wide enough to hang over the tops of his pads instead of riding up on them.
  - The back is cut longer and holds its hang, so it covers his seat.
  - Folds form where the cloth is squeezed or lies on gear, deeper on the loose lower half and shallower where it's held taut over the chest protector.
- **Crest, number and name:** laid on the simulated cloth each frame, so they move and tilt with it.
- **Sleeves:** cut looser (more cloth hanging below the arm). Each is its own cloth, held where it joins the body and at the cuff, hanging off the arm in between.
- **Shoulders:** rounder sections over the arm floaters, and the sleeve rises smoothly out of the body.
- **Cost and detail:**
  - Fixed simulation resolution: jersey 18×29 points, sleeves 10×11, at most 2 substeps per frame.
  - A goalie too far from the camera for the cloth to show uses the static cut instead. Menu-card portraits also use the static cut.
  - While the cloth is still moving, the goalie is redrawn every frame. Once it settles he goes back to being redrawn every third frame when idle.
  - About 0.45 ms per frame for both goalies on a PC.
- **Gameplay:** visual only. Puck collision uses the same hitboxes, so scoring is unchanged.
- **Test mode:** `chl_host gflap DIR` renders the cloth in motion: a shuffle across the crease, a butterfly drop and the recovery.

## Goalie jersey: heavier, calmer cloth (and cheaper on the Vita)

The jersey now behaves like a heavy game jersey rather than a light shirt:

- **Moves with him:** 75% of his movement each frame carries the cloth along with his body, and only the rest is felt as the cloth's own inertia. Even a hard push or a drop into the butterfly gives a small sway, not a flap.
- **Heavy and damped:** much more damping (a swing dies out in a fraction of a second), a firmer pull back to how it's cut, and a low cap on how fast the cloth can move relative to him. Rubbing on his gear slows it a lot.
- **No popping:** cloth touching a pad leaves it by the nearest way (front, outer side, back, or just over the top), so it can't snag on a pad's edge and flip between two places. A point that still reverses direction every frame is damped hard. The leg collision now covers the whole pant leg from the hip, matching its squarish shape, so the shorts and pant legs no longer show through at the sides. It ends above the knee, where the pad takes over.
- **Asleep when settled:** once the cloth stops swinging and his shape isn't changing (turning to follow the puck, small shifts, a stoppage with the clock stopped), it isn't simulated at all. The settled drape is carried rigidly with him until he really moves.
- **Cheaper:**
  - One simulation step per frame, with its constants scaled to the frame's length so it behaves the same at 30 and 60 fps.
  - Fewer rows over the chest and shoulders, where the cloth is held taut.
  - Collisions after the creases are re-checked only where a crease dips in.
  - The cloth now costs about 0.10–0.12 ms per frame on a PC, down from 0.20 (both goalies, all three cloths).

## Goalie shorts and pant legs: solid, and never through the jersey

- **Solid garments:** the padded shorts are now one closed shape. A dark core runs up inside the jersey and the bottom is capped, so you can't look up into them and see out the other side. Each pant leg is capped at the top, inside the shorts, and sealed at its cuff.
- **Shorter pant legs:** hockey pants end a hand's width above the knee, with a slim dark base layer from there to the knee, and the pad's thigh rise covers the rest. The old pants ran nearly to the knee, and their thick cuffs stuck out through the jersey's white hem whenever he dropped into or rose out of the butterfly.
- **No straddling:** the jersey is pushed off the pant legs by side.
  - On top of a thigh or on its outward side, it leaves the nearest way and rests on the thigh.
  - Under or behind a thigh that lies forward (butterfly), it goes up over the thigh, since the cloth hangs from above.
  - Against a steep standing thigh, it goes outward away from his middle.
  - So the hem can't end up with a leg passing between its rows. The collider covers the pant leg from inside the shorts down to where the pants end, matching their squarish shape.
- **Butterfly drape:** as he drops, the loose front of the jersey hangs further down over his lap onto the pads.
- **No see-through:** the jersey's inside is drawn over its whole loose lower half, so where it folds or you look up under it, you see its dark lining, never a hole.
- **Cost:** the cloth is about 0.13–0.14 ms per frame on a PC.

## Goalie jersey: hem just below the waist

- **Shorter:** the goalie's jersey hem now sits just below his waistline, the way goalie jerseys are worn over the padded shorts. You see a band of the shorts between the hem and the top of the pads.
- **Drape scaled to match:** the hem's extra drop, the longer back and the butterfly lap drape all start from the new hem, so the jersey still hangs over his lap when he drops.
- **Collision follows it:** below the waist, the body collider uses the shape of the shorts, so the shorter hem rests on them instead of sinking in.

## Skater jerseys: the same cloth as the goalies

Skaters now wear the same kind of jersey as the goalies, cut for a skater.

- **Real cloth:** the jersey is a surface laid over his shoulder pads, snug at the collar and shoulders and loose below them, with folds.
  - It can't go into the seat of his pants, his chest, his thighs or his arms.
  - It has a dark inside where you can see up under it, so it's never see-through.
  - It ends just below his waist, over the top of the pants.
- **Logos on the cloth:** the crest, the number and the name are laid on the cloth as it lies, so they follow its folds and movement.
- **Physics, heavy like the goalies':**
  - The jersey moves with him at full speed. Only a change of speed (a push off, a stop, a sharp turn) is felt, and only half of it, so it sways a little instead of trailing behind him.
  - The collar is held, the shoulders loosely, and the hem most freely.
- **Loose sleeves:** sleeves are now cut loose, with the arm along the top and cloth hanging below, plus folds and the elbow stripes and trim.
  - At the elbow the sleeve follows an arc no tighter than the sleeve is thick. The top hand on the stick bends the elbow well past a right angle, and a sleeve that turned that corner sharply would fold through itself.
  - Each sleeve starts inside the jersey's shoulder, so there's a clean seam where it comes out.
- **Budgeted for the Vita:**
  - Physics runs only for skaters close to the camera, and for at most three of them per frame. Each of the others carries the drape it last settled into along with him, which costs almost nothing.
  - Skaters further away get a plain cut: fewer rows and columns, no inside lining, only the thighs kept out of it, and a simple loose tube for each sleeve.
  - All skater jerseys together cost about 0.12 ms per drawn frame on a PC, and add about 450 triangles per frame.
- **Gameplay:** visual only, so scoring is unchanged.
- **Test mode:** `chl_host skcloth DIR` renders your skater standing, from six sides (s0–s5), then skating off, turning and gliding to a stop (m00 and up), with the camera alongside him. `CHL_CAMU="dx,dy,dz,tz"` puts the camera near your skater in any test.

## Team logos and colours: every club's real colours, with an original emblem for its city

- **Real colours:** all 32 NHL clubs and their 32 AHL affiliates now use their real colour sets, taken from the home sweater (jersey, stripe, trim and an accent). This is current for 2026-27, including:
  - Carolina's black home sweater.
  - Ottawa's black home sweater.
  - Vegas's gold home sweater.
  - Edmonton's royal blue.
  - Anaheim's orange.
  - Utah's rock black and mountain blue.
  - Hamilton's orange and blue.
  - Cleveland's lake blue, black and gold.
- **Kits:** jerseys, stripes and trim follow those colours. A kit's third colour is the club's real trim whenever it shows against the jersey and stripe. Road whites take their trim from the club too.
- **Original emblems, tied to each club's name:** every club has its own emblem, designed here. Each takes an idea from the club's name or identity and draws something different from the club's real mark, the way a storm cloud stands for the Lightning. Some examples:
  - Lightning: a rain cloud.
  - Maple Leafs: a maple tree.
  - Blue Jackets: a blue military jacket.
  - Admirals: a ship's wheel.
  - Bruins: a bear paw.
  - Sabres: a sabre.
  - Red Wings: an angel's wing.
  - Penguins: an iceberg.
  - Canadiens: the habitant's tuque.
  - Senators: a laurel wreath.
  - Kings: a chess king.
  - Oilers: an oil barrel.
  - Blues: a saxophone.
  - Sharks: a fin over the waves.
  - Kraken: a whirlpool.
  - Jets: a jet engine's fan.
  - Hammers: an anvil.
  - Phantoms: a masquerade mask.
  - Moose: antlers.
  - Roadrunners: their tracks.
  - Wranglers: a horseshoe.
- **Sizing:** each symbol is centred and sized to fill its badge.
- **How they're drawn:**
  - Badges come in seven styles: round, shield, hexagon, diamond, rounded square, crest and octagon.
  - Each badge has a rim, a band in the club's second colour with a fine light line inside it, and the field.
  - The symbol sits on the field with a soft shadow. Anything reaching the edge, like water or the ground, is cut off cleanly at the field's edge.
  - Clubs that aren't real (Ultimate Franchise opponents) still get an emblem picked from their name.
- **Cost:**
  - Menus and centre ice use the full emblem, at about 330 triangles on average.
  - The crest on every player's jersey uses a lighter version, at about 115 triangles on average, with no shadow. That is about what the old crests cost.
  - Each emblem is built once, the first time it's needed. Building all 64 takes about 12 ms on a PC.
- **Tests:**
  - `chl_host emblems DIR` draws every emblem: the NHL and the AHL on a page each, then eight to a page, large.
  - `CHL_TEAMS="DET,TOR"` plays any test as a real matchup.

## Jersey crests: never cut off

- **Skaters:** the crest now sits higher on the chest, clear of the arms holding the stick. It also follows the cloth: the jersey around it is sampled, and each part of the crest is lifted to stand just proud of the cloth. Where the chest and the shoulder pads push the jersey forward, the top of the crest no longer sinks into it.
- **Goalies:** the crest sits a little further out from the jersey over the chest protector, so its top edge shows.

## Logos without a badge, and two-colour kits

- **No badge for most clubs:** many clubs now wear their symbol on its own, with no badge round it, the way most real clubs wear theirs. That's 20 NHL clubs and 18 AHL clubs, among them the Red Wings, Sabres, Bruins, Lightning, Maple Leafs, Penguins and Kings. The rest keep their badges.
  - A symbol on its own is drawn larger.
  - On the jersey it sits straight on the cloth.
  - In menus it gets a thin dark outline, so it reads on any background.
- **Small logos stay light:** the scorebug and lists draw the lighter version of each logo, at about 85 triangles, with no outline.
- **Two-colour kits:** a club whose real colours are just two, like Detroit (red and white) or Toronto and Tampa Bay (blue and white), now wears just those two. The grey or navy third stripe is gone.
- **Polish:**
  - The Devils' trident ends in a plain point.
  - A stray piece next to the Blues' saxophone is gone.
  - The Gulls' shell was too close to a well-known company's mark, so the Gulls now have a curling wave.

## Arena, lighting and effects

- **The crowd wears the teams' colours:** about half the fans wear the home team's jersey, some its second colour, and a section wears the visitors'. Caps, scarves and signs follow suit. The shirts are grey in the texture and painted in the real team colours when the game starts, so every matchup gets its own crowd at no cost per frame.
- **Goal lamps:** a red lamp sits on top of the glass behind each net. It's dark until a goal. Then it pulses, glows, sweeps two beacon beams round the end of the rink, and lights the ice behind the net red.
- **Camera flashes:** flashes go off around the stands all game. A goal sets off a storm of them, bigger when the home team scores. Big hits and the intro bring out more.
- **Snow off the skates:** hard stops throw up snow with a little mist, and hard turns kick snow to the outside of the turn.
- **Player lighting:** the rafter light is a touch warm and the fill from the camera side a touch cool, so players, goalies and gear look more rounded.
- **Vignette:** the corners of the picture darken slightly, like a broadcast. While the goal lamp is on, they pulse red.
- All of this only changes the picture, never the game. Effects use their own random numbers, so scoring is the same as before: about 4.8 goals a game at 50 OVR and 4.9 at 70 over 150 games.

## NHL-style kits, and a lighter vignette

- **Vignette:** about half as dark as before, and it starts further out, so only the very corners dim. It still pulses red during a goal.
- **Pants, helmets and gloves follow NHL practice:** they're in the club's dark colour when it has one (black for Pittsburgh, Boston and Chicago). Otherwise they match the jersey (red for Detroit, blue for Toronto and Tampa Bay). Gloves are cuffed in the stripe colour. Road kits keep the same pants, helmet and gloves.
- **Sleeve numbers:** skaters seen up close wear their number on the outside of each upper arm, as NHL jerseys do. It sits on the cloth as it hangs.
- **V-neck collar:** skater jerseys have a notched collar in the stripe colour, edged in the trim.
- **Bigger name bar:** the name over the number is larger and wider.
- **Goalie pads in team colours:** pads now have a coloured outer roll, a knee block across the face and a boot break near the bottom, all in the team's colours, like modern NHL pads.
- These change only the picture. Scoring is the same as before.

## Necks, and logos that read on every jersey

- **Necks:** the neck now tapers smoothly. It's broad where it leaves the collar and eases into a column about three quarters the width of the head. That column runs up behind the jaw, so the jaw overhangs it the way a real one does. Before, it was fat at the base, then pinched in where it met the head. Skaters, goalies and referees all get the new neck.
- **Jersey logos swap colours when they'd blend in:** if most of a logo is the jersey's own colour, it's repainted in the logo's most contrasting colour. Details that would then disappear take a darker or lighter shade. So Toronto wears a white tree on blue and a blue tree on white; Tampa Bay's cloud is white at home and blue on the road. Detroit's wing is white on red and red on white.
  - Logos inside a badge keep their colours, since the badge already sets them off.
  - It only judges what actually shows, so lines on a fill that already stands out are left alone.
  - Test builds can draw every club's crest on its home and road sweater with `chl_host crestaudit DIR`. Logos in menus and on the scorebug are unchanged.

## Faces, again

- **Repainted face textures:** each face is now painted as smooth fields of light and shade, three times over size, then scaled down.
  - Warm skin on the cheeks, nose and ears.
  - Shadow in the eye sockets, under the brow, beside the nose, under the cheekbones and lower lip, and under the chin. There's light on the bridge and tip of the nose, the cheekbones, forehead and chin.
  - Almond eyes: the upper lid sits over the iris, with a lash line, a crease above and a catch-light. Irises come in brown, blue, green and hazel.
  - Brows made of short hairs, thick by the nose and thin at the tail.
  - A darker upper lip and a fuller lower lip with a highlight.
  - Stubble drawn as fine dots along the real beard line. The beard is drawn as strands.
- **Two new faces:**
  - **Veteran:** forehead lines, crow's feet and greying stubble.
  - **Goatee:** a moustache and goatee.
  - Now six faces in all, also in the Be a Pro creator. Players' faces are reshuffled across the six.
- **A real nose:** the nose is built in planes: a narrow bridge, the tip, the wings and the underside. It's shaded smoothly, so light rolls round it. The old nose was a four-triangle wedge.
- **Jaw and ears:** a squarer jaw and chin, and rounder ears.
- **Clearer visor:** the visor is about half as frosted, so faces show through it.
- Test builds can draw all six faces up close, bare-headed and in a helmet, with `chl_host faces DIR`.

## More faces: brows, structures, expressions

Every player now has seven things that make up his face: skin, face picture, hair, hair colour, brows, structure and expression. The Be a Pro creator lets you pick each one.

- **Faces:** nine pictures now. New are **Moustache** (a thick playoff moustache), **Chinstrap** (a thin beard along the jaw) and **Freckled** (young, with freckles). The Rugged face now has an old scar through one brow. The fine pore noise came out of the face pictures; it didn't show and made them bigger.
- **Brows:** seven styles: Straight, Arched, Thin, Bushy, Angled, Heavy, Soft. Brows are laid on the head as their own pieces, so any style goes with any face. They take a darker shade of the player's hair colour.
- **Structure:** seven builds: Average, Square, Narrow, Round, Long, Broad, Chiseled. Each sets the jaw, chin, cheeks, head width, nose and ears.
  - League players also get a small personal variation on top of their structure, plus a slightly lighter or darker, warmer or cooler skin shade, so two players with the same choices still look different.
  - Your own pro is built exactly as you chose.
- **Expression:** six resting expressions: Neutral, Smile, Smirk, Focused, Scowl, Relaxed. They move the brows (a scowl pulls the inner ends down, a smirk lifts one brow) and shape the mouth. The lips are also their own piece now.
- **The creator** has three new rows: Brows, Structure and Expression. Saved careers keep your choices. Careers saved before this update get brows, structure and expression from the player's name.
- League players' new features come from their names, so each player always looks the same. The game mixes them, and most players rest on Neutral or Focused.
- Test builds can draw every brow style, structure and expression with `chl_host faces DIR`.
- Scoring is unchanged.

## Eyes, looks that follow real players, and your own team logos

### Eyes
- **Seven eye shapes:** Almond, Round, Narrow, Hooded, Deep-set, Upturned, Downturned.
- **Seven eye colours:** Brown, Dark Brown, Hazel, Green, Blue, Grey, Amber.
- **How they're drawn:** each eye is its own piece on the head: the white, the iris (darker at its rim), the pupil, a catch-light, a lash line heavier at the outer corner, and the lower lid. Hooded eyes get a fold of skin over the lid; deep-set eyes get the socket's shadow.
- **Expressions reach the eyes:** a smile lifts the lower lid, and a scowl or a focused look drops the upper one.
- **At a distance:** the face pictures keep small, faint eyes for the broadcast view. The player's own eyes cover them close up.
- **The Be a Pro creator** has Eyes and Eye Colour rows. Saved careers keep them; older saves get eyes from the name.

### One look per player, everywhere
- **Every mode:** a player's look (skin, face, hair, brows, structure, expression, eyes) now comes from one place. That covers Quick Play, Franchise, Be a Pro teammates and opponents, and his Ultimate Team card. Cards used their own skin tone before, so a player could look different on his card than on the ice.
- **Closer to real rosters:**
  - **Eye colour** follows skin tone and hair colour the way it does in real people: brown for darker skin, more blue and green with blonde or red hair.
  - **Skin tone:** a name alone now only ever gives the two lighter tones. The darker tones come only from the hand-set list of players, as they are in real life.
  - **Hair:** mostly short cuts and flows, as on real NHL benches.
- **`assets/looks/looks.txt`:** set any player's look by hand, for example `Auston Matthews|eyecolour=green|structure=chiseled`. The same file can also go on the memory card as `ux0:data/GoalieSimNative/looks.txt`. The README in that folder lists every key and value.
- **Test builds:** `chl_host lookof "Name"` prints the look the game gives any player.

### Your own team logos
- **Swap a logo:** put a PNG named after a team key (for example `TOR.png`) in `assets/logos/`. It is packed into the VPK when GitHub builds it. Or copy it to `ux0:data/GoalieSimNative/logos/` on the memory card; that needs no rebuild, and the game now creates that folder for you.
- **Where it shows:** the picture replaces the team's logo on skaters' and goalies' jerseys, where it follows the cloth, and at centre ice for the home team.
- **Pictures:** use a transparent background. Any normal PNG that isn't interlaced will do, up to 4096×4096. A picture that can't be read is skipped, the reason goes to the log, and the built-in logo stays.
- **Also covered:** the scoreboard, menus and Ultimate Team cards (see below).
- **More detail:** `assets/logos/README.md` lists every team key, NHL and AHL.
- **The new code:** `cpp/src/logos.cpp` holds a small PNG reader (it uses zlib, which the game already has) and packs all logos into one 1024×1024 texture, up to 64 teams.

## Your own logos everywhere

The PNGs in the logos folders (`assets/logos/` and `ux0:data/GoalieSimNative/logos/`) now also replace the built-in logos here:
- **The scoreboard** during games, and the period and game summaries.
- **Every menu** that shows a team's logo: team pickers, standings, schedules, Be a Pro and Franchise screens, Ultimate Team opponents.
- **Ultimate Team cards:** the player on the card wears your logo on his chest. So do the 3D players on the main menu (your Be a Pro player, your best card, your last Quick Play team).
- **Be a Pro apartment:** the crest on the door and on the jersey.

How it's done: menus and cards are drawn without the game's textures, so each picture is redrawn there as a grid of shaded triangles. The grid is finer the bigger the logo is drawn, with soft see-through edges where the picture has them.

Unchanged: frame time is the same with all 64 teams given their own logos, and scoring is the same.

## Smoother frame rate, faceoff rings on top, sharp logos

### Frame rate (nothing looks different)

The game now does less work per frame. Everything you can see on screen is drawn the same as before. Measured on the PC build, building one frame takes about 15% less time, and the static scenery sends about 40% fewer vertices to the GPU.

- **Faces:**
  - Brows, eyes and lips are now only built when a face is big enough on screen to show them.
  - Head shapes and hair now read from precomputed tables instead of doing the same heavy maths each frame.
  - Heads and goalie masks get fewer segments when they're small on screen. Close-ups, replays and cards keep full detail.
- **Referee:** his figure is reused from the frame before on alternate frames while play is on. Up close he is rebuilt every frame.
- **Goalies:**
  - A goalie is rebuilt every frame when he's moving, saving, or the puck is near him.
  - When he's standing still at the far end, his figure from the last frame is reused.
  - Cloth sway only forces a rebuild every other frame.
- **Nets:** a net that's out of the camera's view (and its reflection) isn't drawn.
- **Busy moments:** the game times its own drawing. When a frame starts to run long, players far from the play are refreshed a little less often until things settle. Nothing near the puck changes.

### Faceoff rings over your centre-ice logo

Your own centre-ice logo is now drawn as part of the ice paint, before the faceoff timing rings and the shadows. The rings always show on top of it.

### Logos the right way round

- Crests on jerseys and the centre-ice logo were mirrored, for the built-in logos as well as your own. They now read the same way as on the scoreboard.
- Cards, menus and the Be a Pro screens were checked too.

### Sharp logos

- Each team's logo is now prepared at 512×512, up from 128.
- Small pictures are enlarged with a smooth (Catmull-Rom) resize and then lightly sharpened, so edges stay crisp instead of blurry.
- Large pictures are scaled down by averaging.
- Up close the sharp copy is used. Far away a 128×128 copy is used, so the logo doesn't shimmer.

**Tip:** for the cleanest result, use a PNG of 256×256 or bigger with a transparent background.

### When the work happens

- The two teams' logos are prepared when the game is set up, before the opening faceoff, so it never happens during play.
- The result is saved to the memory card as `logocache_KEY.bin`, next to your saves.
- The next game with that team loads instantly.
- If you change a logo's picture, the cache notices and rebuilds it. You can delete these cache files at any time.

Unchanged: scoring (`games 150` still gives 734 goals). Memory-checker runs are clean.

## Sharp logos on every screen

Your own logos are now drawn as real pictures (textures) everywhere they appear. Before, they were blurry blobs of coloured triangles built from a 64-pixel copy.

- **Scoreboard and menus:**
  - Every team's picture is in one texture (slot 6), at 128, 64 and 32 pixels.
  - Each logo is drawn from the copy closest to its size on screen, so small ones don't shimmer and big ones stay sharp.
  - Logos drawn bigger than 128 pixels use the 256/512 copies.
- **Apartment:** the jersey on the door and the framed jerseys in the man cave show your full-resolution logo.
- **Jerseys and centre ice in a game:**
  - The two teams' logos are kept at 512, 256, 128, 64 and 32 pixels.
  - Each frame the closest size is picked: never stretched (so never soft), and never shrunk more than 2×, so there's no sparkle.
- **Card portraits (Ultimate Team, menu heroes):** the crest on the chest is drawn finer (32×32 grid, up from 18), built from a 128-pixel copy.

**Note:** during play, a crest on a player in the normal camera view is only about 15–30 pixels wide on the Vita screen, so fine detail like small text can't show there. It does show in close-ups, replays, the apartment and the menus.

**Test mode (PC build):** `chl_host portcrest FILE TEAM` draws a card portrait's chest close up, with the 2D logo at three sizes.

Unchanged: scoring (734 goals over 150 games) and frame time. Memory-checker runs are clean.

## Android (Retroid Pocket 6 and other Android handhelds)

CHL 2026 now builds for Android as well as the Vita, from the same code. Every mode is in, apartment included, with the same saves format. The Vita build is unchanged.

### Getting the APK
- On every push, GitHub Actions runs **Build Android** (`.github/workflows/build.yml`).
- Download it from the repo's **Releases** (the front page, right side): *CHL 2026 build N* → tap `CHL2026.apk`. Or open
  the run and download **CHL2026-apk** from its Artifacts section, then unzip it.
- The data pack is inside the APK: there's nothing else to copy onto the device.
- The first time, allow your file manager or browser to install unknown apps.
- Every APK is signed with the same key (`android/chl2026.keystore`), so a new build installs over the old one and keeps your data. The key's password is in `android/app/build.gradle`; it isn't a secret, it only keeps updates working.

### First start
- The game asks for **All files access** once. Allow it and restart the game.
- Your data folder is then `/storage/emulated/0/CHL2026/`, which any file manager can reach. It holds saves, `logos/` for your own team logos, `music/` for your own songs, and `looks.txt`.
- If you don't allow it, the game uses its own folder (`Android/data/com.chl2026.game/files/`). Anything saved there moves over by itself once you do allow it.

### Controls
The Vita's buttons map by position:

| Vita | Pocket 6 |
|---|---|
| Cross (X) | bottom face button |
| Circle (O) | right face button |
| Square | left face button |
| Triangle | top face button |
| L / R | L1 / R1 (L2 / R2 work too) |
| d-pad, both sticks, START, SELECT | the same |

- The touch screen works in the menus, as on the Vita.
- Android's Back button acts as Circle, so it never closes the game.
- Hold START + SELECT to quit.

### Picture and speed
- The game draws at the screen's full resolution: 1920 × 1080 on the Pocket 6, twice the Vita's in each direction, with 4x MSAA.
- **Frame rate:** a 60 FPS cap by default. *Settings → Display → 120 FPS* unlocks it, up to the screen's 120 Hz.
- The game's movement and physics follow the real time between frames, so play is the same at 30, 60 or 120. Test games at all three speeds score alike.

### How it's built
| File | What it does |
|---|---|
| `cpp/src/platform_gles.cpp` | The renderer: OpenGL ES 3 with one small shader (vertex colour × texture, like the Vita's pipeline). The game's vertex arrays go to the GPU as they are; the rink, crowd, nets and apartment live in GPU buffers, sent once. |
| `cpp/src/android_main.cpp` | Window (EGL), gamepad and touch, sound (AAudio), the soundtrack's MP3s (Android's own decoder), files packed in the APK (`apk:/...`), your data folder, frame pacing. |
| `android/` | The Gradle project, `MainActivity.java` (full screen, keeps the screen on, asks for files access), icons. |

**PC check of the Android renderer:**

```
cmake -S cpp -B build-gl -DHOST=ON -DGLCHECK=ON
cmake --build build-gl
```

This builds `chl_glcheck`: the same test modes as `chl_host`, but drawn by `platform_gles.cpp` through Mesa, offscreen at 1920 × 1080.

**Next, if you want it:** sharper text (a higher-resolution font atlas), then the bigger upgrades the Pocket 6 has room for: per-pixel lighting, real shadows and ice reflections, more detailed players and crowd.

## Android: the data pack and the new player bodies

### The data pack

The big extras (about 20 MB). **The APK carries the pack inside it** (Dec 2026): GitHub builds the pack
(`tools/make_pack.py`) and puts it into the APK's assets, so there's nothing to install, and every new APK brings the
pack that goes with it. A pack left in `/storage/emulated/0/CHL2026/pack/` from before is no longer needed (you can
delete it); the game only falls back to it for an APK built without a pack of its own.

`log.txt` in the data folder says `data pack: pack 4 in use (built into the app)` when the game has found it. The game
and the pack must match: a game that wants pack 4 won't use an older one, and the log says which it has (`pack version
3, this game needs 4`). Players then fall back to the simpler built-in look.

**What's in it:**

| File | What it is |
|---|---|
| `font.png` | The font at twice the size, for crisp text at 1080p. Every letter is in the same place, so the game's letter table still fits. |
| `arena.png` | The crowd, boards, ads and ice drawn again at twice the size, by the same drawing code. |
| `player.png` | The jersey cloth, numbers, letters and gear drawn again at twice the size. |
| `skater_body.bin` | The sculpted skater body (see below). |
| `pack.txt` | `CHL2026 PACK 1`. The game checks this before it uses anything in the pack. |

**How it's handled:**
- Everything in the pack is optional. With no pack, or a pack of the wrong version, the game runs on what's built in. A missing file just falls back on its own.
- The Vita never reads it.
- **First game after installing:** a short pause at the start while the large textures load.
- **Rebuilding it:** `python3 tools/make_pack.py OUTDIR` (needs Pillow, numpy, scipy and scikit-image).

### Sculpted skater bodies (needs the pack)

Skaters on Android are now one continuous sculpted body instead of separate tubes and boxes:
- the jersey over shoulder pads and chest, with the hem hanging over the pants;
- hockey pants with hip pads, thigh guards and two pant legs;
- socks over knee caps, shin guards and calves;
- loose sleeves with elbow pads.

**How the body is built** (`tools/make_bodies.py`):
- It's sculpted as a distance field: rounded shapes blended into each other.
- The surface is made with marching cubes, then smoothed.
- Each point is tied to the game's own skeleton. The weights are spread over the surface so knees, hips, elbows and shoulders bend smoothly.
- The kit stripes (hem, collar, elbows, socks) are cut into the mesh along their exact lines, so their edges are clean.
- Shading in creases (armpits, under the hem, behind the knees) is baked in.
- The crest, back number, name, V-neck and sleeve numbers are pinned to the surface, so they move with it.

**How it's drawn:**
- Each frame, the body is posed from the joints the game already works out: torso, hips, knees, ankles, shoulders, elbows, wrists.
- It comes in three detail levels picked by on-screen size: about 24,000 triangles for close-ups, 9,700, and 4,700 for far players.
- Card portraits use the middle level.
- The head, the gloves, the skates and the stick are still built by the game. They were already modelled in detail.
- Without the pack, skaters are drawn the old way.

**What changed:**
- The skater jersey no longer swings as cloth. The goalies' jerseys still do.
- Scoring is unchanged: rendering never touches the game itself.

### Finer gear and goalies (Android, no pack needed)

Every round part has more sides when close, and limbs curve smoothly through their joints.

**Skaters:**
- **Gloves:** four padded finger rolls curled around the stick, a thumb along the shaft, and the padded back of the hand.
- **Skates:** a sculpted boot (heel cup, ankle collar, toe cap), a padded tongue, criss-crossed laces, the white holder on its two towers, and the steel with its bright runner.

**Goalies:**
- The jersey, pants, sleeves, pads and mask are built about 1.5× finer.
- The cloth jersey and the puck collisions are unchanged, so what you see is still what stops the puck.

**PC tests:**
- `CHL_HQ=1` turns these finer models on.
- `CHL_PACK=1` reads a pack from `CHL_DATA/pack/`.
- The OpenGL ES check build is `chl_glcheck` (`-DGLCHECK=ON`).

Memory checks are clean. The 150-game scoring test is unchanged at 734 goals.

## Android: sculpted goalies, new cloth, joints that bend properly

Android only (with the data pack); the Vita is unchanged.

- **The goalie has a sculpted body too** (`goalie_body.bin` in the pack). It is built from the same measurements as the drawn goalie: chest protector, jersey, pants, pant legs and the sleeves over his arm protectors. So the puck still hits exactly the same shapes, and scoring is unchanged (150-game check: 734 goals, 22 challenged, 17 overturned).
- **Clean colour edges.**
  - The yoke, the hem stripes and the sleeve stripes are cut straight into the mesh.
  - Where two pieces meet (sleeve and shoulder, jersey and thighs, pant legs and shorts), the edge is cut where the two shapes are equally near, so it no longer follows the build grid.
- **Skinning.**
  - Bodies now bend with dual-quaternion skinning, so elbows, knees and hips keep their volume instead of pinching.
  - Each point follows only its own side's arm or leg. In the middle (crotch, small of the back) the weight goes to the body, so deep strides no longer tear the pants.
- **Cloth, redone.**
  - The loose parts are simulated: the jersey from the waist down, the sleeves under the arms, and the goalie's jersey.
  - It pushes out over thighs, arms and pads and never sinks into the body.
  - Each frame the cloth is smoothed as one sheet, and how far it can swing is capped, so no single point can spike out.
  - It only runs for players big enough on screen to see it move.
- **Cost on a desktop CPU.** Normal play 1.3 ms per frame, the same as before. Close-camera faceoffs about 3.7 ms.
- **Still to do.** The goalie's jersey stops at the top of his thighs instead of draping over them, and the inside of a sharply bent elbow can fold a little.

## Bigger goalies

The net in this game is drawn about a third bigger than a real one (8.2 ft wide, 5.3 ft tall), but the goalies were drawn at real-life size. So they looked lost in it. They're now a quarter bigger (`GSCL` 1.38 → 1.72 in `sk_draw3d.cpp`) and fill the net the way a real goalie does. This applies on both the Vita and Android.

- **Hit shapes:** the puck still hits exactly what you see. The hit shapes grow with the drawn body.
- **Ice contact:** skate height and the bottom edge of the pads don't grow with him (`G_ICE`). Neither does knee height in the butterfly. Otherwise his pads would ride up off the ice and leave a hole along the ice under his knees.
- **Scoring:** goals are harder to come by. The 150-game check went from 4.89 to 3.74 goals per game (561 goals; it was 734).

## Android: real faces (the sculpted head)

Android only, with the data pack; the Vita keeps its own heads.

- **One sculpted head** (`head.bin` in the pack, made by `tools/make_heads.py`). Its features:
  - a skull, brow ridge and eye sockets;
  - eyeballs with real irises (seven eye colours) under lids;
  - cheekbones and a jawline;
  - a nose with a bridge, a tip and wings round the nostrils;
  - full upper and lower lips, a chin, and modelled ears.

  The skull is the game's own head shape, so hair, helmets and the goalie's mask fit exactly as before.
- **Every player still looks different.** All of his dials change the actual shape: jaw, chin, cheeks, nose (length, size, width), squareness, chin width, head width, ears. The face type sets nose and lip size too.
- **Expressions** move the face itself:
  - a smile lifts the mouth corners and bunches the cheeks;
  - a smirk lifts one side;
  - a scowl drops and draws in the brows and presses the lips.
- **Eye shapes** (almond, round, narrow, hooded, deep-set, upturned, downturned) open the lids to that shape. A smile lifts the lower lids too. The lids' edges roll in to meet the eyeball, with lashes along the top.
- **Skin is painted over the sculpt:**
  - warm cheeks, nose and ears;
  - lips with a cupid's bow, nostrils, lid creases;
  - pores, tinted to every skin tone.
- **Facial hair and marks:**
  - Stubble, full beards, goatees, the playoff moustache and chinstraps are in his hair colour now.
  - Freckles, the old scar and lines of age are kept.
  - The seven brow styles are painted hair, moving with his expression.
- **When it's used:** close up (menus, cards, the creator, the camera up close, through the goalie's cage). Faraway players use the old head, which is cheaper and looks the same at that size. The head's pictures load with the rest of the pack.
- **Textures:** two new texture slots (8, 9) with mipmaps on Android.
- **Tests:** `chl_host headturn DIR` shows one head turned from the front round to the back.

## Android: cleaner faces, and many more face shapes

- **Twelve face structures** (Vita and Android). The new ones are ANGULAR, BABYFACE, HAWKISH, BOXER and HEAVYSET, alongside AVERAGE, SQUARE, NARROW, ROUND, LONG, BROAD and CHISELED. Pick them in the creator. CPU players are spread over all twelve, so the league's CPU players will look different from before.
- **Thirteen new dials on the sculpted head** (Android), on top of the old ones (jaw, chin, cheeks, nose, squareness, chin width, head width, ears):
  - eye spacing, eye size, cheekbones, brow ridge, face length;
  - a hump on the nose, an upturned nose tip, a flat boxer's nose;
  - mouth width, upper lip length, forehead slope, gaunt cheeks, a cleft chin.

  Each structure sets them, and every player's own number moves each one a little, so no two CPU players share a face.
- **Cleanup:**
  - smoother skin with less noise;
  - no crease across the forehead;
  - a rounder crown and back of the skull;
  - more detail under the jaw;
  - the seam at the back of the head blended;
  - real ears (rim, inner ridge, bowl, lobe);
  - softer edges on stubble and beards;
  - a proper moustache and rounded goatee.

## The Vita is retired; the skater rebuilt from scratch (Android)

**The Vita build is gone.** These were removed:
- the VPK workflow;
- the Vita platform code (`platform_vitagl.cpp`, `vita_sys`, `sce_pad`, `mus_vita`);
- `vita/` and its CMake section.

The game is now Android, plus the PC test build (`-DHOST=ON`).

**A new skater** (`skater3.bin` in the pack, made by `tools/make_skater.py`) replaces the old procedural one and the earlier sculpted body.

- **Realistic modern NHL proportions and gear:**
  - a fitted jersey, square over the shoulder pads, hanging straight to a three-stripe hem over the breezers;
  - sleeves over elbow pads, with stripes below the elbow and a trimmed cuff;
  - breezers wide at the hip pads, with a thigh guard and a short leg with a trimmed hem;
  - socks over the shin guards (knee cap, shin shell, calf) with two stripes;
  - a collar with the V-neck lace.
- **A real rig.** Twelve bones: pelvis, chest, clavicles, upper arms, forearms, thighs, shins.
  - The pelvis takes a third of the chest's lean, so the belly bends instead of hinging.
  - The clavicles follow the upper arms a third of the way, so raised arms lift the shoulder pads.
  - Limbs are framed by their bend axis, so knees and elbows never roll round.
  - Every point follows up to four bones by dual-quaternion blending, weighted by each joint's bend plane, so creases are clean.
  - The bind pose has arms and legs clear of the body, so nothing webs or tears when he moves.
- **Cloth.** The hem and the cloth under the arms sway on one spring per skater. There's no per-point cloth to spike.
- **Gear:**
  - gloves with a flared cuff, gauntlet, finger rolls closed round the shaft, a thumb and a palm, turned with the back of the hand forward;
  - skates with boot, toe cap, heel cup, tendon guard, tongue and laces, a white holder and steel;
  - a new helmet shell (`helmet.bin`) with an ear hole, rear adjuster, ridge and vents. The visor and chin strap are the game's own.
- **Detail levels.** Four for the body, three for the gloves, skates and helmet.
- **Cost.** On a desktop CPU, normal play costs about 2.5–3.3 ms a frame (the old skater was 1.4).
- **What's unchanged.** The goalie still uses `goalie_body.bin`. The old skater code stays as a fallback for when the pack is missing.

## Skater: PS2-style fixes (neck, holes, faces)
- **Neck:** the head sits 0.09 body-units lower, down on the shoulders. The jersey now rises into a neck guard in the collar colour, so there's no bare neck showing. The proportions follow the PS2-era NHL look: a broad, padded upper body with a compact head.
- **See-through holes:** two causes, both fixed.
  - Triangles are now back-face culled by their real face normal, not the averaged vertex normals. The old way made edge-on cloth, stripes and folds vanish.
  - Where a band cut split one triangle, its neighbour is now split at the same point. The old cuts left hairline cracks (T-junctions) along stripes and seams. This affects the skater and goalie meshes.
- **Faces:**
  - Narrower eye openings and less exposed white, with darker sclera and matte eyes (no glassy shine).
  - A slightly focused brow on everyone, plus darker upper lids and a shaded brow area.
  - Deeper ambient occlusion and softer, less red lips.
  - Brows that thin out at the edges.
- Checks: scoring unchanged at 561 goals in 150 games; the ASAN runs are clean; in-play frame time is 2.4 ms on the host.

## The players from a real human model (BaseHuman)
The skaters' bodies and every player's face are now built from **BaseHuman**, a rigged human: 278k points, a 60-bone skeleton, skin weights, eyes and teeth. It was made with ManuelBastioniLAB, so it is AGPL-3, which is fine for this personal project. `tools/import_human.py` reads the FBX once into `tools/data/basehuman.npz` (5 MB); the pack builder uses that file, so the FBX isn't needed again.

- **Skater body (`tools/human_body.py`, `make_skater.py`)**
  - The human is posed into the skater's crouch using his own skin weights. Each of his bones takes the place of the matching game bone and is stretched to the game's limb lengths.
  - The kit is built over him: the jersey, sleeves, breezers and socks are his skin pushed out by the gear's thickness. That thickness is about 0.075 at the torso, arms and shins and 0.14 at the thighs.
  - This is blended about 75/25 with the old drawn shapes, and the pads (shoulder caps, chest protector, hip pads, thigh guards, knee caps, shin shells, elbow pads, collar) sit on top. The chest, shoulders, arms, hips and calves follow a real body. The jersey still hangs straight from the belly, and the breezers stay boxy.
  - The jersey ends at a hem all the way round: above it on his torso and inside both hips' bend planes, so it never runs onto his thighs in the crouch. The hem stripes keep their width at the front too.
- **Head and face (`tools/human_head.py`, `make_heads.py`)**
  - The rays of the head grid now find his real skin. Each ray takes the outermost skin triangle it crosses (exact ray-triangle tests, about one second).
  - His face, cheeks, jaw and ears are his own. Behind the ears, the game's old cranium is blended in, so hair, helmets and the goalie mask still fit.
  - His lids are closed over his eyes in the mesh and the game opens them as before. The eye-shape table now scales with his eyeball (0.065, against the old 0.05).
  - His own ears replace the sculpted ones: cut where they meet the head, thinned by clustering to 3.8k and 1.2k triangles.
  - The skin painting (brows, beards, marks, cheeks) is placed on his face through a smooth warp. The warp maps his features (nose tip and wings, mouth line and corners, chin, brows, eyes) onto where the old painting expects them. The rest of his face is pinned so it only moves in and out.
  - His lips, nostrils and the creases by them are painted straight onto his own shape (`paint_lips_human`).
  - All 28 face dials and expressions still work.
- **Visor**: his nose stands further out than the old sculpt's, so the visor now angles out at the bottom (0.5 at the bottom, 0.45 at the top, when the pack's head is loaded).
- **Goalie**: keeps the big gear body; the human shape underneath would only have made him smaller. He gets the new head under the mask.
- **Fallback**: set `CHL_SCULPTED_HEAD=1` when building the pack to get the old sculpted head back.
- **Checks**: scoring unchanged (561 goals in 150 games); the ASAN runs (faces, skcloth, celeb, gstance, headturn, utview) are clean; in play averages 2.1 ms, p99 3.8 ms; the pack builds in about 1 minute.

## The faces from "Human head" (ADAMA)
Every player's face now comes from a dedicated head model, which is better than BaseHuman's head. BaseHuman still makes the skaters' bodies.

- **Credit (CC-BY-4.0):** this work is based on "Human head" (https://sketchfab.com/3d-models/human-head-41319c63c3d34f7ea6b04bf2b8c092f1) by ADAMA (https://sketchfab.com/tnshwsh), licensed under CC-BY-4.0 (http://creativecommons.org/licenses/by/4.0/). The credit is also in `tools/data/head_credit.txt`.
- **Data:** `tools/import_head.py` reads the glTF into `tools/data/head.npz` (18k points, 36k triangles, 330 KB).
- **How it's fitted:**
  - Scaled chin to crown into the head frame and made 10% narrower, so it sits in the game's helmets.
  - The eyes are found on the mesh: the eyeballs' fronts between the lids, with the centres one eyeball radius (0.055) behind. The face is placed so the eyes sit where they did before.
  - The ears are cut off where they stand out from the skull and drawn as their own mesh.
  - Brows are painted level, the same height over the eyes as before.
- **Everything else is as in the section above:** the outermost-skin ray grid, the game's cranium behind the ears, lips and nostrils painted on his own shape, and all 28 dials and expressions.
- **Fallback:** without `head.npz`, or with `CHL_BASEHUMAN_HEAD=1` set when building the pack, the faces come from BaseHuman as before.

## Faces: cleaner and more varied
- **The face dials, rebuilt on this head** (`human_head.deltas_head`). Every dial and expression is now placed by this head's own features: its eyes, nose (bridge, tip, wings), mouth line and corners, lips' borders, chin, jaw angle and cheekbone. The old offsets were built for the sculpted face and only warped onto this one, which made lumps, creases and a stretched mouth.
  - Each one is a broad, smooth offset, so it stays clean at full strength in both directions.
  - The jaw, chin and face-length dials leave the neck's cut and the throat in place, so the head still meets the game's neck.
  - Three new dials (31 offsets now): **fullness** (cheeks low, jowls, under the chin), **heavy jaw** (its angle out and down, chin forward) and **lip thickness**.
  - Stronger where it shows: jaw width, chin, cheeks, nose prominence, face length, head width.
- **Twelve builds re-tuned** with the new dials. Round, babyface and heavyset are fuller; square and boxer have heavy jaws; narrow, angular and chiselled are leaner.
  - A player's own spread round his build is wider (±0.65, ±0.75 on the fine dials), so no two players share a face.
- **Eyes**
  - More open (the eye-shape table up about 20%).
  - The lids' edge is now soft across a couple of grid points, so the line is smooth, not stepped.
  - The grid is finer from the chin to the brows (161 rows instead of 129, with the densest rows through the eyes and lips).
  - Smaller irises (a real 12 mm against the ball) and a warmer white.
- **Brows**
  - Placed level and a man's shape: low at the head, the tail lifted a touch. The old look was worried, with the inner ends high.
  - Painted with hair streaks along them, with a rounded head and a fine tail.
- **Ears**
  - The whole ear is now found (rim, lobe and the flap in front), inside an oval round the rim and standing off a skull fitted to the skin around it.
  - Its cut edge sinks into the head, so there's no ragged seam, and it keeps its own width (the head is narrowed, not the ears).
  - The ear's shadow no longer darkens the head behind it.
- **Smaller fixes**
  - The crown is wholly the game's skull, so there's no pinch at the top where the grid's columns meet.
  - The thin dark line down the back of the head is gone. It came from the empty black corner of the skin picture bleeding into the seam.
  - Beards and moustaches keep off his real lips (found on his own face).
  - A shave's edge on the cheek fades out instead of stopping at a line.
- **Checks**: the ASAN runs (faces, headturn, celeb, utview) are clean; scoring is unchanged (561); in play averages 2.2 ms (p99 4.3).

## Be a Pro: new player creator
Creating a player is now two screens.
- **Step 1, your look** (`pronew`)
  - His face fills the left of the screen, large and lit, inside a framed stage.
    - L/R (or the arrows under him) turn his head 45° at a time; he sways a little on his own.
    - The helmet button shows how he'll look in his gear.
  - The options are a column on the right: skin, face, structure, hair, hair colour, brows, eyes, eye colour and expression. Each has < > buttons.
  - **RANDOMIZE** rolls a new face. **FINISH** moves on; BACK (O) leaves without making him.
- **Step 2, the player** (`proinfo`)
  - Your whole skater stands on lit ice in a red jersey with your number, at ease: up straight, his top hand on the knob of his stick (planted on the ice straight out in front of him), the other arm at his side. He shifts his weight slowly from one skate to the other, breathes and glances round.
  - A plate under him shows his name, number, position and shot.
  - On the right: name (opens the keyboard), jersey number (±1, ±10), position (centre, left or right wing), shoots and difficulty.
  - **START CAREER** stays greyed out ("NAME HIM FIRST") until he has a name. BACK (O) returns to his look with every choice kept. Cancelling the keyboard restores the old name.
- **Under the hood**
  - `sk3SkaterPreview` draws a full skater for a menu with the game's own 3D body, kit and head.
  - The idle animation is in `drawSkater3`, used only while the menu's portrait flag is on, so in-game skaters are unaffected.
  - `plat_clip3d` clips 3D drawing to a box (GL scissor), so the big face can't spill out of its stage.
- **Checks**: `proflow` and the new `creator` test step through both screens (keyboard, cancel, back, start). The ASAN run of `creator` is clean.

## Skaters: real grip, NHL stance, bigger heads
- **The grip, as NHL players hold a stick**
  - A left shot now has his **right** hand on the knob and his left hand down the shaft (a right shot the other way). Before, the top hand was on the blade's side and the other arm reached across his body.
  - Every camera in the game draws the world mirrored (its right is up × forward), so a skater's local +y shows as his right on screen. The goalie's frame and the backhand rule already used this; the skater's stick side now does too. A "shoots left" player carries his blade on his left as you see him.
  - The top hand holds the knob by his hip, with an inch or two of taped butt end showing (it used to stick up about 7 inches above his glove, as an open tube).
  - The stick is drawn at its real length (about 56").
  - The bottom hand goes as far down the shaft as his arm reaches. That's about a third of the way down when gliding and the middle at full stride, around knee height. The coaching rule is a forearm or more below the top hand. Before, his arm couldn't reach the stick and the glove floated off it.
- **The stance**
  - Deeper, as players skate: about 30° forward gliding and nearly 50° in full stride, knees bent until they're over his toes.
  - His shoulders turn and dip toward his stick side so the bottom hand can reach. His head stays square and looks up the ice.
- **Bigger heads**: a skater's head is 1.25× its old size. He stood about 10 helmets tall and his shoulders were 3.6 helmets wide; now it's about 7.5 and 2.4, like a padded NHL player.
- **Gloves**: the pack's glove model was built in a box narrower than its cuff, so the cuff's sides were cut off. It showed as open white slivers round the wrist in close-ups. The cuff is now drawn round and closed, in the glove's colour with a stripe and a roll of trim at its mouth, wide enough to go over the sleeve. The data pack is unchanged.
- **Be a Pro's player screen**: a new standing pose (see above). Right shots are shown turned the other way, so his top hand faces you.
- **Checks**: a `celeb` render (sticks up, the pile at the boards), the stance from six sides and skating (`skcloth`), and the creator. ASAN runs of `creator` and `skcloth` are clean, and scoring is unchanged (561 in `games 150`).

## Sweaters and gloves like the NHL's (data pack 2)
These need the new data pack: install it with the new APK (see "The data pack" above; APKs now carry it).
- **The sweater's cut.** Like the NHL's current sweaters. Each part of the skater is now its own colour slot in the pack, cut along exact lines (`tools/make_skater.py`):
  - **Yoke:** over the shoulders and a third of the way down the upper arm. Its edge runs above the crest in front, curves down toward the armpits, and rises over the nameplate behind. A stripe runs along it.
  - **Elbow stripes:** wider, in three bands (stripe, third colour, stripe) just below the elbow, then the forearm, then a band at the cuff.
  - **Hem stripes:** wider, in three bands.
  - **Collar:** with a V notched down the front.
- **Three styles,** set per team in the game (`kitDesign`):
  - **Classic** (like Vancouver's skate sweater): the body's colour all over, striped at the elbows and hem.
  - **Yoke** (like Florida's remix): a dark yoke edged with the stripe colour; the collar and forearms dark too.
  - **Contrast:** the yoke in the stripe colour, edged with the third colour (like Buffalo's gold shoulders). A team whose stripe is white goes classic instead.
  - Florida is yoke and Vancouver classic; the rest follow a hash of their abbreviation. Road whites use the same cut.
  - Your Be a Pro player wears the yoke style: red with a black yoke and white trim. The face screen's shoulders match it.
- **The collar.** The V is an insert in the body's colour on yoked sweaters, laced with an X in the collar's colour. The league's shield sits at the top of the V: CHL in white on a black shield with a silver rim, where the NHL's would be. The back number and the nameplate moved down a little to sit under the yoke.
- **Gloves, rebuilt** after real Bauer, CCM and Sherwood gloves:
  - a wide cuff over the sleeve, a little flared, with a roll of the trim colour round its mouth and the maker's panels on its sides
  - the backhand in puffy padded pieces, two across and three down
  - four big finger rolls, each in three padded pieces, curled round the shaft
  - a two-piece thumb with its lock, and a leather palm
  - The old glove was built in a box narrower than its own cuff, which left the cuff's sides open. The new one fits its box, so the game no longer draws a cuff of its own.
- **Checks:** renders of the creator, the stance and skating (`skcloth`) for Florida, Buffalo and Vancouver, and a goal celebration. ASAN runs of `creator` and `skcloth` with the new pack are clean, and scoring is unchanged (561 in `games 150`).

## More sweater styles, smaller gloves (data pack 3)
Install the new data pack with this APK: pack 2 won't load.
- **Every stripe set in narrow bands.** The hem's and the elbows' stripes are each cut in six narrow bands (about .8" each), the socks' in five, and the upper arm is a slot of its own. Every band can take any colour, so one cut makes many sweaters.
- **Fourteen styles,** each written as a row of letters in `STYLES` (`sk_draw3d.cpp`): `J` the body, `S` the stripe, `T` the third colour, `D` dark, `K`/`L` a darker and lighter tone of the body.
  - classic: three wide bands
  - yoke: dark yoke edged in the stripe, dark forearms
  - contrast yoke: the yoke in the stripe colour
  - twin: two thin stripes with the body between
  - wide band: one broad band
  - bordered: a broad band edged in the third colour
  - triple: a trim band between two stripes
  - tonal: tones of the body's own colour, like a modern third sweater
  - dark sleeves: dark sleeves striped in the body's colour
  - shoulder caps: a dark yoke with no edge
  - minimal: plain hem, one elbow band
  - retro: thin, gap, broad, gap, thin
  - yoke twin: a dark yoke with two thin stripes
  - contrast sleeves: the sleeves in the stripe colour
- **Which club gets which.** Florida is yoke and Vancouver classic. The rest follow a hash of their abbreviation, and half the clubs lead with their third colour instead of their stripe. Every pair of colours is checked, so a stripe, a yoke's edge or the laces never vanish into what's under them.
- **Road whites.** These use the same style with the team's colours. A tonal style on white uses the stripe and third colours instead.
- **Gloves.**
  - The whole glove is 82% of its old size. The sleeve under the cuff is only about .14 round, so the cuff still covers it.
  - Gloves are always the club's dark colour (its pants', else its sweater's, else near black). A black sweater's light-grey contrast colour no longer turns its gloves grey.
- **The number and name on the back** now ride on the chest bone. When the player stands straighter than the crouch the pack is built in, as on the Be a Pro player screen, they stand off his back a little instead of sinking into it. In a game they sit as before.
- **Shoulder numbers** take their colour from what's under them: the yoke where there is one, else the upper arm.
- **New test:** `chl_host kits DIR` draws every club standing, eight to a page, home on top and road below, with each style's name.
- **Checks:** `kits`, `skcloth` (Rangers), `creator` and `celeb` render as they should. ASAN runs of `kits`, `creator` and `skcloth` are clean, and scoring is unchanged (561 in `games 150`).

## The goalie rebuilt: one-piece stick, bending pads, painted masks (data pack 4)
Install the new data pack with this APK: pack 3 won't load.
- **The stick is one rigid piece.** The old one was built the Vita way, with the blade kept on the ice and the paddle bent to reach his hand. Now the stick is a fixed shape (paddle, shaft, knob and blade at a 58 degree lie) carried by the blocker hand.
  - In his stance the paddle runs down from the blocker and the blade sits flat in front of the five-hole.
  - On a poke it reaches out along the ice. On a high blocker save the whole stick comes up and the blade leaves the ice.
  - The puck hits the same paddle, shaft and blade boxes that are drawn.
  - Sticks are dark or light by club, with a maker's panel up the paddle in the club's colours and white tape on the blade.
- **Pads bend at the knee.** Each pad is two pieces: the shin part along his shin, and the thigh rise strapped to his thigh above the knee.
  - Standing, the bend is slight.
  - In the butterfly the thigh rises turn almost straight up and meet in the middle, sealing the five-hole, while the pads lie flat along the ice either side with their faces to the shooter.
  - The puck, the cloth and the shadows all use the same two pieces.
- **Masks in the club's colours.** Each club gets one of four classic designs:
  - a sweep: a band back along the jaw, edged, with a stripe over the crown
  - two-tone: the crown and jaw in different colours with a pinstripe between
  - teeth: a light shell with the club's colour rising from the jaw in points
  - racing stripes over the top
  - The club's crest is on both sides. Some dark masks get a black cage.
  - The throat guard is clear, the way real ones are, instead of a white square.
- **The goalie wears his club's sweater design,** the same as the skaters: the six hem bands, six elbow bands, the upper arm, forearm, cuff, and the yoke with its edge stripe. The yoke is cut along one straight line round his body and both sleeves, so its edge no longer zigzags at the shoulder. The collar has the V insert, the laces and the CHL shield.
- **Squarer chest protector.** The chest is flatter at the front and the shoulders are carried out high and level before they turn in to the collar, so he looks broad and square instead of round. The puck hits the same shape.
- **Scoring:** goalies stop a little more now, because the stick actually covers the five-hole. A 150-game test gave 3.41 goals a game (was 3.74) and a .925 save percentage.
- **Checks:** close-ups of the stance, butterfly, poke and high saves for several clubs. ASAN runs of the stance poses, `gflap` and `celeb` are clean. The full `make_pack` builds pack 4.

## Livelier goalies: whole-body saves, the stick turns in his hand, crease shoves and pokes
No new data pack: pack 4 is still the one.
- **The stick turns with his hand.** The blocker hand used to keep one fixed angle wherever it went, so a high blocker save slid the whole stick straight up with the blade level.
  - Now the wrist rolls with the forearm (measured from where it sits in his stance), and the blocker board and the stick turn together.
  - On a high blocker save the stick swings out and the blade tips off level.
  - It turns only as far as it can without the blade going through the ice.
- **Saves use his whole body.**
  - His hips shift toward the shot off the far skate, and his spine bends toward it (more for a high one).
  - His chest leans in, his shoulders turn so the reaching side comes forward, and the other arm swings out for balance.
  - The body overshoots a touch and settles after the hand gets there, then eases back to his stance instead of returning at a constant speed.
- **His eyes are on the puck.** His head turns to the puck and tips down to it on the ice. On a save it turns to where he reads the shot going.
- **He stays alive between saves.** He's set on his toes with a small bounce and his hands keep working. Small position adjustments now show as little shuffle steps.
- **He gets set.** When a shooter in front of him winds up or fakes, he drops a little lower, gets his chest over his knees and his hands out front, and stops bouncing.
- **The snag.** When he holds onto a glove save, the glove comes in to his chest and then up and out to show it.
- **No one skates through a goalie.** He has a body on the ice: an oval about his skates, wide across his pads and wider when he's down. A man who runs into him stops against his pads and slides off around him.
- **The shove.** One of theirs parked in his crease without the puck, or right on top of him at its edge, gets the blocker or the glove in the chest and is pushed back out. A bigger goalie shoves a little harder. If it's you: "SHOVED OUT OF THE CREASE".
- **Pokes near the crease.**
  - A carrier who comes in close gets poke-checked more often (about twice as often inside 4.4 ft), including from the side, and a little more successfully.
  - A loose puck at his feet with one of theirs coming for it gets poked away to the corner.
- **Goalie interference** now goes by the goalie's body: driving into his pads is contact, and standing against them in his crease is being in his way. A man just beside him is a screen.
- **Scoring kept where it was.** Leaning into the shot really does cover more net, because the puck hits the body that's drawn. Leaning cost about 0.4 goals a game, so the goalie's base shot read came down from .625 to .53. Two 150-game tests give 3.65 and 3.59 goals a game (about a .921 save percentage), close to the 3.74 before this goalie work. Goalie-interference reviews overturn about as many goals as before.
- **New tests:**
  - `chl_host gsaves DIR` shows saves to each side, high and low, and one at the chest, each caught at five moments.
  - `chl_host gcrease DIR` shows the shove, a skater driving straight into him, and walk-ins for the poke.
  - `gstance` takes `CHL_GFLASH` (the snag) and `CHL_GSET` (a shooter winding up).

## The broadcast look: a closer camera, real-looking ice, glass you can see, a TV grade
No new data pack: pack 4 is still the one.
- **BROADCAST camera (the new default).** It's lower than the old camera (30 degrees down instead of 38) and about two thirds as far away.
  - The players are much bigger, and the far boards, glass and crowd show across the top of the picture the way TV shows them.
  - It follows the puck across the ice more, and leans a little toward the middle when the play is along the boards.
- **Three cameras in Settings and the pause menu:** BROADCAST, CLASSIC (the old low camera) and HIGH (overhead). An older save's HIGH stays HIGH, and LOW becomes BROADCAST.
  - The camera and textures settings were never actually loaded back from the save: a comment had swallowed that line in `save.cpp`. They load now.
- **Same cost as before.** Closer players would get the finer meshes (body, head and helmet levels, the finer gloves and skates), which doubled the CPU time per frame.
  - On the broadcast camera, detail goes by 0.6 of the on-screen size (`g_detK`).
  - `perf` in play: 11.1 ms a frame, the same as the classic camera.
- **The ice.**
  - It's a cool grey-white instead of paper white, so the skate marks show.
  - The marks are finer and come in two layers: bright cuts, and over them the same marks turned and darker, the crisscross of a game's skating.
  - The lines and creases are painted under the ice, with a little frost over them, so they're softer.
- **Contact shadows.** Every skater, goalie and official has a soft dark patch around his skates, where his body blocks the roof's light, so he stands on the ice instead of floating over it.
- **The glass.**
  - Stanchions hold it about every 8 ft around the rink: a pale upright with the panel gap beside it.
  - The glass's top edge catches the light.
- **Players lit by the rafters.** The overhead light does more of the work and the fill from the camera less, so shapes read round, the way arena light models them.
- **The grade** (Android renderer, 3D only; menus and the HUD are untouched):
  - a little haze at the far end of the building, so the play stands out in front of it
  - a gentle S-curve in the darks and middle tones, with the brightest whites rolled off instead of clipped
  - a touch more colour, cool shadows and warm lights
- **New test:** `chl_host vis DIR [frames]` captures a quick game as you'd see it: the faceoff, then play at the frames given. `CHL_CAMMODE=0/1` picks the camera for tests.

