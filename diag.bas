' ============================================================================
' diag.bas - render diagnostics: runs the real engine for one frame of the
' first track and reports, on the serial console AND the screen, what the
' polygon batch contains and which POLYGON forms actually draw.
'
' Run from the game's folder (where shapes.dat and tracks/ are), with the
' engine in its engine/ sub-folder:
'   CHDIR "racer" : CMM2 RUN "engine/diag.bas"
' Press a key after each test screen. Then copy the list at the end.
' ============================================================================
OPTION EXPLICIT
OPTION DEFAULT NONE

#INCLUDE "globals.inc"
#INCLUDE "util.inc"
#INCLUDE "palette.inc"
#INCLUDE "shapes.inc"
#INCLUDE "track.inc"
#INCLUDE "bg.inc"
#INCLUDE "render.inc"
#INCLUDE "fast.inc"
#INCLUDE "input.inc"
#INCLUDE "physics.inc"
#INCLUDE "ai.inc"
#INCLUDE "race.inc"
#INCLUDE "audio.inc"
#INCLUDE "core.inc"

DIM dLog$(40) LENGTH 80, nNote%

Main
END

SUB Main
  LOCAL i%, t%, z!
  EngineInit "shapes.dat"
  ScanTracks "tracks"
  UseTrack trkFile$(0)
  Note "device " + MM.DEVICE$ + "  fixedPal=" + STR$(fixedPal%)
  Note "drawMode " + STR$(drawMode%) + " (0 batched POLYGON, 1 batched TRIANGLE, 2 one POLYGON each)"
  Note "fastMode " + STR$(fastMode%) + " (1 = AFFINE road + BLIT RESIZE sprites)  sprites " + STR$(nSpr%)
  Note "track " + trackName$ + " nSeg=" + STR$(nSeg%) + " nObj=" + STR$(nObj%) + " dd=" + STR$(dd%)
  ' first tunnel segment, if any
  t% = -1
  FOR i% = 0 TO nSeg% - 1
    IF sFlag%(i%) AND F_TUNNEL% THEN
      t% = i%
      EXIT FOR
    END IF
  NEXT i%
  z! = pZ!
  SpriteTest
  ShowBoth "start line"
  IF t% >= 0 THEN
    pZ! = (t% + 20) * SEG_LEN!
    UpdateCamera 0
    ShowBoth "tunnel"
    pZ! = z!
    UpdateCamera 0
  END IF
  IF fastMode% THEN Profile 30
  FRAMEBUFFER WRITE N
  FRAMEBUFFER CLOSE
  MODE 1
  CLS
  FOR i% = 0 TO nNote% - 1
    PRINT dLog$(i%)
  NEXT i%
  ' stop here: nothing after the diagnostics may run
  END
END SUB

' Where do the sprites go missing? 1) show the atlas itself, 2) blit the
' player sprite by hand at 1:1 and 2x, 3) report what one fast frame did.
SUB SpriteTest
  LOCAL k%, ip%
  FRAMEBUFFER COPY 2, F
  Probe "ATLAS: ships/objects should be in the lower part"
  FOR k% = 0 TO MIN(4, nSpr% - 1)
    Note "spr" + STR$(k%) + " x" + STR$(sprX%(k%)) + " y" + STR$(sprY%(k%)) + " w" + STR$(sprW%(k%)) + " h" + STR$(sprH%(k%)) + " s" + STR$(sprS!(k%), 0, 1) + " up" + STR$(sprUp!(k%), 0, 0)
  NEXT k%
  IF nSpr% = 0 THEN
    Note "no sprites (packing failed): objects use polygons"
    EXIT SUB
  END IF
  FRAMEBUFFER WRITE F
  CLS RGB(0, 0, 128)
  BLIT RESIZE 2, F, sprX%(1), sprY%(1), sprW%(1), sprH%(1), 10, 60, sprW%(1), sprH%(1), 0
  BLIT RESIZE 2, F, sprX%(1), sprY%(1), sprW%(1), sprH%(1), 120, 60, sprW%(1) * 2, sprH%(1) * 2, 0
  clipY% = SH%
  DrawSprite 1, 160, 230, sprS!(1)
  Probe "BLIT by hand: 3 ships (1:1, 2x, DrawSprite at bottom)"
  RenderFast
  ip% = INT((playerZ! + camZ! - INT(camZ! / SEG_LEN!) * SEG_LEN!) / SEG_LEN!)
  Note "fast frame: blits " + STR$(nBlit%) + " clipped " + STR$(nClipped%) + " player seg " + STR$(ip%) + " clip " + STR$(qClip%(ip%)) + " qY " + STR$(qY%(ip%)) + " qS " + STR$(qS!(ip%), 0, 4)
  Probe "one fast frame"
END SUB

' Draw the current view with the polygon renderer and (if available) the
' fast one; show each, and time 10 frames of each.
SUB ShowBoth(where$)
  LOCAL m%, f%, k%, t!
  f% = fastMode%
  FOR m% = 0 TO f%
    fastMode% = m%
    t! = TIMER
    FOR k% = 1 TO 10
      RenderScene
    NEXT k%
    t! = (TIMER - t!) / 10
    Probe where$ + ": " + FIELD$("polygons,fast", m% + 1, ",") + " " + STR$(t!, 0, 1) + " ms/frame"
  NEXT m%
  fastMode% = f%
END SUB

' Time each phase of a fast frame, averaged over n% views spread along the
' track, plus the old per-row road loop (RoadRowsLoop) for comparison and
' the per-frame game logic. Results go to the log.
SUB Profile(n%)
  LOCAL k%, base%, camOff!, pf!, ip%, t!, z!, st%
  LOCAL tPLoop!, tProj!, tBg!, tRows!, tLoop!, tAff!, tDraw!, tCopy!, tLogic!
  z! = pZ!
  FOR k% = 1 TO n%
    pZ! = (k% * nSeg% \ (n% + 1)) * SEG_LEN!
    UpdateCamera 0
    base% = INT(camZ! / SEG_LEN!)
    camOff! = camZ! - base% * SEG_LEN!
    t! = TIMER
    ProjectTrackLoop base%, camOff!
    INC tPLoop!, TIMER - t!
    t! = TIMER
    ProjectTrack base%, camOff!
    PlaceCars camOff!
    INC tProj!, TIMER - t!
    pf! = (playerZ! + camOff!) / SEG_LEN!
    ip% = INT(pf!)
    INC pf!, -ip%
    FRAMEBUFFER WRITE F
    t! = TIMER
    DrawBackground
    INC tBg!, TIMER - t!
    t! = TIMER
    RoadRowsLoop
    INC tLoop!, TIMER - t!
    t! = TIMER
    RoadRows
    INC tRows!, TIMER - t!
    t! = TIMER
    FRAMEBUFFER AFFINE 2, F, aU%(), aV%(), aDU%(), aDV%(), 1, 0, 0, SW%, -1
    INC tAff!, TIMER - t!
    t! = TIMER
    DrawThings ip%, pf!
    INC tDraw!, TIMER - t!
    t! = TIMER
    FRAMEBUFFER COPY F, N, B
    INC tCopy!, TIMER - t!
  NEXT k%
  ' game logic: a racing frame of physics, AI and camera
  st% = raceState%
  raceState% = RS_RACE%
  inAcc% = 1
  t! = TIMER
  FOR k% = 1 TO n%
    RaceUpdate 1 / 60
    UpdateCamera 1 / 60
  NEXT k%
  tLogic! = TIMER - t!
  raceState% = st%
  inAcc% = 0
  pZ! = z!
  UpdateCamera 0
  Note "PROFILE ms/frame over " + STR$(n%) + " views (dd=" + STR$(dd%) + "):"
  Note "  project " + STR$(tProj! / n%, 0, 2) + " (old loop " + STR$(tPLoop! / n%, 0, 2) + ")  background " + STR$(tBg! / n%, 0, 2)
  Note "  road rows " + STR$(tRows! / n%, 0, 2) + " (old loop " + STR$(tLoop! / n%, 0, 2) + ")  affine " + STR$(tAff! / n%, 0, 2)
  Note "  things " + STR$(tDraw! / n%, 0, 2) + "  present " + STR$(tCopy! / n%, 0, 2) + "  logic " + STR$(tLogic! / n%, 0, 2)
  Note "  total " + STR$((tProj! + tBg! + tRows! + tAff! + tDraw! + tCopy! + tLogic!) / n%, 0, 2) + " (without the old loops)"
END SUB

' The projection as it was before the MATH version: one BASIC statement
' group per segment boundary. Kept only to time against ProjectTrack.
SUB ProjectTrackLoop(base%, camOff!)
  LOCAL i%, s%, x!, dx!, dz!, sc!, camXw!, maxy%
  camXw! = camX! * ROAD_W!
  x! = 0
  dx! = -sCurve!(base% MOD nSeg%) * camOff! / SEG_LEN!
  maxy% = SH%
  FOR i% = 0 TO dd%
    s% = (base% + i%) MOD nSeg%
    qSeg%(i%) = s%
    dz! = i% * SEG_LEN! - camOff!
    IF dz! > NEAR_Z! THEN
      sc! = camDepth! * HW% / dz!
      qS!(i%) = sc!
      qX%(i%) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, HW% + sc! * (x! - camXw!)))
      qY%(i%) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, HH% - sc! * (sY!(s%) - camY!)))
      qW%(i%) = MIN(PIX_CLAMP%, sc! * ROAD_W!)
    ELSE
      qS!(i%) = 0
    END IF
    qVis%(i%) = 0
    qCar%(i%) = -1
    ' the crest line in front of segment i-1: rows below it are nearer ground
    IF i% > 0 THEN qClip%(i% - 1) = maxy%
    ' segment i-1 spans boundaries i-1 and i
    IF i% > 0 THEN
      IF qS!(i% - 1) > 0 THEN
        IF sFlag%(qSeg%(i% - 1)) AND F_TUNNEL% THEN
          qVis%(i% - 1) = 1
        ELSEIF qY%(i%) < qY%(i% - 1) AND qY%(i%) < maxy% THEN
          qVis%(i% - 1) = 1
        END IF
        IF qVis%(i% - 1) AND qY%(i%) < maxy% THEN maxy% = qY%(i%)
      END IF
    END IF
    INC x!, dx!
    INC dx!, sCurve!(s%)
  NEXT i%
  MergeRuns
END SUB

' The road rows as they were before RoadRows: one BASIC statement group per
' screen row. Kept only to time against RoadRows.
SUB RoadRowsLoop
  LOCAL i%, s%, f%, alt%, c%, n0%, ya%, yb%, y0%, y1%, r%, v%, du%
  LOCAL xc!, w!, dX!, dW!, h!, tk!
  tk! = 65536 * HW% / (1 + RUMBLE_W!)
  ARRAY SET -262144, aU%()
  ARRAY SET 0, aDU%()
  FOR i% = dd% - 1 TO 0 STEP -1
    IF qRun%(i%) > 0 THEN
      n0% = i% - qRun%(i%) + 1
      s% = qSeg%(i%)
      f% = sFlag%(s%)
      ya% = qY%(n0%)
      yb% = qY%(i% + 1)
      y0% = MAX(0, yb%)
      y1% = MIN(SH%, ya%)
      IF y1% > y0% THEN
        alt% = (s% \ RUMBLE_LEN%) AND 1
        IF f% AND F_TUNNEL% THEN
          IF alt% THEN c% = kFloor1% ELSE c% = kFloor2%
        ELSE
          IF alt% THEN c% = kGrass1% ELSE c% = kGrass2%
        END IF
        BOX 0, y0%, SW%, y1% - y0%, 0, c%, c%
        IF f% AND F_START% THEN
          v% = (TEX_Y% + 2 + (s% AND 1)) * 65536
        ELSE
          v% = (TEX_Y% + 1 - alt%) * 65536
        END IF
        h! = ya% - yb%
        dX! = (qX%(n0%) - qX%(i% + 1)) / h!
        dW! = (qW%(n0%) - qW%(i% + 1)) / h!
        xc! = qX%(i% + 1) + dX! * (y0% - yb%)
        w! = qW%(i% + 1) + dW! * (y0% - yb%)
        FOR r% = y0% TO y1% - 1
          IF w! >= 0.5 THEN
            du% = tk! / w!
            aDU%(r%) = du%
            aU%(r%) = HW% * 65536 - xc! * du%
          ELSE
            aU%(r%) = -262144
            aDU%(r%) = 0
          END IF
          aV%(r%) = v%
          INC xc!, dX!
          INC w!, dW!
        NEXT r%
      END IF
    END IF
  NEXT i%
END SUB

SUB Note(s$)
  PRINT s$
  IF nNote% <= 40 THEN
    dLog$(nNote%) = LEFT$(s$, 80)
    INC nNote%
  END IF
END SUB

' Show F, sample the screen below the horizon, wait for a key.
SUB Probe(t$)
  LOCAL x%, y%, n%, c%
  FRAMEBUFFER COPY F, N
  FRAMEBUFFER WRITE N
  n% = 0
  FOR y% = 130 TO 230 STEP 10
    FOR x% = 10 TO 310 STEP 20
      c% = PIXEL(x%, y%)
      IF c% <> PIXEL(2, 236) THEN INC n%
    NEXT x%
  NEXT y%
  Note "TEST " + t$ + ": " + STR$(n%) + " of 176 sample points differ from the far ground"
  TEXT 160, 4, t$, "CT", 1, 1, RGB(255, 255, 255), RGB(0, 0, 0)
  TEXT 160, 16, "press a key", "CT", 1, 1, RGB(255, 255, 255), RGB(0, 0, 0)
  DO WHILE INKEY$ <> ""
  LOOP
  DO WHILE INKEY$ = ""
  LOOP
  FRAMEBUFFER WRITE F
END SUB
