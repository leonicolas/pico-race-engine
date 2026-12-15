' ============================================================================
' core.inc - engine entry points: tuning defaults, start-up, per-frame step,
' shut-down. A game calls EngineInit once, may then change any tuning
' variable (see EngineDefaults), and drives races with UseTrack, RaceSetup
' and EngineStep.
' See README.md for a complete minimal game.
' ============================================================================

' Default tuning. Every value is a global variable (globals.inc), so a game
' overrides it after EngineInit, e.g.  maxSpd! = 15000
SUB EngineDefaults
  ' camera
  camHt! = 1000              ' camera height above the road (world units)
  camDepth! = 0.84           ' 1/tan(fov/2): 0.84 is a ~100 degree view
  playerZ! = 1300            ' distance from the camera to the player ship
  camFollow! = 3.5           ' how fast the camera catches up with the ship sideways
  ' player ship (world units / second; ROAD_W! = 1 lateral unit)
  maxSpd! = 12000            ' top speed
  accelRate! = 2600          ' acceleration
  brakeRate! = 11000         ' braking
  dragRate! = 1800           ' slowing down with no throttle
  offDrag! = 7000            ' extra slowing off-road
  offMaxSpd! = 3200          ' top speed off-road
  driftRate! = 0.22          ' outward drift in curves (full speed, curve 5: just above full steer)
  steerRate! = 2.0           ' lateral units / second at full steer
  slopeGrav! = 2600          ' speed lost going up a slope (gained going down)
  boostMul! = 1.35           ' top speed x this while boosting
  boostTime! = 1.6           ' seconds a boost pad lasts
  shipHW! = 0.15             ' ship half-width in lateral units (collisions)
  spdKmh! = 0.035            ' world units/s -> displayed km/h
  ' opponents (a medium difficulty)
  aiMin! = 0.97              ' slowest top speed, x maxSpd!
  aiRng! = 0.09              ' + random 0..aiRng!
  aiCurve! = 0.014           ' speed lost per unit of curvature ahead
  aiAhead! = 0.97            ' pace when far ahead of the player
  aiBehind! = 1.12           ' pace when far behind the player
  aiAcc! = 1.0               ' acceleration, x accelRate!
  ' settings
  dd% = 60                   ' draw distance in segments (max MAX_DD%)
  optStyle% = 0
  optMusic% = 1
  musicFile$ = ""
  sfxFile$ = ""
  shShipC% = -1
  shShipL% = -1
  shShipR% = -1
  shRival% = -1
END SUB

' Start the engine: MODE 2, buffers, renderer detection, palette, shapes,
' input. shapes$ is the shape file (e.g. "shapes.dat").
SUB EngineInit(shapes$)
  EngineDefaults
  VideoInit
  PalInit
  LoadShapes shapes$
  PalSaveBase
  PalApply
  InputInit
END SUB

' MODE 2 with the hardware layer L (HUD), back buffer F and atlas 2, then
' pick the drawing paths this firmware supports.
SUB VideoInit
  IF MM.HRES <> 640 AND MM.HRES <> 320 THEN ERROR "set OPTION RESOLUTION 640x480 first"
  MODE 2
  IF MM.HRES <> SW% OR MM.VRES <> SH% THEN ERROR "MODE 2 is not 320x240: set OPTION RESOLUTION 640x480"
  ' the layer first, so it takes the pre-allocated video memory (on the
  ' PC3 a layer cannot live in PSRAM); then F and the background atlas 2
  FRAMEBUFFER LAYER 0
  FRAMEBUFFER CREATE
  FRAMEBUFFER CREATE 2
  DetectDrawMode
  DetectFast
  FRAMEBUFFER WRITE F
  CLS 0
END SUB

' Load a track file, build its backdrop/sprite atlas and put every ship on
' the grid. Call again (or just RaceSetup) to restart on the same track.
SUB UseTrack(f$)
  LoadTrack f$
  BuildAtlas
  RaceSetup
END SUB

' One frame of a race: simulation, camera, render to the screen, engine
' sound. The game reads input before it and draws its HUD after it.
SUB EngineStep(dt!)
  RaceUpdate dt!
  UpdateCamera dt!
  RenderFrame
  AudioUpdate
END SUB

' Back to the console.
SUB EngineClose
  PLAY STOP
  FRAMEBUFFER WRITE N
  FRAMEBUFFER CLOSE
  MAP RESET
  MODE 1
  CLS
END SUB
