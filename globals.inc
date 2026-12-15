' ============================================================================
' globals.inc - engine constants, tuning variables and global state.
' Included first by the game's main program, before every other engine
' file. A game keeps its own globals in its own .inc (included after the
' engine files) and must not reuse any name declared here.
' ============================================================================

' ---- screen (MODE 2 at OPTION RESOLUTION 640x480 = 320x240x16) ----
CONST SW% = 320, SH% = 240
CONST HW% = 160, HH% = 120

' ---- world geometry ----
CONST SEG_LEN! = 200.0            ' length of one track segment (world units)
CONST ROAD_W! = 2000.0            ' road half-width (world units) = 1.0 lateral unit
CONST NEAR_Z! = 60.0              ' near plane: points closer than this are culled
CONST RUMBLE_LEN% = 3           ' segments per colour band
CONST MERGE2% = 10              ' from this segment on, road slices span up to 2 segments
CONST MERGE3% = 20              ' ... and from here on up to RUMBLE_LEN% segments
CONST RUMBLE_W! = 0.12          ' rumble strip width (fraction of half-width)
CONST LANE_W! = 0.02            ' lane mark half-width (fraction of half-width)
CONST TUN_H! = 2600.0             ' tunnel ceiling height (world units)
CONST TUN_W! = 1.3              ' tunnel wall position (lateral units)
CONST PORTAL_H! = 4600.0          ' height of the tunnel portal face
CONST PORTAL_W! = 24.0            ' half-width of the portal cliff face (lateral units)
CONST PIX_CLAMP% = 4000         ' screen coordinates are clamped to +-this
CONST LOD_SC! = 14.0              ' below this many px per unit only a shape's first poly is drawn
CONST BG_SCROLL! = 0.9          ' parallax pixels per (curve * segment travelled)

' ---- tuning: variables, so a game can change them after EngineInit ----
' (defaults and meanings in EngineDefaults, core.inc)
DIM camHt!, camDepth!, playerZ!, camFollow!
DIM maxSpd!, accelRate!, brakeRate!, dragRate!, offDrag!, offMaxSpd!
DIM driftRate!, steerRate!, slopeGrav!, boostMul!, boostTime!, shipHW!, spdKmh!

' ---- capacities ----
CONST MAX_SEG% = 2000
CONST MAX_OBJ% = 900
CONST MAX_SHAPE% = 48
CONST MAX_SPOLY% = 400
CONST MAX_SVERT% = 1800
CONST MAX_POLY% = 2000
CONST MAX_VERT% = 8000
CONST MAX_TRI% = 4000            ' triangles when the batch is drawn as TRIANGLEs
CONST MAX_DD% = 100
CONST MAX_CAR% = 7
CONST MAX_BG% = 4
CONST MAX_DECO% = 4
CONST MAX_TRK% = 16
CONST NLOG% = 159                ' logical (named) colours: 0..NLOG%
CONST NPHYS% = 16               ' physical colours in MODE 2
CONST NSKY% = 6                 ' sky gradient bands

' ---- segment flags / shape kinds ----
CONST F_TUNNEL% = 1, F_PORTAL% = 2, F_START% = 4
CONST K_DECO% = 0, K_SOLID% = 1, K_BOOST% = 2

' ---- race states ----
CONST RS_COUNT% = 0, RS_RACE% = 1, RS_DONE% = 2

' ---- track (segments) ----
DIM sCurve!(MAX_SEG%)           ' curvature of each segment
DIM sY!(MAX_SEG% + 1)           ' world height at the start of each segment; sY(nSeg) = sY(0)
DIM sFlag%(MAX_SEG%)            ' F_* flags
DIM sObj%(MAX_SEG%)             ' first object index + count * 65536
DIM nSeg%, trackLen!
DIM trackName$ LENGTH 40
DIM trackLaps%, trackCars%, trackLanes%

' ---- trackside objects (sorted by segment by construction) ----
DIM oShape%(MAX_OBJ%), oX!(MAX_OBJ%), nObj%

' ---- vector shapes ----
DIM shName$(MAX_SHAPE%) LENGTH 16
DIM shP0%(MAX_SHAPE%), shPN%(MAX_SHAPE%), shKind%(MAX_SHAPE%)
DIM shW!(MAX_SHAPE%), shExt!(MAX_SHAPE%), nShape%
DIM spN%(MAX_SPOLY%), spC%(MAX_SPOLY%), spV0%(MAX_SPOLY%), nSPoly%
DIM svX!(MAX_SVERT%), svY!(MAX_SVERT%), nSVert%
DIM shShipC%, shShipL%, shShipR%, shRival%   ' ship shapes (SetShips; -1 until set)

' ---- palette ----
DIM palName$(NLOG%) LENGTH 12   ' logical colours (names from the data files)
DIM palRGB%(NLOG%), palFrom%(NLOG%), palUse%(NLOG%), nPal%, palOrigin%
DIM palBaseRGB%(NLOG%), nPalBase%
DIM logDraw%(NLOG%)             ' value to draw each logical colour with
DIM cIdx%(NPHYS% - 1)           ' RGB888 value that draws physical index k
DIM physRGB%(NPHYS% - 1)        ' what each physical index shows
DIM fixedPal%                   ' 1 = VGA: fixed palette, no custom MAP
' engine colours, resolved to drawable values after a track loads
DIM kGrass1%, kGrass2%, kRumble1%, kRumble2%, kRoad1%, kRoad2%, kLane%
DIM kStart1%, kStart2%, kFloor1%, kFloor2%, kWall1%, kWall2%, kCeil1%, kCeil2%
DIM kPortal%, kFar%, kPlayer%, kHud%, kHudHi%, kHudDim%, kMenuBg%, kMenuHi%
DIM carSlot%(MAX_CAR%)

' ---- polygon batch (drawn by FlushBatch) ----
DIM pn%(MAX_POLY%), pc%(MAX_POLY%), np%
DIM vx%(MAX_VERT%), vy%(MAX_VERT%), nv%
DIM drawMode%                   ' 0 batched POLYGON, 1 batched TRIANGLE, 2 one POLYGON each
DIM tx1%(MAX_TRI%), ty1%(MAX_TRI%), tx2%(MAX_TRI%), ty2%(MAX_TRI%)
DIM tx3%(MAX_TRI%), ty3%(MAX_TRI%), tc%(MAX_TRI%)
DIM p1x%(7), p1y%(7)            ' one polygon, for drawMode% 2

' ---- projected segment boundary points ----
DIM qX%(MAX_DD% + 1), qY%(MAX_DD% + 1), qW%(MAX_DD% + 1)
DIM qS!(MAX_DD% + 1), qSeg%(MAX_DD% + 1), qVis%(MAX_DD% + 1)
DIM qRun%(MAX_DD% + 1)
DIM qFlag%(MAX_DD% + 1)         ' sFlag% of each boundary's segment
DIM qT1!(MAX_DD% + 1), qT2!(MAX_DD% + 1), qIota!(MAX_DD% + 1)    ' ProjectTrack scratch; qIota! = 0,1,2..
' ProjectTrack tables (BuildProjTables, after a track loads), indexed by
' boundary e = 0 .. nSeg + MAX_DD% + 1 wrapping past the lap line, so the
' boundaries ahead of any segment are one contiguous run for MEMORY COPY:
' segment number, flags, height, and the curvature sums
' xC1!(e) = sum of sCurve over k < e,  xC2!(e) = sum of xC1! over j < e.
CONST NQ% = MAX_DD% + 2          ' elements in each q array
DIM xSeg%(MAX_SEG% + MAX_DD% + 1), xFlag%(MAX_SEG% + MAX_DD% + 1)
DIM xY!(MAX_SEG% + MAX_DD% + 1), xC1!(MAX_SEG% + MAX_DD% + 1), xC2!(MAX_SEG% + MAX_DD% + 1)
DIM qClip%(MAX_DD% + 1)         ' screen row of the nearest crest in front of each segment

' ---- fast renderer (fast.inc): road by AFFINE, objects as atlas sprites ----
CONST TEX_ROWS% = 4             ' road texture rows at the bottom of atlas 2
CONST TEX_Y% = SH% - TEX_ROWS%  ' first texture row
CONST MAX_SPR% = 40
CONST SPR_UP! = 3.0               ' a sprite drawn larger than this x its size uses polygons
CONST SPR_CAR! = 80.0             ' opponent sprites: pixels per lateral unit
DIM fastMode%                   ' 1 when AFFINE and BLIT RESIZE work (DetectFast)
DIM nBlit%, nClipped%           ' per-frame statistics: sprites drawn, sprites hidden by a crest
DIM immMode%                    ' 1: Quad/EmitShape draw at once instead of batching
DIM clipY%                      ' immediate shapes are cut off below this row
DIM aU%(SH% - 1), aV%(SH% - 1), aDU%(SH% - 1), aDV%(SH% - 1)
' RoadRows: road width and centre of every screen row, turned into the
' AFFINE arrays with whole-array MATH. rRamp! = 0,1,2..; rTk! = the texture
' scale (constant). Slices at least ROW_VEC% rows tall are filled with MATH +
' MEMORY instead of a BASIC loop.
CONST ROW_VEC% = 4
DIM rW!(SH% - 1), rX!(SH% - 1), rMask!(SH% - 1), rTmp!(SH% - 1), rTmp2!(SH% - 1)
DIM rRamp!(SH% - 1), rTk!(SH% - 1)
DIM sprX%(MAX_SPR%), sprY%(MAX_SPR%), sprW%(MAX_SPR%), sprH%(MAX_SPR%)
DIM sprUp!(MAX_SPR%)             ' largest magnification before polygons are used
DIM sprOx%(MAX_SPR%), sprOy%(MAX_SPR%), sprS!(MAX_SPR%), sprShp%(MAX_SPR%), sprBody%(MAX_SPR%), nSpr%
DIM shSpr%(MAX_SHAPE%), carSpr%(MAX_CAR%), plSpr%(2)          ' >0 at the far end of a run of segments drawn as one slice
DIM dd%                         ' current draw distance (segments)

' ---- background ----
DIM nBg%, bgKind%(MAX_BG%), bgDst%(MAX_BG%), bgH%(MAX_BG%), bgSrc%(MAX_BG%)
DIM bgPar!(MAX_BG%), bgSeed%(MAX_BG%), bgColA%(MAX_BG%), bgColB%(MAX_BG%)
DIM bgFile$(MAX_BG%) LENGTH 64
DIM bgX%(0), bgR%(0)            ' single-band arrays for FRAMEBUFFER WARPH
DIM skyX%(NSKY% - 1), skyY%(NSKY% - 1), skyH%(NSKY% - 1), skyC%(NSKY% - 1)
DIM skyOff!                     ' accumulated parallax scroll (pixels)

' ---- player / camera ----
DIM pZ!, pX!, pSpd!, pLap%, pSeg%, pBoost!, pHit!, pCrossed%, pBank%
DIM camZ!, camX!, camY!

' ---- opponents ----
DIM nCar%
DIM cZ!(MAX_CAR%), cX!(MAX_CAR%), cSpd!(MAX_CAR%), cMax!(MAX_CAR%)
DIM cLap%(MAX_CAR%), cLane!(MAX_CAR%), cFin!(MAX_CAR%)
DIM carN%(MAX_CAR%), carF!(MAX_CAR%), carOrd%(MAX_CAR%), carNx%(MAX_CAR%)
DIM qCar%(MAX_DD% + 1)          ' first car on each visible segment (-1 none), chained by carNx%()

' ---- race ----
DIM raceState%, raceT!, lapT!, bestLap!, countT!, doneT!, pFin!, pPlace%
DIM msg$ LENGTH 24
DIM msgT!
DIM lastBeep%, pWall!, pLapTime!(9)

' ---- input (levels and this-frame presses) ----
DIM inSteer!, inAcc%, inBrk%
DIM inUp%, inDown%, inLeft%, inRight%, inOK%, inBack%, inPause%
DIM inUpP%, inDownP%, inLeftP%, inRightP%, inOKP%, inBackP%, inPauseP%
DIM padCh%, padCheckT!

' ---- settings a game exposes in its options ----
DIM optStyle%                   ' 0 colour, 1 retro mono, 2 black & white (PalApply after a change)
DIM optMusic%                   ' 1 music, 0 sound effects only (AudioStart)
' opponent tuning (defaults in EngineDefaults):
' top speed = maxSpd! * (aiMin! + aiRng! * random), speed lost per unit of
' curvature ahead, pace when well ahead of / behind the player, accel x accelRate!
DIM aiMin!, aiRng!, aiCurve!, aiAhead!, aiBehind!, aiAcc!

' ---- track list ----
DIM trkFile$(MAX_TRK%) LENGTH 64
DIM trkName$(MAX_TRK%) LENGTH 40
DIM nTrk%

' ---- track loader state (track.inc) ----
DIM dcShape%(MAX_DECO%), dcX!(MAX_DECO%), dcEvery%(MAX_DECO%), dcOn%(MAX_DECO%), dcStart%(MAX_DECO%)
DIM ldTun%, ldPortal%

' ---- audio ----
DIM audOn%, audEngine%
DIM musicFile$ LENGTH 64, sfxFile$ LENGTH 64   ' MOD files (EngineDefaults; "" = none)

' ---- parser state (util.inc) ----
DIM curLine$, curN%, curFile$ LENGTH 64, curLineNo%
DIM rngState%
