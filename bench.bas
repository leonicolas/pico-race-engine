' ============================================================================
' bench.bas - race engine device benchmark and firmware checks.
' Run with:  RUN "bench.bas"   (from the engine folder; no includes)
'
' Checks (PASS/FAIL):
'   1. MODE 2 is 320x240 and the layer + two framebuffers can be created
'   2. palette: drawing colour cIdx(k) gives index k for all 16 k; INFO
'      lines say whether MAP can make new colours (HDMI) or not (VGA),
'      and which of the two the game will assume (it must match)
'   3. FRAMEBUFFER WARPH accepts an empty 'edge' argument and wraps
' Timings (ms, averaged):
'   projection loop (60 segments), polygon batch (400 quads, one POLYGON),
'   WARPH (one 60-row band), FRAMEBUFFER COPY F->N with and without B.
' Results go to the serial console and the screen. Re-run after firmware
' updates and when tuning render.inc / dd%.
' ============================================================================
OPTION EXPLICIT
OPTION DEFAULT NONE

' shared state only; every SUB keeps its working variables LOCAL
DIM cIdx%(15)
DIM res$(20) LENGTH 120, nRes%
DIM qX%(100), qY%(100), qW%(100), qS!(100), sY!(100), sCurve!(100)
DIM pn%(400), pc%(400), vx%(1600), vy%(1600)
DIM bgX%(0), bgR%(0)

Main
END

SUB Main
  TestVideo
  TestPalette
  TestWarph
  TimeProjection
  TimePolygons
  TimeWarph
  TimeCopy
  ShowSummary
END SUB

SUB Report(s$)
  PRINT s$
  res$(nRes%) = LEFT$(s$, 120)
  INC nRes%
END SUB

' Average ms per call since t!, as text.
FUNCTION Ms$(t!, n%)
  Ms$ = STR$((TIMER - t!) / n%, 0, 2) + " ms"
END FUNCTION

' ---- 1. video setup ----
SUB TestVideo
  PRINT "Device: "; MM.DEVICE$
  MODE 2
  IF MM.HRES = 320 AND MM.VRES = 240 THEN
    Report "PASS mode 2 is 320x240"
  ELSE
    Report "FAIL mode 2 is " + STR$(MM.HRES) + "x" + STR$(MM.VRES) + " (need OPTION RESOLUTION 640x480)"
  END IF
  FRAMEBUFFER LAYER 0
  FRAMEBUFFER CREATE
  FRAMEBUFFER CREATE 2
  Report "PASS layer L, framebuffers F and 2 created"
  MEMORY
END SUB

' ---- 2. palette: does colour cIdx(k) draw index k? can MAP make new colours? ----
SUB TestPalette
  LOCAL k%, bad%, got%, idx%
  FOR k% = 0 TO 15
    cIdx%(k%) = ((((k% >> 3) AND 1) * 128 + 64) << 16) OR ((((k% >> 1) AND 3) * 64 + 32) << 8) OR ((k% AND 1) * 128 + 64)
  NEXT k%
  MAP RESET
  PAUSE 100
  FRAMEBUFFER WRITE N
  CLS 0
  FOR k% = 0 TO 15
    BOX k% * 20, 0, 20, 20, 0, cIdx%(k%), cIdx%(k%)
  NEXT k%
  bad% = 0
  FOR k% = 0 TO 15
    got% = PIXEL(k% * 20 + 10, 10)
    idx% = (((got% >> 16) AND 255) >= 128) * 8 + (((got% >> 8) AND 255) \ 64) * 2 + ((got% AND 255) >= 128)
    IF idx% <> k% THEN
      PRINT "  index"; k%; " reads back as "; HEX$(got%, 6)
      INC bad%
    END IF
  NEXT k%
  IF bad% = 0 THEN
    Report "PASS palette: cIdx(k) draws index k for all 16"
  ELSE
    Report "FAIL palette: " + STR$(bad%) + " of 16 wrong (see palette.inc cIdx)"
  END IF
  ' diagnostics: what index 5 shows before MAP, after mapping it to a colour
  ' the RGB121 hardware has (pure red), and to one it does not have
  PRINT "  index 5 before MAP: "; HEX$(PIXEL(110, 10), 6); "   index 8 (red): "; HEX$(PIXEL(170, 10), 6)
  MAP(5) = RGB(255, 0, 0)
  MAP SET
  PAUSE 100
  PRINT "  after MAP(5)=RGB(255,0,0):   "; HEX$(PIXEL(110, 10), 6)
  MAP(5) = RGB(200, 40, 160)
  MAP SET
  PAUSE 100
  got% = PIXEL(110, 10)
  PRINT "  after MAP(5)=RGB(200,40,160): "; HEX$(got%, 6)
  IF ABS(((got% >> 16) AND 255) - 200) < 16 AND ABS(((got% >> 8) AND 255) - 40) < 16 THEN
    Report "INFO custom MAP colours work (HDMI-style palette)"
  ELSE
    Report "INFO MAP cannot make new colours: fixed palette (VGA-style); read " + HEX$(got%, 6)
  END IF
  IF INSTR(UCASE$(MM.DEVICE$), "VGA") > 0 THEN
    Report "INFO the engine will assume a FIXED palette (device name has VGA)"
  ELSE
    Report "INFO the engine will assume a CUSTOM palette (device name has no VGA)"
  END IF
  PAUSE 1500
  MAP RESET
  PAUSE 100
END SUB

' ---- 3. WARPH with an empty edge argument ----
SUB TestWarph
  LOCAL got%
  FRAMEBUFFER WRITE 2
  CLS 0
  BOX 0, 0, 10, 10, 0, RGB(255, 255, 255), RGB(255, 255, 255)
  FRAMEBUFFER WRITE F
  CLS RGB(255, 0, 0)
  bgX%(0) = 315
  bgR%(0) = 0
  FRAMEBUFFER WARPH 2, F, bgX%(), 10, 100, 0, , 0, bgR%()
  ' the white square shifted right by 315 wraps: columns 315-319 and 0-4
  FRAMEBUFFER COPY F, N
  FRAMEBUFFER WRITE N
  got% = PIXEL(2, 105)
  IF (got% AND &HF0F0F0) = &HF0F0F0 AND (PIXEL(100, 50) AND &HF00000) = &HF00000 THEN
    Report "PASS WARPH: empty edge wraps, transparent 0 keeps background"
  ELSE
    Report "FAIL WARPH: pixel " + HEX$(got%) + " (check edge/transparent arguments in bg.inc)"
  END IF
END SUB

' ---- timings ----
SUB TimeProjection
  LOCAL i%, n%, t!
  FOR i% = 0 TO 100
    sY!(i%) = SIN(i% / 10) * 400
    sCurve!(i%) = SIN(i% / 17) * 4
  NEXT i%
  t! = TIMER
  FOR n% = 1 TO 50
    ProjectLoop
  NEXT n%
  Report "projection loop (60 segs): " + Ms$(t!, 50)
END SUB

SUB TimePolygons
  LOCAL i%, n%, x%, y%, t!
  FOR i% = 0 TO 399
    pn%(i%) = 4
    pc%(i%) = RGB(RND * 255, RND * 255, RND * 255)
    x% = RND * 300
    y% = RND * 220
    vx%(i% * 4) = x%
    vy%(i% * 4) = y%
    vx%(i% * 4 + 1) = x% + 20
    vy%(i% * 4 + 1) = y%
    vx%(i% * 4 + 2) = x% + 30
    vy%(i% * 4 + 2) = y% + 20
    vx%(i% * 4 + 3) = x% - 10
    vy%(i% * 4 + 3) = y% + 20
  NEXT i%
  pn%(400) = 0
  FRAMEBUFFER WRITE F
  t! = TIMER
  FOR n% = 1 TO 20
    POLYGON pn%(), vx%(), vy%(), pc%(), pc%()
  NEXT n%
  Report "POLYGON batch (400 quads): " + Ms$(t!, 20)
  t! = TIMER
  FOR n% = 1 TO 20
    FOR i% = 0 TO 399
      vx%(i% * 4) = vx%(i% * 4) + 1
      vy%(i% * 4) = vy%(i% * 4)
      vx%(i% * 4 + 1) = vx%(i% * 4 + 1)
      vy%(i% * 4 + 1) = vy%(i% * 4 + 1)
    NEXT i%
  NEXT n%
  Report "batch fill (400 quads, 4 writes each): " + Ms$(t!, 20)
END SUB

SUB TimeWarph
  LOCAL n%, t!
  FRAMEBUFFER WRITE 2
  CLS 0
  FRAMEBUFFER WRITE F
  bgR%(0) = 0
  t! = TIMER
  FOR n% = 1 TO 50
    bgX%(0) = n%
    FRAMEBUFFER WARPH 2, F, bgX%(), 60, 60, 0, , 0, bgR%()
  NEXT n%
  Report "WARPH (60-row band): " + Ms$(t!, 50)
END SUB

SUB TimeCopy
  LOCAL n%, t!
  t! = TIMER
  FOR n% = 1 TO 20
    FRAMEBUFFER COPY F, N
  NEXT n%
  Report "COPY F->N: " + Ms$(t!, 20)
  t! = TIMER
  FOR n% = 1 TO 20
    FRAMEBUFFER COPY F, N, B
  NEXT n%
  Report "COPY F->N,B (waits for blanking): " + Ms$(t!, 20)
END SUB

' ---- summary on screen ----
SUB ShowSummary
  LOCAL i%
  FRAMEBUFFER CLOSE
  MODE 1
  CLS
  FOR i% = 0 TO nRes% - 1
    PRINT res$(i%)
  NEXT i%
  PRINT "Estimated frame (60 segs ~ 6 polys each): projection + fill + POLYGON + COPY"
END SUB

' Same shape of work as ProjectTrack in render.inc.
SUB ProjectLoop
  LOCAL i%, s%, x!, dx!, cz!, sc!
  x! = 0
  dx! = 0
  FOR i% = 0 TO 60
    s% = i% MOD 100
    cz! = i% * 200 - 50
    IF cz! > 60 THEN
      sc! = 0.84 * 160 / cz!
      qS!(i%) = sc!
      qX%(i%) = MAX(-4000, MIN(4000, 160 + sc! * (x! - 0)))
      qY%(i%) = MAX(-4000, MIN(4000, 120 - sc! * (sY!(s%) - 1000)))
      qW%(i%) = MIN(4000, sc! * 2000)
    END IF
    x! = x! + dx!
    dx! = dx! + sCurve!(s%)
  NEXT i%
END SUB
