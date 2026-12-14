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

DIM dLog$(40) LENGTH 80, nLog%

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
  FRAMEBUFFER WRITE N
  FRAMEBUFFER CLOSE
  MODE 1
  CLS
  FOR i% = 0 TO nLog% - 1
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

SUB Note(s$)
  PRINT s$
  IF nLog% <= 40 THEN
    dLog$(nLog%) = LEFT$(s$, 80)
    INC nLog%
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
