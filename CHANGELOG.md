# Changelog

What each release added, changed and fixed, newest first. Releases are git tags; each one's game
carts and desktop and Android builds are on its GitHub release. Entries name the game they touch.

## 0.46.12

- BikeMesa’s Downtown Mesa course now features the official Mesa Synth logo
  and “MESA SYNTH TONIGHT” on The Nile’s marquee. The theater keeps its
  painted name, 1924 date and Egyptian crest.

## 0.46.11

- BikeMesa removes the checkerboard on the mountains near the start of
  Red Rock Run. Powder Line, Moon Base and Red Planet use the same fix.
- Rebuilt the roadside rocks on twelve courses with sloping faces,
  undercut edges and weathered stone. Crash collisions follow each new
  rock. The riding line, checkpoints and bike handling are unchanged.

## 0.46.10

- Rebuilt trees on nine BikeMesa courses with layered foliage, snow-tipped
  pines, divided palm fronds and forked bare branches.

- BikeMesa updates all 19 courses with new lighting, road wear, shaded
  shoulders and contact shadows. Sixteen courses have sculpted slopes.
  Moon Base and Red Planet gain crater fields, Downtown gains a more
  detailed skyline, and Night Burbs gets varied rooflines and street lighting.
- Fixed repeating rows of spectators in Liberty Leap. Grass now grows in
  irregular patches along the verges. Bike handling and collision surfaces
  are unchanged.
- Added a [course gallery](docs/bikemesa/README.md) and a romdev capture
  check that verifies the course number and shader availability on each map.

## 0.46.9

- BikeMesa adds continuous terrain behind the riding line on Red Rock
  Run, Powder Line and Dune Sea. The slopes shade each other, and
  side lighting brings out the rock shelves, snowdrifts and dunes.
  Track geometry, rider controls and crash physics are unchanged.

## 0.46.8

- BikeMesa adds twelve landmarks across three tracks. Red Rock Run has a
  larger opening span, a balancing rock and twin windows. Powder Line
  has blue glacier ice, and Dune Sea has wind-carved limestone. The
  routes, checkpoints and collision shapes are unchanged.
- Updated the first three launcher screenshots to show the new scenery.

## 0.46.7

- BikeMesa adds a sandstone arch behind the first downhill stretch of Red Rock Run.
  A signed field shapes the opening when the track loads. The riding line,
  crash shapes and checkpoint locations stay the same.

## 0.46.6

- BikeMesa gives Candy Comet two flowing chocolate crossings with glossy folds, slower edges and wheel wakes.
  Leaf Fall adds a shallow stream by the cider barn. The rear wheel sends up spray in place of dust.
  Both crossings use the existing riding surface. Two new gameplay shots show them in the launcher.

## 0.46.5

- **Pugball** moves the title lineup into sunlight. The cover, icon and backdrop show the new lighting, and the four launcher shots now show different plays. Match lighting and controls are unchanged.
- **Spout** refreshes its launcher title and four gameplay shots, from rain on the cottage downpipe to a bird approaching the barn gutter.

## 0.46.4

- **Spout** gives the paper scenery a streaked wash and makes the spider easier to follow in the rain. Raindrops now fall independently.
- **Pugball** has varied grass and beach ripples, with a new gallery view of Sunset Sands.

- **Derby** keeps car colours visible under the floodlights. Reflections follow the dents in the paint, and irregular groups of trees break up the fairground skyline.

## 0.46.3

**BikeMesa** has clearer rider silhouettes and softer horizons on Red Rock Run, Dune Sea, Leaf Fall and Big Top Tumble. The new lighting leaves the tracks, physics and scoring unchanged.

## 0.46.2

- **Racer**: a race run without drawing (CW_SIMULATE=1) leaves the grid instead of waiting on the scenery, and a new test, tests/racer-simulation.mjs, runs 50 computer races that way. Carts draw and play as before.

## 0.46.1

- **Every game**: built against Cartwheel Engine v0.129.3, which lets a debug build of a game close without stopping over the models and materials the game still holds, and compiles text drawn with a style written in the call in a debug build. Release builds and carts draw and play as before.

## 0.46.0

- **Every game**: a Display resolution setting in the Graphics page: Auto (the size the player's host asks for, as before), 720p, 1080p, 1440p or 2160p. On play.wasmcart.org, which asks every game for 720p, a player can pick 1080p or 1440p in the game itself. The page asks before it keeps a larger size and goes back after ten seconds without an answer; menus, HUD and text keep their layout and get sharper, and the choice is saved with the other graphics settings.
- **Chromite**: fire on the title's graphics line opens the Graphics page, with every setting on its own; left and right still step the preset.
- **Every game**: built against Cartwheel Engine v0.129.2, which also fixes a stop some frames after the picture was made larger on Low or Very Low in a scene with many lights.

## 0.45.0

- **Bike Mesa**: the folding starter bike has a low beam, a hinge, a tall stem and a rear suspension block, and the e-bike has a corrected head angle, tube junctions, battery rail, motor and light mounts. Frame ends, sprocket, motor and chain stay attached to the wheels through bounces, at both levels of detail.

## 0.44.0

- **Bike Mesa, Bomberdude, Derby, Pugball and Racer** say in their carts that four can play at once (the manifest's `players`), so a launcher or play.wasmcart.org can offer them to several people. Chromite and Spout are for one player and say nothing.
- **Every game**: built against Cartwheel Engine v0.128.0, which writes that count into the cart from the game's project.

## 0.43.1

- **Bike Mesa**: the cover shows the game again: a rider upside down at the top of Red Rock Run's loop, with the track and the canyon around them, instead of a close-up of the rider.

## 0.43.0

- **Bike Mesa**: the first rider has a slimmer profile at the waistband and a trimmed chin beard, and the cover, icon and screenshots show more of the course.
- **Chromite**: the deck's pipes and channels line up, the stages gain solar arrays and foundry crust, and the stripe across the orbital ocean is gone.
- **Every game**: built against Cartwheel Engine v0.127.5. On WebGPU, characters whose skeletons differ by a few bones, and morphed meshes of any size, now share shader programs, so new characters cause fewer first-draw stalls.

## 0.42.0

- **Bike Mesa**: the roadside below the riding line breaks into stone shelves on natural courses and recessed joints on built ones. Packed sand is softer, folded cloth chevrons replace the flat checkpoint cones, and the masts have reflective collars.

## 0.41.0

- **Bike Mesa** relights all 19 courses and opens up the riding view.

## v0.40.1

- **Every game**: The examples build against Cartwheel Engine v0.127.4 (from v0.127.3). On WebGPU the engine now sends large geometry, index and instance buffers to the GPU in parts of 4 MiB, where one very large write on a scene change could stop the game. A light turned down to zero no longer takes one of the places among the lights that shine through volumetric fog, so the lit ones after it show in the fog. The engine's CHANGELOG lists each change.

## v0.40.0

- **Bike Mesa** riders have new facial and limb details, relaxed hands and planted feet on the selection screen. Their ankles follow the pedals, their shoulders shift with effort, and their arms flex on landing. On jumps, riders on chain-driven bikes level the pedals before resuming the stroke.
- **Every game**: The examples build against Cartwheel Engine v0.127.3 (from v0.127.0). The engine places objects kept on the drawn ground faster (Bike Mesa scatters its plants this way), fixes instanced models whose geometry or instance data is swapped, and fixes triangle culling on WebGPU for geometries that share an index. The engine's CHANGELOG lists each change.

## v0.39.2

- **Every game**: built on cartwheel engine v0.127.0 (from v0.126.5). Its fix: a Water3D keeps its surface object when a graphics preset change rebuilds it, where a game still holding the old one could write into freed memory. The engine's CHANGELOG lists each change. Its new Show controls setting belongs to the engine's own menus, which these games do not use, so their menus are as they were.
- **Tests**: every game's release cart builds and passes its button prompt, key, art and version checks, and loads as a player's host runs it through romdev on GL and WebGPU with no missing program state, skipped draw or GPU error. No engine shader changed, so no program table did.

## v0.39.1

- **Every game**: built on cartwheel engine v0.126.5 (from v0.126.3). Its fixes: a game that names more than 512 debug values no longer writes past the engine's table into its own state in a release cart (the table holds 1,024 now), and a native WebGPU build with triangle culling no longer crashes now and then. The engine's CHANGELOG lists each.
- **Tests**: every game's cart surveyed for missing program states along Auto's whole ladder, the rungs between the presets included (High with shadows Medium, Medium with ambient occlusion off, Low with effects Very Low), from the start and switched both ways in play, on GL and WebGPU through romdev: no table lacks a state, so none changed; each game's self-playing cart (1200 frames) and its cart as a player's host runs it, on the release carts through romdev on GL and WebGPU, draw with no missing program state, skipped draw or GPU error; every _auto gate passes through romdev on GL, each with its control caught.

## v0.39.0

- **Every game**: built on cartwheel engine v0.126.3 (from v0.92.0). What a player sees from it: the graphics start on Auto at High and step down where a machine is slower, unless the player picked a quality (a host that asks for a preset, such as a web player's setting, starts there instead); the graphics page no longer reads the press that opened it on a slow machine; the loading screen moves every frame and shows the seconds of a long stage; the engine's many rendering speedups since v0.92.0 (culling, the depth prepass, shadow cascades, screen-space reflections and occlusion, terrain layers in BC7 where the device samples it) and fixes (large WebGPU scenes, triangle culling in carts, held shadow maps). The engine's CHANGELOG lists each.
- **Every game**: its program tables generated again for the engine's shaders: the shadowless twin of every clustered-light state, and in derby the two terrain states of its floodlit arena the engine now draws.
- **Tests**: checks run for this engine move. Every game builds and passes its button prompt, key, art and version checks; Tint accepts every WebGPU program of every table; each game's self-playing cart (1200 frames) and its cart as a player's host runs it (300 frames, the warm-up spread over frames) draw with no missing program state, skipped draw or GPU error through romdev on GL and on WebGPU; derby's cart has no missing state at any preset or preset switch; every game's _auto gate passes natively and through romdev.

## v0.38.5

- **bikemesa**: the first rider, the grown man, looks a few years older and has a small belly. Under his T-shirt a soft, rounded belly sits about the navel and over the waistband, easing into his sides; the shirt drapes over it and falls to the hem as before, and nothing shows through it riding. His upper back is a little rounder and his chest a touch lower. His face keeps its features, with the cheeks settled a little lower, slightly heavier upper lids, soft fullness and a faint shade under the eyes, a faint fold from the nose to the corners of the mouth and a slightly heavier jaw line; his hairline sits a few millimetres higher at the temples. His height, hair, clothes and colours are unchanged, and the other two riders are unchanged. In `tools/riders`: a rider spec's `belly` and `age` (body.mjs `settle`, make-riders' face and skin shading). New launcher art and README screenshot.
- **Tests**: `make-riders --check` passes for all three riders (the other two rebuild byte for byte as committed); a ride on Red Rock Run with the first rider played through romdev on GL and on WebGPU, from the side and from the front, with no missing program states and no GPU errors.

## v0.38.4

- **racer**: the window never looks locked up while racer loads. At start-up the first frames held for 0.7 to 1.4 s each (the sounds and the announcer's lines decoded and every font glyph made in init, then a texture set, the road and the land each in one go); a race picked from the menus held one frame for 0.4 to 3.6 s (Spillway Dam's terrain alone 3.5 s, Frostbite Pass 1.1 s, Wreck Orbit and the space arenas 0.3 to 0.5 s). Now everything loads in slices of about 20 ms under the loading screen, which keeps moving: the sounds, the announcer's lines and the fonts' glyphs a few a frame in the warm-up; a race's texture sets a band of rows a frame before its road (each map lists the kinds it asks for); the realistic land's heights and paint, and Spillway Dam's terrain, a band of rows a frame on the job pool, with the dam's scatter models loaded one a frame ahead of its terrain; Frostbite Pass's packed snow, Wreck Orbit's planet and the space arenas' world a few rows a frame; each map's scenery in steps. Every piece is made in the order it always was, so the races are the same to the bit. Left: the frame the engine builds a Terrain3D in (its eight layer images, 170 to 390 ms on a loaded machine) and the engine's shader phase.
- **racer**: debug command `loadrace <map> [arena]` loads a race (or an arena round) the way the menus do, under the loading screen; debug field `tex.used` lists the texture kinds the last load asked for.
- **Tests**: frame 1200 of a deterministic run of the v0.38.2 racer cart and this one are the same to the bit on GL and on WebGPU (control: GL against WebGPU differs); a race on each of the eight maps and on the two space arenas, loaded in play, the same to the bit after 180 frames; the racer-salt, racer-drowned and racer-reload gates pass through romdev; the start-up and a race picked in play were watched as frame bursts on a spread load, the bar moving every frame or two.

## v0.38.3

- **bikemesa**: the riders' bodies read as natural, athletic people instead of barrel-chested and boxy. The base figure's ribcage was as deep as it was wide, and the trunk was clamped flat down the flanks so the hanging arms fit, which gave square sides from the arm pit to the waist. The trunk is now shaped slice by slice (`tools/riders/body.mjs`): a shallower chest and ribcage, a profile that tapers from the chest to the waist with each slice keeping its round, shoulders that slope from the neck out to the arm, and smaller, lower deltoids. Heights, builds, limbs and faces are as they were.
- **bikemesa**: shirts follow the body. Below the chest the shirt falls in toward the waist instead of hanging straight down from it, with soft drape folds that fill out toward the hem; its top follows the shoulders' slope instead of being cut flat across them; short sleeves flare less; the hem goes over the shorts close and in one sweep off the waistband, with no ledge or bell. The shorts are drawn in over the hips to the waistband. Riding, the collar follows the neck, and the skin of the arm pit and of the thigh inside the shorts' back hem no longer comes through the cloth (it showed as a faint streak on the first rider's shirt flank).
- **bikemesa**: the first rider, the grown man, has a sturdier build than the other two: broader shoulders (the arms hang a little further out, the hands still on the grips), a fuller chest and waist, thicker arms and neck, a solid build rather than a slim one. His hips and legs are as before, and the shirt still drapes and falls in toward the hem. The other two riders are unchanged.
- **bikemesa**: hair: the first rider's crop ends in a clean edge under the cap, and the slim rider's hair makes no bumps over the ears.
- **bikemesa**: `make-riders.mjs --check` also measures that no skin comes through the clothes, standing and riding with the crank at four angles (control `RIDERS_CONTROL=skin`); `--sheet` adds close views of the trunk and the hem. New launcher art and README screenshot.
- **Tests**: the GPU time of a frame on Red Rock Run at 1080p on High, the v0.38.2 cart against this one in alternating rounds on a Radeon RX 7600M XT: 1.437 against 1.436 ms on WebGPU and 1.350 against 1.351 ms on GL (no difference resolved over 6 rounds on either)
- **Tests**: the bikemesa title, select and auto (a computer-played race) gates pass natively and through romdev on GL and on WebGPU (on WebGPU also in Chromium), with no prompt errors, and the launcher art check passes with its control; a ride and a wipeout with each rider played through romdev on both APIs with no missing program states and no GPU errors; `make-riders --check` passes for all three riders and its grip, sole, cap, hair and skin controls each fail. The three riders were compared with v0.38.2 at full size from every side, standing and riding

## v0.38.2

- **bikemesa**: the rider pick screen no longer labels the riders. The single-player pick screen and each seat of the split-screen pick screen show the rider alone, with no name under it; the bike and colour picks keep their names.
- **Tests**: the bikemesa select, split3 and title gates and a launch smoke pass on GL and on WebGPU; the rider pick screen checked through romdev for all three riders, solo and in a three-seat split screen, on both APIs.

## v0.38.1

- **bikemesa**: the riders' hair is black again, as it was before v0.38.0 turned it dark brown: a natural black with a little variation from strand to strand and a soft cool sheen. Its lengths are the old riders' too: the slim rider's is a medium cut to about the ears with a fringe (it hung to the neck), the rider in jeans keeps a fuller, longer mop whose fringe ends over the brows, clear of the eyes, and the first rider has a short crop under the backwards cap
- **bikemesa**: the hair is built the way game hair is, in place of locks sculpted as solid shapes (they read as faceted shards with ragged edges, light gaps and glossy glints): a solid inner shell, one smooth volume over the scalp, and over it layers of clump cards that follow the volume from the crown to the hair's edge and a little past it. Each card carries one clump of a new strand texture, solid at the root and parting into tapering strands toward the tip, so the fringe, the hair over the ears and the nape end in fine strands, the outline is soft, and no scalp shows. Cards are lit with the volume's own normal, so the head shades as one head of hair; the hair over the ears lies flat instead of standing out round them; the short crop ends in a soft line of fine strands at the temples and the nape with the skin shaded under it. The material is matte with a soft sheen and no anisotropy (its tangents made the glints)
- **bikemesa**: friendlier faces. Each rider's smile is wider and softer (the corners of the mouth lift over a broader area, with no crease beside them), the upper lids are more open, the brows are soft dark arches a little raised instead of inked lines, and the lashes are a soft line. The eyes are a mesh and a material of their own up close: the whites are white (they were tinted by the skin's material), the irises a brighter brown, and each has a larger catch light. The first rider's chin beard is a close layer with short cards of strands over it and off its edge, in the same dark brown, instead of a solid patch
- **bikemesa**: shirts. The ragged strip down the flank under each arm is gone (the cloth hung from the ragged edge of the body's field at the arm pit, and where the hanging arm presses into the flank the trunk's field had hollows: the trunk is solid there now and the cloth hangs from the chest and back only); the dent the hanging arm leaves in the cloth is shallow and soft and is no longer shaded as a crease; a thin layer of shirt always covers the waistband. Over the shorts the shirt is skinned exactly as they are, so the hip no longer comes through the hem when the rider sits. A long sleeve past the arm pit is a piece of its own, so nothing joins it to the flank it hangs against (it tore into dark slivers when the arms went to the bars). Hems and collars are meshed finer
- **bikemesa**: fixed: a rider's play meshes are drawn in play. v0.38.0 read every lighter mesh in a rider's file as its far mesh and set the riders' view masks only in split screen, so a solo race and its replay drew the close meshes (every triangle, 27 to 32 thousand) and never the play meshes, and a split-screen wipeout replay drew the bike with no rider on it. A solo race now draws the play meshes (8 to 13 thousand triangles in six draws: the same pieces, the hair's shell and the cards along its edge, the eyes in the skin's mesh), the pick screen the close ones, and a replay in split screen shows its rider. The art captures (BIKEMESA_ART_CAM in the autopilot build) draw the close meshes
- **bikemesa**: `games/bikemesa/tools/riders/hair.mjs` (new) builds the hair and the beard; `hair-tex.mjs` writes the clump texture; `make-riders.mjs --check` also measures that every hair card is rooted on its shell and that no card comes through the cap, and its `hair` control (a piece of hair and a card's root off the head) fails with the other three. New launcher art and README screenshot with the final riders
- **Tests**: the GPU time of a frame on Red Rock Run at 1080p on High, the v0.37.0 cart (the old riders) against this one in alternating rounds on one GPU: on a Radeon RX 7600M XT 1.437 against 1.437 ms on WebGPU (no difference resolved over 6 rounds; v0.38.0 measured 1.451) and 1.356 against 1.351 ms on GL (0.005 ms less, in every round); on a Radeon 780M 4.88 against 4.86 ms on WebGPU and 4.78 against 4.77 ms on GL (neither difference resolved)
- **Tests**: every bikemesa gate that runs natively and through romdev passes on GL and on WebGPU (title, ride, presets, rides, crash, respawn, bail, race2, split3, touchfirst, auto, select, replay, the loops, pad, tracks, logs, drawbridge, liberty-leap, djbike, newcomer, grass-wind, low-programs; on GL also no-shake and touch) with the quality sweep; no program state is missing on any of the nineteen tracks at any preset with any rider on either backend, on the pick screen, in a ride or in a crash. The three riders were looked at full size on the pick screen (eight views of each head, the face from three sides, the body from four) on both backends and played riding and crashing as frame bursts, solo and in split screen with its replay. The program table loses the 16 anisotropic hair states and gains the 24 without anisotropy

## v0.38.0

- **bikemesa**: new riders. The three riders are sculpted, skinned figures in place of lathe-turned limbs, ball hands and a ball for a head: bodies with real faces (a slight smile, soft brows, eyes with an iris and a catch light), hands with fingers closed round the grips, and clothes with folds, seams, hems and pockets. Each keeps what told it apart: the first is a grown man in a cotton T-shirt in the player's colour (black for the first seat), khaki cargo shorts with flapped pockets, white crew socks, black canvas shoes, a black six-panel cap worn backwards (it still flies off in a crash, over short hair now) and a short chin beard; the slim one wears the same T-shirt (red in the first seat), darker khaki cargo shorts, white socks and brown shoes under medium-length hair; the third wears a near-black long-sleeved shirt, blue jeans with stitched seams and black shoes under fuller, longer hair. Skin tone, builds, heights and every colour are the old ones. The shoes have midsoles, treads, toe caps, tongues, eyelets and laces
- **bikemesa**: hair is layered locks of strands instead of opaque cards on a ball: each lock carries a strand texture along its length, cards cut to strands by the texture's alpha thin the ends and the fringe out, the hairline is soft, and a band of light runs across the strands (anisotropy). It is matte black-brown with a little variation from strand to strand, and all of it rides the head, so none of it lifts off in any pose or crash. The cap sits on the short hair with no hair through it
- **bikemesa**: the riders move as before: each is skinned to the bones the game already drove (the torso, the head, two an arm, two a leg, the feet with their ankle hinges, the cap), with weights blended across the shoulders, elbows, hips and knees, so riding, the lean, the poses and a crash's ragdoll are the same motions on one continuous figure. Physics, fit points and play are untouched. A rider is five or six draws (skin, shirt, shorts or jeans, socks and shoes and cap, hair, hair cards) where the old one was thirteen, and the other players' far figures are one coarser mesh
- **bikemesa**: the riders are made by `games/bikemesa/tools/riders/make-riders.mjs` (plain JavaScript, no downloads): it stands Quaternius' CC0 base figure in the game's rest pose with its fists on the bars, gives each rider its build and face, sculpts the clothes, shoes, hair, brows, beard and cap round that body as signed distance functions and writes `assets/riders/r0..r2.rider`; `hair-tex.mjs` writes the strand texture. `--sheet` draws contact sheets on the CPU, and `--check` measures that nothing floats: both fists closed round the 18 mm grips with no skin inside them, both soles at the pedals' height, every lock rooted on the scalp, the cap's crown on the hair with none through it. Its four controls (the fists 5 cm off the bar, the shoes 3 cm up, the cap 2 cm up, a crumb of hair over the crown) each fail
- **bikemesa**: new launcher art and README screenshot with the new riders (cover, icon, title, background and the four shots), made by `games/bikemesa/tools/art-shots.mjs` from the built carts through romdev. A debug request `rider_pick <0..2> [seat]` gives a seat a rider
- **bikemesa**: each rider comes in three meshes: every triangle for the pick screen, where a rider fills the view (27 to 32 thousand), the same pieces in 14 to 19 thousand for play, where a rider is a hundred or so pixels tall, and one mesh of 7 to 10 thousand for the other players' views in split screen
- **Tests**: the GPU time of a frame on Red Rock Run at 1080p on High, the old cart against the new in alternating rounds on one GPU. With the riders' full meshes in play: on a Radeon RX 7600M XT 1.363 against 1.374 ms on GL and 1.437 against 1.453 ms on WebGPU (0.011 and 0.016 ms more, about 1%), on a Radeon 780M 4.57 against 4.64 ms on GL and 4.86 against 4.94 ms on WebGPU (neither difference resolved over 6 rounds), and four players in split screen 2.298 against 2.280 ms on WebGPU. Play now draws the meshes of half as many triangles
- **Tests**: every bikemesa gate that runs natively and through romdev passes on GL and on WebGPU (title, ride, presets, rides, crash, respawn, bail, race2, split3, auto, select, replay, pad, tracks, djbike, quality, newcomer, low-programs; on GL also touch, touchfirst, the loops, logs, drawbridge, liberty-leap and grass-wind); no program state is missing on any of the nineteen tracks at any preset with any rider, on the pick screen, in a crash or on any of the seven bikes, and the three riders were looked at riding, crashing, on the pick screen and in four-player split screen on both backends. The program table gains the 40 states of the riders' materials (vertex colours on skinned meshes, the hair's texture with anisotropy, its cards' alpha test)

## v0.37.0

- **pugball**: new pugs. Each pug is now a cartoon pug sculpted from smooth shapes instead of a box body on straight cylinder legs with a ball for a head: a cobby body in one piece (deep chest, tucked waist, round haunches, straight topline), a short neck with its roll, a big round head with a flat wrinkled face, a brown-charcoal muzzle and a wet black nose, big glossy eyes with two catchlights, button ears folded on the skull, legs that bend at the elbow and the hock down to paws with four toes and pads, and a tail curled on the hip. The harness is a collar with a buckle and a girth strap in the team colour under the jet pack. Pugs are drawn 1.12 times their old size so they read better on the pitch; the hitbox, speeds and every collision are unchanged (the sim never sees the model), and the boost plume starts at the new nozzles
- **pugball**: the cat keeps its round build and size, with a better face: a round head with fluffy cheeks, whisker pads, a chin and a small pink nose, tall cupped ears with pink linings and pale tufts, toes and beans on its tucked paws and a thick tail that tapers to a round tip. Every round part shades as one surface (no seam lines)
- **pugball**: new launcher art with the new pugs (cover, title, background, icon and the four screenshots), made by `games/pugball/tools/art-shots.mjs` from the built carts through romdev; the turntable dev aid (PUG_TT) gains `cover` and `icon` views

## v0.36.1

- **Every game**: the games bind and name no keys. Every wasmcart host (the web player, wasmcart-native, the libretro core, romdev) maps the keyboard to pad 1 with its own keymap, the same for every game, so a game reads the pad and a keyboard player gets the host's keys. The games' own key bindings are gone from their input maps (bikemesa: Z X C, A S D, R, G, Esc and more; racer: W S A D, the arrows, Shift, Ctrl, E, Q, R, F, C; bomberdude, chromite, derby, pugball and spout the same), so a key the host does not map no longer drives a game behind the keymap: on the web player a racer kart held still on the keymap's A key and kept going back on track, and bikemesa pedalled on Z where the keymap brakes. Every prompt, controls card and title line shows the pad's buttons and d-pad; a raw key a host passes outside its keymap leaves the prompts on the pad (they showed key caps, Z pedal X brake). bikemesa's ride line and controls card have one form, hold the pose button and a direction (the keyboard's three pose keys are gone; its superman pose stays on the touch button and both shoulders)
- **bomberdude**: the second keyboard player ("Player (arrows)": arrows, Enter, Right Shift) is gone: a second player takes pad 2. The players screen says "pad 1" for P1
- **pugball**: the team sheet says "P1  pad 1" (was "pad / keys"). **racer**: the join screen says each player needs a pad
- **Tests**: tests/no-game-keys.mjs (in CI after the prompt check) fails on a key binding in a game's input map or binding text and on a key named in text a player reads; its control fixture must be reported line for line. tests/keymap-pad.mjs, on the carts through romdev: once riding, racer's old gas keys (W, Up) and bikemesa's old pedal key (Z) sent as raw keys move nothing and leave P1's prompts on the pad, and pad south (the keymap's A key) drives (racer 492 progress) and pedals (bikemesa 20 m); the control, the v0.36.0 carts, fails all four checks (their raw keys drive and turn the prompts to key caps). Every game builds (native and cart) and passes check-prompts; the newcomer gates of bikemesa, bomberdude, derby, pugball, racer and spout pass on GL through romdev with their controls failing, and chromite's newcomer played level 1 by the screen (the prompts drawn as pad glyphs) until the run's 25 minute cap

## v0.36.0

- **Every game**: built on cartwheel engine v0.92.0 (from v0.91.0). The engine's debug channel gains `screen`, which says where nodes are on the picture (a 3D node's meshes as a box through its view's camera, a control's rectangle, a 2D node's point) in drawable and canvas pixels, per view in split screen, and `screen watch`, which boxes up to 16 nodes at the end of every frame into the debug field screen.box, for overlays that follow things in a recording. Nothing else in the engine changed, so every program table is unchanged (the build's table check passes)
- **racer**: Each kart's node is named by its slot, Kart0 to Kart7 (Kart0 is the first player's), where every kart was named Kart, so `screen Kart0` boxes one kart on the picture
- **Tests**: checks run for this engine move. Every game builds and passes its button prompt, art and version checks, its cart runs on WebGPU (derby past its loading screen, 300 frames), and its cart has no missing program state on GL or WebGPU through romdev. In racer the first player's kart, with its shadow off (kshadow 0 0), is boxed by `screen watch Kart0` at four points just after the start of a race on GL and WebGPU: the box holds 92 to 100% of the pixels that hiding the kart changes; another kart's box and the kart's own box moved aside hold none of them

## v0.35.2

- **racer**: An arena's chase camera stays level and never whips round. A kart spun by a hit, tumbling down a slope or flung through the air no longer turns or rolls the view: the camera keeps the world's up, looks the way the kart is going, turns at most 1.2 radians a second while the kart is out of hand and 2.4 for a second after while it comes round behind it again, and rolls at most 0.6 radians a second. Another kart out of hand (spun, tumbling or in the air) shrinks away from a camera from 7 m out instead of 4 m, so one flung over beside it no longer turns its dark tyres and pale underside to the view in turn (Twin Spires, 36 s). It never sits in a wall, trim or cover: over a low one it rises and looks over it, otherwise it comes in before it, never nearer than 2.5 m, and eases back out. A kart tumbling down Floodgate's spillway rolled the view under its dark bridge, four flashes in a second (15.6 s). There is still no screen shake; hits rumble the pad. The debug switch sw cam_calm 0 brings the old camera back
- **racer**: The HUD's hit, spin, shield, fall and boost edges swell in over 8 ticks, hold while the events keep coming and fade over most of a second; another hit while one shows holds it longer and never starts it over. The hit edge is a warm coral held short of saturated red. While a kart comes back after a wreck or a fall, its own view no longer blinks it and its screen at 2 Hz (other views still see it blink); the HUD says BACK ON TRACK. Snapped on in saturated red at every hit, hits a quarter of a second apart were four red flashes in a second round the edge of the view. The debug switch sw edge_swell 0 brings the old edges back
- **racer**: Blasts by a camera are calmer. Each is drawn small and dim near a camera as before, and now a second or later blast within 18 m of a camera in under a second is drawn at two fifths of that again, its smoke, debris and the pad's rumble carrying it. A blast's fireball, flash sphere and ring burn amber short of saturated red, and the sphere and ring swell in instead of starting whole; they were orange-red, born at full strength and whole by the camera. By a camera the fireball is dimmer as well as smaller, the flash sphere fainter still and a shockwave dims too, and a kart coming back throws no sparkles in its own view or near a camera. Dust clouds within 14 m of a camera and sparkles and flares within 12 m are thinner and dimmer the nearer they are, the dust, smoke and mist a kart throws are thinner by a camera, a trick's sparkle trail is left out within 12 m of a camera (the HUD says TRICK! there), and an assault objective under fire swells its marker in and holds it instead of snapping it to white at every shot. Breakout's scrambles were four flashes in a second over the bottom of the view (10.4 s), and Sunspire Keep, Deepwell and Floodgate saw blasts, dust and sparkle trails by the camera as flashes too. The debug switch sw blast_calm 0 brings all of that back
- **racer**: An arena's hazard trims are ochre on dark slate instead of yellow on near-black. A kart wedged on Spindle's hull trims swung the view across their stripes, four flashes in a second (20.6 s). The debug switch sw trim_soft 0, sent before the round loads, brings the old trims back
- **racer**: An arena's concrete walls, cover and trims take their texture three times as large (at most 18 m a repeat). Their rain streaks and scuffs came round every 5 m, and a kart running along Breakwater's seawall had them cross the side of the view six times a second (37.5 s). The debug switch sw wall_tile 0, sent before the round loads, brings the old size back
- **racer**: The glowing ring on the deck round an assault objective's foot glows at a tenth, and the objective's gold marker ring is fainter while a camera is over it or by it. Swinging round Deepwell's south pump, the near-white ring, the dark housing and the gold band crossed the bottom of the view four times in a second (33 s). The debug switch sw glow_disc 0, sent before the round loads, brings both back
- **racer**: A debug request hudhit [view] has that view's HUD take a hit (its edge and popup) with the race untouched
- **Tests**: the flash sweep gains six arenas over a whole shortened round with one bot-driven kart in view, each passing on GL and WebGPU: racer-arena-breakwater, racer-arena-sunspire, racer-arena-breakout and racer-arena-deepwell (assault), racer-arena-floodgate and racer-arena-spindle (capture the flag). New must-fail controls, each failing on GL and WebGPU: racer-arena-floodgate-cam (sw cam_calm 0), racer-arena-sunspire-hits-snap (sw edge_swell 0, five hits a quarter of a second apart, beside racer-arena-sunspire-hits, which passes), racer-arena-breakout-blasts (sw blast_calm 0), racer-arena-spindle-trim (sw trim_soft 0 with the old camera, beside racer-arena-spindle-oldcam, which passes), racer-arena-breakwater-wall (sw wall_tile 0) and racer-arena-deepwell-disc (sw glow_disc 0)
- **Tests**: racer-arena-mesa-trick, the control for a trick's sparkles by the camera, also runs sw blast_calm 0, sw cam_calm 0 and sw edge_swell 0: each of those now keeps its moment under the bounds on its own, so with sw trick_soft 0 alone it passed

## v0.35.1

- **Tests**: a native gate run may take 10 minutes (tests/gate.mjs sets CW_RUN_TIMEOUT_MS unless it is already set; CI sets its own hour). The engine runner's 2 minute default stopped racer-dam's native WebGPU run at frame 2631 of 3000 on a slower GPU shared with another job (22 frames a second, its 2 GB of video memory full), while the race still played; alone the run takes 62 s there, beside another race 103 s. No GPU fault and no crash: the kernel log has no GPU errors, and the run finishes the race when it is given the time. With the limit back at 2 minutes and the gate given 50 s, the gate fails as the earlier run did

## v0.35.0

- **Every game**: built on cartwheel engine v0.91.0 (from v0.90.0), with the same three.c v0.187.26. At High the engine's water draws the meshes that cross its surface (a hull, a rider's legs, a post) into the refraction at the view's own size, so their outline under the line stays sharp. Racer's program table was generated again for the new water shaders; the other tables are unchanged
- **racer**: Drowned Downtown, the dam and Salt Flats draw as before: at the same seed frames 600 and 1200 of the race (Salt Flats 600) are the same bit for bit on GL and WebGPU, and the dam's tunnel at 1700, 1850 and 2000 on GL, no mesh crossing the water in view there
- **Tests**: the engine's gate runner now runs a tool gate on the WebGPU axis with the backend argument it takes. The gates that run both backends themselves and take `--webgpu` say so (`"gpuArg": "--webgpu"`: racer-newcomer, chromite-rules and 19 more), and so do the gates whose part or task has no WebGPU leg of its own (`"webgpu": false`: quality-range-1 to -8 and quality-grounding-derby-1 to -4, each fixed to one backend with the WebGPU parts run on the GL axis, and save-store, which reads save files). chromite-rules runs on WebGPU for the first time and passes. tests/bikemesa-rides.mjs takes `--gpu gl|webgpu` beside `--gl` and `--webgpu` (a backend value is no longer read as a ride's name)
- **Tests**: checks run for this engine move. Every game builds (native, and release carts) and passes its button prompt, art and version checks, its self-playing cart runs on WebGPU (derby past its loading screen, 300 frames), and its cart has no missing program state on GL or WebGPU through romdev with a preset switch in every run. racer-drowned and racer-dam pass on GL and WebGPU, and the flash sweep's water map entries (racer-drowned, racer-dam, racer-temple) pass on GL and WebGPU through romdev with their controls (racer-drowned-storm, racer-drowned-shops, racer-dam-dash, racer-dam-splash, racer-temple-kerb) failing as they must

## v0.34.2

- **racer**: Kerb stripes are held short of saturated red (a red stripe mixed toward its own grey until red is at most 72 percent of its light). Where Rustwheel Fairgrounds' boardwalk and Overgrowth Temple's climb to the arch bring the kerb along the bottom of the view, saturated red stripes passing 14 times a second were red flashes there (14 in a second at 30 s on the fairgrounds, 4 at 62 s in the temple). The debug switch sw kerb_sat 1, sent before the race loads, brings the full red back
- **racer**: Cinder Refinery's tunnel band changes colour every fourth frame (24 m) instead of every frame (6 m), and the pipe tunnel's red slits stand 18 m apart instead of 11 m. At racing speed the band was a regular flicker down the side of the view (amplitude 0.063 at 3.5 Hz at 22 s) and the slits four flashes in a second, three red (50 s). The debug switch sw refinery_bays 0, sent before the race loads, brings both back
- **racer**: Cinder Refinery's lightning is one stroke that swells in a sixth of a second and fades over a second, bolt, sky glow and light together (it was three strokes in a third of a second, each jumping in brightness every frame, its 80 m glow switched on and off). The welding torches and their light swell in as the arc is struck and fade out when it stops, wavering under 3 Hz (the torch glow pulsed at 11 Hz and the light buzzed at 4 and 16 Hz and switched on and off), the fire lamps sway under 3 Hz (they flickered at 4 and 8 Hz), and the beacons swell and fade on their beat instead of snapping on and off. The debug switch sw refinery_calm 0 brings all of that back
- **racer**: Rustwheel Fairgrounds' haunted house windows and porch light gutter like old bulbs, now and then sagging nearly dark and recovering over half a second; they snapped between dark and lit at random up to eight times a second. The debug switch sw fair_calm 0 brings that back
- **racer**: Frostbite Pass's moon shadows on the snow are at 55 percent: at full dark the firs' and the corner boards' shadows across the road passed the view four times a second (14 s). The debug switch sw frost_shade 0 brings full dark back
- **racer**: The ice road's texture repeats every 24 m instead of 8 m, and Frostbite Pass's packed snow every 24 m with its photograph drawn out along the road (it came round every 4 m). Their bright scratches, cracks and tracks came round under the camera five and nine and a half times a second, a regular flicker over the bottom of the view (0.046 at 5 Hz on the lake at 42 s, 0.023 at 9.5 Hz at 94 s). The debug switch sw road_tile 0, sent before the race loads, brings both back
- **racer**: Drowned Downtown's shops before the line carry a lit name sign at least 20 m apart on a side, and are lit inside at least 18 m apart, the ones between closed with a dim night light. A sign over every shop and every shop lit, 7 to 11 m apart, passed the view four times a second (78 s). The debug switch sw shop_gap 0, sent before the race loads, brings that back
- **racer**: A trick throws its sparkles only from 16 m out from a camera: on the kart a chase camera follows they were a white cloud over the middle of the view, and with a boost after it four flashes in a second (Mesa Run, 53 s). The HUD's TRICK! says it there. The debug switch sw trick_soft 0 brings them back
- **racer**: An arena's boost strips are a mid grey plate under chevrons lit at 1.2 (a near-black plate under chevrons lit at 3 passed under the camera as black and blazing bands, four flashes in a second on Mesa Run at 17 s), and an arena's ice floor (Frost Lake) takes its texture three times as large under sw road_tile (its frost edges and polished lines crossed a kart five times a second). The debug switch sw arena_pads 0, sent before the round loads, brings the old strips back
- **racer**: A comment on the item odds no longer names another game
- **Tests**: the flash sweep covers every race map, each over the whole race to the results: racer-fair, racer-refinery, racer-frost and racer-temple are new, and racer-salt, racer-drowned, racer-dam and racer-orbit now run to the results too. They pass on GL and WebGPU. New must-fail controls, each failing on GL and WebGPU: racer-fair-kerb and racer-temple-kerb (sw kerb_sat 1), racer-refinery-bays (sw refinery_bays 0), racer-refinery-works-snap (sw refinery_calm 0, a camera held by the welders and then on the lightning tower, beside racer-refinery-works), racer-fair-haunt-snap (sw fair_calm 0, a camera held before the haunted house, beside racer-fair-haunt), racer-frost-shade (sw frost_shade 0), racer-frost-ice and racer-frost-snow (sw road_tile 0)
- **Tests**: the flash sweep gains five arenas over a whole shortened round with one bot-driven kart in view, each passing on GL and WebGPU: racer-arena-foundry, racer-arena-spillway, racer-arena-frostlake, racer-arena-spires and racer-arena-mesa, with must-fail controls racer-arena-frostlake-ice (sw road_tile 0), racer-arena-mesa-pads (sw arena_pads 0) and racer-arena-mesa-trick (sw trick_soft 0), and racer-drowned-shops (sw shop_gap 0) beside racer-drowned
- **Tests**: racer-salt-signs and racer-orbit-cage fail again on GPUs, on GL and WebGPU. Their old settings (chevron boards 10 m apart, corkscrew rings at 2.2) were tuned on a software renderer and pass on a GPU, so they proved nothing there. The debug switches take a strength: racer-salt-signs runs sw sign_gap 7 (seven boards 7 m apart at each corner: 5 flashes in a second and a regular flicker at 5 Hz) and racer-orbit-cage runs sw cage_soft 88 (the rings at 8.8: a regular flicker at 3.5 Hz, 0.035)

## v0.34.1

- **racer**: A tunnel's lamp strip is lit end to end (it was dashes 2.8 m long every 4 m). Where the dam's corkscrew rolls the strip down beside the view, the dashes passed nine and a half times a second, a regular flicker over the side of the screen (amplitude 0.137 at 9.5 Hz, 10 flashes in a second at 31 s). The debug switch sw tunnel_dash 1, sent before the race loads, brings the dashes back
- **racer**: A kart going into water throws one splash and cloud, and while it stays in, its spray and mist carry on. A splash and a white cloud came every 8 ticks, pulsing under the kart seven and a half times a second through the dam's flooded tunnel (8 flashes in a second at 26.7 s). The debug switch sw splash_once 0 brings that back
- **racer**: Drowned Downtown's neon swells and fades: a dying tube jumped between three levels eleven times a second and now sags and recovers a step every 0.8 s, and a buzzing one hummed at 5 Hz and blinked off, and now breathes and sometimes dims for a second. Its holograms breathe and fade out and back over a second (they dropped out up to nine times a second). Its lightning is one stroke that swells in a sixth of a second and fades over a second (it was a stroke and three echoes in 0.6 s, two flashes over the whole view). A flush sign or poster on its street walls stands at least 24 m from the last one on that side (they filled bays 9 to 15 m apart). The debug switch sw drowned_calm 0, sent before the race loads, brings all of that back
- **racer**: A shield bubble swells in when raised, fades out when it goes, and breathes at 2 Hz in its last seconds instead of blinking. A kart whose shield took a hit and raised another at once lost its bubble for a single frame in front of the chase camera. The debug switch sw shield_fade 0 brings the on and off back
- **racer**: A boost by the kart a view follows flares small and dim and throws no sparks at its camera, as a blast there does, and a missile's light dims near a camera; both are whole from 17 m out. The boost lit the road under the bottom of the view, and a missile chasing the view's kart lit it from behind the camera and went dark in a frame as it struck. The debug switch sw cam_soft 0 brings both back
- **Tests**: the flash sweep gains racer-drowned and racer-dam, which pass on GL and WebGPU (3 flashes in the worst second, from 4 and 10, and no regular flicker, from 0.137 at 9.5 Hz on the dam), and their must-fail controls racer-drowned-storm (sw drowned_calm 0, sw shield_fade 0, sw cam_soft 0), racer-dam-dash (sw tunnel_dash 1) and racer-dam-splash (sw splash_once 0), each failing on GL and WebGPU. Every other racer entry and control holds

## v0.34.0

- **Every game**: built on cartwheel engine v0.90.0 (from v0.86.0), with three.c v0.187.26. On GL a skinned figure's bone matrices are written once a render call instead of once a draw, the per-draw uniform ring sits in video memory, the velocity pass behind motion blur draws only the meshes that moved (terrain scatter cells count as standing still), and particles simulate in a fragment pass instead of transform feedback. The engine's water gains collars where things stand in it, a reflection that meets what stands in the water on a swell, and foam that stands back only where an object meets the surface; the refraction stays the half-view planar one at High. Racer's program table was generated again for the new water shaders; the other tables are unchanged
- **racer**: Drowned Downtown's flooded streets show their ripples and the city's lights in the water more clearly, the engine's reflection now following the drawn surface (6.5 % of the picture changes at frame 1200 of the race, all of it on the water; GL and WebGPU draw it alike). Salt Flats, the dam and every other map draw as before
- **Tests**: checks run for this engine move. Every game builds (native, and release carts), passes its button prompt, art, version and program table checks, and its cart has no missing program state on GL or WebGPU through romdev with a preset switch in every run (racer: WebGPU through romdev, GL natively on Mesa's software renderer). The flash sweep passes every entry on GL and WebGPU (racer's GL entries on the software renderer), every control failing; bikemesa-ride and bikemesa-crash (the rider's skinned figure), motion-blur (pugball on GL and WebGPU, racer on WebGPU), bikemesa-grass-wind and racer-psys-fade (WebGPU) pass. Before and after frames at the same seed and frame (each game at frames 600 and 1500 on GL and WebGPU, racer's drowned and dam maps at 600 and 1200 on WebGPU) match bit for bit, except the dam at 600 (0.01 % of the picture) and Drowned Downtown's water

## v0.33.0

- **Every game**: built on cartwheel engine v0.86.0 (from v0.78.2), with three.c v0.187.23. On GL the per-draw uniform blocks, bone matrices and morph influences now come from fenced ring buffers, and the velocity pass behind motion blur and the temporal effects uploads the previous poses of moving meshes once before its draws. On native WebGPU the first frame after loading waits once for the GPU, so a driver that compiles shaders at first draw on a cold cache no longer ends the run as a GPU failure (derby's cold start on the arm64 software renderer). The engine's input hash now covers eight seats, and a tick's input is hashed when the tick ends; the games' replays are held to their own recordings and to other platforms, never to stored hashes, so nothing in them changes. Every game's program table was regenerated on the new engine; only racer's changed (below)
- **racer**: Another kart that comes within 4 m of a view's camera shrinks away, gone within 1.5 m. On Wreck Orbit a kart flying off a jump past the chase camera filled the bottom of the view with its white body and black tyres in turn, four flashes in a second there. A view's own kart never shrinks. The debug switch sw kart_lens 0 draws it whole as before
- **racer**: The program table gains six see-through states under the height fog that the battle arenas and Drowned Downtown draw at Very Low and Low (`physical+trans+senv+l1001+xcluster_hfog` and its relatives), which the quality sweep found missing; the variant closure adds 38 more for the same materials
- **racer**: Wreck Orbit's corkscrew rings glow half as bright (glow 1.1, was 2.2). At racing speed they pass overhead about three and a half times a second, and their passing read as a regular flicker over the top of the view on GL. The debug switch sw cage_soft 0, sent before the race loads, brings the old glow back
- **racer**: The three chevron boards along the outside of a corner stand 16 m apart (were 10 m). At race speed the dark boards passed against the bright ground three and a half times a second, a regular flicker at the side of the view on GL (Salt Flats Run). The debug switch sw sign_gap 0, sent before the race loads, brings the old spacing back
- **Tests**: flash-sweep gains racer-orbit-lens (sw kart_lens 0), racer-orbit-cage (sw cage_soft 0, GL) and racer-salt-signs (sw sign_gap 0, GL), the old drawing, which must fail; racer-orbit passes on WebGPU and on GL (3 flashes in its worst second, from 4, and no regular flicker, from 0.031 at 3.5 Hz), and racer-salt on GL (no regular flicker, from 0.068 at 3.5 Hz). A must-fail entry run with --host native is judged by its own strobe control line, which a native run's result does not carry
- **Tests**: racer-newcomer and racer-slow-finish wait for the new race's countdown before they read its GO. The menus' demo race runs behind them, and its phase was sometimes read as the new race's before that race had loaded, so the gas went into the loading and the countdown (P1 gained -21 m, or -1965 m with the idle seat)
- **Tests**: racer-quality's control takes out the terrain's Very Low state together with the state of more lights that the variant closure served it with, so the control fails as it must
- **Tests**: quality-grounding judges bomberdude on a sweep of its round, every 100 frames from 300 to 1000 on Very Low, as derby's: in each frame only one caster is big enough to judge, and a frame needs two

## v0.32.2

- **racer**: The program table gains the see-through physical surface with a normal map under the height fog with no scene environment map (`physical+trans+nmap+shadow+l1001+xcluster_hfog`): Drowned Downtown has no sky, so its fogged water film over the fords asked for a state the table only held with the environment map, and those draws were skipped. racer-reload (which loads every map) failed on GL and WebGPU in the nightly run. The variant closure adds the other 13 see-through materials in that environment.

## v0.32.1

- **racer**: A kart boosting from a slipstream or a close call no longer reads its flame colour from past the end of the boost colour table (a global buffer overflow that AddressSanitizer found in fx.c). Those two flames now burn the plain boost blue instead of whatever bytes came after the table.
- **racer**: Overgrowth Temple's three bird flocks and four butterfly swarms switch off where no view can see them: beyond 320 m from every camera for a flock, 90 m for a swarm, fading in over the last 40 percent of that range, as the maps' other world emitters already do. They used to run their simulation on every step of every race wherever the views were. On the GL path each simulation step is a transform feedback pass, and split 4 temple ran about 22 of those a frame where split 4 salt runs 9 (17 a frame now on llvmpipe over 300 frames). A new debug switch, sw amb_fade 0, keeps them on at any distance, and new debug fields fx.fade_off, fx.psys and fx.psys_hidden count them.
- **Tests**: racer-psys-fade (natively, GL and WebGPU, split 4 temple at Very Low with the bot: at least three of the seven canopy emitters off on frame 1500 (four are); control: sw amb_fade 0, none off)

## v0.32.0

- **racer**: The wheels no longer look like they roll backwards. At race speed a spoked rim turns more than half a spoke gap between two drawn frames, so the eye read it turning the other way (the wagon-wheel effect), and the tread blocks did the same. Each wheel is now drawn by how far it turns a frame: crisp spokes turning with the wheel at a crawl, then smeared spokes that step forward under a third of a gap a frame, then a blurred disc in the colours the spokes average to, and the tread crisp, then a smooth ring. The turn is taken from the wheel's own spin rate and the time since the last drawn frame, so it holds at any frame rate. No new materials
- **Tests**: racer-wheel-alias (the drawing rule over every vehicle, 0 to 100 m/s and back, 24 to 240 frames a second: every frame of every rim and tyre reads forward or blurred, where the old rule reads wrong on up to 76% of frames; then the cart through romdev, GL and WebGPU, in all six vehicles from the grid to 90 m/s: 0 wrong frames of 783 each, and the rule run over the cart's frame steps draws what the cart drew; control: sw wheel_alias 1 reads wrong on 509 of 783 rim frames)
- **Tests**: native-replay warms the driver's shader cache before each WebGPU replay (eight frames of the game, unchecked). derby's WebGPU replay on the arm64 runner failed about two runs in five with "waiting for the GPU failed (status 2)": a replay draws every program in frame 1, the software renderer compiles each one when its first draw executes (about 25 s for derby there), and when frame 1 did not wait for that, about 12 s of it was still queued when frame 4 waited for frame 2, past the engine's 10 s frame wait. With the cache warm that wait is about 1 s. CW_REPLAY_NO_PRIME=1 skips the warm-up (the control)

## v0.31.0 (2026-11-26)

- **bikemesa**: The verge grass sways with the engine's foliage wind, on the GPU: each blade bends over from its root (its tip leans most) with gust fronts rolling along the verge, in every view of a split screen, and its shadow bends with it. Before, the visible tufts were sheared on the CPU every frame and their instance matrices uploaded again; now each tuft's matrix is written once when the track is built. Its program table gains the grass's foliage states, the height-fog states tracks 10, 15 and 17 draw at Very Low (the plain lighting) and their depth pass at every preset, which the quality sweep found missing, and the states the variant closure adds for them
- **derby**: The arena floor gets its character back without the grid: soaked mud (dark, glossy puddles and wet patches 1 to 5 m across) laid by a noise at no pitch, and churned dirt where the cars drive (tyre furrows and berms, laid along the tracks of earlier bouts and painted into the floor by every wheel as it rolls, deeper in a slide, the furrows turned along the way the wheels went on High and Ultra). Its puddles and ruts no longer stand in rows, the floor keeps as much contrast and dark wet ground as the old floor, the bowl fills with tracks as the bout goes on, and the dirt is made at twice the resolution under the loading screen (about 0.2 ms a frame in a four-way split on a Radeon RX 7600). Its program table gains the two see-through states that Very Low draws in the height fog, which the quality sweep found missing.
- **Tests**: a quality sweep's control may name the state the scene then reports (`reports`) when the state taken out is the one the table's variant closure served it with; derby's control takes out the Very Low arena floor's terrain program (the old floor mesh it used to name is gone since the floor became a terrain) and bikemesa's the Very Low verge grass's (its old state has a closure variant with more lights that serves it silently)
- **Tests**: derby-floor (the cart through romdev, GL and WebGPU, High and Low: top-down over the bowl, the brightness autocorrelation at the old tile's 6 m period, measured as the engine's terrain-detail test does, falls from 0.044 to -0.012 on High and from 0.077 to 0.006 on Low; the luma spread (0.40 to 0.46 High, 0.28 to 0.31 Low) and the share of dark ground (0.11 to 0.17 High, 0.10 to 0.12 Low) do not drop, 2 m patches vary at least as much and the pixel-to-pixel detail holds; in a four-way split at a fixed preset, 20 s and 50 s into a bout, each view's floor keeps at least the old floor's luma spread and dark ground (High 0.40 to 0.49 and 0.13 to 0.17 at 20 s); 12 s into the bout the CPU drivers have churned 585 texels and 4 % of the floor is darker than in the same frame without the churn. Controls: sw old_floor 1, the old floor, shows the repeat; sw no_churn 1 churns nothing (0.8 % darker the other way)
- **Tests**: bikemesa-grass-wind (the cart through romdev, GL and WebGPU, track 1 with the rider waiting: 4.3 % of the verge band changes over 15 frames as the grass sways, no program missing; control: sw still_grass 1, no wind, 0.03 %)
- **Tests**: native-replay prints the engine's WebGPU error lines when a replay counts GPU errors, so an intermittent count says what went wrong.

## v0.30.0 (2026-11-24)

- **derby**: The arena floor no longer repeats one 6 m tile across the bowl. The dirt is now a terrain of two dirts made from different seeds, tiling at 6 m and 7.3 m and blended along their own shapes by a noise over the floor, with the engine's near-ground variation over it (brightness drifting over 14 m patches, and from 10 m out a second, larger read of each dirt) and, on High and Ultra, the tile turned zone by zone with the turns blended. Its puddles and ruts no longer stand in rows, the near ground stays as sharp as before, and the dirt is made at twice the resolution under the loading screen
- **chromite**: The star flare at the heart of every blast and the muzzle flare at the guns start upright (the particles' start angle, from engine v0.70.1): their four spikes sit square to the screen, as the bloom's glints do, instead of tilting at random from blast to blast. Its program table gains the see-through chrome under the haze on Very Low and Low (`physical+trans+env+cc+l1001+xcluster_hfog_plain_gi`), which the variant closure did not add and the engine drew with its nearest program. The first heavy craft that falls still builds the passes of the ring that bends the picture on the frame it first fires (4 builds on WebGPU, 2 on GL): the engine cannot build those ahead yet
- **bomberdude**: The meadow's grass sways in the engine's foliage wind, drawn on the GPU every frame (gusts travelling across the meadow and a gentle sway between, each blade in its own phase), instead of the CPU bending every blade 30 times a second. A neon sign that sags now dims and comes back over half a second, a soft dip, instead of switching off and on at 10 Hz. The program table carries the grass's foliage states
- **pugball**: The pitch's grass sways in the engine's foliage wind, and the clumps the pugs and the cat roll through lie over away from them and stand up again behind (foliage movers), on the GPU every frame instead of the CPU bending every clump 30 times a second. The program table carries the grass's foliage states
- **Tests**: grass-sway (bomberdude's meadow and pugball's pitch on the cart through romdev, GL and WebGPU, the game paused at the start of a round so only the wind's clock runs: the grass regions change over 20 frames while a region with no grass holds still; in play the pugs and the cat are foliage movers and the grass at P1's pug is pushed over (debug fields grass.movers and grass.push_p1); controls: `sw still_grass 1`, the grass without the wind, holds still, and `sw grass_movers 0` leaves no mover and no push)
- **Tests**: bomberdude's and pugball's quality sweep controls take every foliage state of the table out (a control may now name several states, taken out together): their old controls, a plain physical state, reported nothing on v0.78 tables, and the grass's Very Low state alone is drawn with another foliage row of the closure, so neither could fail
- **Tests**: bomberdude-touch runs natively only, as pugball-touch and bikemesa-touch do: it drives the game's own on-screen controls, which only native builds draw since the hosts draw the on-screen pad (the cart runs never reached the round)
- **Tests**: the quality sweeps' control (one state taken out of a game's table) passes when the engine reports the state and either skips its draws or, since engine v0.78.0, draws them with the nearest program that covers them (`cw.three.covered`); it failed on every game since the pin move
- **Tests**: derby-floor (the cart through romdev, GL and WebGPU, High and Low: top-down over the bowl, the brightness autocorrelation at the old tile's 6 m period, measured as the engine's terrain-detail test does, falls from 0.044 to -0.004 on High and from 0.077 to -0.003 on Low; 2 m patches vary at least as much and the pixel-to-pixel detail holds; control: sw old_floor 1, the old floor, shows the repeat)

## v0.29.1 (2026-11-24)

- **bikemesa, derby**: Their program tables carry the stamp of the engine sources they were made from again. v0.29.0 shipped the two tables without it (the programs inside were the same), so configuring the games stopped at the table check

## v0.29.0 (2026-11-24)

- **All games**: Engine v0.78.2 (from v0.57.6). Every program table is regenerated against the new SDK with its variant closure (each surveyed material in every fog, shadow, environment and lighting combination its class reaches, and each terrain material at every terrain quality), so no draw goes missing after a preset change in play; a state no table has would now draw with the nearest program that covers it instead of being skipped. Split screen draws each view's spot and omni shadows from that view's own casters (the picture matches each view drawn alone). With height or volumetric fog, transparent materials, particles and trails are fogged at their own distance after the fog
- **spout**: The depth of field that softens the garden behind the spider on High and Ultra is built under the loading screen (the engine prewarm, `cw_post_prewarm`) instead of on the first frame of a climb, where it cost one engine program on GL and two on WebGPU. New gate spout-prewarm holds the engine pass builds from the title into the climb at 0 (debug field `pass.late_builds`); its control, `CW_TEST_NO_PREWARM=1`, builds it in play
- **Tests and tools**: racer's tools/programs.sh and AGENTS.md use the SDK's tools/programs.mjs (the copy that matches the SDK the games build with), a few tables at a time
- **Checks for this pin move**: every table regenerated on v0.78.2; every game builds natively and as a release cart; the program survey of every cart (each preset from the start and each switch both ways, GL and WebGPU, `--dry`) lists no missing state; every cart starts and draws on GL and WebGPU through romdev with no missing state; check-prompts, cart-art, check-art and cart-version pass

## v0.28.0 (2026-11-21)

- **All games**: Engine v0.57.6 (from v0.53.4). Split screen draws every view in one pass: one render of the scene for all the views, with reflection probes, the depth prepass, water, screen-space reflections and the clustered lights' shadows taking part, and on GL each view handed to the GPU as soon as it is drawn. Every program table is regenerated and stamped with the engine's shader sources (racer's water reads its view's rectangle)
- **bikemesa**: Split screen says once a frame which rider each view draws close up and which far (view masks) instead of switching the riders before each view, so a split race draws in one pass on every track, Downtown's reflection probes included. A rider's wipeout replay in its own view still draws view by view, for the frames it plays
- **derby**: Each split view's car detail (full, light or silhouette, and the followed car without the small parts its view cannot show) is chosen from that view's camera once a frame instead of before each view, so a split-screen bout draws in one pass in both arenas
- **pugball**: Pugs and the cat far from a view's camera, and the grass thinned with distance, are chosen per view once a frame (each view has its own copy of each grass band, sharing its blades), so a split-screen match draws in one pass
- **Timing** (wall ms a frame, the view-switching build against this one, release carts through romdev on a Radeon 890M, interleaved rounds of 600 frames, rounds another session ran in left out; load average 2 to 7, GPU clock 1.9 to 2.4 GHz):

  | | GL 2 players | GL 4 players | WebGPU 2 players | WebGPU 4 players |
  |---|---|---|---|---|
  | bikemesa, Red Rock Run | 5.07 -> 4.81 | 5.29 -> 5.06 | 7.46 -> 6.93 | 6.08 -> 5.92 |
  | bikemesa, Downtown | 7.01 -> 6.43 | 7.75 -> 6.99 | 6.99 -> 6.84 | 7.59 -> 7.44 |
  | derby, arena 1 | 12.11 -> 11.82 | 13.97 -> 13.41 | 14.93 -> 14.40 | 16.23 -> 15.99 |
  | derby, arena 2 | 12.00 -> 11.10 | 14.34 -> 12.40 | 14.20 -> 13.35 | 16.26 -> 14.90 |
  | pugball | 7.09 -> 6.81 | 8.09 -> 7.76 | 8.25 -> 7.93 | 8.82 -> 8.61 |

  (derby arena 2 and bikemesa Red Rock Run measured on engine v0.57.1, pugball at 2 players on GL on v0.57.6, the rest on v0.57.4, the same engine as v0.57.6)
- **Tests**: split-onepass (each game's split screen on the cart through romdev, pads driving: the frame drawn in one pass, and the picture against the view-switching build within 0.3% of pixels over 16 levels; controls: that build 20 frames later must differ, and `pipeline views_array 0` must report the views drawn on their own) and split-onepass-timing (the two builds interleaved). bikemesa-touch and pugball-touch drive the games' own on-screen controls, which only native builds draw since the hosts draw the on-screen pad, so they run natively only; bikemesa-rides plays its touch rides on the cart as the host's pad sends them (both pass, their controls fail)
- **Checks for this release**: one pass in all 112 surveyed split frames (bikemesa tracks 1 to 19, derby arenas 1 and 2, pugball stadiums 1 to 5; 2 and 4 players; every preset on the tracks, arenas and stadiums that have probes, a depth prepass or water; GL and WebGPU); the picture against the view-switching build at 2 and 4 players on GL and WebGPU at most 0.123% at single frames and at most 0.086% over 240 frames of play (derby arena 1 at most 0.018%); bikemesa's split wipeout replay identical to that build's; racer's water map at 2 players High, one pass against the views drawn on their own, at most 0.004% (control 25% or more); the program survey of every app natively (racer without its gates) and of every cart with every gate's runs finds no state missing (engine v0.57.1; bikemesa, derby and pugball again on v0.57.4); every gate of bikemesa, derby and pugball passes on GL and WebGPU, natively and as carts (v0.57.1; the split-screen, touch and ride gates again on v0.57.4); every cart starts and draws on GL and WebGPU through romdev; check-prompts, cart-art, check-art and cart-version pass

## v0.27.0 (2026-11-21)

- **All games**: Saves use the engine's save store: one "progress" slot that can grow. A later update that adds a field to a game's save keeps every player's progress (Chromite and Spout used to start over on any change). Saves from before load once through each game's old version chain and are rewritten as a store, so nothing earned is lost
- **derby**: The four corner floodlights are shaped by a floodlight profile (an IES photometric file the game generates): an even pool, a brighter ring from the reflector and a firm edge. The arena reads a little brighter than under the plain cones
- **pugball**: The night stadium's floodlights throw further out over the pitch than back at the wall, with a firm edge (a generated IES profile). Motion blur opens as your pug nears supersonic and closes as it slows: one view only, High graphics and up, off with reduced motion
- **racer**: Motion blur under a boost in a solo race: the roadside smears while your kart stays sharp. High graphics and up, off with reduced motion; split screen never blurs
- **chromite**: Star glints on blasts, glowing craft and the fighter's chrome (High graphics and up)
- **Tests**: save-store (all seven games: the last old save and an older one load exactly as the new store's slot of the same bytes; control: no import, every game fails), ies-floods (derby and pugball through romdev on GL and WebGPU: every lit flood drawn with its profile, the picture changed and not darker; control: plain cones fail the count), motion-blur (racer and pugball on GL and WebGPU: the shutter opens at speed and closes after, never in two views; control: blur off fails). The flash sweep passes on GL and WebGPU for every chromite, derby, pugball and racer entry with the glints and blur on, every control failing; the program survey of derby, pugball, chromite and racer (native, racer without its gates, and the carts with every gate's runs) finds no state missing. The _auto replays of bikemesa, bomberdude, chromite, derby, pugball and spout reach identical state on GL and WebGPU; check-prompts, cart-art and check-art pass. The per-game save migration scripts are replaced by save-store
- **Tried and not kept**: motion blur in BikeMesa (its side view pans all the time, so the whole picture smeared at an ordinary pace) and Derby (the big-hit slow motion already sells a hit; blur added little); automatic exposure in Racer's Drowned Downtown (the glass tube is not darker than the street, and adapting lifted the night to a washed grey); toon shading on BomberDude's critters (in a match on GL and WebGPU, flat tones lost the fur's shading and the frog's wet sheen, and toon critters sat oddly among the physically lit stones and crates)

## v0.26.0 (2026-11-20)

- **All games**: Engine v0.53.4 (from v0.50.4). Reflection probes are lit as the room around them is: under clustered lights and cascaded sun shadows their captures used the main camera's light data, so reflections came out wrong and differed between GL and WebGPU, and a probe captured once on WebGPU could reflect a darker room. Meshes that repeat cast their shadows as one instanced draw. A material that needs five or more shading parts no longer loses one without a word
- **bikemesa**: Downtown's five reflection probes (captured once, under the city's clustered lights) reflect the same city on GL and WebGPU: at the start line, pixels more than 2 levels apart between the GL and WebGPU carts fell from 4.6% to 0.7% of the frame. Shadow casters repeated across a track draw as one instanced draw (a new program state)
- **chromite**: The live reflection probe the chrome mirrors is captured with its own camera's clustered flash lights
- **spout**: Repeated shadow casters draw as one instanced draw (a new program state)
- **Tests**: Checks for this pin move: every game builds natively and as a cart; the program survey of every game on GL and WebGPU, natively (with every gate's runs, except racer's, whose long races outrun the survey's time limit per run; racer natively on every preset and preset switch) and as carts with every gate's runs, finds no state missing beyond the two added for bikemesa and spout; racer-cup passes on GL with its control; check-prompts, cart-art, check-art and cart-version pass; the _auto replays of bikemesa, bomberdude, chromite, derby, pugball and spout pass natively on GL and WebGPU and the two reach identical state; every cart starts and draws on GL and WebGPU through romdev; BikeMesa's Downtown probes and Chromite's chrome title were compared with the v0.50.4 carts on GL and WebGPU at native scale. None of these games uses TAA

## v0.25.0 (2026-11-19)

- **All games**: Engine v0.50.4 (from v0.49.0). In a cart the wasmcart host draws the on-screen pad, so a phone or tablet never shows two sets of controls: each cart's manifest lists the pad parts the game uses (worked out from its input bindings), and the host draws those. Native builds (desktop, Android) keep the engine's own touch controls as before. Also three.c 0.187.8: no holes in distant ground on Metal (racer's far terrain on a Mac)
- **bikemesa, bomberdude, chromite, derby, pugball, spout**: Their own touch buttons and sticks draw only in native builds; in a cart the host's pad takes their place, and a tap still works every menu

## v0.24.0 (2026-11-19)

- **All games**: Engine v0.49.0 (from v0.46.0). A level loaded in play shows the loading screen instead of freezing the window, the loading bar never steps back, overlays draw at the output's full size over a scaled scene, and water shows what is just under its surface
- **All games**: No more frozen start-up. Every game used to build its fonts, textures and first scene inside one frame before the first picture; each now loads a step a frame under the loading screen with its bar, then compiles its shaders a slice a frame under the same bar
- **racer**: The demo race behind the title and every race picked from the menus (start, restart, next map, the cup's next race) load in stages under the loading screen instead of one frame of over a second followed by long shader compiles. The terrain fills on every core, and the track clearing that follows (which held one frame for 1.3 to 1.9 s) goes in small bites with a "Preparing the track" bar
- **spout**: Start-up's longest frame went from 310 to 830 ms to under 100 ms; the paper textures are made on every core (the world's first build from about 130 ms to about 35 ms)
- **derby**: The fonts load under the loading screen instead of a first frame of 120 to 145 ms with the bar at 0
- **pugball**: No 0.75 s frozen first frame: the fonts and the title stadium load under the loading screen. A first match in a new stadium compiles its shaders under the loading screen (stadium 2 used to stop for 1.36 s in one frame), and the arena's collision mesh builds in 1.5 ms instead of 82
- **bomberdude**: No 0.5 s frozen first frame: the fonts and the title load under the loading screen
- **bikemesa**: Start-up's longest frame went from 590 to 730 ms to under 100 ms. A race loads under the loading screen with the countdown after it: Downtown used to freeze for 476 to 588 ms (its street signs now decode a few a frame), and now loads in steps of at most about 130 ms
- **chromite**: Start-up's worst frame went from 0.9 to 1.8 s to about 170 ms (its maps are made in bands over frames, on every core). Levels 2 and 3 load in about 80 ms frames instead of 256 ms, and a graphics preset change on the title in 68 ms instead of 1.0 to 1.3 s
- **Tests**: bikemesa-djbike compares the game's named state (no longer the host's audio and job counters) and bounds the canyon's grass blades as every Red Rock Run gate does, and runs on WebGPU too

## v0.23.3 (2026-11-10)

- **racer**: Wreck Orbit's corkscrew cages cast no shadows. Their frames pass the kart about three and a half times a second, and their sun shadows swept over the kart and the road as often, a regular light and dark pulse. The frames and their glowing rings look the same; the kart stays evenly lit through the corkscrews

## v0.23.2 (2026-11-10)

- **racer**: Nothing at the start of a race flashes any more, and the salt flats' kerbs stop flickering. GO! fades in over a tenth of a second instead of appearing whole in one frame. A taken item box shrinks away instead of swelling to over twice its size, and boxes near a camera shrink out of the way. A box taken near a camera lights up softly and throws no sparkles (they used to fly back through the view as a cloud of pale discs). Sparkles fade in instead of starting white at full strength. A quick run of boosts flares once. The sparkle, spark and flare pools are larger, and a new flash light takes over the dimmest light, so an effect still on screen is no longer cut off in a frame. Kerb stripes blend softly into each other and the pale stripe stays near the red one's brightness, which ends the 20 Hz flicker at the edge of the view at speed. The flash sweep's salt flats and orbit entries pass on GL and WebGPU, and their known-failure marks are gone

## v0.23.1 (2026-11-10)

- **derby**: The cover's hit moment lit: the yellow car reads at a thumbnail's size, with the glass and mud flying off the hit under the floodlights, still at night. The `keyart` command takes `light <energy>` for a lamp of its own over the car
- **spout**: A new cover rendered from the game: the paper spider mid-leap high on the barn gutter, seen from above with the pipe and the garden far below. A `keyart` command (the camera held round the spout from the spider, the HUD off) replaces the autopilot build's environment switches, so key art renders on a cart

## v0.23.0 (2026-11-10)

- **All games**: Engine v0.46.0 (from v0.44.2): the flash check and GPU timing run through romdev; a test's scripted finger taps on the frame it lands on a native run.
- **Tests**: the flash sweep runs every entry on the built cart through romdev on GL and WebGPU side by side, with the engine's `flash-check --host romdev`: one `frame({op:'flash'})` call a run (the server steps the frames, filters each in linear light and applies the WCAG 2.3.1 / Harding rules with the 8 Hz strobe control) instead of a native run; `--host native` keeps the old way. Derby, BomberDude, Pugball, BikeMesa, Spout and Chromite pass every entry on both backends
- **racer**: two sweep entries are marked as known failures, waiting on the game: at speed the kerbs' crisp red and white stripes pass the corner of the view about 20 times a second (a regular 20 Hz flicker on the salt flats, just over the bound on an integrated GPU and under it on a discrete one), and off the orbit track's start the item boxes taken at the chase camera (their sparkle bursts and light, the boxes' shells sweeping the view) and the start boosts' flares flash the bottom of the view four times in a second

## v0.22.0 (2026-11-10)

- **All games**: Engine v0.44.2 (from v0.42.0). The menus take touch: a tap works the title, pause, settings and graphics pages, and a tap on the join screen seats you and starts. While a game loads, its first frames draw the shadows and lights play draws instead of leaving out the sunlit parts of the scene (and a red "no program" warning up for good)
- **All games**: Each game carries its name for launchers and frontends: BikeMesa, BomberDude, Chromite, Derby, Pugball, Racer and Spout
- **derby**: A new cover: the yellow car in a hit under the floodlights, rendered from the game itself
- **Tests**: BikeMesa's ride gates (tricks off the jumps, lane changes, contact between riders, the wrecking ball, the moon's big jump) play the cart through romdev timed from the game's own state: they press through the menus as each screen comes up and play the ride from the countdown's GO (debug field `ride.start`) instead of fixed frame numbers, with timings that follow Red Rock Run as it is now (its opening loop, the pinch on lane 0). Every game's cart surveyed as a player's machine runs it finds no missing program, and CI checks every cart's launcher art with the engine's check-art

## v0.21.0 (2026-11-09)

- **All games**: Engine v0.42.0 (from v0.38.9, three.c v0.187.7). Terrain reads two cells for its tiling instead of three (racer and BikeMesa draw their ground a little faster, with a slightly crisper surface), reflection probes capture at their own size and spread the work over frames, and a distortion no longer splits into rainbow colours
- **bomberdude**: Team battles (TEAMS beside FIGHT: P1+P2 against P3+P4, or P1+P3 against P2+P4; a round ends with one team standing, and the computer players never bomb a teammate), a CATCH-UP row that starts whoever is behind in round wins in a bubble, and a RANDOM arena button
- **chromite**: The first command craft can be beaten by a newcomer. Under the modern rules its beam charges before each burst (a cyan glow swells at the muzzle with a soft sound) and rests after it, its aimed slugs come slower and half as often, and the level 1 craft has 65% of its hull. Classic keeps the original fight
- **derby**: Mud that reads as mud: the wheels throw it up the flanks and onto the tail, darkest just after it is thrown and lighter as it dries, full after about 160 m of driving. A bumper hanging by a bracket or a sprung bonnet comes off on the next hard hit and lies in the dirt. The results open on a slow replay of the bout's biggest hit (a press skips it)
- **pugball**: Hard touches and demolitions hold the match for a beat. BIG CAT, a fourth party rule (the cat half as big again). Lower boards and steeper stands put the crowd in view, a goal sends rings through the air and leaves its confetti on the turf until kickoff, and the night stadium's floodlights draw beams through the haze from Medium effects
- **racer**: The chase camera follows the kart over the jumps again (since v0.20.1 it held still at every jump as if the kart had fallen off the road). Frost's ground stays drawn when the graphics drop from High to Very Low in the middle of a race. Karts sit on the road on every map (checked every frame of a lap of each map on GL and WebGPU)
- **spout**: A line to let down and reel home ({down} + {silk}), a web that stops the next wash or knock ({brace} + {silk}), two-hand climbing (the shoulders pull hand over hand) as a choice on the spout select, the best climb of each spout kept and climbing beside you as a paper ghost, ribbons for catching every fly and for a dry climb, and a pipe that soaks darker in the rain. Saves go to version 5 (versions 3 and 4 carry forward)
- **Tests**: every gate's switches reach a cart on romdev, the scripts that play through romdev decide every 100 to 300 ms and step the frames between in one request, the touch-first gates' controls run without the touch hint, and racer-jump-camera follows the chase camera over every jump; chromite's newcomer gate plays level 1 with a person's reaction time, aim error and missed rounds

## v0.20.1 (2026-11-08)

- **All games**: Engine v0.38.9 (from v0.38.8). The shell's Settings page has no Screen shake row: no camera shakes, and hits, landings and blasts are felt in the pads
- **racer**: Salt and Orbit pass the flash sweep, so `tests/flash-sweep.json` has no known failures left. On Salt the derrick field throws no sun shadow (its lattices laid a grille of shade across the lanes that flickered past at speed); each derrick stands on a pad of dark oiled concrete that stands proud of the crust. The container rows before the jumps stand end to end instead of barring the road with shade every 13 m, a jump's hazard stripes are yellow on dark ochre with softly glowing chevrons, and the boost pads sit on light teal ground
- **racer**: A fall off the road (into space on Orbit) no longer tumbles the camera with the kart. The view holds still where the fall began and watches the kart drop away, then cuts once back to the chase at the respawn

## v0.20.0 (2026-11-08)

- **All games**: Engine v0.38.8 (from v0.38.3). Its explosion kit swells over a few frames instead of flashing on the first one
- **All games**: No strobing. `tests/flash-sweep.mjs` plays a stretch of each game's brightest play (natively, on GL) through the engine's flash check, which holds it to the photosensitive flash limits: at most three general or red flashes a second over a sixth of the screen, small lights switching together, no regular flicker above 3 Hz. Every entry runs a control, the same frames under an 8 Hz full-screen strobe, that must fail. The flashes it found now rise over a few frames and fade over many, a burst holds a light up instead of restarting it, and any blink is at 2 Hz or slower. AGENTS.md has a No strobing section
- **All games**: No camera shake. Blasts, goals, crashes and hard landings rumble the pads instead. bomberdude-no-shake, pugball-no-shake and bikemesa-no-shake count frames whose camera moved unlike the smooth follow, each with a control that puts the old shake back and must fail
- **bikemesa**: Crashes and hard landings shook the camera and rumbled nothing; they now rumble the rider's pad and the camera holds steady
- **bomberdude**: Revenge riders (Battle, on by default). A knocked-out player rides the rim wall and throws a bomb every 2.5 s; a rider's bomb that knocks someone out swaps the two. The computer players ride and aim too, and a person just knocked out is told how once the first throw is ready
- **bomberdude**: A faster opening. Each start keeps a pocket round it, so a first bomb always has a corner to hide behind, and the arenas hold fewer crates (Clover 58% of the open tiles). With riders and three or four players, HURRY UP drops the clock to 30 s once only two are standing. Median round on Clover 62 s before, 69 s now, with first contact in about 11 s instead of 18
- **bomberdude**: Every arena is open in Battle from the start (Adventure still opens its stages in order). The glove power-up throws the bomb underfoot or the one just ahead three tiles, over what is in the way. The round end names the most knockouts, the chains and who fought back in
- **bomberdude**: The blast is a flame cross of rounded slabs along each arm to the last tile the fire reaches, with a white-hot core through a thinner orange skin; it swells over four frames and wavers at 2.4 Hz. The camera sits lower and closer (about 52 degrees) with the whole arena and a rider on any wall still in frame. Sandstorm Ruins' crates are dark weathered wood against the sand
- **chromite**: Modern rules (the default; the classic ones are a row on the title, kept in the save). An enemy that gets past costs twice its score and the chain, never a ship. After the last ship, the results card offers a continue that plays on from where the run ended with three ships and the score from zero. Classic has no continues
- **chromite**: Scoring: chains (kills close together raise a multiplier up to x5, shown with a draining bar), point blank kills score double, and a boss's fall or the super bomb turns enemy rounds into score chips that fly home to the ship. One GAME OVER on a kinder results card, and the fleet holds its fire while the ship is down
- **chromite**: Feel and readability: pads rumble on hits, bombs, escapes and big kills, and a boss's fall holds for three ticks. Enemy rounds are magenta and cyan with white cores, the ship's bolts thinner and dimmer, deck lamps warm, and a ringed white hit-point dot over the ship. Bosses shed six rim plates as their hull goes and switch to a second attack at half; big kills throw shock rings; blast lights ramp over a few frames
- **chromite**: Three stage worlds in turn: the fortress, an orbital ring over a turning planet (its map repeats so continents and cloud bands read at the ring's scale, its equator up) and a foundry whose melt channels glow under the action. Every third fortress and foundry segment opens on a pit down to a machinery floor under a sweeping work light (its parts throw no sun shadow)
- **derby**: Weight classes, picked on the title with left and right (kept in the save): the sedan is light (more pull, top speed and grip), the wagon middleweight, the pickup and the van heavy. Over 200 computer bouts no body's wins per start are more than 20% off the mean (the van was 47% under). A newcomer in the default sedan now survives the opening: the first wreck came at 7.9 s with the old bodies, now at 23.7 s
- **derby**: Damage drives: a hit beside a front wheel bends it and the car pulls toward that side, a battered flank's tyres grip less, a failing engine tops out lower. Steam from a staved-in radiator; a pool of oil spreads under a car below 30 hp
- **derby**: A crash of 9 tonne m/s or more on a player's car gets a beat (the bout slows to a third for six ticks while the sound runs on); every hard hit throws a ring of dust, the crowd swells with the size of a hit, and the pads rumble on crashes, wall hits, landings and wrecks. When two are left the game calls it, the crowd and the music come up and the chase camera eases back. The camera no longer shakes
- **derby**: The rust at the sills, arch lips and door bottoms fades in smoothly instead of stepping cell by cell; the near dust fog is thinner; failing headlamps and the fire light flicker slowly and crash flashes do not stack. The floods stay sodium orange
- **pugball**: The Exhibition plays any of the five stadiums from the start (the Pug Cup still opens its fixtures in order, and its wins still unlock the hats and trails). Party rules on the team sheet's KICK OFF row: MOON CAT (the cat at 40% gravity) and BOTTOMLESS BOOST; the Cup plays straight
- **pugball**: The kickoff countdown sits in one block under the scoreboard and steps aside where it would cover the cat, keeping the side it stepped to. The chase camera keeps off the goal posts and crossbar and, when cramped in a goal mouth, looks down over the pug so it stays in the picture. The view opens up to 9 degrees as a pug nears supersonic, 2 more on boost. Full boost pads glow a saturated orange with a slow swell, empty ones are dark steel. A goal no longer shakes the camera
- **racer**: The flashes the sweep found are gone or slowed: the boost pads' chevrons sit close to the ground in brightness, the exhaust has no white-hot core and its cones grow and shrink over a few ticks (and shrink away when a bump or a close call pushes the chase camera right onto a kart), the INCOMING warning fades in and holds steady, the lock-on ring turns and swells slowly, brake lights ease, a shocked kart's paint swells at 2.3 Hz, a missile's flame and trail light fade out at the camera, the orbit road's centre line is solid, and HUD blinks are at 2 Hz. Known failures, marked in `tests/flash-sweep.json` and being fixed: racer-salt and racer-orbit late in a race at speed, 4 flashes a second where 3 is the limit (a gantry's shadow lattice at 185 km/h on Salt, the tumble of a fall into space on Orbit)
- **spout**: Hazards that cross the climb: in the warning and the rain the stream nearest the spider is pushed round toward it (a walk round outpaces it), and the paper bird comes sooner and more often and marks where the spider will be when it pecks. Neither reaches below the first bracket, where a newcomer learns the weather
- **spout**: Par times and paper medals for each spout (gold at par, silver within a third more, bronze for the top), on the win card and the spout select. The time card stands on the left rail and the banners in the lower right, so nothing covers the pipe above the spider. High and Ultra have a miniature's depth of field in play
- **Tests**: newcomer gates for bomberdude, chromite and spout (from power-on by what the screen shows, alone and with an idle second seat, each with a control that must fail); derby-opening, derby-beat, pugball-feel, spout-feel and chromite-rules, each with controls

## v0.19.8 (2026-11-08)

- **bikemesa**: The program table has the two states the rider pick and the first track draw at Low and Very Low on WebGPU (the grass and the low terrain). A machine that Auto stepped down saw the red no-program banner over the rider pick, and no grass. `tests/bikemesa-low-programs.mjs` checks the title, the rider pick alone and in split screen, and the first seconds of track 1 at both presets on GL and WebGPU through romdev
- **racer**: The karts throw their shadows below High again (the sun's shadow box ended short of the road, so the karts looked to hover), each kart darkens the road where it meets it (so it sits on the road in the shade of a stand or a bridge and on the night map too), and each wheel is drawn on the road from the pose the kart is drawn at, not a tick behind. `tests/racer-grounded.mjs` gates all three on every map, on GL and WebGPU

## v0.19.7 (2026-11-08)

- **bikemesa**: A pad that joined the rider pick and then presses nothing for 5 s no longer holds the start. Once P1 is ready, P1's panel offers start now, and the idle seat sits the race out. A seat still picking is waited for as before
- **racer**: In split screen, a seat that joined and presses nothing for 5 s on the ride pick no longer holds the race. P1's READY! button turns to START NOW, and the idle seat sits the race out
- **racer**: A race ends 40 s after the first person over the line (with nobody racing, the first kart), not after the first kart of all, so a slow newcomer is never cut off because the computer field is home
- **derby**: The controls hint stays up from the countdown until each player gives it gas (or 10 s into the bout), on one screen and in every split view on that player's own pad. Before, split screen showed no controls, and one screen only for the 3 s countdown, while the gas is not the button the title names
- **pugball**: Every split-screen view shows its player how to drive at the first kickoff (the throttle is on the triggers). Before, split screen left the line out
- **Tests**: newcomer gates, each the built cart through romdev on GL and WebGPU with a control that must fail: `bikemesa-newcomer`, `derby-newcomer`, `pugball-newcomer`, `racer-newcomer` and `racer-slow-finish`. Each tears its romdev host down when it exits. AGENTS.md says every new game needs a newcomer gate and an idle-seat gate

## v0.19.6 (2026-11-08)

- **All games**: Engine v0.38.3 (from v0.38.1). The engine's grounding check judges a wall or a row of stands at its foot nearest the camera and leaves out what stands around the camera (the wall ring, the floor), instead of the middle of its box; cascaded sun shadows skip their lookups where no cascade weighs in. Every game has a program for everything it draws at every preset on GL and WebGPU with the new engine, and the quality range gates pass with the limits of v0.19.4
- **derby**: The grounding sweep no longer needs a size cap of its own. A frame with fewer than 5 bases counts toward the sweep but is not judged alone. The sweep runs as four gates, quality-grounding-derby-1 to -4 (Very Low and Low, GL and WebGPU)

## v0.19.5 (2026-11-08)

- **All games**: Engine v0.38.1. Every cart's manifest says which version it is: a release's carts carry the release's version (every cart said 0.1.0 before), and a cart built from any other commit says `<last tag>-dev.g<commit>`, so it is never taken for a release. The engine works the version out from the checkout on every build; `project.cwproj` no longer carries one. Engine v0.37.0 and v0.38.0 (the 2D renderer's HDR canvas, post chain, tiled lights and global illumination) come with it
- **All games**: The desktop and Android packages take the same version as the carts (`cwexport` follows the engine's rule), and the release checks that every cart's manifest and every package's name carry the tag's version (`tests/cart-version.mjs`, which every build runs on the carts too; its control, a cart rewritten to another version, must fail)

## v0.19.4 (2026-11-07)

- **derby**: At night Very Low and Low light the arena with two floodlights as lights that cast, one from each end of a long side, a little flatter than before, in place of one on Very Low and four on Low. The cars are shaded from both ends and stand on their shadows through the whole bout, not only at one moment of it. Low costs 0.37 / 0.38 of High (GL / WebGPU), down from 0.54 / 0.59, and Very Low 0.28 / 0.29; the range gates hold derby to 0.30 and 0.44
- **derby**: The grounding gate judges a sweep of the autopilot's bout, every 50 frames from frame 300 to 900, on Very Low and on Low, GL and WebGPU, instead of one frame of Very Low. Its control (each frame and the whole sweep with no shadows) must fail

## v0.19.3 (2026-11-07)

- **derby**: The night arena keeps its shadows on Very Low and Low. One floodlight becomes a light that casts a shadow from above, so every car is shaded and stands on its shadow instead of floating; on Low the other three floodlights cast too. Very Low costs 0.27 / 0.29 of High (GL / WebGPU) and Low 0.54 / 0.59; the range gates hold derby to 0.32 and 0.66

## v0.19.2 (2026-11-07)

- **All games**: Engine v0.36.1. On WebGPU a game's GPU time now includes its reflection probe and sky captures (they were untimed), every frame is timed, and the range gates count a frame as the sum of each pass's average
- **chromite**: Its WebGPU High now counts the chrome reflection's captures (about 1.6 ms a frame), so its WebGPU shares are true: Very Low 0.46 and Low 0.58 of High
- **All games**: GPU time on Very Low and Low as a share of High (1080p, Radeon 890M, GL / WebGPU, measured on a quiet machine): racer 0.55 / 0.44 and 0.66 / 0.56; BikeMesa 0.37 / 0.35 and 0.53 / 0.50; derby 0.29 / 0.28 and 0.37 / 0.37; pugball 0.33 / 0.35 and 0.47 / 0.50; bomberdude 0.43 / 0.39 and 0.55 / 0.51; chromite 0.42 / 0.46 and 0.55 / 0.58; spout 0.29 / 0.21 and 0.37 / 0.41. The range gates hold each game to these shares plus 0.06 (spout's Low to 0.45 of High)

## v0.19.1 (2026-11-07)

- **racer**: The options page has no Text background row: every line of the racer's screens is outlined and shadowed already, so the setting made no difference
- **racer**: At 200% text the TRY ME tag on the assists row is sized from its word and sits between the row's name and value (it stays away when there is no room), the place suffix and the number of racers keep clear of the place, and the lap record star fits between the best lap and the points
- **bikemesa**: On Very Low each bike has a soft shadow under it, so the rider no longer looks as if it hovers where the shadows give a small figure almost none
- **derby**: On Very Low and Low the soft shadows under the cars are drawn, and reach past the body all round: they were placed every frame but never sent to the GPU, so the cars sat on nothing
- **Tests**: bikemesa's input scripts step through the bike colour choice, its ride and two-player race run long enough for Red Rock Run's opening loop, its respawn sweep counts the newer tracks; racer-trial has the time its long run needs; the touch tests of bomberdude and pugball expect the state their inputs reach now

## v0.19.0 (2026-11-06)

- **All games**: Engine v0.36.0. Low and Very Low cost less GPU time with the same picture or close to it: both draw the scene into a smaller HDR target (half the bytes a pixel), Low runs the fog, the edge smoothing and bloom inside one final pass with a lighter first bloom level, and draws no volumetric fog or heat haze. A sky whose light keeps easing re-renders at most every 8 frames on Very Low, 4 on Low and 2 on Medium (spout's weather changes cost about 3 ms of GL time a frame before)
- **bomberdude**: Low and Very Low draw the arena after a depth pass, so the crates, walls and grass stacked over the meadow are shaded once a pixel
- **chromite**: The chrome reflection is refreshed every eighth frame on Low, as on Very Low (every other frame from Medium up)
- **All games**: GPU time on Very Low and Low as a share of High (1080p, Radeon 890M, GL / WebGPU), before -> after: racer 0.46 / 0.41 -> 0.42 / 0.38 and 0.67 / 0.59 -> 0.49 / 0.48; BikeMesa 0.43 / 0.39 -> 0.38 / 0.38 and 0.67 / 0.64 -> 0.53 / 0.49; derby 0.33 / 0.33 -> 0.27 / 0.28 and 0.42 / 0.43 -> 0.35 / 0.37; pugball 0.35 / 0.40 -> 0.35 / 0.35 and 0.55 / 0.59 -> 0.64 / 0.49 (the GL Low figure varies run to run with the same frame: 0.41 in an earlier run); bomberdude 0.55 / 0.51 -> 0.43 / 0.39 and 0.79 / 0.75 -> 0.57 / 0.51; chromite 0.29 / 0.61 -> 0.27 / 0.54 and 0.90 / 0.75 -> 0.38 / 0.71 (WebGPU does not time the reflection captures, so its High reads low); spout 0.71 / 0.39 -> 0.15 / 0.28 and 0.85 / 0.57 -> 0.21 / 0.37. The range gates (tests/quality-range-1 to -8) hold each game to these shares: spout to Very Low 0.3 of High, derby and spout to Low 0.45

## v0.18.1 (2026-11-06)

- **All games**: Engine v0.34.3. Control hints for movement show the d-pad, with the arms to press solid, wherever the d-pad and the left stick both move: steering, leaning, moving and the menus. A single direction lights its one arm. Actions only a stick does still show the stick
- **All games**: The graphics page keeps every row on screen at 200% text, the Resolution row included: its names and values are laid out from their measured widths
- **racer**: No more graphics errors on WebGPU at Very Low while the camera is under the water on the flooded track
- **racer**: Tilting in the air also takes the d-pad up and down, so the controls page shows the d-pad for it like every other movement

## v0.18.0 (2026-11-06)

- **All games**: Engine v0.34.1. A Very Low graphics preset below Low, for handhelds and older laptops. It keeps the full resolution and gives up what costs most: the sun's shadow only, with small objects left out, no multisampling, bloom, ambient occlusion or volumetric fog, fewer particles and less grass, and a cheaper lighting model. Low and Medium also drop the 4x multisampling. The resolution setting is its own choice now: picking a preset no longer resets it
- **All games**: Every game draws everything at every preset with nothing missing: program tables regenerated, each game's quality sweep (tests/<game>-quality.mjs) at all five presets and with Auto stepping down in play, on GL and WebGPU
- **All games**: Launcher art in every cart: an icon, a cover with the name, a background, a logo, the title screen and three or four labelled screenshots of real play, with a short description and the author. A launcher that reads the cart's art shows them without running it
- **All games**: GPU time on Very Low against High (1080p, Radeon 890M, GL / WebGPU): racer 5.0 / 4.6 against 10.3 / 10.5 ms, BikeMesa 2.2 / 2.7 against 4.6 / 6.2 ms, derby 6.2 / 3.8 against 11.1 / 10.2 ms, pugball 4.8 / 4.1 against 10.5 / 8.7 ms, bomberdude 7.4 / 3.4 against 11.4 / 6.8 ms, spout 6.3 / 2.1 against 8.2 / 5.2 ms, chromite 4.1 / 4.0 against 12.5 / 7.6 ms; the range gates (tests/quality-range-1 to -8) hold each game to these shares
- **All games**: Readable text: body text (HUD values, menus, hints) is at least 26 px at 1080 lines (2.4% of the screen height) and nothing is under 18 px, in split screen too. Each game's settings or pause menu has Text size (100% to 200%) and Text background (off, outline, panel) rows, kept in its save (older saves still load), and every screen lays out from the size its text draws at, so 200% keeps HUDs, menus and results apart
- **bomberdude**: The player cards show bombs, fire and speed as icons with their numbers; at large text the cards go down both sides of the arena
- **pugball**: Team names, the boost gauge and the camera chips are larger in every view, four-way split screen included; the team sheet and stadium select scroll at large text
- **derby**: The HUD plates in split screen keep their text size and size themselves from it; the pause menu has Text size and Text background rows
- **racer**: The speed, lap, place and battle readouts keep the body size in split screen; the options page has Text size and Text background rows and scrolls when they do not fit
- **derby**: On Very Low and Low, where the floodlights cast no shadow, each car has a soft dark shadow under it, so no car looks as if it hovers
- **chromite**: The reflection probe captures less often on Very Low and Low, so those presets cost less than High (Low cost more than High before)
- **chromite**: The graphics setting is saved in full (it lost part of its value in one byte); older saves still load

## v0.17.1 (2026-11-03)

- **All games**: Engine v0.30.1: the analog stick prompt is a picture of a thumbstick, with the other stick shown smaller beside it, instead of a ring and dot that read as an eye. Single-letter keys are drawn larger so they read in small hint text

## v0.17.0 (2026-11-03)

- **All games**: Controls are shown with the engine's button prompts (engine v0.30.0). On a pad a four-dot diamond marks the face button to press, with shoulder, trigger and stick pictures for the rest; on a keyboard it shows the key; on a touch screen it shows touch until a pad or key is used. Prompts follow whichever device each player last used and follow rebinding
- **BikeMesa**: On the finish screen Esc goes back to the bikes, as its label says, instead of retrying
- **pugball**: The pads 2 to 4 join line shows the pad's buttons; a first tap or click picks the menu item under it
- **bomberdude**: The controls line on the players screen no longer overlaps the player cards
- **derby**: Each join plate shows its own seat's buttons
- **spout**: On the pause card the quit prompt shows Backspace, the key that quits (Esc resumes)
- **racer**: The controls screen shows your actual bindings, so a rebound action shows its new button; the pad picture's face buttons are one colour
- **chromite**: The title, pause, game over and self-destruct lines show button prompts

## v0.16.23 (2026-11-01)

- **BikeMesa**: Reloading tracks no longer runs the cart out of memory: each load left a whole rider behind (about 8 MB on the first track), which crashed the game after about 84 loads. The log and a `mem` debug command now show memory at each load

## v0.16.22 (2026-11-01)

- **racer**: The truck's windscreen is an open frame: the opaque glass hid its driver and left only the wheel and hands on show

## v0.16.21 (2026-11-01)

- **racer**: An open helmet's dust wrap is dull cloth lying flat on the face (in v0.16.20 it stuck out in the suit's colour like a beak)

## v0.16.20 (2026-11-01)

- **racer**: The drivers look like people: a shaped racing suit with sloped shoulders and a harness, tapered arms and legs, gloved fists, closed helmets with visors (or open ones with goggles and a dust wrap), a thin scarf; the propeller beanie and helmet spikes are gone

## v0.16.19 (2026-11-01)

- **racer**: The wall's U needs steering: the road does 80% of the turn and the rest is the driver's, so a kart that does not steer runs wide into the outside rail and loses speed
- **racer**: A kart takes one item box from a row, the nearest it touches, even when it touches two

## v0.16.18 (2026-11-01)

- **racer**: The chase view keeps up through the wall's U (it fell 45 degrees behind the kart and stared at the outside rail)

## v0.16.17 (2026-11-01)

- **racer**: The wall's U carries the kart round like a rail: in v0.16.16 it slid to the outside rail and fell from 38 to 23 m/s at the top; now it holds 38 m/s within 2.7 m of the middle at every entry speed tried, 2.7 s on the wall; Fairgrounds' medal times from the measured lap

## v0.16.16 (2026-11-01)

- **racer**: Fairgrounds' wall U-turn is tight now: the course's two long sides pinch in to it through S bends and the map runs about 70 m further out, and the U is one 68 m arc on 100 m of wall (it was 291 m of wall, about 210 m across)

## v0.16.15 (2026-11-01)

- **racer**: Fairgrounds' second U-turn really goes up a wall now: a new road piece (P_WALLU) curls the road up onto a 110 m painted wall, climbs it, arcs over and along it and comes back down to the ground going the other way, the kart's up level the whole way (v0.16.14's level turn on a steep bank was not that); time trial times sit on see-through panels; a CPU kart backing round for 2 s turns round forwards instead (one slid backwards down a Temple wall for 50 s); debug: karts.y, karts.upy

## v0.16.14 (2026-10-31)

- **racer**: Fairgrounds' second U-turn is now a wall turn: the road banks to 78 degrees over 330 m on low walls so the fair stays in view, carried on rusted hydraulic rams and raking struts on concrete pads over a dug pit; karts hold to it like a loop but can still drift and pass; entries from 38 to 58 m/s run clean, faster ones scrape the wall without falling; debug: put <s> [speed] [lat] and karts.lat

## v0.16.13 (2026-10-31)

- **racer**: Fords drag less and a boost skims them (a kart crawled at half speed for 5 to 7 s of every lap on Drowned, Temple and the Dam, with no way round); at least 40 s between Shockwaves (at 25 s one spun the leader about three times a race)

## v0.16.12 (2026-10-31)

- **racer**: Engine v0.28.6 (no stall on the first turn, water as before v0.26.0); art from a race-camera survey of all eight maps: Frost's road is the photographed packed snow with tyre tracks (it was a flat white), its aurora has no hard hem or cut ends; Temple's walls are stone, not green, under a blue-sky ambient; Salt's sky is no longer green; the Dam's rainbows are a faint arc; Drowned's lit windows are lit from the ceiling and dimmer, its road glow a sheen

## v0.16.11 (2026-10-31)

- **racer**: Concrete roads mostly grey and paler (the photo's brown read as chocolate in a warm sun); the Dam's ground bounce less red, so its steep shaded climb reads as weathered concrete

## v0.16.10 (2026-10-31)

- **racer**: Salt's standing stones are weathered textured rock, more and rougher drums in buff and grey (flat pink drums with gold tops sat oddly on the photographed land)

## v0.16.9 (2026-10-31)

- **racer**: Temple in hazy mid-morning light, with twice the palms (it read as a temperate wood in a dusk sky): four views 7.8 ms on the 890M, Low in lean mode 6.0

## v0.16.8 (2026-10-31)

- racer at Low: terrain's macro colour from 40 m (0.5-1 ms of the 890M's scene pass, no change seen from the race camera); log marks at the green light and the race's end, for a host with no debug channel

## v0.16.7 (2026-10-31)

- **racer**: Auto measures only from three seconds past the green (it stepped Medium to Low on the load's tail and the countdown); below High the sun's shadows reach 70 m (a seventh to a quarter fewer draws, no change seen from the race camera)

## v0.16.6 (2026-10-31)

- examples on cartwheel-engine v0.28.2: Auto's level is saved and retried one level up each run; tables regenerated. racer: writes the settings when Auto steps, so a weak machine starts its next session at that level. BikeMesa: BIKEMESA_BENCH_QUALITY turns Auto off before it sets the level (the other order reset it to High).

## v0.16.5 (2026-10-31)

- **racer**: Auto takes one step a race (a step shows only in the next race's scenery, so it walked High to Low on one heavy race); examples on cartwheel-engine v0.27.0 (full resolution is the default)

## v0.16.4 (2026-10-30)

- examples on cartwheel-engine v0.26.1: Auto graphics reads the real clock, so it steps down on a libretro core, which delivers a fixed time step (the Vega 8 box never stepped); tables regenerated. Every game stays at full resolution under Auto (Auto gives up detail, never pixels). BikeMesa: the seven draw states its table lacked on the new engine (the red banner on Red Planet).

## v0.16.3 (2026-10-30)

- racer perf on weak machines (a Vega 8 at 40-55 fps): below High the graphics settings build what three or four views get at any number of views: shorter ranges, fewer trees, no tree shadows, no planar water, no ambient occlusion and so no depth prepass (that pass doubles the draws, 20k WebGPU calls a frame on the Dam). Dam 1332 draws to 401, Temple 1872 to 734; on the 890M Temple 14.4 to 7.8 ms of CPU and 13.2 to 7.6 of GPU. Auto's budget 17.5 ms (the default 19 sat at 53 fps at High), at full resolution always (Auto gives up detail, never pixels), terrain follows the settings, the level goes in the log. Temple: palms (tools/palm-gen.py) and giant calathea leaves, canopy to 170 m; CREDITS

## v0.16.2 (2026-10-30)

- **racer**: The time trial's ghost draws again (it took the tyre's rough diffuse, a state no table has for a see-through material)

## v0.16.1 (2026-10-30)

- cartwheel-engine v0.25.4 SDKs (games link on macOS again)

## v0.16.0 (2026-10-30)

- **otium**: A Roman trade game where time moves only while you act
- **otium**: Board-game goods and values, a calm icon HUD, gates on every host
- Revert "otium: board-game goods and values, a calm icon HUD, gates on every host"
- Revert "otium: a Roman trade game where time moves only while you act"
- examples on cartwheel-engine v0.24.1 (scattered glTF trees keep their crowns). racer: the debug command eye (a fixed camera for stills on a cart, as RACER_EYE natively) and tools/rd-shot.sh (stills of the cart on romdev)
- **racer**: Breakout's yard floor at half the repeat (at 9 m its cracks read as giant tiles), Sunspire's mud warmer and brighter (it read near black)
- **racer**: One Shockwave at a time and none from a box for 25 s after one goes off (a leader who missed a hop was spun five times a race: the keyboard-driven bot on Salt Flats, 5 of its 6 spins); RACER_STATS adds the human's wall hits, spins by cause, falls, hits taken and seconds crawling under half speed
- **racer**: A square hit on a wall in a race turns the kart's speed along the wall the way the road goes, keeping some of it (driven straight into the Refinery's last bend at 41 m/s a kart was thrown back at 11 and crawled for 2.5 s, every lap); keyboard-driven bot, 3 laps on all 8 maps: seconds crawling 141 -> 107, its spins 38 -> 25, one fall in the whole field; RACER_SLOWLOG=1 logs each crawl with where it ended
- racer pilot (branch only): the Dam's land on Terrain3D (ambientCG CC0 layers by slope and strata, tools/terrain-layers.sh) with the oax EZ-Tree conifers and Yughues grass as TerrainScatter3D layers (tools/foliage-art.mjs, licences beside them); the debug command eye (fixed camera stills on a cart); tools/rd-shot.sh (stills on romdev); engine v0.24.1
- racer pilot (branch): the realistic Dam, wip: buttes in the land, Poly Haven rock scans (tools/rock-decimate.py, CC0) as scatter layers, matte ground layers, the switchyard pad, no cartoon clouds, mesas or procedural rocks; RACER_NOSCATTER
- **racer**: The realistic Dam. Its land on Terrain3D with photo layers by slope and strata, real buttes in the land, EZ-Tree conifers, Yughues grass and Poly Haven rock scans as scatter layers, no cartoon mesas, cactus, procedural rocks or clouds; the switchyard on a gravel pad; terrain High alone, Medium in split screen; examples on cartwheel-engine v0.24.2 (terrain shading 38 -> 8 ms on a screen of cliffs); CREDITS for the new art; dam_perf.sh takes RACER_EXE
- **racer**: The Dam's rock outcrops only on slopes to 55 degrees and sunk deeper (to 80 degrees and sunk 0.6 they hung off the cliff faces)
- **racer**: The realistic Salt Flats on a shared land module (land.c: a map's Terrain3D, paint and scatter layers): a real mountain range out of the foothills, the pan's white crust and bright salt, the plateau's stony ground, the escarpment's rust rock, gravel fans; rock scans, junipers, pinyons and dry grass; no cartoon ridges, mesas, cliff slabs or clouds (RACER_CARTOON=1 brings the old ground back); 4.1-5.3 ms of GPU at 1 and 4 players; tools/terrain-layers.sh takes the map and Poly Haven sets; CREDITS
- **racer**: Photo bases for road textures (textures.c: a terrain layer's photographed albedo and height, decoded once with a private stb_image and sampled by metres, the generator's lane paint and tyre tracks over it); the Salt Flats' road is now packed salt from the photographed crust, not cartoon hex plates
- **racer**: Photo bases for the concrete road too (the Dam, the arenas' ramps): Poly Haven worn concrete under the slab joints, stains, cracks and lane paint; tools/terrain-layers.sh roads packs the road photos (concrete, race-track asphalt, old asphalt)
- racer CREDITS: the road photo bases
- **racer**: The realistic Frostbite Pass on the land module: snow, drifts, packed verges, grey and dark rock, scree and glossy lake ice painted by slope and height, firs, ponderosas, snags and rock scans; no cartoon peaks, pines, crags or crystals (the aurora, stars, cave and set pieces stay); its cut banks a smooth clamp (a hard one creased into a sawtooth); split screen without tree shadows and with fewer, nearer trees on Frost and the Dam (four views: Frost 7.4-7.7 ms, the Dam 4.3-6.5); examples on cartwheel-engine v0.24.3 (terrain cliffs without bands or diamonds); CREDITS
- **racer**: The realistic Overgrowth Temple: jungle soil, leaf litter, moss, mud, clearings and mossy rock on the land module; a canopy of generated broadleaf emergents and mid-storey trees (EZ-Tree, ambientCG LeafSet004; configs in tools/eztree-configs), Poly Haven ferns and anthurium below (tools/plant-split.py); the temple road on photographed mossy paving; no planar water reflections there (each redrew the jungle), no cartoon jungle or crowns on the masonry; four views 5.2-7.3 ms; water_opts.no_planar; CREDITS
- examples on cartwheel-engine v0.25.1 (three.c on three.js r187): every game's program tables regenerated. racer: the realistic Rustwheel Fairgrounds and Cinder Refinery on the land module with photo wood, metal and dirt roads; Fairgrounds mesas in the land itself, grey weathered plank walls and a clearer dusk sky; the Refinery's plate is rusted paint, not bare metal (a dusk sky left it black); Drowned photo asphalt and building facades; land follows the road grading on Salt, Frost and Temple (ground_bind); reversed depth; rough diffuse on roads, walls, props and rubber; the Dam's brush patches blend in; CREDITS

## v0.15.0 (2026-10-29)

- examples on cartwheel-engine v0.24.0. racer: a blast at a player's camera comes out small, thin and dim (a hit on the followed kart whited out the whole view for half a second), smoke, fireballs and flares fade near the lens (camera_fade); no camera shake anywhere (the pad rumbles); Breakwater's cove walls get rock ledges and strata with grass on them, low sand dunes up the beach and sand tracks up the cliff

## v0.14.3 (2026-10-29)

- **racer**: Breakwater's shore: the sea in over the shallows and the sea bed under it (no grass at the waterline), tide pools, kelp lines and damp patches on the beach; Breakout's yard: the exercise court painted on it, the gate's no-go box, oil stains and puddles, tyre tracks down the canyon road

## v0.14.2 (2026-10-29)

- **racer**: Floodgate's dams get buttress ribs, white water spilling down two chutes into foam, lamps along the crests and a girder under the bridge, the canyon's sides in rock; Breakout gets guard towers with lit cabins at each stretch's corners, razor wire along the walls' tops and a warmer dusk

## v0.14.1 (2026-10-29)

- **racer**: Breakwater is a cove now: grey rock cliffs either side and behind (the land rising behind them, pines and gorse on the rims), the beach running down into the sea at the open south end (drive in and you are back at the boats), grassy terraces behind concrete parapets, a concrete seawall with its parapet, storm line and lamps, a brighter morning
- **racer**: Sunspire Keep sits down in a jungle valley (steep slopes to over its walls, canopy giants leaning in along them), a mud floor and mossier stone; Floodgate's rails are concrete, not hazard stripes

## v0.14.0 (2026-10-29)

- **racer**: Four new arena weapons (arena item boxes only): the Flak Burst (a cone of pellets: close in a kart spins, farther a jolt), the Shock Orb (a slow ball of light set off with a second press, by a foe running into it, or by a blaster bolt for the bigger shock combo), the Rocket Pod (four missiles in a fan) and the Rail Lance (a short charge with its aiming line drawn for all to see, then an instant shot 140 m straight on). HUD icons, their shots drawn, the CPU drivers use them all (and on assault targets). RACER_ITEMLOG logs every arena item used
- **racer**: Two more big capture the flag maps. Floodgate: two dams across a flooded canyon, 740 m flag to flag, three ways across (the broken bridge with a 36 m kicker jump over the water, the covered spillways whose tunnels end in one-way pads up onto the enemy crest and whose roofs are a middle road, the reservoir floor with an island). Spindle: an orbital foundry in half gravity (arena_def.gravity), the enclosed core rail down its spine, broken hull plating with floating kicker jumps, the furnace ring in the middle; Twin Spires' space sky shared (space_sky_build). CPU drivers go straight up a ramp once lined up on it (the route pulled them back to its foot: Mesa Run 1-2 -> 2-3 in a 3-minute round). Breakwater's masts and wrecks set on the ground they stand on. README

## v0.13.0 (2026-10-29)

- **racer**: Assault, a fourth arena round: one team attacks a fortress stage by stage while the other holds it, then they swap and the second attack must beat the first's time. Objectives to destroy (hit points: missiles, bombs, boomerangs, turbo rams), reach or hold; gates and doors that sink away when their objective or stage is done (each a static body of its own); spawns that move up with the stages; defender gun nests that fire homing missiles at attackers in sight. A blaster for any kart with nothing in hand (fast bolts that chip targets and jolt karts). CPU drivers attack the stage's objectives and defend them, their route rebuilt as gates open. HUD: ATTACK/DEFEND, the stage and its pips, a pointer with the target's health, the half clock and the time to beat; news, stamps, results. First map: Breakwater (beach landing, three pillboxes behind a tank-trap line, the seawall gate, a three-terrace switchback cliff, the cannon bunker). New racer-assault gate
- **racer**: Assault plays by full stage rules: both halves always run, the second half's clock is the time the first attack took (the whole clock if it failed), only breaking through counts (no credit for objectives short of it) and two failed attacks are a draw. Karts have hit points in an assault: wrecked at none and back at the team's spawn for the stage (UT's respawn, the attrition that is the defenders' job), healing a while after the last hit; armour on the HUD. Gun nests knocked out wake again 15 s later until their stage is passed (UT's cannons). A hold counts while an attacker is in the zone (a timed hold). +10 points an objective, +25 the last. CPU drivers: a goal counts as seen past its own solid, ramps chained level by level, attackers stay on the objective. Second map: Sunspire Keep (blow the tunnel, drop the drawbridge, hold the altar, destroy the crystal on the pyramid)
- **racer**: Assault's four maps: Breakout (prisoners blast a pen door, take the yard switch, break the portcullis winches, hold the gate lever and hold the pad down the canyon for the lift) and Deepwell (an oil rig over open sea: blow the gangway's boom gate, destroy all four pumps in any order, then the wellhead up the drilling tower) join Breakwater and Sunspire Keep. README: assault

## v0.12.16 (2026-10-29)

- **racer**: CPU karts take a shortcut's bends at a speed they can hold and fly straight off jumps: on a branch the corner speed is judged from where the kart is (it ignored the bend it was in and sped up through the boardwalk's first one into the wall) with less grip trusted beside a wall; in the air a CPU leaves the stick alone and the yaw nobody asks for dies away (the pull to the flight path alone swung the nose 20 degrees off by the Dam jump's landing). Fall sweep, 3 classes x 8 maps x 2 laps: 2 left, none on a shortcut. Time trial references redone (Orbit +1.7 s: the spacewalk is braked for)

## v0.12.15 (2026-10-29)

- **racer**: CPU karts stop falling off open edges: on a branch they brake for the bend by how fast the wheels can turn it (a 40 m bend at 41 m/s was full lock and off the Orbit spacewalk), trust less grip with no wall beside them, and brake harder when over; a kart left facing the wrong way backs round to the line, and if that is blocked turns forward instead (the old escape backed out again and sat there). Fall sweep, 3 classes x 8 maps x 2 laps: 12 falls -> 2. RACER_TEST_YAW turns a test-placed kart off the road's heading

## v0.12.14 (2026-10-29)

- **racer**: Capture the flag cannot stall at 0-0: a carrier at its base scores once its own flag has been away 20 s (both teams holding the other's flag at their bases left whole rounds scoreless: Mesa Run 0-0 -> 1-2, Twin Spires 0-1 -> 1-3), the HUD counts it down (HOME (SCORES IN 12s)); main.c's keyboard bot compares its integer steer with abs, not fabsf

## v0.12.13 (2026-10-29)

- **racer**: Overgrowth Temple thins its trees again with three or four views (70 canopy giants round the pyramid, wider-spaced roadside trees): four views 7.35 -> 7.14 ms CPU, 6.58 -> 6.41 ms GPU

## v0.12.12 (2026-10-29)

- **racer**: Frostbite Pass: the slope ledges are outcrops swelled out of the slope instead of a sheer cliff band over a flat tread (from the road below that read as a grey fence hovering on the snow). Each one rises gently from the hill behind with the snow drifted over its top, drops steeply in front and runs out into a bank of snow at its foot; its whole border ring is sunk just under the ground, its height rolls along its length and it fades into the slope over its ends. Faces that look up wear the ground's own snow colour at that steepness (no bright rim), steep faces are cool slate in strata by height, dusted between; it is wound by its own grid so every face looks up and out of the hill. Four views at frame 1625: draws unchanged (873), triangles 1.77M -> 1.95M; GPU 5.01 -> 5.21 ms
- **racer**: Salt Flats Run road varies by stretch (dark tyre wear heavier into bends, wind-rippled salt drifts across the deck on the pan, an ochre dirt road with ragged ends through the derrick field) laid as skins in the road's own uv; pan set pieces read through the haze (salt stones dark at the foot and gold at the crown, stouter signal towers, the airship's hull weathered dark with a raised nose and a red beacon) and a little less haze at range
- **racer**: Spillway Dam gate hoist towers read as towers from the road: the hoist house sits 8 m up on a flared pier head (was 12) and the towers stand 7.5 m off the road (was 4.2) with their piers running further down the dam face, so the red roof stays in the view as a tower comes alongside instead of the top of the frame cutting it to a stump
- **racer**: Cinder Refinery cutting's strata read: the old skin followed a terrain cliff and lay flat at the plain's height (thin ribbons floating over the cut, the banks bare); now each bank is a rock face of its own from the wall cap to the plain, in wavy beds of pale ash and ochre between near-black basalt (rock texture, colour per corner so the beds run on unbroken), each bed edge a lit lip over a strip of shadow, the foot warmed by the sodium lamps; the height fog thins more slowly with depth (falloff 0.1 -> 0.06), so the 22 m deep cut is less smothered while the plant above looks the same
- **racer**: Wreck Orbit's loops were the weakest stretch (from inside, the road curling up into a black void): each loop now runs between two great hoops tied to its reactor by spokes, a ring of lamps round every hoop and runway lights flush on both kerbs chasing round the way the karts go (four meshes stepped by the frame); a far belt of rocks wheels slowly about the course, so the backdrop has parallax against the stars

## v0.12.11 (2026-10-29)

- **racer**: Drowned Downtown art pass 3: the shop fronts on the run to the line get deep frames with the glass set back, lit reveals, pendant lamps, rain running down the glass, a street reflection, names standing off the fascia and their own awning or steel canopy; the overpass gets a lit edge line, hazard chevrons toward the karts, deck lamps under the span and lit pier bands; the plaza's fountain throws a tall lit jet, the clock tower is taller with neon corners and brighter faces, the statue stands higher and the lamps are taller (4-player draws unchanged, 1450)
- **racer**: Rustwheel Fairgrounds art pass 3: the high run home (the road some 16 m up between tall walls) gets what shows over the walls from up there: two lattice drop towers with chase bulbs and flags, a second big wheel standing still and facing the karts, a swing ride frozen mid-swing, tents on tall poles flying long pennants with bunting, and masts on the wall tops with strings of bulbs at eye level. The midway and the scatter keep off the new rides. Draws at frame 1625 in four views unchanged (692); one view on the high run 743..1063 -> 763..1093 (+2..3%)
- **racer**: Overgrowth Temple art pass 3: the jungle's trees are the map's own now (the toolbox's jungle tree and broadleaf were faceted lumps on a stick, plain blobs once the canopy giants scaled them up): a flanged trunk, limbs, a canopy in tiers of flattened pads dark underneath, a ragged rim, aerial roots and vines hanging from under it, some in flower; the crowns over the road get the same tiers, roots and flowering vines; bird flocks wheel high over the canopy and butterfly swarms flutter over the verges as particles. Four views at frame 1625: draws 1547 -> 1565, GPU 5.87 -> 5.98 ms

## v0.12.10 (2026-10-29)

- **racer**: With three or four views the height fog keeps its haze but drops its volumetric light shafts (a froxel grid per view): the temple in four views 7.9 -> 6.8 ms CPU, 7.3 -> 6.2 ms GPU; every map now 4.1-6.9 ms CPU

## v0.12.9 (2026-10-29)

- **racer**: With three or four views the water draws no planar reflection or refraction (each redrew the scene twice more per view: the temple's water pass was 4.7 ms of CPU in four views); one and two views keep both. Four players mid-race, quiet machine: CPU 4.1-7.9 ms, GPU 3.6-7.3 ms on all eight maps

## v0.12.8 (2026-10-28)

- **racer**: A hit on a jump's run-up or in its flight only shakes the kart, at full speed (spun on Wreck Orbit's ramp at 62 m/s one left the lip at 25 and dropped into the pit); a jump's flight bends up toward the landing's arc when a kart near the jump's speed falls below it; the crest hold stays off over the whole jump (it held karts down just past the lip). Fast class, two laps, all eight maps: 1 fall

## v0.12.7 (2026-10-28)

- **racer**: Air control over the road: in a long flight (off a crest at speed, down a slope) a kart drifts no further out over an edge and bends gently back past three quarters of the half width (a boosted kart off the top of the temple's descent drifted 6 m out, clipped the wall top and tumbled off: temple falls 1 -> 0, tricks 5 -> 6)

## v0.12.6 (2026-10-28)

- **racer**: An unwalled edge (the temple's rope bridge) is safe from other karts: a bump there only nudges, and the tyres bite against a sideways slide unless drifting (a kart clipped in a pass slid off sideways at 13 m/s, nose still straight); a jump's last 14 m carries a kart to the jump's speed whichever way it faces (one spun at the lip dropped into the pit at 1 m/s)

## v0.12.5 (2026-10-28)

- **racer**: A crest holds a kart that is lifting off where the road falls away faster than gravity can follow (beyond 0.85 g, up to 2 g, never at a jump's lip or in a loop): fast karts were thrown off the fairground's lift hill into the drop (2 Blazing laps 5 falls -> 0, a full race 3 -> 0); the fairground's helix rolls in over 60 m (over 24 at 46 m/s it threw the player off); time-trial references re-measured

## v0.12.4 (2026-10-28)

- **racer**: Drowned Downtown straights each get a landmark (bus terminal canopy, billboard canyon, collapsed overpass, flooded plaza with clock tower and statue, lit shop fronts to the line); the road a shade lighter with cat's eyes down the lane lines
- **racer**: Rustwheel Fairgrounds tall walls rise out of the low ones over a 22 m swept fairing at the top of the drop and fall away again before the jump ramp, no more hard step
- **racer**: Overgrowth Temple, the helix's last turn over the approach is an open span on slim columns instead of a 20 m carved wall, piers by a lower road slim down; the ground round the jump becomes a ruined court (broken walls with vines, a colonnade, two giant guardians, a spring falling into a pool)
- **racer**: Wreck Orbit spacewalk reads as a walkway: knee-high rails with a lit handrail and lamps down the straight between the bends, unbroken edge lights and chevrons on the two open bends, a dashed centre line

## v0.12.3 (2026-10-28)

- **racer**: Salt Flats pan dressed with tall verticals (standing stones of salt, red and white signal towers on guy wires, wrecked drilling rigs, a crashed airship) in one chunked builder; escarpment faces tested over their whole footprint and slid back so none is hidden from the lanes
- **racer**: Spillway Dam closing crest opened to the reservoir (lake-side wall drawn as a balustrade, collision unchanged), lamp standards, banners and spillway gate hoist towers; water tunnel relined in pale sea-green tile with ring frames, cable trays, a hazard tide line and lit section plates
- **racer**: Frostbite Pass snowfield texture laid through a slow two-level warp with broad lavender and cyan tint patches and softer ripple relief, so the wind ripples no longer stamp one pattern over the pass; rock ledges with snow treads and icicles (some frozen seeps) lifted out of the steep faces themselves, so they sit on the slope
- **racer**: Cinder Refinery cracked mud laid through a two-level warp with soot, rust and ash patches; the cutting's banks above the retaining walls wear a skin of rock strata with basalt and ochre ledges and drain pipes; both tunnels get ring frames, cable trays and a painted band, the tank tunnel lined in blued steel plate and the pipe tunnel in sooty red
- **racer**: Frostbite Pass has no loose rocks on steep snow: the half-drowned rocks and the ice lumps keep to slopes under about 20 degrees, the boulder scatter over the steep faces is gone (a pale rim with no contact line read as floating); the steep faces and the banks graded between the climb's switchbacks carry ledges shaped out of the slope itself, in grey slate
- examples on cartwheel-engine v0.21.1 (water seen from under its surface on WebGPU)

## v0.12.2 (2026-10-28)

- **racer**: The touch stick sits still in the bottom left corner where it is drawn (a fixed stick in a square round it, its throw scaled to the screen); the floating stick over the left half jumped to wherever the thumb landed
- examples on cartwheel-engine v0.21.0: touch sticks keep their ring at a home in the bottom left instead of jumping to the thumb; bikemesa, bomberdude, chromite and spout draw the ring where the engine keeps it

## v0.12.1 (2026-10-28)

- **racer**: Rustwheel Fairgrounds midway (game stalls, tent pairs, small carousels and dodgem wrecks on the bare grass between the attractions) and paving that follows the ground; Cinder Refinery cutting dressed (retaining walls with buttresses and sodium lamps, three pipe bridges high over the road) and blotchier ground
- **racer**: Rustwheel Fairgrounds walls whitewashed (the mint tint read as mouldy grey-green boards on the tall helix walls)
- **racer**: Rustwheel Fairgrounds lift hill tops out over a long rounded crest (same height, length and place), the tall walls stand 4.4 m and run on from the helix to the jump ramp: fewer karts thrown off the summit or over the walls at the foot of the drop; its time trial reference re-measured
- examples on cartwheel-engine v0.20.1 (three.c v0.186.22): clustered lighting once a frame in split screen

## v0.12.0 (2026-10-28)

- Add BikeMesa bikes, Night Burbs, and level and rider improvements
- **racer**: A kart racer on Box3D: turtle-path tracks (loops, corkscrews, jumps), karts on cw_vehicle3d, CPU drivers, first light
- **racer**: Split main.c into the race (main.c) and the front end (ui.c); stubs for fx, audio, textures, props, items and eight map files; loop easing, jump design speeds, wall handling
- **racer**: Kartgfx.c, build and run helpers
- **racer**: Sim_init takes the map def; RACER_MAP=-1 runs the proving ground; world_frame hook
- **racer**: Procedural PBR textures for every road, wall, ground, kerb and boost kind; world materials use them
- **racer**: Fx first pass: kart emitters, pooled bursts, skid marks, missile trails, ambient emitter API
- **racer**: Eight track layouts (closing solve bounds, lapcheck, tracktest dump), kart shoves stay level
- **racer**: Rocket starts and flooded engines, CPU rubber band
- **racer**: Steering ease for keys, speed field of view, best lap debug fields
- **racer**: Road and wall texture tuning, brighter asphalt, texture dump tool
- **racer**: The front end and HUD (title, join, vehicle and map select, options, pause, results, race HUD, touch overlay)
- **racer**: Six kart models, kart rig and animation, item graphics, studio view
- **racer**: Texture tuning, material states for emissive and rough maps
- **racer**: Program table for kart and item materials
- **racer**: Audio (engines, tyres, wind, event sounds, tunnel echo, ten music tracks, generators, offline mix render)
- **racer**: Ui polish, dev screens, scripted-input helpers
- **racer**: Touch layout, results hold, dev hud demo
- **racer**: Ui fixes (escape is back, touch hud, menu font)
- **racer**: Audio fixes (drop-away sound, attract demo stays quiet, pause music level), music brightness
- **racer**: Kart hull rides above the road, loop gravity and alignment, AI holds the middle on corkscrews
- **racer**: Narrow view scale
- **racer**: Race debug command for carts, audio frame and pause hooks
- **racer**: Fx: shockwave and skid decals, effect sheet generator, dev aids (RACER_FX), tuned bursts
- **racer**: Props toolbox (generators, instancing, scatter), track dressing, ground and water
- **racer**: Finish banner placement, race count on the title
- **racer**: Fx: pad boost lighter, cached camera lookup, trail log aid
- **racer**: Final lap time, finished karts cruise on the CPU driver, results in one view
- **racer**: Dam map, first pass: anchors from the track, canyon terrain with strata, reservoir, midday scene
- **racer**: Props polish (ruins, statues, wrecks, lit signs), ground grades to banked roads, fewer draws, water polygon and hills helpers
- **racer**: Drowned downtown, first pass (neon walls, street canyons, storm sky, grade)
- **racer**: Frostbite Pass first pass (twilight scene, aurora, stars, peaks, terrain, forest, lake, ice cave, start gantry)
- **racer**: Dam map, spillway water, river, tunnel hill, dam face, dressing
- **racer**: Salt Flats Run scenery, dawn scene, ground, set pieces, animation
- **racer**: Cinder Refinery first pass (dusk scene, flares, pits, tunnels, racks, lightning tower, robots)
- **racer**: Overgrowth temple map, first pass (start gate, jungle, tunnels, rope bridge, ring, waterfall, pyramid)
- **racer**: Program tables for the kart, item, prop and water materials
- **racer**: Drowned downtown, lake tube, jump billboard, corkscrew ruins, wheel, sky life
- **racer**: Sheet tool
- **racer**: Drowned downtown, window and searchlight tuning
- **racer**: Refinery grade, perf tools, ground follows banked road, fewer draws
- **racer**: Salt Flats Run dust devils, yard scatter, telegraph poles, performance toggles
- **racer**: A gate per map (eight CPU karts, state must match on every host)
- **racer**: Rustwheel Fairgrounds first pass (clown mouth, wheel, carousel tower, strings, loops dressed, backdrop, fireworks)
- **racer**: Dam map: jet gates, rainbows, tunnel lining and drips, bridge, lookout, intake towers, power station, props, clouds and eagles
- **racer**: Refinery keep-outs, slits, flames
- **racer**: Frostbite Pass crevasse with rope bridges and prayer flags, cave portals, station and mast, camps, wrecks, weather, colour grade
- **racer**: Drowned downtown, colour grade in the pack list, program tables
- **racer**: Refinery brighter ground, signage, blinking lip lamps
- **racer**: Wreck Orbit scenery (sky dome, planet, giant, sun, station, deck, reactors, hangar, jump modules, animation)
- **racer**: Refinery shot helper
- **racer**: Fair map: tears in the tents, fences, clouds, batched scatter, fewer draws
- **racer**: Wreck Orbit docking arms, banners, far modules, pit bays, checkpoints, tuning
- **racer**: Run.sh waits as long as a race takes; program tables
- **racer**: Frostbite Pass frozen waterfalls, lantern posts, lake cracks, fisher hut, lookout, cave veins, anemometer, ridge plumes
- **racer**: Fair map: sky left unfogged, no strings over the crest, scene fixes
- **racer**: Fair map: no clouds, smaller corner boards, three real lights
- **racer**: Overgrowth temple map, full pass (ford and waterfall, gorge, ring, pyramid, grade)
- **racer**: Kart and item frame hooks, perf tool, program tables
- **racer**: The _auto build starts its own race; gate, CI lists, README, credits
- **racer**: Game_planned_views for maps
- **racer**: Frostbite Pass round 2 (thinner in split screen, brighter aurora, bigger ice falls, slide crystals, jump warning hoops, snow-blue spires)
- **racer**: Temple round 2 (views-aware thinning, tree variety, visible birds, grid clearance)
- **racer**: Wreck Orbit round 2 (camera-anchored sky, brighter fill, second hangar, bigger reactor cores, smaller masts)
- **racer**: Refinery round 2 (view-aware cost, landmarks, river, pads, pit walls)
- **racer**: Salt Flats Run thinner split screen, jump bollards, lifted shadow fill, programs
- **racer**: Refinery smoke, program tables
- **racer**: Drowned downtown round 2: view-count thinning, flash hold, rim lights, sea level
- **racer**: Dam map round 2: saturated strata, smooth clouds, stronger sun, split-screen thinning, spillway plant, climb detail, jump hoops
- **racer**: Fair map round 2: thinning for split views, round hot bulbs, moving lift chain, smoother ground and paving, hall flank windows
- **racer**: Maps reload cleanly (water and road-index state reset, drowned buffers and handles), carts start at 256 MB, the _auto build starts before the demo, reload dev aid
- **racer**: A reload gate
- **racer**: RACER_BOT dev aid drives human karts with the CPU driver
- **racer**: Move the lap record label off the TIME header
- **racer**: The bot taps the trick button in the air so the human trick path is exercised
- **racer**: Racer-reload also runs on the WebGPU axis
- **racer**: RACER_BOT=keys drives with keyboard-style steering
- **racer**: RACER_TEST_AT=L<n>:speed and RACER_TEST_KART put a chosen kart before a loop or corkscrew
- **racer**: Cheaper frames: ground cells batched into 128 m blocks, 80 m track chunks, far karts draw simpler wheels and no driver detail, no depth prepass in split screen; prof.sh and draw-count dev aids
- **racer**: Slipstream boost and tow, a catch-up for humans far behind
- **racer**: The Shockwave gives a warning and can be dodged with a hop; RACER_USE dev aid
- **racer**: Time trial with a ghost and medals, cups with trophies and unlocks, speed classes and assists
- **racer**: Pad rumble for the human karts (compiles to nothing without the engine's cw_input_rumble)
- **racer**: Camera debug fields; racer-drowned compares a quiet frame (a spin-out burst renders differently per host)
- **racer**: Loops cap the speed at 40 m/s and jumps at 50 m/s, so the faster speed classes stop flying off corkscrews and overshooting landings
- **racer**: Trial medal references re-measured after the speed caps
- **racer**: Racer-trial also runs on the WebGPU axis (racer-cup's 19000 frames outlast romdev's request limit there)
- **racer**: Program table states for the ghost's translucent paint under the frost and dam skies
- **racer**: The ghost kart glows more so it reads beside the player
- **racer**: The cup trophy's handles loop out of the bowl
- **racer**: The cup trophy is polished metal: lathed shading, a sweeping glint, twinkles
- **racer**: Close calls: shaving past a kart at speed pays a little boost
- **racer**: TURBOS ONLY item preset, fewer Shockwaves on the last lap
- **racer**: Battle mode: two arenas, balloons, points, a clock, battle CPU drivers, HUD, arena select and results
- **racer**: Racer-battle gate; battle results name the winner, CPU karts take paints no human has, arenas play their own music
- **racer**: Program table states for the arenas
- **racer**: Battle CPU drivers: brake for close obstacles, back out only when boxed in, take the open way round, slow to pick up a box instead of circling it
- **racer**: Battle HUD: the spectator's tag, no HIT and SPIN OUT under POPPED, the POP stamp clear of the item; floor paint for Crusher Yard; smaller balloons
- **racer**: Crusher Yard's ring painted orange so it reads on the salt
- **racer**: The turbos-only preset makes a battle of turbo rams
- **racer**: A kart's balloons blink while it cannot lose another; battle dev aids in main.c's notes
- **racer**: Battle oil lies on the deck it was dropped on; a bigger arena map in split screen
- **racer**: Hold an oil drum or a mine out behind to stop a missile from behind; the skilled CPU drivers do it too; program states
- **racer**: Branches, alternate routes that leave the main road and rejoin it (track, meshes, physics, progress, CPU drivers); Wreck Orbit's spacewalk
- **racer**: Shortcuts signposted (deco_branches: lane arrow, island sign, striped noses, markers, chevrons), roadside dressing keeps off forks, the minimap draws them; the spacewalk's keel and edge lights
- **racer**: Toxic Refinery's pipe-yard jump, a shortcut across the first dirt hairpin over a lava pit; branch jumps get the jump markings; RACER_SPLIT dev aid
- **racer**: Funfair's boardwalk (a raised wall-less walk across the first hairpin) and Frostbite Pass's ice chute; checkpoint arches step over a fork; a fall off a raised branch respawns before the ground
- **racer**: Trial medal references re-measured on the maps with shortcuts; dev aids documented
- **racer**: Temple canopy crowns keep clear of road that climbs to canopy height (the chase camera flew through the leaves)
- **racer**: Shortcut signposting fixes (a big arrow board on the approach, bigger island signs, the orbit sign on a plinth, sign backs painted grey, a thicker minimap line); Toxic Refinery's second jump lands on a longer slope so a boosted kart no longer flies off into the hairpin; its medal reference re-measured
- **racer**: The announcer's voice lines, spoken by Kokoro-82M (Apache-2.0) run locally
- **racer**: The announcer calls the race
- **racer**: Options: ANNOUNCER on/off, saved; the voice calls records, medals and cups
- **racer**: The announcer in a battle: the countdown, hits and pops, alarms and colour; no laps, places or welcome
- **racer**: Temple's scenery draws its random numbers in sequence, so native and carts grow the same trees
- **racer**: A second OK on the cup standings no longer skips a race or ends the cup early
- **racer**: Kart air_peak records the flight's highest point (the announcer and tricks can read it)
- **racer**: Announcer lines for close calls, a blocked missile, and the battle (pops, last balloon, knocked out, a rival out, the winner)
- **racer**: Battle CPU drivers steer by a field of nine rays, back out only when boxed in, keep to the box they chose; stuck CPU karts are put back sooner
- **racer**: Battle sounds: a balloon pop and a knockout, synthesised by tools/make-battle-audio.mjs
- **racer**: Battle results stand the top three on a podium with the balloons they kept; the pause screen says which battle, the clock and who is still in
- **racer**: A salt-crust ground texture with no road paint for Crusher Yard, calmer Foundry ramps, a bigger arena map in split screen
- **racer**: The announcer calls close calls, big air by height (air_peak over 6 m), blocked missiles, and the battle: the player's pops, last balloon, knocked out, rivals out, the winner
- **racer**: Every scenery and prop generator draws its random numbers in sequence, so native and carts build the same world
- **racer**: Battle handling for a quick getaway (more drive and turn-in at a crawl, battle only), shorter battle spins, scrums pushed apart, ramps with flared sides nothing hangs on, CPU drivers wary of pile-ups; arena floors capped in brightness
- **racer**: Toxic Refinery's shortcut signposted inside the tunnel: lit SHORTCUT gantry boards hung from the roof over its lane, one 100 m before the mouth and one at the exit, and floor arrows drawing that lane across
- **racer**: Battle CPU drivers see with the kart's width, brake for a wall ahead and slide round it, pass a target they are on top of instead of circling it, leave corner boxes; ramps get gentle banked sides; the battle trace names why a kart is slow
- **racer**: Battle arenas opened up and CPU drivers kept on their wheels: Crusher Yard's deck and pinwheel ramps become a drive-over mound with the crusher hung above it, shorter container walls, drums in the corners, kickers and corner boxes moved in; Foundry's tanks and cover boxes become posts with room round them and its booth backs onto the wall; CPU drivers cap their steering at speed and never drift through a lift; battle spins shorter (BATTLE_SPIN_K) with the kart's flip animation matched; the HUD map draws the mound's slopes and top
- **racer**: The arena select counts Crusher Yard's mound
- **racer**: Playtest round: a closer chase camera, kart racer handling and a clean HUD
- **racer**: CPU drivers hold a drift while their line still bends that way and let go as they straighten: drift boosts went from none to up to 22 a race, falls over the 8 maps from 24 to 12; reference laps re-measured
- **racer**: Playtest round 2: no geometry in the lanes, item boxes that show, no fenders, a turbo with a kick
- **racer**: Collision walls keep their drawn height in loops and corkscrews (the extra 1.2 m only on open road); geomcheck checks collision walls to 0.15 m from the lane edge
- **racer**: A wacky 90s radio DJ announcer (am_michael pitched down, a close-miked booth chain, every line rewritten; Whisper hears them all), karts right themselves near the road instead of rolling into the barrier, and the road holds a kart 7 m out in loops and corkscrews (bounced off upside down, karts fell out of Orbit's corkscrews)
- **racer**: Weaker CPU drivers hold fire at a human: a Rookie never fires a missile at one, a Pro only from 25 m or more back (time for the INCOMING warning and a hop); hits on the player over 8 maps 24 -> 19
- **racer**: No more falling out of loops and corkscrews: off the deck in one, a kart stops drifting away from the road and bends back toward the tube's middle, the road's hold reaches 6 m past the edge there, and a mine's blast is only a hop inside a loop (Orbit's corkscrew falls 2-6 a race -> 0; all maps 17-24 -> 11)
- **racer**: No invisible wall at loop mouths: the loop speed cap snapped a kart over 40 m/s to 40 in one tick (10-15 m/s gone at every loop's entrance); karts now ease toward 45 m/s over the last 40 m before a loop, all 16 loops taken at 50 m/s with no fall and at most 1.4 m/s shed a tick. Wall contact costs speed by how square the hit is (a graze next to nothing). RACER_BUMPLOG=1 logs any sudden unexplained stop
- **racer**: RACER_BUMPLOG logs each sudden stop once with the nearest kart's distance; RACER_TEST_AT takes a lateral place (s:speed:lat)
- **racer**: A crooked landing keeps its speed: the slide turns into travel along the nose at the same pace (it threw away a third of the sideways speed each tick, 24 m/s in two ticks off a crooked crevasse landing)
- **racer**: Ace drivers drift the medium bends too (radius under 125 m); falls over 8 maps 11, lead changes 4-19 a race
- **racer**: The map banner says 1 LAP, not 1 LAPS
- **racer**: The battle HUD as the race's: no panels behind the balloons, pops and clock (outlined on the scene, the clock flashing red at the end), no standings list in the round, a smaller see-through arena map
- **racer**: No ground over the road where a road runs along the edge of a big ground cell: a cell now splits when any road point lies inside it (the nearest-road lookup from the cell's middle gave up past ~150 m, so such cells stayed coarse and their triangles rose over half the deck, the Refinery's straight before the line); the ground keeps a bank under every road (just below it, rising 1:1 for 12 m). Dev aids RACER_GROUNDQ, RACER_GROUNDV; geomcheck reports up to 4 m
- **racer**: Playtest round 3 on engine v0.16.0 (rumble live), distance-based catch-up, a wacky announcer, the jungle cleaned up
- **racer**: The menus show the real 3D karts, not 2D drawings
- **racer**: The announcer's line ends gated (the squeeze raised end-of-word breath into an 's': 'baby' heard as 'babies'); the loading screen holds black until the map's lanes are cleared and the race waits for it; no minimap prebuilds during a race (a 40-100 ms hitch every sixth frame at the start)
- **racer**: Capture the Flag and King of the Mountain, two new arenas, and three new weapons
- **racer**: Battle balloons smaller (radius 0.36 -> 0.28 m), half a metre higher and translucent (55% opacity, no shadow) so they mark a kart without hiding the arena
- **racer**: The new mode and weapon announcer lines rebuilt through the gated voice chain, a few reworded so they are heard right
- **racer**: Two long capture the flag maps (Twin Spires, Mesa Run), round-first arena menus, teleports, boost strips and CPU routes
- **racer**: Twin Spires rebuilt as one long asteroid: arena_terrain (a rock top cut to any outline, sampled into a collision mesh with a rim round its edge), two 34 m paths rising 20 m to a crossing in a double X, broad jagged islands, 184 m stone towers with the flag in a lit gatehouse hall, a galaxy and a bigger blue world in the sky
- **racer**: Twin Spires: the towers' light named for the tower
- **racer**: Twin Spires rock tinted olive-brown, flag carrier reads YOU HAVE IT; examples on cartwheel-engine v0.17.0
- **racer**: A diving board off each Twin Spires tower roof (a gap in the battlements, a deck and a kicker angled down the near path, a rock apron where it lands); long arena drops level out in the air and land without a tumble; RACER_BATTLE_AT takes a height
- **racer**: Mesa Run in red sandstone at sundown: the butte, spires and boulders in the strata's own warm colours (no mossy rock texture in the desert), a later sun, warm haze on the horizon
- **racer**: A streaked weathered rock texture (grey-olive and brown bands, dark seams, pale grit) for Twin Spires' ground and rim
- **racer**: Twin Spires' towers heavier: corner buttresses with stepped plinths and sloped caps up every stage (the foot's from 34 m, over the karts), stone string courses round each stage
- **racer**: No falling short of a jump (the ramp carries a kart up to the jump's design speed over its last 14 m); the fairground helix banked and walled tall from the drop, which a boosted fast-class kart leaves at 74 m/s; CPU drivers brake for a bend up to 126 m ahead and fire turbos only with 150 m of open road
- **racer**: Loops and corkscrews keep a kart rolling (at least 14 m/s along the road): one slowed by a bump in Wreck Orbit's corkscrew stalled 3.5 s until put back
- examples on cartwheel-engine v0.18.0 (three.c v0.186.20)
- **racer**: Program tables rebuilt for three.c v0.186.20 (the double-sided water states: water draws were skipped on Drowned Downtown and Spillway Dam)
- **racer**: Twin Spires' paths bend at sharp diamond corners, as the old map's do (were rounded)
- examples on cartwheel-engine v0.18.1: the dual cart only (no GL-only cart tree or SDK), SDK files dated at extraction
- **racer**: Scattered scenery never stands above the ground as drawn (cut down beside the roads), the ground record reset for each map, Frostbite's slope rocks set deeper into the snow; RACER_FLOATLOG lists props over a metre above the ground
- examples on cartwheel-engine v0.19.0
- **racer**: Capture the flag karts wear a rim light in their team's colour (engine v0.19.0), so a kart across the field reads red or blue; program tables through the engine's programs tool, which composes the rim with the clustered lights
- scripts/build.sh refuses a GL-only cart tree (only the dual cart is built; GL is tested by running it on a GL host); README without the GL-only cart
- **racer**: Split screen draws less: a kart far from a view draws as its merged far version (one mesh per material instead of about thirty parts; each view picks, 22 m in split screen, 45 m in one), bigger prop cells and longer track chunks when there is more than one view; 4 players mid-race 20-27% fewer draws
- **racer**: Fewer draws per view: the ground merges 256 m blocks in split screen (128 in one view), and a prop cell is not drawn in a view where its biggest copy would be under two pixels tall (per-view LOD, distance from the prop's size, the view's height and field of view)
- **racer**: A near kart's tyres, rims, arms, forearms and gloves draw as instanced sets (one draw a set, culled as the kart) placed from their part objects each frame; tables for the new states
- examples on cartwheel-engine v0.19.1 (three.c v0.186.21); racer tables with the time-trial ghost's instanced parts
- **racer**: A second's grace after a race spin before another can start; CPU drivers never fire at a human in the first 8 s, and an Ace only from 15 m back (6 left no time for the warning)
- **racer**: Frostbite Pass rocks sit in the snow: sunk by the slope under them (a level rock on a steep face showed its underside and looked stuck on), leaned with it, and dressed as slate with snow on the faces that look up
- **racer**: Spillway Dam at a real midday: a clean azure sky (less air in the sky model, a midday grade from tools/dam_grade.mjs), far mesas and spires in the canyon's sandstone, and no red slab of land through the corkscrew's tube when it rolls
- gitignore the agent worktrees directory
- **README**: The racer's modes, items and a screenshot; CI's nightly gates split by renderer and game so they finish inside the job limit (one job was cancelled at 4 hours every night)
- **racer**: Overgrowth Temple polish: the waterfall's plateau ends behind the falls (it stood 34 m high over the start, the S-bend and the first tunnel: a dark 45-degree bank beside the road and an earth slab through the tube), tunnels stand in a clearing, carved stone tunnel lining lit by the torches, light beams stand on the sun's side of the road and lean away from it
- **racer**: Export presets per platform target like the other games (CI packaged nothing for racer and failed every native job)
- racer tools/run.sh: runs through the machine-wide GPU suite lock (RACER_NOLOCK=1 inside a suite)
- **racer**: Wreck Orbit's spacewalk is 8.8 m wide instead of 6.8 (CPU packs lost one to four karts off its first bend each pass at the Fast class: now 7 falls -> 2 over the three classes' first pass); its time trial reference re-measured (7810 -> 7812)
- **racer**: Drowned Downtown's glass tube reads clear (the sea's underwater view gets 60 m of clarity and softer light shafts instead of a 5 m teal wall); Salt Flats Run soft-edged clouds and a thinner low haze over the pan
- **racer**: A kart is never a ramp (one riding up onto another, a spun kart in the lane, cannot rise or pitch up off it: the player took off 8 m over the Dam's wall before its tunnel), and a hit inside a loop or corkscrew shakes the kart and costs a quarter of its speed instead of spinning it backwards through the tube

## v0.11.0 (2026-10-22)

- Add Liberty Leap bus jump stunt course

## v0.10.7 (2026-10-22)

- Steady BikeMesa corkscrew camera and refine riders

## v0.10.6 (2026-10-22)

- Add BikeMesa bikes, rider, ski jump, and storm clouds
- Pin cartwheel-engine v0.15.0 SDKs

## v0.10.4 (2026-10-21)

- Fix BikeMesa lane visuals and default course route

## v0.10.3 (2026-10-21)

- Improve Enchanted Forest character materials and silhouettes (#3)
- Add Helix Harbor corkscrew course to BikeMesa

## v0.10.2 (2026-10-21)

- Improve Enchanted Forest character materials and silhouettes

## v0.10.1 (2026-10-21)

- Add two Downtown storefronts and ground forest replay scenes (#2)

## v0.10.0 (2026-10-21)

- Prepare six games for the next release
- Build enchanted forest encounters and move opening loop
- Make deer crossings avoidable after braking
- Pin cartwheel-engine v0.14.0 source
- Port games to engine v0.14.0 and deepen forest

## v0.9.0 (2026-10-18)

- **Derby**: Cars scrape and scorch (mesh decals on the bodywork at dents, soot round fires, restamped as dents grow)

## v0.8.4 (2026-10-17)

- cartwheel-engine v0.13.0 SDKs (mesh decals lit like their surface)
- **BikeMesa**: The start line and its flag sit just ahead of the front tyre (the bike started 2 m past them)

## v0.8.3 (2026-10-17)

- **Chromite**: The hatches' iris blades stack at staggered heights (they z-fought round the lamp and flickered)

## v0.8.2 (2026-10-17)

- **README**: Chromite's blurb without the fixed tick (an implementation detail, not a feature)
- Chromite's project.cwproj, so the release packages it for every platform; CI fails when a game in GAMES packaged nothing

## v0.8.1 (2026-10-17)

- CI and releases include Chromite: GAMES and the auto gates list it, and the README counts six carts

## v0.8.0 (2026-10-17)

- **Chromite**: The chrome's live probe is the engine's ReflectionProbe3D, capturing the same stand-in (sky dome, scrolling deck plate, flash glows) on a layer of its own, 128 every other frame at every preset
- **Chromite**: Clustered lighting (LightingSettings CLUSTERED): a light per blast from a pool of 32 that reaches the deck below, and every deck lamp lights the plating round it; cheat.blasts sets off a field of blasts for lighting work
- **Chromite**: Program tables for the clustered and GI shading parts (18 states, from 38: every lit material now draws with cluster_gi)
- **README**: Chromite's reflections are a ReflectionProbe3D, and its blasts and deck lamps light the deck through clustered lighting
- **Derby**: The floodlights and the fires light the bowl, beams in the dust
- **Derby**: Real burn scars under the wrecks
- **BomberDude**: Blasts light the arena, a clustered light over every burning tile
- **Spout**: The paper wraps' loose ends lift in the wind and rain
- **README**: Derby's floodlights, fires and dust, a new screenshot
- **Pugball**: Real floodlights at night, cascaded sun shadows, cloth goal nets
- **Pugball**: The stadium's reverb, and headphones with 3D sound
- Spout's spider clings to the pipe: legs grip it, eyes on top, turns out when washed down
- **BikeMesa**: Real land behind the bank (Terrain3D) in the canyon, alpine, Moon and Mars worlds
- **BikeMesa**: Scary Town's ground mist (volumetric fog and a drifting FogVolume3D)
- **Pugball**: README screenshot (the cat in the back of the cloth net), from the cart in romdev
- **BikeMesa**: The canyon backdrop's boulders only, drawn to 240 m (fewer draws a view)
- **Pugball**: The night's floodlights tuned for cost
- **Derby**: Floodlight shadows follow the Shadows setting
- **Chromite**: The probe shadow workaround goes, cartwheel-engine v0.12 redraws the sun's shadow maps after a probe capture
- cartwheel-engine v0.12.1 SDKs (clustered lighting, GI, volumetric fog, terrain, cloth, HRTF, and the probe shadow fix)

## v0.7.0 (2026-10-16)

- **Chromite**: A vertical shooter after Chromium B.S.U., in three.c
- **Chromite**: Gritty art pass, 3D title logo and instruments, live reflection probe
- **Chromite**: The original's proportions and framing, contrast, a working probe sky, gates
- **Chromite**: README screenshot, from the cart in romdev
- **Chromite**: Tank rebuilt after the original sprite, enemy guns face the player, mirror-chrome hero, cheat.gallery lineup
- cartwheel-engine v0.10.0 SDKs (three.c v0.186.11: PMREMGenerator.fromScene options, which Chromite's reflection probe uses)
- cartwheel-engine v0.11.1 SDKs (many lights and shadows, light bounce and reflections, limbs that reach and plant, cloth, big open worlds, 3D sound, water, fog and more)

## v0.6.0 (2026-10-15)

- Build against cartwheel-engine's prebuilt SDKs (v0.5.2), and native builds for every platform
- cartwheel-engine v0.5.3 SDKs; dev carts by default (RELEASE=1 for release carts, which CI publishes); CI installs libEGL for the replays
- **native-replay**: A real window on macOS (ANGLE cannot back SDL's offscreen driver)
- cartwheel-engine v0.6.2 SDKs (GL on macOS, GLES by soname on Linux, the game shell); native jobs get 4 hours (software rendering)
- cartwheel-engine v0.6.3 SDKs: headless GL on macOS, so the replays run without a window there too
- cartwheel-engine v0.6.5 SDKs; macOS: replays on WebGPU, GL launch-checked (native-replay --smoke), GL on those runners drawing about a second a frame
- cartwheel-engine v0.6.6 SDKs
- cartwheel-engine v0.6.7 SDKs
- CI in minutes: pushes replay each game's first 300 frames on every platform and API, held to Linux x64 GL's state bit for bit; the full gates run nightly
- **CI**: The macOS GL launch check on one game for 10 frames (those runners draw the games' GL at seconds a frame)
- **CI**: 200-frame slices, and one game's slice on the Windows runner (WARP draws on the CPU); the comparison takes runs of some of the games
- Graphics settings page in every game: each setting on its own, Auto by default
- cartwheel-engine v0.7.0 SDKs (graphics settings)

## v0.5.1 (2026-10-15)

- cartwheel-engine 44c086b: three.c v0.186.5 (less renderer CPU per draw)
- cartwheel-engine efc5f62: three.c v0.186.5, and the engine's WebGPU draws into one target share a render pass

## v0.5.0 (2026-10-15)

- cartwheel-engine 714bbad: wasmcart v0.34.3
- cartwheel-engine ad46681: post fusion on WebGPU, the fog inside the SSAO composite, the lens inside FXAA or the tonemap pass

## v0.4.0 (2026-10-15)

- Derby split screen: lighter views
- **Derby**: The chrome details back in their own mesh
- Derby split screen: full detail for the cars close by
- cartwheel-engine f4d38cc: GPU particles in one compute and one render pass per view, small sorts in one dispatch (WebGPU) or two passes (GL)
- Derby's split-screen benchmark: side-by-side pairs
- cartwheel-engine 5e53ba4: a shared post chain's views lay out their scene targets directly (one copy pass fewer per view)

## v0.3.0 (2026-10-14)

- **Derby**: Split screen for up to four players
- **README**: Pugball's split screen for up to four players, and its benchmark
- BikeMesa split screen: one draw per far rider, no grass in quarter views
- **Derby**: Fewer draws a view
- Derby's split-screen benchmark, and the README on Derby's split screen

## v0.2.0 (2026-10-14)

- **README**: A daytime Spout screenshot
- **BikeMesa**: Split screen for up to four players
- BikeMesa split screen: cheap views, pads checked per player, a benchmark
- gates.json: leave Pugball's split-screen gates to Pugball's own commit
- **Pugball**: Split screen for up to four players

## v0.1.0 (2026-10-14)

- Five games built with cartwheel-engine: BikeMesa, BomberDude, derby, pugball and spout
- **CI**: Two jobs, the carts (uploaded as an artifact) and each game's _auto gate on GL and WebGPU; the full gate set runs locally
- Remove tests/ci.mjs; README describes the two-job CI
- **README**: A screenshot of each game
- **README**: One screenshot per game, alt text matching the shots
- **Releases**: A v* tag publishes the ten carts as a GitHub release
- One cart per game: the GL + WebGPU cart (it falls back to GL on hosts without WebGPU)
