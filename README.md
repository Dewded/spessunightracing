# CTR Native

A native PC port of Crash Team Racing (PS1, 1999), built on top of the [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) decompilation project.

## Philosophy

- **No byte budget.** Game source lives in `game/` as our own copies. Edit freely.
- **No PSX toolchain.** Targets Windows and Linux with SDL3. No MIPS compiler needed.
- **Clean platform layer.** `main.c` owns process startup; host details stay in `platform/native_*`.
- **No build system nonsense.** Just `build.bat` / `build.sh`.
- **Fully static build.** Single executable, zero dependencies. SDL3 is compiled from vendored source and linked statically.

## Directory Layout

```
ctr_native/
  main.c              Entrypoint and native platform boundary
  platform/           Native-owned audio, input, memcard, CD, and PSX facade glue
  build-msvc.bat      Windows build (MSVC x86)
  build.bat           Windows build (MinGW i686)
  build.sh            Linux build
  CMakePresets.json   Shared CLion/command-line CMake configurations
  README.md           This file
  game/               Our copies of all decompiled game source (943 files)
    game_unity.h      Ordered unity include chain for all game source files
  include/            Project headers (structs, globals, declarations, platform facade)
  externals/
    SDL/              SDL3 source (static build)
```

## Prerequisites

### Windows

The recommended native Windows toolchain is MSVC x86:

1. Install Visual Studio 2022 or Visual Studio Build Tools 2022.
2. Select the **Desktop development with C++** workload and a current Windows SDK.
3. Ensure CMake 3.20 or newer is on `PATH` (standalone or the Visual Studio C++ CMake tools component).
4. Run `build-msvc.bat`, or select the `windows-msvc-x86` CMake preset in CLion.

The existing MinGW i686 build remains supported:

1. Install [MSYS2](https://www.msys2.org/).
2. In an MSYS2 terminal:
   ```
   pacman -Syu
   pacman -S --needed git mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-make
   ```
   If the update asks you to close the terminal, reopen MSYS2 and run the install command.
3. Add `C:\msys64\mingw32\bin` to your system PATH
4. Open a new Command Prompt or PowerShell and run `build.bat`.

That's it. SDL3 is compiled from vendored source -- no separate install needed.

### Linux (Debian/Ubuntu)

```
sudo apt install gcc-multilib
sudo apt install libx11-dev libxext-dev libgl1-mesa-dev libasound2-dev libudev-dev libdbus-1-dev
```

## Building

```
build-msvc.bat       # Windows, MSVC x86 (recommended)
build.bat            # Windows, MinGW i686
chmod +x build.sh
./build.sh           # Linux
```

The shared CMake presets can also be used directly or selected as CLion CMake profiles:

```
cmake --preset windows-msvc-x86
cmake --build --preset windows-msvc-x86-debug
ctest --preset windows-msvc-x86-debug
```

First build compiles SDL3 from source. This is cached as a static library in the selected build directory.

Output:

- MSVC: `build-msvc-x86/Release/ctr_native.exe`
- MinGW: `build/ctr_native.exe`
- Linux: `build/ctr_native`

### Clean build

```
rmdir /s /q build    # Windows: delete cached libraries
build.bat            # Windows: rebuild everything

rmdir /s /q build-msvc-x86
build-msvc.bat       # Windows MSVC: rebuild everything

rm -rf build/        # Linux: delete cached libraries
./build.sh           # Linux: rebuild everything
```

## Running

### Normal Setup

If you downloaded a release build, you only need two things for normal play:

1. The game executable:
   - `ctr_native.exe` on Windows
   - `ctr_native` on Linux
2. Your own NTSC-U retail CTR disc image, named (put in directory called `assets`):
   - `assets/ctr-u.bin`

Example:

```
CTR-Native/
  ctr_native.exe
  assets/
    ctr-u.bin
```

Then run `ctr_native.exe`.

The disc image must be the common single-track raw PSX BIN layout: MODE2/2352 sectors, with the data track starting at byte 0. A cooked 2048-byte `.iso` does not preserve the XA/STR sector data needed for audio and video playback.

For development builds run from `build/`, put the same `assets/ctr-u.bin` next to the source tree:

```
ctr-native/
  build/
    ctr_native.exe
  assets/
    ctr-u.bin
```

### Extracted Asset Override

You do not need extracted assets for normal play.

Extracted files are still supported for development, modding, and debugging. If present, they override files from `ctr-u.bin`.

Extracted-asset override structure:

```
CTR-Native/
  ctr_native.exe
  assets/
    BIGFILE.BIG
    SOUNDS/KART.HWL
    TEST.STR
    XA/
      ENG.XNF
      ENG/EXTRA/S00.XA ... S05.XA
      ENG/GAME/S00.XA ... S20.XA
      MUSIC/S00.XA ... S01.XA
```

The full extracted asset list is:

- `BIGFILE.BIG`
- `SOUNDS/KART.HWL`
- `TEST.STR`
- `XA/ENG.XNF`
- `XA/ENG/EXTRA/S00.XA` through `S05.XA`
- `XA/ENG/GAME/S00.XA` through `S20.XA`
- `XA/MUSIC/S00.XA` through `S01.XA`

`BIGFILE.BIG` and `SOUNDS/KART.HWL` are required. Missing XA/XNF files or
`TEST.STR` produce a startup warning: the game can continue without the affected streamed audio or Scrapbook video. Files available in `ctr-u.bin` still provide the fallback for missing extracted files. A present but invalid XA manifest remains a startup error.

## Display Options

By default the game renders in 16:9 widescreen at a resolution matched to the window. Race and menu 3D views gain extra
picture at the left and right edges, while the HUD, menus and videos keep their original 4:3 layout in the middle.

**SETTINGS** in the main menu changes all of this, and more, while the game runs (see
[SETTINGS](#settings-in-the-main-menu)). The options below set it from the command line instead. They win over the
saved settings, for that start only.

| Option | Effect |
|---|---|
| `--fullscreen`, `--windowed` | Start in fullscreen or in a window (`F11` or `Alt+Enter` toggles at any time) |
| `--4x3` | Original 4:3 picture |
| `--no-draw-thread` | The game draws each picture itself before it goes on, instead of a second processor core drawing it meanwhile. Same pictures, only slower: for comparing, or if a graphics driver has trouble |
| `--no-beat-thread` | The music waits for the game again: when something takes long, it hangs and then hurries. For comparing |
| `--scale N` | Render at N× PS1 resolution (`1`–`8`); `0` (default) picks the smallest scale that fills the window height |
| `--retail-karts` | Retail's per-player-count kart models in 2P-4P instead of high detail for all |
| `--retail-tracks` | Retail's reduced multiplayer track versions in 2P-4P instead of the 1P track |
| `--no-snapping` | Corners of polygons are drawn where they belong instead of jumping from pixel to pixel. Not on the reduced tracks of `--retail-tracks` |
| `--no-dithering` | Without the PS1's dot pattern |
| `--frame-rate N` | Pictures a second in races: `30` (default, as on the PS1), `60` or `120`. See [FRAME RATE](#frame-rate) |
| `--retail-clock` | Exactly the PS1's 59.8 pictures a second. Otherwise the game keeps in step with a 60, 120 or 240 Hz screen (Windows), so that no picture stays on it for too long |

`--scale 1 --4x3` reproduces the original presentation.

**F12** takes a screenshot at any time. The pictures go to `screenshots/` in the game's base folder, named after the time, the
track and the number of players. A text file with the same name notes where each player's camera was and which things were
drawn where in each view. When you report a glitch, send both.

**If the game stutters**: after each race the log has a few lines that begin with `[Frames]`. They say how many pictures came
late, when, and which part of the game took longer than usual. With FRAME RATE at 60 or 120 they also say how many extra
pictures were shown, and how many were left out because there was no time for them.

## FRAME RATE

CTR moves everything 30 times a second, and that stays so: steering, speeds, turbos, items and the computer drivers are the
same at every setting. **SETTINGS > GRAPHICS > FRAME RATE** at 60 or 120 shows more pictures of it. Between two steps the
game draws the karts, the items and the cameras part of the way from one to the next.

- **No added delay**: each step's own picture comes at the same moment as at 30. The extra ones come before it.
- **Races only**, with 1 to 4 players. Menus, replays, cutscenes and the podium stay at 30.
- The numbers, the map and the turbo meter change 30 times a second, and so do the poses of the characters.
- When there is no time for an extra picture, it is left out, and the race goes on as at 30.
- With ray tracing on AUTO, each picture gets a smaller share of the time, so the light is drawn less finely.

## SETTINGS in the main menu

A panel over a live picture: a kart lapping a track, drawn the way a race draws it. A change shows, and costs frame
rate, there at once. It starts on Derek's Gullet; the TRACKS page can put any other track there, the original ones too.

| Page (**L1/R1**) | What is on it |
|---|---|
| GRAPHICS | Ray tracing (off, or how finely), night, light bounces, sharpness, 16:9 or 4:3, fullscreen, frame rate, vertex snapping and dithering, frame times on the screen, kart models and track detail in split screen |
| SOUND | Volume of effects, music and voices |
| TRACKS | How each track is lit, by day and by night. Pick any track on the top row, and the scene behind the panel becomes that track in its own light. These are the settings of [LIGHTING](#ray-traced-lighting-and-the-lighting-editor) in the pause menu, where you see them on the track itself |

**L2/R2** goes to another place of the track, **Square** stops and starts the kart, **Triangle** saves and goes back.
The original tracks are read from the disc image as you pick them and come without crates, animals and machines. In
battle arenas and hubs the kart stands and the camera walks around it. If a track can't be read, Derek's Gullet stands
in for it and the log says why.
The first two pages belong to this PC and go to `graphics-settings.txt` in the game's base folder. The volumes in it win
over the memory card's. The third page goes to `track-lighting.txt`, which is meant to be shared.

## Special Nights Mods

- Every character is unlocked at character select, and every Arcade difficulty (Easy, Medium, Hard) is open.
- **The same HUD in every view:** with 3 and 4 players the weapon is top left, the fruit top right, laps and place bottom
  left and the turbos (in a battle the points) bottom right, for everybody. The original mirrors it for players 2 and 4.
- **Turbo meter for 3 and 4 players:** a swoop for the timing of the next turbo, which fills from left to right in the
  game's own colours: green as long as a press fizzles, then from the mark in the middle on yellow, orange and red for
  what a press is worth right now. The red field at its end is PERFECT, the last 3 frames, and the bar flashes there.
  Now and then, and only while holy fire burns, a PERFECT is a NOICCU! or a TENDEE!
  The fuse under the bar is the time the fire has left. The flame behind the bar is the fire itself: the longer it will
  burn, the faster it is and the more turbos are in it, the bigger it gets. Orange is a normal turbo, gold is holy fire
  (a turbo pad's speed, kept for as long as the fire never goes out), blue is a super turbo pad's. Any other turbo ends
  a blue one. Fire and smoke are the game's own exhaust puffs, the letters those of its HUD.
- **Turbos in a row:** the big number over the fire counts every turbo for as long as the fire stays lit, slides, jumps
  and pads alike. It grows and glows the higher it gets, bursts at every 10, and shakes when less than a second is left.
  When a long fire goes out, the meter says how far it got and how long it burnt. The best of each race goes into the
  stats, with 1 and 2 players too.
- **Arcade for 1-4 players with 8 racers:** Arcade's player menu offers 1P-4P, and AI racers always fill the grid to
  8. Retail Arcade had 1P (8 racers) and 2P (6 racers) only. VS and Battle stay humans only. Each player needs a
  connected controller, and the keyboard counts as one: **F4** moves the keyboard to the next player slot, **F6**
  cycles gamepads. With three or four inputs connected, the game automatically emulates the PS1 multitap.
- **The computer drives as anybody:** in Arcade races and cups its drivers are drawn at random from all 16 characters,
  Oxide too, and never as somebody a player drives as. A cup keeps its line-up for all four races. Adventure keeps the
  drivers it always had.
- **Detailed karts at any distance:** multiplayer no longer swaps distant karts for sprites. In races and battles
  every racer uses its high-detail (1P) model. `--retail-karts` keeps retail's lower-detail models for 2P-4P (for
  example if their textures look wrong).
- **Blue super turbo flames:** super turbo pads, and the Super Turbo Pads cheat, boost a kart well past its sacred fire
  speed, but the original game draws the same orange flames for every boost. Karts boosting that fast now get light
  blue flames. Normal boosts stay orange.
- **Full-detail tracks in multiplayer:** 2P-4P races and battles load the 1P version of the track, and every view is
  drawn like a single player's: the same distances for the finer polygons and textures, the sky and the water. With
  three or four players corners are placed on half pixels, so a small view does not wobble more than a big one.
  `--retail-tracks` goes back to the reduced multiplayer versions.
- The red ribbon under the title logo reads **SPESSU NIGHT**. The game rebuilds it each time the main menu loads, from
  the ribbon's own original letters (P is made from R and U from H). Nothing changes unless the ribbon is the
  untouched NTSC-U original.
- **Engine class picker:** on character select, press **L1/R1** before confirming to choose a stat class for your kart:
  the character's own (orange), or BALANCED, ACCEL, SPEED or TURN (white). Human players' karts use the chosen class's
  stats and engine sound; AI racers keep their character's class. The choice is kept between races.
- **Nitros Oxide is playable:** he has his own (16th) icon on character select, next to Fake Crash. His kart preview is
  loaded from the disc on demand. He also appears on the cup podium; as the winner he uses his beaten-boss dance,
  because the game has no winning one for him. Quick test: `--track "Crash Cove" --character oxide`.

### The Slop Cup, track 1: Derek's Gullet

An original track, built from scratch by code (`game/SlopCup/`): shape, textures, characters and baked light are all
made when it loads. Derek is a goose the size of a hill. The lap goes through the slop factory, over the lake, in at
his beak, down his throat, through his stomach and out at the back.

- **Where:** at the end of the track list, in single races (Arcade and VS). It isn't in time trials, cups or battles.
  Quick test: `--track "Derek's Gullet"`.
- **Shortcuts:** the factory's back door (left, in the yard) opens for a moment each time Klonk hits the floor. The broken
  planks (right, before the bridge) need full speed or a hop. The tall grass (right, after the tail) is short but slow:
  bring a boost.
- **The pool in his throat** is deep enough to swallow a kart: it slows you down and hides you while you are in it. The
  dry ledge along its side has a boost pad on it. The slop in the holes and in the lake is deeper still and costs you a rescue.
- **Look out for** Klonk, Binjamin the bin, Dangle, Gorp and the goslings. Each has a rhythm that can be learned.
- It borrows from your own disc at load time: Crash Cove's item crates, fruit, start banner, boost pad picture and
  music. No game data is in this repository. Without them it uses pictures of its own.
- It has its own map and lighting settings. Best times on it are kept until the game is closed, and leave Crash Cove's alone.

### The Slop Cup, track 2: Slop Factory

A lap along one assembly line, high above a sea of slag. Something is being built, and every step of it stands by the
road, in order. What comes out at the end is not told here. Made by code like track 1, and found next to it in the track
list. Quick test: `--track "Slop Factory"`.

- **The belts** are as wide as the road and carry you along. The first runs your way, the second against you, past the
  arrows that point at you. What is being built rides on them, on the left and on the right by turns: weave through.
- **Presses and rams** work on what lies on the belts, on a steady beat. Each one draws back and trembles before it
  strikes. The presses run across to whatever comes next, and under one you are flattened. The rams shove things from
  one side of the belt to the other.
- **The leak test** fills every cup with slop to see if it holds. Two loose buckets over the road tip over whoever is
  late: then you have one upside down on your head, dripping, and it goes off like a TNT. Hop to shake it off. Masks and
  shields keep it away.
- **Stains** of glowing goop spin you out. You can hop over them.
- **Side roads:** the span (left, after the leak test) saves time but has a gap that needs a hop at its edge. The catwalk
  (right, before the second belt) goes round that belt; it is narrow, with a long drop beside it.

### The Slop Cup, track 3: Kiiltävä muna

A jungle island with a giant shiny egg in its nest, after a song by a friend of the group. The eggplants who live there
worship the egg and have built everything around it. The snakes from the old temple would like to eat it. Made by code
like the other two, and found next to them in the track list, where the menu's letters turn it into KIILTAVA MUNA. Quick
test: `--track "Kiiltava muna"` or `--track shinyegg`.

- **The weather changes every lap**, following whoever leads: sun, then rain, then a thunderstorm at sunset. The egg
  mirrors all of it. Take a good look at it on the last lap.
- **Eggplants** run laps on the road past the nursery, and carry eggs across it further on. In the rain some come rolling
  down the road around the nest. One polishes the egg, and one plays to it by the start.
- **Hit one that carries an egg** and the egg lands on your head. It works like a TNT: hop until it falls off, or it goes
  off after three seconds. It cracks further open all the while. Shields and masks keep it off.
- **Snakes** cross the warm stones of the temple from hole to hole while it is dry. In the rain they stay in, and puddles
  spread instead.
- **The guitar** is the bridge over the bay. Its strings sound when you drive over them, each with its own note. Once
  lightning has struck its head they glow, and whoever rides on one gets faster. The sound hole is a real hole: jump it.
- **Side roads:** the arbour (right, at the nursery) is longer, but has crates under the hanging eggplants and nobody
  running in it. The old bridge (left, before the first snakes' sign) goes straight across the bay, with a gap that needs
  full speed. Behind it the big snake bites the left half, always in the same rhythm, and a boost pad lies on the right
  half.
- The strings, the rain and the thunder are worked out by the game while you play. There are no samples in the repository.

### The Slop Cup, track 4: Olga's Plumbing

A lap along the bottom of the sea, through the works of a plumber who is also an octopus. A hot cavern round a glowing
belly of rock, a glass dome with a pool in its floor, a glass tunnel, a huge cave to cross from island to island, and a long
half pipe that winds up around itself and comes down through the reef. Made by code like the other three, and found next to them in the track list. Quick
test: `--track "Olga's Plumbing"` or `--track olga`.

- **The cavern.** The road bends right after the first jump and goes all the way round the glowing belly. On the left,
  behind a shoulder of rock, a gravel track cuts across. The gravel eats your speed, there is no boost pad, and at the end
  there is a gap: without a good turbo that you keep burning you fall, and that costs more than the long way.
- **Olga** sits behind the dome and watches whoever leads. Five of her arms thrash about in the pool in its floor.
- **The pool** is a real hole. The road goes round it on both sides, calm and wide, with the weapon crates. The fast way is
  over it: two ramps with blue pads stand at an angle at its edge. The arms thrash with their upper ends only. Down where you
  fly they keep to their places, so the same line always works, and a fruit crate hangs on it. Crooked, or too near to an
  arm, and you are in the water. The deck is narrow, bends, leans and has no rails, and you come down on it at full speed and
  at an angle.
- **The glass tunnel** has lost a piece of its floor behind the second saw. With some speed you hardly notice.
- **Saw blades** turn in red rings: two in the glass tunnel, five in the pipe. There is always a gap between two spokes.
- **Yellow and black stripes** on the road mean that a piece of it is missing right behind them: in the glass tunnel, near
  the top of the pipe, and before the finish, where two pipes have burst and the water has taken the floor with it.
- **Blue boost pads** give blue fire. They lie in the middle of the pipe, all the way up.
- **The islands** are narrow, have no rails, and end in ramps with boost pads. Below them there is only acid.
- **The wide bend** after the islands goes over a hump to the left, down into a valley and back round to the right. There
  is room for one long powerslide all the way, and the boost pads lie on the left and point along it. It can also be cut.
  Come with a turbo that already burns, stay to the right of where the pads point, and hop right at the edge: you fly
  over the acid and come down far ahead, on a road without rails. The pads alone never carry you that far.

### What is wet in the Slop Cup

The slop, the lava, the water and the acid move: they roll in slow waves, flow, and shine. Bubbles come up in the thick
ones, and the slop, the lava and the acid light the walls and the rocks around them. Their pictures are drawn smoothly,
without visible texels, unlike everything solid. Whoever falls in goes under with a splash and sinks before the mask comes.

### Ray-traced lighting and the LIGHTING editor

**RAY TRACING** in SETTINGS, the launcher's option or **PageUp** turns on ray-traced light: a sun with real shadows, light that
bounces between surfaces, and flames, rockets, explosions, portals, shields, masks, beakers, nitro crates and boost pads
that light up what is around them, and so do the lamps on the track. **NIGHT ON/OFF** in the pause menus, or **NIGHT** in
SETTINGS, switches to night: moonlight and headlights. The last choice is remembered.

**LIGHTING** in the race and battle pause menus opens an editor over the paused race. On the title screen it opens with
**SELECT** (Space on the keyboard), and the **Home** key opens it from anywhere.

| | Controller | Keyboard |
| --- | --- | --- |
| Choose and change settings | D-pad, Cross | Arrow keys, C |
| Fly | Left stick, L2/R2 for down/up | W A S D, Q/E for down/up |
| Look around | Right stick | Mouse, with its right button held |
| Fly faster | L1 or R1 | Shift |
| Camera back to the kart | SELECT | Space |
| Hide or show the panel | Square | X |
| Save and leave | Triangle or START | Z or Home |

- Every track has its own look for day and for night: where the sun or moon stands, shadows, strength of the sunlight
  and sky, warmth, how bright the shade is, bounced light and glow. **PUT SUN IN VIEW** moves the sun to where the camera
  looks. In split screen only player 1's view flies.
- **SKY LIGHT** evens a track out: it reaches everywhere, in the sun and out of it. **SHADOW DEPTH** is how much of the
  sunlight a shadow takes away. **SOFT EDGES** blurs shadow edges, more the farther away what casts them is; 0% is sharp
  and the cheapest.
- **LAMPS** is how bright the track's own lamps shine, after how many of them there are. The game finds them by itself:
  bright spots in the textures with light painted around them. If it misses some, turn **LAMP FINDER** up; if it takes
  something for a lamp that is none, turn it down.
- **HEADLIGHTS** are **OFF**, **AUTO** or **ON**. AUTO has them on at night, on tracks without a sun and where the sky is
  dark, and turns them on when a kart drives into the dark, such as a tunnel or a cave.
- Leaving saves to `track-lighting.txt` in the game's base folder. It is a small text file: commit it to share your
  looks with everyone.
- **RAY TRACING** is off, or how finely the light is traced: **AUTO**, **LOW**, **MEDIUM**, **HIGH** or **MAX**. AUTO, the
  one it starts with, times the graphics card and goes up and down by itself between a step below LOW and HIGH, to keep
  a steady 30 frames a second. **LIGHT BOUNCES** (1 to 12) costs frame rate too; the lowest steps stop at 1 or 2. Both are
  kept per PC and are in SETTINGS too.
- **TIMINGS** (FRAME TIMES in SETTINGS) puts milliseconds on the screen, also while racing. A frame has 33.3 of them. FRAME is the time from one to
  the next, WORST the longest lately, LATE how many came late in the last ten seconds. GAME is what the game needs for a
  frame, CARD what the graphics card needs, DETAIL the step in use. Below that is the card's part by pass: shadows and
  lights, bounced light, the picture itself, and mixing it all.

## Spessu Night

**SPESSU NIGHT** in the main menu runs a whole evening of cups when there are more of you than controllers.

1. **WHO IS HERE:** tick everyone who is in the room. **NEW NAME** adds someone to the list for good. **AI** is how good the
   computer racers are, or NONE. Four drive at once, always: with fewer people the night doesn't start.
2. **The draw:** the game picks who drives the first cup.
3. **Who has which controller:** everyone chooses their own name with **left/right** and **Cross** on the controller they
   hold. Then come the character select and a normal cup.
4. **After the podium** come the highlights of that cup, the scores of the evening, and the next draw. The cups take turns.

- **The draw is fair:** those who waited drive next, and every line-up comes up once before any comes up again. Then a new
  round starts. If someone arrives or goes home, change it in WHO IS HERE. **DRAW AGAIN** draws another line-up, and
  **Square** on a name in WHO IS HERE puts someone in or takes them out by hand.
- **Somebody took the wrong controller?** **WHO DROVE** corrects the names of any cup of the evening, also afterwards.
  Scores, Elo, highlights and the draw go by the corrected names. Pressing **Cross** on RECENT CUPS in SPESSU STATS does the
  same for every cup ever driven.
- **Highlights:** at least one thing for everybody, whoever won: most hits, best laps, longest in front, the biggest
  comeback, a win by a hair, the most turbos in a row, the most fruit and some thirty others. **END THE NIGHT** shows those of the whole evening and
  the final scores.
- The names are on the screen during the countdown and under the karts on the podium.
- **Triangle** goes to the main menu and leaves the evening open: SPESSU NIGHT carries on where you were, also after
  closing the game. An evening nobody touched for 12 hours is over.
- A cup that is quit doesn't count, and the same people are up again.

### On your own: a night with bots

**TRY WITH BOTS** on the same pages runs the same evening, on the same four-way split screen, with bots in the empty
seats. One controller is enough.

- Every seat without a controller is driven by the game's own AI under one of the names. With more controllers plugged in
  than people, press **Start** once you are ready and bots take the rest.
- **Square** gives your own seat to a bot too: then all four are bots and you watch.
- Draws, highlights, scores, Elo, who hit whom and the reel after the podium all work as on a real night. They are kept in
  a database of their own (`special_nights_bots.db`), so nothing of it ends up in your real statistics. Delete the file to
  start over.
- **WITH PEOPLE** goes back to the real night, which is where you left it.
- Races of nights with bots keep their 8 latest replays. Those don't push out the replays of real races.

## Special Nights Stats

Arcade and VS cups are recorded for the stats tables when every human player has picked a player name.

- **Pick your name:** on character select, press **L2/R2** before confirming. The window shows your name in white, or
  `L2/R2 PLAYER` in red while none is picked. Two players can't hold the same name, and the choice is kept between
  races. The default names are JustusJulma, Zamiza, Arturo Senna, Memuli9000, Fröttis and Tom Lennon. A
  `special_nights_players.txt` file (UTF-8, one name per line, `#` for comments) in the game's base folder replaces them.
- **What is recorded:** the game writes straight into `special_nights.db`, a SQLite database in the game's base
  folder (the folder holding `assets/`). Each scored race stores, for all 8 racers (AI included): place, points,
  running cup points, character, engine class, race time, best lap, time on turbo, and average and top speed (in game
  speed units). The end of a cup stores the final placements and point totals. The console and log say whether a cup is
  being recorded and confirm each save.
- **Only finished, confirmed cups count:** if anyone has no name when the first race finishes, nothing in that cup is
  written. If a cup is quit early, its races stay in the database but every view and report skips them.
- **In the game:** the main menu has a **SPESSU STATS** entry under HIGH SCORE. Its pages are the cup leaderboard,
  a **points race chart for each year** (every player's running points, cup by cup, one coloured line each),
  Elo ratings and their history, recent cups, head to head (races and cups), who hits whom and with what, turbo combos
  and the combo record of each track, best laps, top speeds, the Spessu Nights and one page per player. Switch pages with
  **L1/R1** or **left/right**, scroll long pages with **up/down**, and press **Triangle** to go back.
- **Scoring:** each cup gives points for the overall finishing place: by default 10 for 1st, 6 for 2nd, 3 for 3rd
  and 1 for 4th. The AI racers count as one competitor, **AI**, which takes the result of its best-placed racer in each
  race and cup. AI has its own row on the leaderboard, line on the charts, head-to-head records and player page. To
  change the points, edit the `placement_points` table in the database; every place without a row scores 0. The game's
  own cup score is still stored, as `total_cup_points` in `player_cup_summary`.
- **Elo:** every race of every counted cup is a match of each against each. All start at 1000, and a race moves a rating by
  at most 24. Beating someone rated higher is worth more. The ratings are worked out anew from the races each time, so old
  cups count too, and so do corrected names.
- **Hits:** who hit whom, with what and how often, counted for each race from now on. The AI racers are one competitor here
  too. Running into your own crate counts as your own hit. The clock isn't in the totals, because it hits everybody at once.
- **Turbos in a row:** for each race and racer the most turbos before the fire went out, how long that fire burnt, the
  longest fire, and how many slide turbos were PERFECT. Counted from now on: races before this have none.
- **Ties:** a bug of the original game could mix up the drivers when a cup ended in a tie for first place, and such a cup
  could not be saved. That is fixed: of those with the most points, the one who was ahead in the last race wins. Cups that were
  lost to it come back by themselves, from their saved races.
- **Looking at the data:** `python tools/special_nights/stats.py` (run from the base folder, or pass the path to the
  database) prints the cup leaderboard, Elo ratings, Spessu Nights, cup history, per-track results, head-to-head records
  for races and cups, hits, turbos in a row, and track records. Any SQLite browser can open the database. Its views `player_cup_summary`,
  `player_track_summary`, `head_to_head_races`, `head_to_head_cups`, `hit_summary`, `hit_pairs`, `fire_summary`, `player_track_fires`, `fire_records`, `night_scores` and
  `track_records` hold the same tables. The schema is `tools/special_nights/schema.sql`. The game holds the file open only
  while saving, so it can be read while the game runs. Back it up: it is your group's history.

## Race Replays

Every Arcade and VS race is recorded while you drive. What you get out of it:

- **Photo finish.** When two or more players reach the line within about a third of a second, the game keeps quiet: places,
  FINISHED and the winner's confetti stay hidden until everybody in that bunch is across. Then the finish is shown again in
  slow motion from a camera right on the line, with the gaps in thousandths, and only then comes the result. **Cross** skips.
  At least one of the two has to be a person: in a night with bots, a bot in a player's seat can be the other one. Two bots
  don't get one, and the computer's own drivers never do. The log says how close it was, and between whom.
  Without one, everybody in a race with 3 or 4 players sees their place in big letters as soon as they are across.
- **Best of the cup.** After the podium comes a reel of up to seven clips from all four races. They are about the people
  who play; computer drivers only show up as the other one. There are disaster chains (hit by a
  rocket, blown up, and down the hole), good shots, several overtakes in a row, taking the lead, long flights and close
  finishes between players. Long chains, places lost and deep falls count most, and everybody who played should be in it
  once. **Cross** goes to the next clip, **Start** to the main menu.
  - A hit gets its whole story if it was fired no more than six seconds before: first the one who takes aim, then the camera
    rides behind the rocket, bomb or orb all the way to the victim. For a TNT, nitro or beaker it shows who drops it, and
    then waits behind it for whoever comes along.
  - Whoever stops a rocket or bomb with a crate, a beaker, a bomb of their own or a shield gets a clip for that: BLOCKED.
  - A TNT on somebody's head is a story of its own: who left it on the road, how it got onto the head, the seconds
    counting down, and the blast that takes along whoever is near. That is also the one thing a computer driver gets a clip
    for: bringing its crate to a player. Shaking the crate off so that it lands on somebody behind counts as well, and if it
    gets the one who dropped it in the first place, that beats nearly everything.
  - Two or more drivers with one bomb, nitro, TNT or mask at the same moment: DOUBLE HIT, TRIPLE HIT and so on.
  - The places it costs are counted on the screen while they are lost, each one with a thump.
  - Putting an end to somebody's row of turbos: twenty or more without the fire going out, holy fire still burning (or
    thirty with an ordinary fire), and then a hit. It starts with the driver on fire and their number going up, shows who
    fires what at them, and the number goes out with them. Replays from before this was added don't have it.
  - A good mask gets a clip too: three or more drivers run over within five seconds, or four or more with one mask. With
    four or more it shows the whole ride, from the moment Aku Aku or Uka Uka comes until they leave, and counts them up.
- **Watch it yourself.** Press **Select** on the results of a race, or open SPESSU STATS and press **Circle** for the saved
  ones. There, **Cross** plays the whole race and **Circle** only its best bits. While watching:

| Button | What it does |
| --- | --- |
| Cross | Pause |
| Left / Right | Wind back and forth |
| Up / Down | Speed, from an eighth to double |
| Square | Camera: TV, chase, front, around |
| Circle | Next driver |
| L1 / R1 | The good part before / after this one (marked on the timeline) |
| Select | Keep this replay |
| Triangle | Back |

The files are in `replays/` next to the game, two to three megabytes for each minute. The newest 16 stay, older ones are
deleted unless you chose to keep them. They hold numbers only, no game data, and need the same version of the game; the page
says so when a file is from another one. Copy them to another PC with the same build and they play there too. Git ignores
the folder.

## Quick Launcher (Windows)

Double-click `play.bat` in the repository root, or run `.\play.bat` from PowerShell. It opens a menu: **Up/Down**
move, **Space** or **Enter** picks, **Esc** goes back.

| Menu entry | Does |
|---|---|
| Update + build + play | `git pull`, build, start the game |
| Update + build + race | `git pull`, build, then pick a track and a character and go straight into a race |
| Play / Race | The same without pulling or building |
| Game options | Tick fullscreen, classic 4:3, retail multiplayer karts or tracks, ray tracing, night: the same settings as in the game's SETTINGS menu |

The last race is remembered in `play-settings.json`. When `git pull` fails (for example because of
local changes), it lets you build what you have or go back. The menu itself is `tools/play.ps1` and needs no
installation.

## Debug Quick Start

`--track <name|number>` skips the "SCEA Presents" splash and its voice line, the copyright page, the boot intro and the menus, and loads straight into a 1-player medium Arcade race, without
the start-line fly-in. `--character <name|number>` picks the racer (default Crash). Names ignore case and punctuation and may be
shortened, e.g. `--track "Crash Cove"`, `--track blizzard`, `--character pura`.

`--texture-sheets` is for building tracks: it writes numbered pictures of what is on the ground and walls of Roo's Tubes, Sewer Speedway
and N. Gin Labs to `screenshots/` (with a list next to each), and quits. They come from your disc: never commit them.

Set `CTR_GPU_TRACE=1` to log every write into PS1 VRAM (uploads, copies, fills, GPU packs) to the console and log file.

## Bug Replays

Internal builds can record a small bug report folder. See `docs/REPLAYS.md`.

## Architecture

```
main.c (entrypoint)
  |
  +-- platform/native_* (platform shell, audio, input, memcard, CD, renderer, PSX facade glue)
  |
  +-- game/game_unity.h
        |
        +-- game/ (all decompiled game source)
              |
              +-- include/ (headers: structs, globals, declarations)
```

- `CTR_NATIVE` is defined for native host/platform-specific code
- First-party native code targets portable C17 with compiler extensions disabled
- The default build uses 32-bit mode while remaining PSX address-shaped data and host-pointer contracts are audited. GPU primitive links are bridged through 24-bit native tokens; see `docs/MEMORY_MODEL.md`.

## Roadmap

- Clean up `game/` copies strip byte budget hacks and route platform-specific code through `CTR_NATIVE`
- Keep reducing 32-bit host-pointer assumptions in PSX-shaped data, and keep pruning inherited compatibility code now owned in `include/` and `platform/`.

## Credits

- [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) — the decompilation project this is built on
- [PsyCross](https://github.com/OpenDriver2/PsyCross) — original PS1 compatibility code from which parts of CTR Native's owned platform layer and PsyQ facade headers are derived
- [SDL3](https://github.com/libsdl-org/SDL) — cross-platform multimedia
- Crash Team Racing is a trademark of Sony Computer Entertainment / Naughty Dog
