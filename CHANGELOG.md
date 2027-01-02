# Changelog

## Next version, OpenSpidey

- The texts on the screen name the buttons of your gamepad, in both games: A, B,
  X, Y on an Xbox gamepad, Cross, Circle, Square, Triangle on a PlayStation one,
  and the printed letters on a Nintendo one. The joystick menu does the same, and
  the browser version knows its touch buttons. Use a key or a mouse button and
  the next text has the key again (#10).
- The hint "Press ... in mid-air to swing" in the first level has the name of the
  key. Before, it had wrong letters in that place.

## v0.3.0, OpenSpidey

- Continue works right after the start. The game loads your last save by itself,
  in both games, on the desktop and in the browser. Before, you had to load it in
  the options first (#4).
- The camera stays still where a level locks it, for example in Tunnel Crawl.
  The mouse and the right stick do not move it there. Before, the lock worked the
  wrong way round (#5).
- The building scene of "Catch Venom" ends on the roof, with Venom in front of
  you. Before, Spider-Man hung on a wall and the camera looked the wrong way. He
  also runs straight into the hole now. In the corridor and out of the building,
  Venom goes first and Spider-Man runs after him (#6).
- In "Catch Venom", Spider-Man runs behind the windows of the building while the
  camera follows him. Before, the camera was about two seconds early and showed
  an empty corridor. The original game has this bug on a fast computer.
- "Catch Venom" has the yellow mist of the first level below the rooftops.
  Before, everything below the sky was black.
- Press T, the middle mouse button or the right stick of a gamepad to put the
  camera behind Spider-Man. In Enter Electro this happens when there is no enemy
  to lock on.
- On the rooftops of the first game, the shadows of buildings and characters fall
  in the same direction as the shadows painted on the roofs. Each level has its
  own direction.
- A character on a box no longer has a second shadow on the roof below the box.
- In Opera, shooting webs with the right mouse button no longer leaves the
  browser version. Opera has its own mouse gestures on that button, and the page
  tells you to turn them off.

## v0.2.2, OpenSpidey

- On the rooftops of the first game, the sky fades into the color below it.
  Before, there was a hard edge. The flat strips that hung in the air far
  outside of the city are gone.
- Enemies of Enter Electro look right from far away. The game used simple models
  for them, made for the PlayStation, and their arms and legs came apart.
- The Lizard of Enter Electro follows you into the next room. Before, he could
  get stuck in an open door.
- The laser turrets of Enter Electro can kill you. Before, you stayed alive with
  no health left. In Mission: Spidey their lasers also destroy other turrets.
- Objects in Enter Electro that you pull with a web fall down like in the
  original. A cover pulled out of a ceiling broke up there before.
- A training level without a challenge no longer crashes at the end. It shows
  the menu without a score table.
- The turret lasers of Enter Electro make smoke wherever they hit, also on you
  and on other turrets.
- The ice on the ice web of Enter Electro has its own light.
- Two looped sounds of Enter Electro fade in like on the PlayStation. Before,
  they started at full volume.

## v0.2.1, OpenSpidey

- Both games have a loading screen between levels. The last picture turns blue
  and fades out, like on the PlayStation, while a small spider builds its web.
  Before, the picture just stood still for two seconds and then went black.
- Enter Electro has the Paddle Duel game of the "What If" mode, on the computer
  in Spidey in the Machine. Win it to turn the laser grid off.
- The funny objects of the "What If" mode in Enter Electro (gifts, light bulbs,
  hot dogs and bowling pins) show up in that mode. Before, they were in kid mode.

## v0.2.0, OpenSpidey

- The setup app has a new look. It has the same menu, pictures and settings
  screens as the browser version, and first asks which game you want to play. It
  works with the mouse and the keyboard, and scales to small and very large
  screens. The app now always opens with this menu and remembers everything you
  choose, also without a start. The separate Settings app is gone.
- The first game can be played in French, German, Italian and Spanish. The texts
  and pictures come from an image of your own PlayStation disc of that language.
  French and German also have dubbed voices and movies. Add the disc in setup,
  then choose the language there or in the game under Options. The browser version
  asks when you start without a save, and the save keeps the answer. The page then
  uses the same language. See docs/LANGUAGES.md.
- Enter Electro can be played in French and German, with the texts, pictures,
  voices, movies and newspapers of your own French or German disc. You still need
  the European disc. Setup and the browser version have the same choice for it as
  for the first game.
- The first game has a PlayStation version. It shows the characters, costumes
  and cutscenes of the PlayStation game. The levels, menus and sounds stay the
  PC ones, and saves work in both. You need an image of your own European
  PlayStation disc and the PC files. Choose it in setup under Version. The
  browser version asks when you start without a save, and it is in the Graphics
  menu. See docs/PLAYSTATION_VERSION.md.
- Enter Electro has a setting for the lost scene with Thor. It plays after the
  last fight, before the normal ending. Setup can download the original file
  from the Internet Archive. The browser version asks about it when you start
  without a save.
- The Mysterio fight has its original speed. His lasers and turns were 1.5 times
  too fast, and health and web items disappeared after 6 seconds, not 9 (#3).
- Rhino turns at his original speed in his fight, and the health and web items in
  the Doc Ock fight stay 14 seconds, not 9, like on the PlayStation.
- Servers need the game files sent again once for this version, see step 5 of
  docs/DEPLOYING.md.

## v0.1.0, OpenSpidey

- Spider-Man 2: Enter Electro runs on the same engine. This is experimental. You
  need an image of your own European PlayStation disc and the PC files of the
  first game. Setup asks which game you want to play. See
  docs/ENTER_ELECTRO.md.
- The browser version can have both games. The page asks which one you want to
  play, and links with `?game=spider-man` or `?game=enter-electro` open one
  directly. Each game has its own save and settings, and old save files still
  work. A server without the second game shows no choice.
- The browser version no longer takes more and more memory while you play. This
  made phones very slow after a short time.
- The browser version draws faster, and phones start with light settings and at
  most 720 lines.
- The browser version has touch controls for phones and tablets, and a page
  with all keys.
- Phones with a pen start with the light settings for phones too.
- The picture on some moving textures no longer has stripes.
- Fire no longer blinks when its light gets dark.
- The spider-sense arrows show on every side.
- Servers need the game files sent again once for this version, see step 5 of
  docs/DEPLOYING.md.

## v0.0.6, OpenSpidey

- The game runs in the browser. One Docker image, built with your own game
  files, serves it. Players keep their save and settings in one file that they
  download and upload. The page has a menu in the style of the game. See
  docs/WEB_PORT.md.
- On the rooftop levels the foot of the buildings fades into the sky color again,
  like in the original game. The haze gave it another color, so the ends of the
  buildings showed.

## v0.0.5, OpenSpidey

- Far buildings outdoors fade into the color of the sky, and the sky has
  smoother colors. You can turn this off in setup.
- On a wide display the health panel, the compass and the boss bar are in the
  corners of the screen. You can turn this off in setup.
- Smoke and fire fade where they touch a wall or the ground. You can turn this
  off in setup.
- Spider-Man and the enemies throw a shadow with their real shape in place of
  the round one. You can turn this off in setup.
- The light on walls and characters is smoother. You can turn this off in setup.
- Corners, ledges and big objects have softer and wider contact shadows.
- Sparks, energy and other light effects glow more than plain bright walls.
- Outdoors, towers, billboards and ledges throw shadows. You can turn this off
  in setup.
- Fire, explosions and energy light up the walls, floors and characters near
  them. You can turn this off in setup.
- Polished floors, water and lab metal reflect the room. You can turn this off
  in setup.
- Levels need less than half of the processor time for each picture, and
  contact shadows cost much less on big displays, so big levels run without
  drops on more computers.
- Levels run at 60 FPS. The game draws one extra picture
  between two steps, so the speed and the rules of the game stay the same. You
  can turn this off in setup.
- The game clock is even now. Before, one picture stayed too long about twice
  a second, which looked like a small stutter.
- Building shadows no longer shake when the camera moves.
- Floor reflections are softer and weaker, so a polished floor no longer looks
  like a mirror.
- Building shadows stay outdoors. They made some rooms too dark, for example
  the Scorpion fight, and showed the single polygons of the characters.
- The web of the little Spider-Man in the Kid Mode menus is joined to his hand.
  The original game has a gap there.
- F3 shows and hides an FPS counter.
- The Windows DLL no longer asks for the game disc.
- Distant fences and railings shimmer less.
- After Venom breaks out of the building in "Catch Venom", Spider-Man jumps out
  through the hole and no longer into the wall. The original game has this bug.
- The picture no longer shakes when the camera moves slowly. The game rounds the
  camera to whole units, which is several pixels on a big display.
- Roofs and floors have no dark stripes where two flat pieces meet.

## v0.0.4, OpenSpidey

- Add widescreen. Levels show more at the sides on displays up to 21:9. Menus
  and movies keep their 4:3 shape. You can turn it off in setup.
- Add contact shadows and a light glow in levels. You can turn them off in
  setup.
- Web lines no longer show through buildings. The original game has this bug.
- Some enemies walked to a point at the wrong height and got stuck. Fixed.
- Fullscreen falls back to borderless when the display does not give the size
  you picked.
- Screenshots use the full size of the picture.

## v0.0.3, OpenSpidey

This development preview has the work since v0.0.2 from 4 September 2026. The
full story has not been played through on this version yet.

### Decompilation

- Every game function now has code, there are no stubs left. 2,442 of 2,936
  functions are marked as equivalent to the original.
- Check many of the older functions against the original again and fix the
  differences, for example in enemy behavior, bosses and the player code.

### Menus, saves and training

- Load saved games. Before, a save could be written but not read back.
- Save the sound levels.
- Add the training mission menu with speed training and item collection. Fix
  the crash at the end of a training run and the comparison of new records.
- Level select, the movie viewer and the storyboard viewer open the item you
  picked. Before, they opened a wrong one.
- Show comics in the comic collection, and the missing models in the character
  viewer.
- Fix the crash when you type a save name, and menus that Escape or Back could
  not close.
- Roll the credits after the last level.

### Stability

- Fix crashes when you leave the Jonah and Scorpion levels, fall into the water
  in l6a2 and l6a3, meet turrets in l8a2, use target practice, or burn long
  trap webs.
- Fix the memory leak that used up the heap after several retries with a comic
  cover.
- Draw the pause menu on levels with very many polygons.

### Gamepad and desktop

- Use a gamepad in the menus, skip movies with it, and move the camera with the
  right stick. Start pauses the game. A gamepad can also confirm a save name.
- Pause the game when its window loses focus.
- Switch between window and borderless fullscreen with Alt+Enter.
- A key that you bind yourself keeps only that meaning.

### Picture and sound

- Fix swapped left and right speakers, too weak stereo, and sounds that became
  too loud after a pause.
- Play the intro movie at its full speed.
- Fix the colors of tinted models, black textures, searchlights and the bottom
  line of menu boxes.

### Setup and downloads

- Add an OpenSpidey setup app for the first launch, with saved preferences
  and a separate Settings app. Scale the layout to desktop font settings
  and keep controls reachable on small screens.
- Name the video options instead of showing numbers. Detect an ISO or a folder
  from the path you choose, and explain which disc images do not work.
- Add an app icon.
- Import the four required PC game files from a disc ISO without mounting
  it or running the original installer. Check the supported executable and
  archive indexes, show progress, allow cancellation and preserve saves.
- Offer windowed, borderless and fullscreen modes, output resolution,
  antialiasing, texture filtering, VSync, volume and mouse settings.
  Borderless fullscreen uses the desktop resolution and pixel density.
- Add native Windows build support and CI packaging for Linux and Windows,
  with the launcher and runtime dependencies. Keep the original-game DLL
  as a separate developer download.
- Enable PulseAudio in the Linux runtime and check audio startup failures.
- Use a working native 32 bit graphics stack when available, keeping its
  driver and libraries together. Retain the bundled software fallback.
- Consume the movie skip key before returning to gameplay, so holding
  Escape to skip a movie does not immediately open the pause menu.
- Process keyboard and window events during comic-cover waits. Reduce CPU
  use during standalone timer waits while preserving the original tick
  deadlines and game speed.
- Move the game source into `src/`. The machine code stayed the same.
- Rename the app and repository to OpenSpidey, and document setup, builds,
  contributions and current test coverage.

### Graphics and animation

- Keep distant loaded map geometry visible by default. Correct frustum
  normals and extend the depth range while keeping the sky behind the map.
- Fix stretched thug limbs caused by stale model stitch indices. Restore
  stitched lighting colors and the original ambient color order.
- Fix texture perspective, billboard vertices, sprite depth and vertical
  projection. Correct scratch buffer pointers used by effect rendering.
- Fix the main-menu model reader's face stride, which caused a native
  menu crash.
- Restore the Kid Mode menu web effect to its original position beside
  Spider-Man's hand.
- Add MSAA with a fallback when the requested sample count is unsupported.
- Cover every edge of cinematic bars and flat overlays at scaled resolutions,
  including multisampled and high density fullscreen output.
- Add mipmaps and anisotropic filtering for suitable repeating world
  surfaces. Preserve character, sprite and HUD texture sampling.
- Fix Spider-Man's scripted animation transitions and completed joint
  branches. Correct Black Cat head tracking and part-angle calculations.
- Correct camera quaternion conversion so horizontal turns do not add roll.
- Fix Rhino shadows and textured ribbons, and restore Mysterio's model
  filenames.

### Controls and gameplay

- Add WASD movement, mouse look, mouse attacks, configurable sensitivity
  and vertical inversion. F1 releases or captures the mouse.
- Restore melee combo tracking and power-up effects in the native game.
- Fix native save paths and create the save folder, using relative paths
  instead of Windows separators and an encoded absolute folder name.
- Restore many thug states: patrol, chase, melee, aimed shooting, grenade
  throws, grabs, web reactions, hits, falling and death.
- Restore grenade motion, bullet tracers, ricochets and impact flashes.
- Fix thug recoil movement and animation sound flags.
- Restore police and SWAT officers: guard and search animations, attacks,
  hit reactions, messages and sound cues.
- Keep script-only actors on their control list, away from enemy combat
  collision tests. Fix trigger-node reads and scene cleanup.
- Fix platform command numbers, helicopter update loops, region-pool
  checks and model/access lookup paths.
- Use the original game's globals for the next Windows DLL model and
  animation calls, one fix at a time.

### Web effects

- Restore visible swing and tug webs, their endpoints, retraction and
  released strands.
- Restore tug release and broken web fragments, with cleanup that uses
  native code rather than jumping into the original Windows executable.
- Restore moving web balls, enemy damage, wall marks, impact rings and
  fragment animation and lifetimes.

### Audio and cinematics

- Decode original packed Bink dialogue and music into independent SDL
  streams, with volume, pause, completion and bounded buffering.
- Play the original Bink movies with sound and timed frames. Stop and clean
  up decoders when playback finishes, is replaced or the game exits.
- Use Escape to skip movies and eligible in-engine scenes, with the
  original scene flags and cleanup.
- Correct the original effect pitch conversion and restore the original
  sample rate when pitch is zero.
- Set native sound-bank readiness from loaded WAV buffers, so player attack
  sounds do not depend on an uninitialized Dreamcast allocation result.
- Add master, music/voice and effect volume controls, including cinematic
  audio mute.

### Verification and remaining work

- On 22 December, 34 levels ran for 38 seconds each without a crash on Linux,
  and again with AddressSanitizer without a report. This does not prove that
  every mission can be completed.
- The 1 October Linux checkpoint passed loading and short idle gameplay
  checks for 68 map entries and 23 training configurations. These are
  smoke tests, not completed missions or objectives.
- Separate runtime checks covered web-ball hits, misses and wall impacts,
  tug release, left-mouse melee, camera sweeps and death-menu selection.
- Initial level-one player and NPC state matched the original game. Later
  spawn waves and complete routes remain to be compared.
- Checked decoded audio, pitch fixtures, pause/mute/cleanup, world texture
  filtering, character/HUD sampling and build/layout checks.
- Check native save-file creation, write/read, size and callbacks under
  normal, Unicode and long Linux working folders, and Unicode Windows
  working folders under Wine.
- Test the frozen Windows setup, ISO import, saved settings, movie skip,
  main menu and short level-one movement and attack input under Wine.
  Test the Linux app in a clean Ubuntu 22.04 container without Python,
  Tkinter or a system 32 bit runtime.
- Full story routes, boss fights and collectibles still need a complete
  playthrough. 494 functions still differ from the original in some way.
- Twelve voice-table references were absent from the available original
  installation. Missing assets are reported rather than replaced.
- The legacy Windows/Wine proxy still has a known late stack-overflow
  fault. The native Windows app is separate and still needs full mission
  and physical Windows testing.

See [the recorded checkpoint](tests/gameplay/checkpoints/2026-10-01.json)
and [scenario inventory](tests/gameplay/scenarios.json) for the exact scope.

## v0.0.2, 4 September 2026

- Restore keyboard input and fix the swapped mouse axes.
- Fix Black Cat's movement, aim and body matrix in the opening scene.
- Fix the difficulty menu, HUD shear, title screen color order and sky.
- Fix animation decoding, a wall collision seam and missing level-one
  buildings.
- Open at 1280x960 by default and keep the original 30 fps game timing.

## v0.0.1

First tagged standalone build, with native Linux rendering and the
original-game Windows proxy DLL.
