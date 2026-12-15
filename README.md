# pico-race-engine

A pseudo-3D racing engine in MMBasic for the **Pico Computer 3** (RP2350, `PicoMitePC3` firmware). It draws a segment-based road in 320x240 with 16 colours, with curves, hills, tunnels, parallax backdrops and trackside scenery. It also simulates a player ship, AI opponents and a lap race.

Tracks, colours, backdrops and vehicles are all **data**: text track files and a vector shape file. A game supplies its data, a main loop, a HUD and menus, and the engine does the rest.

The engine was written for **Hyperlane**, a hover racer, which uses it as a git submodule. Hyperlane is a complete example of a game built on it.

---

## Contents

1. [Adding the engine to a game](#adding-the-engine-to-a-game)
2. [A minimal game](#a-minimal-game)
3. [API](#api)
4. [Tuning](#tuning)
5. [Data formats](#data-formats)
6. [Architecture](#architecture)
7. [Tools and device tests](#tools-and-device-tests)
8. [Rules for game code](#rules-for-game-code)

---

## Adding the engine to a game

The engine is included as source, so it must sit **inside the game folder** that is copied to the SD card. The recommended layout:

```
mygame/                  the folder copied to the SD card
  mygame.bas             the game's main program
  game.inc, hud.inc ...  the game's own modules
  engine/                this repository (git submodule)
  shapes.dat             vector shapes: the game's ships and scenery
  tracks/*.trk           tracks
  music/                 optional MOD music and sound effects
```

Add it as a submodule:

```sh
cd my-game-repo
git submodule add <engine-repo-url> mygame/engine
git commit -m "Add the race engine"
```

After cloning a game that uses it:

```sh
git clone --recurse-submodules <game-repo-url>
# or, in an existing clone:
git submodule update --init
```

Update the game to the latest engine:

```sh
git submodule update --remote mygame/engine
git commit -am "Update the race engine"
```

A submodule is pinned to one engine commit, so each game keeps working with the engine version it was tested with until you update it.

### Running on the device

Copy the whole game folder, `engine/` included, to the SD card, then:

```
CHDIR "mygame"
CMM2 RUN "mygame.bas"
```

- `CMM2 RUN` is required: it expands the `#INCLUDE` lines, which plain `RUN` does not.
- Included files are found relative to the main program, so `#INCLUDE "engine/render.inc"` works.
- Included files cannot include other files, so the main program lists every engine file itself.
- Data files (`shapes.dat`, tracks, music) are opened relative to the **current folder**, so `CHDIR` into the game folder first.
- The game needs `OPTION RESOLUTION 640x480` (the default) and runs in `MODE 2`. `OPTION COMPILE ON`, set once at the prompt, makes it faster.

You don't need to copy `engine/tools/` or the `.md` files to the card, but they do no harm there.

---

## A minimal game

This is a complete program: one track, a countdown, three laps and a small HUD. Save it as `mygame.bas` next to `engine/`, with a `shapes.dat` (which must name its ships with a `SHIPS` line) and a `tracks/` folder. Hyperlane's `shapes.dat` and tracks are a good starting point.

```basic
OPTION EXPLICIT
OPTION DEFAULT NONE

' the engine, in exactly this order
#INCLUDE "engine/globals.inc"
#INCLUDE "engine/util.inc"
#INCLUDE "engine/palette.inc"
#INCLUDE "engine/shapes.inc"
#INCLUDE "engine/track.inc"
#INCLUDE "engine/bg.inc"
#INCLUDE "engine/render.inc"
#INCLUDE "engine/fast.inc"
#INCLUDE "engine/input.inc"
#INCLUDE "engine/physics.inc"
#INCLUDE "engine/ai.inc"
#INCLUDE "engine/race.inc"
#INCLUDE "engine/audio.inc"
#INCLUDE "engine/core.inc"
' the game's own files come after the engine

Main
END

SUB Main
  LOCAL t0!, t1!, dt!
  EngineInit "shapes.dat"          ' video, palette, shapes, input
  maxSpd! = 14000                  ' tuning overrides go here
  musicFile$ = "music/song.mod"    ' optional
  sfxFile$ = "music/sfx.mod"       ' optional
  ScanTracks "tracks"              ' trkFile$(0..nTrk%-1), trkName$()
  UseTrack trkFile$(0)             ' load, build the atlas, grid the ships
  AudioStart
  t0! = TIMER
  DO
    t1! = TIMER
    dt! = MIN(0.1, (t1! - t0!) / 1000)
    t0! = t1!
    ReadInput
    IF inBackP% THEN EXIT DO
    EngineStep dt!                 ' simulate, render, engine sound
    DrawHud
    IF raceState% = RS_DONE% AND doneT! > 4 THEN EXIT DO
  LOOP
  AudioStop
  EngineClose
  PRINT "Finished in place"; pPlace%; ", time "; pFin!
END SUB

' The HUD goes on layer L (colour 0 is see-through), so the scene in F is
' never touched. Redraw only when something changes: this is the slow way.
SUB DrawHud
  FRAMEBUFFER WRITE L
  CLS 0
  TEXT 4, 4, STR$(INT(pSpd! * spdKmh!)) + " KM/H", "LT", 1, 1, kHud%, -1
  TEXT 316, 4, "P" + STR$(pPlace%) + " L" + STR$(MAX(1, pLap%)), "RT", 1, 1, kHud%, -1
  IF msgT! > 0 THEN TEXT HW%, 80, msg$, "CM", 1, 2, kHudHi%, -1
  FRAMEBUFFER WRITE F
END SUB
```

Hyperlane's `racer.bas`, `hud.inc` and `menu.inc` show the full version: a title menu, track and option selection, pause, a HUD that redraws only on change, and a results table.

---

## API

### Files and include order

| File | Role |
|---|---|
| `globals.inc` | Constants, tuning variables and all engine state (**first**) |
| `util.inc` | CSV and string parsing, easing, seeded random numbers |
| `palette.inc` | Named colours reduced to 16 screen colours; colour styles |
| `shapes.inc` | Shape file loader; draws a shape as polygons |
| `track.inc` | Track loader (sections → segments, objects, tunnels, backdrops); track list |
| `bg.inc` | Background/sprite atlas; per-frame sky and parallax |
| `render.inc` | Projection, segment merging, polygon renderer (fallback), draw-mode detection |
| `fast.inc` | Fast renderer: AFFINE road texture, BLIT RESIZE sprites, box tunnels |
| `input.inc` | Keyboard + gamepad → normalised controls |
| `physics.inc` | Player ship and camera |
| `ai.inc` | Opponents |
| `race.inc` | Race rules: grid, countdown, laps, positions, finish times |
| `audio.inc` | MOD music, sound effects, engine sound |
| `core.inc` | Entry points: `EngineDefaults`, `EngineInit`, `UseTrack`, `EngineStep`, `EngineClose` (**last**) |

### Entry points

| Call | What it does |
|---|---|
| `EngineInit shapes$` | `EngineDefaults`, `MODE 2`, creates the buffers, detects the drawing paths, builds the palette, loads the shape file, sets up input. Call once. |
| `EngineDefaults` | Resets every tuning variable to its default (called by `EngineInit`) |
| `ScanTracks folder$` | Lists `folder$/*.trk` into `trkFile$(0..nTrk%-1)` and their titles into `trkName$()` |
| `SetShips player$, left$, right$, rival$` | Switches the ship shapes (the shape file's `SHIPS` line sets them at load). Call `UseTrack` after it. |
| `UseTrack file$` | Loads a track, builds its backdrop and sprite atlas, puts every ship on the grid |
| `RaceSetup` | Restarts the race on the loaded track (grid, countdown) |
| `ReadInput` | Reads keyboard and gamepad into the `in*` variables. Call once per frame. |
| `EngineStep dt!` | One frame: `RaceUpdate`, `UpdateCamera`, `RenderFrame` (draw and show), `AudioUpdate`. `dt!` is in seconds; cap it at about 0.1. |
| `RenderScene` | Draws the current view into F without showing it, for menus drawn over the scene. Follow it with `FRAMEBUFFER COPY F, N`. |
| `AudioStart` / `AudioStop` | Start or stop the MOD (music, or effects only if `optMusic% = 0`) |
| `Sfx n%` | One-shot effect: 1 beep, 2 crash, 3 boost, 4 go (the engine calls these itself) |
| `MenuBeep` | A short click for menus |
| `PalApply` | Rebuilds the palette after `optStyle%` changes. Call `BuildAtlas` too, because the sprites are pre-coloured. The HUD colours `kHud%`, `kHudHi%`, `kHudDim%`, `kMenuBg%`, `kMenuHi%` follow every rebuild. |
| `PlayerPlace%()` | The player's current position (1 = leading) |
| `SortResults` / `EstimateFinish` | Finishing order of the opponents into `carOrd%()`; estimated times for those still racing |
| `EngineClose` | Stops sound, frees the buffers, restores the palette and `MODE 1` |

### State a game reads

| Variable | Meaning |
|---|---|
| `raceState%` | `RS_COUNT%` (countdown), `RS_RACE%`, `RS_DONE%` (player finished; autopilot) |
| `countT!`, `raceT!`, `lapT!`, `doneT!` | Countdown left, race clock, current lap time, seconds since finishing (in seconds) |
| `pSpd!`, `pX!`, `pZ!`, `pLap%`, `pPlace%` | Player speed (× `spdKmh!` for km/h), lateral position (±1 = road edge), track position, lap (0 before the first crossing), place |
| `pFin!`, `bestLap!`, `pLapTime!(0..9)` | Finish time (0 = not finished), best lap, each lap's time |
| `pBoost!`, `pHit!`, `pWall!` | Boost time left, crash wobble time left, 1 while scraping a tunnel wall |
| `msg$`, `msgT!` | Race message ("3", "GO!", "FINAL LAP", "2ND PLACE"…) and how long to show it |
| `nCar%`, `cLap%()`, `cZ!()`, `cFin!()`, `carOrd%()` | Opponents: count, lap, position, finish time, finishing order |
| `trackName$`, `trackLaps%`, `nTrk%`, `trkFile$()`, `trkName$()` | Loaded track; track list |
| `fastMode%`, `drawMode%` | Which renderer the firmware got (for a diagnostics screen) |

### Input variables

| Variable | Meaning |
|---|---|
| `inSteer!` | -1 (left) … 1 (right); analogue on a stick |
| `inAcc%`, `inBrk%` | Throttle, brake held |
| `inUp%`, `inDown%`, `inLeft%`, `inRight%`, `inOK%`, `inBack%`, `inPause%` | Held this frame |
| `inUpP%`, `inDownP%`, `inLeftP%`, `inRightP%`, `inOKP%`, `inBackP%`, `inPauseP%` | Pressed this frame (1 only on the frame the button goes down) |

The bindings are: arrows / d-pad / left stick; accelerate Up, Space, X, pad A or R2; brake Down, Z, pad B or L2; OK Enter, Space, pad A; back Esc, pad B; pause Esc, P, pad Start. A gamepad plugged in late is found within 2 seconds.

### Settings

| Variable | Meaning |
|---|---|
| `optStyle%` | 0 colour, 1 retro mono (green phosphor), 2 black & white. Then call `PalApply` and `BuildAtlas`. |
| `optMusic%` | 1 play `musicFile$`, 0 effects only (`sfxFile$`). Takes effect at `AudioStart`. |
| `dd%` | Draw distance in segments (default 60, max `MAX_DD%` = 100). Lower is faster. |

### Buffers

| Buffer | Owner | Use |
|---|---|---|
| `N` | — | The screen |
| `F` | engine | Back buffer; the scene is drawn here and copied to `N` in `RenderFrame`. A game can draw menus here after `RenderScene`. |
| `L` | game | Hardware layer composited over the screen; colour 0 is see-through. The engine never draws on it, so it is the HUD's. |
| `2` | engine | Atlas: backdrops, sprites, road texture. Rebuilt by `UseTrack`/`BuildAtlas`. |

Leave `FRAMEBUFFER WRITE F` selected when you hand control back to the engine.

---

## Tuning

Every value is a global variable set by `EngineDefaults`. Change any of them after `EngineInit` (and again after any later `EngineDefaults` call).

| Variable | Default | Meaning |
|---|---|---|
| `camHt!` | 1000 | Camera height above the road (world units; road half-width = 2000) |
| `camDepth!` | 0.84 | 1/tan(fov/2); 0.84 ≈ 100° view. Smaller = wider. |
| `playerZ!` | 1300 | Distance from the camera to the player ship |
| `camFollow!` | 3.5 | How fast the camera catches up with the ship sideways |
| `maxSpd!` | 12000 | Top speed (world units/s) |
| `accelRate!` | 2600 | Acceleration |
| `brakeRate!` | 11000 | Braking |
| `dragRate!` | 1800 | Slowing down with no throttle |
| `offDrag!` | 7000 | Extra slowing off-road |
| `offMaxSpd!` | 3200 | Top speed off-road |
| `driftRate!` | 0.22 | Outward drift in curves |
| `steerRate!` | 2.0 | Lateral units per second at full steer |
| `slopeGrav!` | 2600 | Speed lost uphill / gained downhill |
| `boostMul!` | 1.35 | Top speed multiplier while boosting |
| `boostTime!` | 1.6 | Seconds a boost lasts |
| `shipHW!` | 0.15 | Ship half-width for collisions (lateral units) |
| `spdKmh!` | 0.035 | World units/s → displayed km/h |
| `aiMin!`, `aiRng!` | 0.97, 0.09 | Opponent top speed = `maxSpd! × (aiMin! + aiRng! × random)` |
| `aiCurve!` | 0.014 | Opponent speed lost per unit of curvature ahead |
| `aiAhead!`, `aiBehind!` | 0.97, 1.12 | Opponent pace when far ahead of / behind the player (rubber-band) |
| `aiAcc!` | 1.0 | Opponent acceleration × `accelRate!` |

Opponents read their top speed at `RaceSetup`, so set the `ai*` values before starting a race. Hyperlane's `SetDifficulty` (in its `menu.inc`) is an example of easy / medium / hard presets.

World geometry and capacities are `CONST`s in `globals.inc`, because the renderer's inner loops and array sizes depend on them:

- `SEG_LEN!`, `ROAD_W!`, rumble/lane widths, tunnel size, merging distances;
- `MAX_SEG%` 2000, `MAX_OBJ%` 900, `MAX_SHAPE%` 48, `MAX_CAR%` 7, `MAX_TRK%` 16, `NLOG%` 159 (160 named colours).

Changing those changes the engine for every game.

---

## Data formats

Both formats are plain text, one directive per line. Fields are separated by commas, and `'` starts a comment. `tools/check.py` validates them.

### Shape file

Shapes are flat vector drawings that stand upright on the track. Units are road half-widths: `x` runs left (-) to right (+), and `y` runs up from the ground (0).

| Directive | Meaning |
|---|---|
| `COLOR, name, r, g, b` | Define or redefine a named colour |
| `SHAPE, name, kind, halfwidth` | Start a shape. `kind`: `DECO` (scenery, no collision), `SOLID` (ships crash into it) or `BOOST` (a pad). `halfwidth`: collision half-width. |
| `POLY, colour, x1,y1, x2,y2, x3,y3 [, ...]` | A filled polygon of 3 or more points. Colour `BODY` = the colour of the ship using the shape. |
| `COPY, source, roll, pivot_y` | Append another shape's polygons rolled by `roll` degrees around `(0, pivot_y)` |
| `END` | End of the shape |
| `SHIPS, player, left, right, rival` | **Required, once.** Which shapes are the ships: the player's straight, banked left and banked right (shown while steering), and the opponents' (each drawn in its own colour where the shape uses `BODY`). May come before the shapes it names. |

- Polygons are drawn in order (later ones on top).
- Put the silhouette first: far away, only the first polygon is drawn.
- A shape made only of axis-aligned rectangles scales cleanly as a sprite at any size. Other shapes switch to polygons when magnified more than 3×.
- A shape of kind `BOOST` is a boost pad: a ship driving over it gets a boost. Tracks place it like any object (`OBJ`).
- The engine knows no shape names: everything a track or the ships use comes from the game's shape file.

### Track files

**Header**

| Directive | Meaning |
|---|---|
| `NAME, text` | Title (`trkName$()`) |
| `LAPS, n` | Laps per race (1–9) |
| `CARS, n` | Number of opponents (0–7) |
| `LANES, n` | Lanes painted on the road (1–6) |

**Colours**

| Directive | Meaning |
|---|---|
| `COLOR, name, r, g, b` | Define a colour, or change an existing one (0–255 each) |
| `SKY, top, horizon` | Sky gradient between two named colours |

The engine's own colour names (defaults in `PalDefaults`, `palette.inc`):

| Purpose | Names |
|---|---|
| Ground | `grass1`, `grass2`, `far` (ground near the horizon) |
| Road | `road1`, `road2`, `rumble1`, `rumble2`, `lane`, `start1`, `start2` |
| Tunnels | `floor1`, `floor2`, `wall1`, `wall2`, `ceil1`, `ceil2`, `portal` |
| Sky | `skytop`, `skybot` |
| Ships | `player`, `car1`…`car7` |
| HUD and menu | `hud`, `hudhi`, `huddim`, `menubg`, `menuhi` (as `kHud%`…`kMenuHi%`) |

Names defined in the shape file can be recoloured by a track too.

**Backdrop layers** (up to 5, drawn in order)

```
BG, MOUNTAINS|HILLS|CITY, top, height, parallax, seed, colourA, colourB
BG, PNG, top, height, parallax, file
```

- `top`, `height`: the screen rows covered. The horizon is row 120.
- `parallax`: scroll speed. 0 is fixed, 1 is normal, smaller looks farther away.
- `seed`: varies the procedural outline.
- `colourA` / `colourB`: body and rim (MOUNTAINS, HILLS), or blocks and lit windows (CITY).
- `file`: a PNG `height` rows tall, relative to the game folder, that tiles left to right; alpha is see-through. A PNG is loaded at its nearest fixed colours, so it looks right only on VGA or with matching track colours.
- Backdrops share the 240-row atlas with the sprites: tall backdrops make the scenery sprites smaller.

**Road**, built from the start line onwards

| Directive | Meaning |
|---|---|
| `SEG, enter, hold, leave, curve, hill` | `enter+hold+leave` segments. The curve eases in over `enter`, holds for `hold`, eases out over `leave`. `curve`: -6 (hard left) … 6 (hard right). `hill`: height change over the section in segment lengths (+ up). |
| `STRAIGHT, n` | `n` flat, straight segments |

The total climb of a lap is evened out so the end meets the start.

**Placed at the build cursor** (the next segment to be built)

| Directive | Meaning |
|---|---|
| `TUNNEL, ON` / `TUNNEL, OFF` | Segments built while ON are in a tunnel |
| `DECO, slot, shape, x, every` | From here on, `shape` at lateral `x` every `every` segments. 1.0 = road edge, negative = left. Slots 0–4 run together. |
| `DECO, slot, OFF` | Stop a slot |
| `OBJ, shape, x` | One object on the next segment (a `BOOST`-kind shape is a boost pad) |

A track needs at least 102 segments (up to 2000) and up to 900 objects.

```
NAME, Example Ring
LAPS, 3
CARS, 4
LANES, 2
COLOR, grass1, 20, 90, 40
COLOR, grass2, 16, 76, 34
BG, HILLS, 80, 40, 0.5, 3, grass2, grass1
DECO, 0, lamp, -1.4, 6
STRAIGHT, 40
SEG, 20, 30, 20, 4, 0       ' right-hander
OBJ, boostpad, 0             ' a BOOST-kind shape
SEG, 10, 10, 10, 0, 12      ' crest
TUNNEL, ON
SEG, 20, 40, 20, -3, -12    ' left-hander downhill in a tunnel
TUNNEL, OFF
STRAIGHT, 40
```

### Audio

Sound effects are samples inside a MOD file, played with `PLAY MODSAMPLE`. On this firmware that works only while a MOD is playing. So a game supplies two files:

- `musicFile$`: the music;
- `sfxFile$`: the same samples with a silent song, played when `optMusic% = 0`.

Either can be `""`, and with no files the game is silent. The sample numbers are fixed:

| # | Sample | # | Sample |
|---|---|---|---|
| 5 | engine (looped; pitch follows speed) | 8 | beep (countdown, menus) |
| 6 | crash / wall scrape | 9 | go |
| 7 | boost | 1–4 | free for the music |

---

## Architecture

### Frame

`EngineStep` does the following each frame:

1. Updates the player, the opponents and the race state.
2. Places the camera behind the player.
3. Renders into F.
4. Copies F to the screen during vertical blanking.
5. Updates the engine sound.

### Track

A track is a looped array of **segments** (200 world units). Each segment stores:

- a curvature (`sCurve!`) and a start height (`sY!`);
- flags (tunnel, portal, start line);
- the range of its objects in the object table.

Track positions (`z`) wrap at the track length. Lateral positions (`x`) are in road half-widths.

### Rendering

**Projection**: the boundaries of the `dd%` segments ahead are projected all at once with whole-array `MATH` commands.

- Curves accumulate a sideways offset (`x += dx; dx += curve`), so no 3D rotation is needed. That offset is read from running curvature sums built when the track loads (`BuildProjTables`), so a frame needs no per-segment loop for it.
- A segment is visible only if it rises above everything nearer, which is how hill crests hide the road.
- Distant segments are merged into wider slices (2, then 3 segments) to cut draw commands.

**Drawing** (far to near, painter's algorithm). There are two renderers, chosen at start-up by what the firmware can do:

- **Fast renderer** (`fast.inc`):
  - The road, rumble strips, lanes and start chequer are painted once into a texture, and one `FRAMEBUFFER AFFINE` draws every road row.
  - Every shape the track uses is pre-rendered into a sprite atlas (the player in 3 bank angles, each opponent in its own colour) and drawn with one `BLIT RESIZE` each.
  - Tunnels are 3 boxes per slice.
  - Objects behind a crest are clipped at the crest row.
- **Polygon renderer** (`render.inc`, fallback): every polygon goes into a batch, drawn with whichever method works (`DetectDrawMode`).

### Colour

Data files name **logical colours** freely, with full RGB values. A track redefines any of them, which gives each track its own theme. After each track load or style change, `PalBuild` maps them to the **16 physical colours**:

- **HDMI:** the colours the track uses are clustered (weighted k-means) into 15 colours set with `MAP`. Index 0 stays black, because it is the transparent colour.
- **VGA:** each colour takes the nearest fixed colour.

Colours that alternate per segment are kept on different indices. The mono styles convert to brightness before clustering.

### Simulation

- **Player** (`physics.inc`):
  - acceleration, braking and drag;
  - steering, with drift in curves;
  - off-road slowdown and slopes;
  - tunnel walls;
  - boosts;
  - bumps from solid objects and ships.
- **Opponents** (`ai.inc`):
  - each has its own top speed and slows for curves ahead;
  - light rubber-banding;
  - each steers around slower ships and the player, and changes lanes.
- **Race** (`race.inc`):
  - lap 0 on the grid; crossing the line after the last lap finishes;
  - positions from `lap × length + z`;
  - the clock runs on after the player finishes, so later finishers get later times.

---

## Tools and device tests

### On the device

- **`bench.bas`** is a standalone test with no includes. From the engine folder run `RUN "bench.bas"`. It PASS/FAILs the firmware assumptions (MODE 2 size, layer and framebuffers, palette indices, `WARPH`) and times the hot drawing commands. Run it first on new firmware.
- **`diag.bas`** uses the game's data. From the game folder run `CMM2 RUN "engine/diag.bas"`. It reports the chosen drawing paths, shows the sprite atlas, and shows and times both renderers at the start line and in the first tunnel. With the fast renderer it then prints a per-phase profile (projection, background, road rows, AFFINE, sprites, present, game logic) averaged over 30 views along the track, with the old per-row road loop timed alongside for comparison.

### On the PC

These need Python 3 and Pillow. There is no emulator, so these are the only off-device checks.

```sh
# static checks of a program and everything it includes, plus its data
# (shapes.dat and tracks/*.trk next to the program, if present)
python3 mygame/engine/tools/check.py mygame/mygame.bas mygame/engine/diag.bas

# render the view at segment 120 as the device would (shapes.dat is taken
# from the folder above the track's, or --shapes FILE)
python3 mygame/engine/tools/preview.py mygame/tracks/x.trk 120 out.png [--cars] [--mono|--bw] [--vga] [--poly] [--dd N]

# 12 views round the lap
python3 mygame/engine/tools/preview.py mygame/tracks/x.trk 0 sheet.png --sheet 12 --cars --scale 1
```

`check.py` catches:

- unbalanced blocks;
- calls to missing SUBs/FUNCTIONs, or with the wrong number of arguments;
- undeclared variables;
- FOR counters that aren't LOCAL;
- names that clash (see below);
- data errors.

`tools/engine.py` is a Python port of the loaders, palette and both renderers. Keep it in step with the BASIC code. It reads the `CONST`s from `globals.inc` and the defaults from `EngineDefaults`; a game's own overrides are not seen by the preview. `preview.py` prints the draw commands per view, a good proxy for frame time.

---

## Rules for game code

- Use `OPTION EXPLICIT` and `OPTION DEFAULT NONE`. Every variable has a type suffix (`%`, `!`, `$`) and is declared.
- **Don't reuse an engine name.** MMBasic names are case-insensitive and ignore the type suffix, so a game global, LOCAL or parameter called `sh%` silently hides the engine's `SH%`, and `cz!` hides `cZ!()`. `check.py` reports these clashes. It also reports clashes with built-in names (`DIR$`, `LOG`…).
- Declare every working variable in a SUB/FUNCTION as `LOCAL`.
- Draw the HUD on layer `L`, or draw into F after `RenderScene` and before the copy to `N`.
- Firmware behaviour that couldn't be checked on a PC is marked `' VERIFY:` in the source; confirm it with `bench.bas`/`diag.bas`.
