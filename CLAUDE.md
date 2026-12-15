# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

A data-driven pseudo-3D racing engine in MMBasic for the **Pico Computer 3**, used by games as a git submodule (normally at `<game>/engine/`; the first game is Hyperlane, repo `pico-hyperlane`). Tracks, palettes, backgrounds, parallax layers, tunnels, hills and trackside elements come from text files; vehicles and objects from a vector shape file. `README.md` is the user documentation: how to add the engine to a game, a minimal game, the API, tuning variables, and the data formats. Keep it in step with the code.

The engine has **no data of its own**: `diag.bas` and the PC tools run against a game's `shapes.dat` and `tracks/`. To work on the engine, work inside a game checkout (`pico-hyperlane/engine/`), commit here, then commit the submodule bump in the game.

## Target platform

- **Hardware:** Pico Computer 3 (RP2350B + PSRAM, HDMI, I2S audio, SD card, USB/Bluetooth controllers), firmware build `PicoMitePC3` (256K program memory, ~104K SRAM heap).
- **Display:** `OPTION RESOLUTION 640x480` (the default) + `MODE 2` = 320x240, 16 colours. The user's firmware accepts only MODE 1-3, so the engine targets MODE 2. It works with both a custom `MAP` palette (HDMI) and the fixed RGB121 palette of VGA builds, chosen by whether `MM.DEVICE$` contains "VGA".
- **No host-side build.** Code is interpreted on the device. RP2350-only features (`FRAMEBUFFER CREATE 2`, `WARPH`, `AFFINE`, `LAYER`, `BLIT RESIZE`, `CMM2 RUN`) are used freely.
- **Includes:** a game's main program `#INCLUDE`s every engine file in a fixed order (see README). `CMM2 RUN` resolves an include relative to the main program and does not allow nested includes, so engine files never include anything. Data files are opened relative to the current folder (the game's).

## Commands

```sh
python3 tools/check.py                                   # diag.bas + bench.bas (no data checks: the engine has no data)
python3 tools/check.py ../racer.bas diag.bas            # from a game's engine/ folder: the game, its data, and diag
python3 tools/preview.py ../tracks/harbor.trk 120 out.png [--px -0.5] [--bank 1] [--cars] [--mono|--bw] [--vga] [--dd 80] [--poly]
python3 tools/preview.py ../tracks/canyon.trk 0 sheet.png --sheet 12 --cars --scale 1
```

On the device: `bench.bas` (plain `RUN`, no includes) PASS/FAILs the firmware assumptions and times the hot primitives; `diag.bas` (`CMM2 RUN "engine/diag.bas"` from the game folder) reports the draw mode and fast mode, shows the atlas, and times both renderers at the start line and the first tunnel, then prints a per-phase ms/frame profile of the fast renderer (`Profile`). There is no emulator, so `check.py` and `preview.py` are the only PC verification; physics/AI/race logic has no PC port, and firmware behaviour must be confirmed on the device.

`tools/engine.py` is a Python port of the loaders, palette reduction and both renderers (`render`, `render_fast`), used by the other two tools. Keep it in step with `track.inc`/`shapes.inc`/`palette.inc`/`render.inc`/`fast.inc`/`bg.inc`. It reads `CONST`s from `globals.inc` and the defaults assigned in `EngineDefaults` (`core.inc`), keyed by upper-case name without suffix (`K["CAMDEPTH"]`).

## Architecture

### Public surface (`core.inc`)

`EngineDefaults` (all tuning variables), `EngineInit shapes$` (defaults, `VideoInit`, palette, shapes, input), `UseTrack f$` (LoadTrack + BuildAtlas + RaceSetup), `EngineStep dt!` (RaceUpdate, UpdateCamera, RenderFrame, AudioUpdate), `EngineClose`. Tuning that a game may change is **global variables** set in `EngineDefaults` (camera, player physics, AI pace, `dd%`, `optStyle%`, `optMusic%`, `musicFile$`/`sfxFile$`). World geometry and capacities stay `CONST` in `globals.inc` (inner loops and array sizes depend on them). Anything game-specific (menus, HUD, difficulty presets, names, file locations) belongs in the game, not here; the engine never calls game code.

### Rendering: segment-based pseudo-3D

The track is a looped array of short segments (`SEG_LEN` world units). Each segment stores a curve value, a start height (`sY!()`), flags (tunnel, start line, …) and an index range into the object table. Per frame (`render.inc`):

1. **Project**: the `dd%+1` segment boundary points ahead of the camera are projected into `qX%/qY%/qW%/qS!` (screen x, y, road half-width, scale) and `qSeg%/qFlag%` with whole-array `MATH` — no per-boundary BASIC. Curves are a lateral offset `x += dx; dx += curve`, computed in closed form from the curvature sums `xC1!/xC2!`. `BuildProjTables` (end of `LoadTrack`) builds those and the `xSeg%/xFlag%/xY!` tables for boundaries `0..nSeg+MAX_DD%+1`, wrapping past the lap line, so the run ahead of any segment is one `MEMORY COPY`. Any code that changes `sFlag%`/`sY!`/`sCurve!` after loading must call `BuildProjTables` again. Only the crest test is a BASIC loop: a segment is visible only if it is in front of the camera and rises above the running `maxy` (hill occlusion). `MergeRuns` then groups distant visible segments (same colour band and tunnel/start flags) into one slice: up to 2 segments from `MERGE2%`, up to `RUMBLE_LEN%` from `MERGE3%`; `qRun%(i)` holds the run length at its far end.
2. **Emit** (far→near, painter's algorithm): for every segment, its polygons (ground band, rumble strips, road, lane marks, tunnel ceiling/walls, portal), then its trackside objects, then any cars on it, are appended to one polygon batch (`pn%/pc%/vx%/vy%`).
3. **Draw**: `FlushBatch` draws the batch. Batched `POLYGON` draws nothing on the user's device, so `DetectDrawMode` (from `VideoInit`) draws a test batch, reads it back with `PIXEL`, and picks the first method that works: 0 = one batched `POLYGON`, 1 = one batched `TRIANGLE` (fans, ended by an all -1 entry), 2 = one `POLYGON` per polygon (always works, slowest; the user's device needs it). Array-form `BOX` doesn't draw into F on that firmware either, so the sky is one `BOX` per band; avoid array-form drawing commands into F unless `bench`/`diag` show they work.

Trackside objects and ships are **vector shapes** (polygon lists, units of road half-widths). Shapes smaller than a threshold are skipped; below `LOD_SC!` only their first polygon (the silhouette) is emitted. The engine knows **no shape names**: the game's shape file names its ships with `SHIPS, player, left, right, rival` (resolved at the end of `LoadShapes`; `SetShips` switches them), and any shape of kind `BOOST` is a boost pad placed with `OBJ`. Keep it that way — nothing game-specific in the engine.

### Fast renderer (`fast.inc`) — the normal path

Steps 2–3 above are the **polygon renderer**, kept as the fallback. When `DetectFast` (from `VideoInit`) finds that `FRAMEBUFFER AFFINE` and `BLIT RESIZE` exist and draw into F, `RenderScene` uses `RenderFast`:

- **Road by AFFINE:** road, rumble strips, lane marks and start chequer are drawn once per track into `TEX_ROWS%` rows at the bottom of atlas 2 (`BuildRoadTex`). Pass 1 (`RoadRows`, far→near) draws each slice's ground band as one `BOX` and records each screen row's road width/centre (`rW!/rX!`) and texture row (`aV%`) — short slices with a BASIC loop, slices of `ROW_VEC%`+ rows with `MATH SCALE/ADD` ramps copied in by `MEMORY COPY FLOAT` — then turns all rows into `aU%/aDU%` with whole-array `MATH` (`C_DIV`, `C_MUL`, `CLAMP` for the no-road mask); one `FRAMEBUFFER AFFINE 2, F, …, edge -1` draws every road row. Rows without road keep `u` off the texture so they are left unchanged.
- **Sprites by BLIT RESIZE:** `BuildSprites` renders every shape the track uses, the player ship (3 banks, at its on-screen size, scaled by `camDepth!`/`playerZ!`) and each opponent's ship (own body colour) into the atlas rows between the background layers and the road texture (shelf-packed, scenery shrunk from 40 to 16 px until it fits). Pass 2 (`DrawThings`) draws each with one `BLIT RESIZE …, 0`. A shape magnified more than `SPR_UP!` falls back to polygons, except rectangle-only shapes, which scale cleanly.
- **Tunnels** are 3 `BOX`es per slice. Portals and magnified shapes are drawn immediately (`immMode%`: `Quad`/`EmitShape` issue `TRIANGLE`s).
- Shapes behind a hill crest are cut off at the crest row `qClip%(i)`.

Because the atlas holds pre-coloured sprites, `BuildAtlas` must run again after a palette/style change.

### Buffers and layers

- `F` – back buffer; everything is drawn here, then `FRAMEBUFFER COPY F, N, B` (waits for blanking).
- `L` – layer (transparent colour 0), created **first** so it gets the pre-allocated video memory (on PC3 a layer cannot live in PSRAM). The engine never draws on it: it is the game's HUD.
- `2` – atlas, created after `L`. Layout: background layers from row 0 (rendered procedurally or from a PNG at track load), then sprites, then the road texture rows (from `TEX_Y%`). Each frame every layer is copied to `F` with `FRAMEBUFFER WARPH 2, F, …` using single-band `xoff%()` (parallax scroll, wraps at 320) and `rows%()`, skipping colour 0.

### Colour: logical colours -> 16 physical colours

Data files name colours freely with full RGB — **logical colours** (`palName$/palRGB%`, `PalSet`/`PalSlot%`); a track redefines the RGB of any name. Nothing draws with an RGB directly: everything draws with `logDraw%(logical)` (engine colours are cached in `k*%` variables; shape polygons store logical ids and are translated in `EmitShape`).

`PalBuild` (after every track load and style change) maps logical to the 16 **physical** MODE 2 indices; physical `k` is drawn with `cIdx%(k)`, the RGB888 bucket centre that quantises to RGB121 index `k`. HDMI: the colours the track can actually show (`PalMarkUsed`) are clustered — weighted farthest-point start + k-means; road/ground/sky weigh most — into 15 colours set with `MAP`. VGA: each colour takes the nearest RGB121 colour (luminance-weighted distance). Alternating pairs (road1/road2, grass, rumble, floor, wall, ceil, start) are forced onto different indices. Index 0 is black and the see-through colour of layer L and the atlas. Styles (`optStyle%`, `StyleRGB%`): 1 retro mono (green phosphor) and 2 black & white (greys) use square-root-lifted luminance before clustering; `hudhi`/`menuhi` keep their colour. PNG backgrounds load at their nearest RGB121 index, so they only look right on VGA.

### Simulation

- `physics.inc` – player: speed/accel/brake, steering, centrifugal drift on curves, off-road slowdown, slope effect, tunnel-wall scraping, boost pads, collisions with solid objects and cars; camera follows laterally with lag (`camX!` → `pX!`), and the ship banks (the `SHIPS` left/right shapes, `shShipL%`/`shShipR%`). `pX!` is in road half-widths (|pX| > 1 is off-road).
- `ai.inc` – opponents: per-car top speed (`aiMin!`/`aiRng!`, read at `RaceSetup`), corner slowdown from curvature ahead, light rubber-banding (`aiAhead!`/`aiBehind!`), avoidance of slower cars/player ahead, lane changes.
- `race.inc` – state machine (countdown → racing → done), lap counting at the start line, positions from `lap*trackLen + z`; the clock keeps running after the player finishes so later finishers get later times; `EstimateFinish` gives unfinished cars a time.
- `audio.inc` – MOD music + `PLAY MODSAMPLE` effects (engine pitch follows speed). Effects only work while a MOD plays, so with music off it plays `sfxFile$` (same samples, silent song). Fixed sample numbers: 5 engine (looped), 6 crash, 7 boost, 8 beep, 9 go; 1–4 belong to the music.

### Files

| File | Role |
|---|---|
| `globals.inc` | Constants, tuning variables, all engine `DIM`s (included first) |
| `util.inc` | String parsing (CSV fields, trim), easing, seeded PRNG |
| `palette.inc` | Logical colours, 16-colour reduction (`PalBuild`), MAP, styles |
| `shapes.inc` | Shape file loader, `EmitShape` |
| `track.inc` | `.trk` loader (sections → segments, objects, tunnels, backgrounds), `ScanTracks folder$` |
| `bg.inc` | Atlas build + per-frame sky/parallax |
| `render.inc` | Projection, segment runs, polygon renderer, `DetectDrawMode`, `RenderFrame` |
| `fast.inc` | Fast renderer: road texture + AFFINE, sprite atlas + BLIT RESIZE, box tunnels, `DetectFast` |
| `input.inc` | Keyboard + gamepad → normalised controls |
| `physics.inc`, `ai.inc`, `race.inc`, `audio.inc` | Simulation and sound (see above) |
| `core.inc` | Public entry points (included last) |
| `diag.bas`, `bench.bas` | Device diagnostics / firmware benchmark |
| `tools/` | `check.py`, `preview.py`, `engine.py` (Python port) |

## MMBasic conventions

- `OPTION EXPLICIT` + `OPTION DEFAULT NONE`: every variable has a type suffix (`%` integer, `!` float, `$` string) and is declared.
- **Variables inside a SUB or FUNCTION are LOCAL.** Every working variable is declared with `LOCAL` at the top of the routine. The only non-local variables a routine may touch are the shared-state globals in `globals.inc` — never use a global as a scratch variable. `check.py` enforces that FOR counters are LOCAL.
- **No name reuse.** MMBasic names are case-insensitive and ignore the type suffix, so a LOCAL or parameter named like a global or CONST silently hides it (`LOCAL sh%` hid the screen-height `SH%` and every sprite with it; `cz!` hid `cZ!()`). Game globals must not reuse engine names either. `check.py` rejects these, same-name/different-type clashes, and names that are built-ins (`DIR$`, `LOG`, …).
- **Performance vs. structure:** keep subs small *except* in the per-segment/per-vertex loops in `render.inc`, `fast.inc`, `EmitShape` and the crest loop, where work is deliberately inlined — a SUB call per polygon costs more than the polygon. Use integer arithmetic for screen coordinates.
- Arrays are 0-based; `DIM a%(n)` has n+1 elements.

### Prefer firmware built-ins to BASIC loops

Every interpreted statement costs time; the built-ins below do the work in C. Check the manual for one before writing a loop, and measure hot-path changes with `diag.bas` (`Profile` prints ms/frame per phase).

- `INC v[, step]` instead of `v = v + step` (the manual: "much faster"). On an integer variable the step is rounded to an integer first.
- Whole arrays: `MATH SET n, a()` fills, `MATH ADD a(), 0, b()` copies (same element count). Element-wise maths: `MATH SCALE`, `MATH ADD`, `MATH C_ADD/C_SUB/C_MUL/C_DIV` (all arrays the same size and type), `MATH CLAMP a(), lo, hi, b()`. Replace a per-element `IF` with a 0/1 mask built with `MATH CLAMP` and applied with `MATH C_MUL` (see `RoadRows`).
- Part of an array: `MEMORY COPY INTEGER|FLOAT PEEK(VARADDR a()) + i * 8, PEEK(VARADDR b()) + j * 8, n` and `MEMORY SET INTEGER|FLOAT addr, value, n` (8 bytes per element). `ProjectTrack` uses wrapped per-track tables so the run it needs is one contiguous copy.
- `MIN()`/`MAX()` take any number of arguments: use them instead of `IF x > a THEN x = a`.
- `SORT key(), idx%(), flags, start, count` instead of a hand-written sort (stable; `idx%()` gets the original positions; `count` must be at least 1).
- `TRIM$(s$, chars$, "B")`, `FIELD$`, `INSTR` for strings. `TRIM$` trims only the left by default.
- `ProjectTrack` and `RoadRows` are vectorised this way; keep new per-frame code free of per-row and per-segment BASIC loops where a `MATH`/`MEMORY` form exists. Only genuinely sequential logic (the crest test, a running minimum) stays a loop.

### Firmware strictness (errors only the device shows)

These run fine on the PC tools and then stop the program on the device. `check.py` catches the first four.

- **CONST takes its type from its value**, not its suffix: `CONST A! = 200` is an integer constant and stops with "Conflicting variable type". Give float constants a float value (`200.0`); an integer constant must not contain a decimal point or `/`.
- **No name of a built-in**, for SUBs, FUNCTIONs or variables, including built-ins added by firmware updates (`Trim$` broke with "Invalid identifier" when `TRIM$` arrived). Grep the manual for a new name first.
- **No name declared twice**, ignoring case and suffix: `DIM nLog%` next to `CONST NLOG%` is the same name.
- Commands and functions must exist in `check.py`'s lists; add new ones there (`MATH`, `SORT`, `MEMORY` ...) after checking the manual.
- **Fixed-length strings** (`DIM s$ LENGTH n`): anything from data, file names or the game is cut with `LEFT$(x$, n)` or rejected with `DataError` before it is assigned, else "String too long".
- An array passed to an array parameter must have the same type (`cen%()` to `cen%()`); plain variables are converted.
- To confirm interpreter behaviour without the device, read the MMB4L source (`~/Tools/mmb4l/src`, the same interpreter core): e.g. `commands/cmd_const.c`, `commands/cmd_sort.c`, `core/MMBasic.c` (`findvar`, argument passing).
- Firmware behaviour that could not be verified on the PC is marked `' VERIFY:` — check it with `bench.bas`/`diag.bas`.

## Using the manual

The PicoMite manual as plain text is `manual.txt` in the Hyperlane repo (`../manual.txt` from the game's `engine/` folder), about 17,400 lines. Grep it and read only around each match. Command reference near line 14198, functions near 16612; FRAMEBUFFER (WARPH/AFFINE/MERGE) ~8670, MODE ~10390, MAP ~9760, POLYGON ~11441, PLAY MODFILE/MODSAMPLE ~11172, DEVICE(GAMEPAD) ~13157, KEYDOWN ~13434, CMM2 RUN ~8024.
