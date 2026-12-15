' ============================================================================
' palette.inc - named colours reduced to the 16-colour MODE 2 palette.
'
' Data files name colours freely (grass1, road1, bldg1, ...), each with its
' own RGB: these are LOGICAL colours (palName$/palRGB%, up to NLOG%+1).
' MODE 2 shows 16 PHYSICAL colours (RGB121 indices 0-15). PalBuild maps
' every logical colour to a physical one, after each track load and style
' change, and fills logDraw%(): the value to draw that logical colour with.
'
'  - HDMI (custom palette): the colours the track actually uses are
'    clustered (weighted k-means) into 15 colours, set with MAP; index 0
'    stays black (it is the see-through colour of the layer and the atlas).
'  - VGA (fixed resistor palette, MAP cannot make new colours): each
'    logical colour takes the nearest of the 16 fixed RGB121 colours.
'
' Colours that alternate segment by segment (road1/road2, ...) are kept on
' different physical colours, or the road would lose its sense of speed.
' Styles (optStyle%): 0 colour; 1 retro mono = green phosphor (shades of
' green on HDMI, the fixed palette's greens on VGA); 2 black & white =
' greys on HDMI (VGA has only black and white among its greys).
' ============================================================================

SUB PalInit
  LOCAL k%
  FOR k% = 0 TO NPHYS% - 1
    ' bucket centres: draws index k whether the firmware truncates or rounds
    cIdx%(k%) = ((((k% >> 3) AND 1) * 128 + 64) << 16) OR ((((k% >> 1) AND 3) * 64 + 32) << 8) OR ((k% AND 1) * 128 + 64)
  NEXT k%
  ' VERIFY: VGA builds have a fixed palette (MAP picks among the 16 only)
  fixedPal% = INSTR(UCASE$(MM.DEVICE$), "VGA") > 0
  nPal% = 0
  palOrigin% = 0
  PalSet "black", 0, 0, 0
  PalDefaults
END SUB

' Engine colour names with defaults; shapes.dat and track files override them.
SUB PalDefaults
  PalSet "grass1", 20, 60, 30
  PalSet "grass2", 16, 50, 24
  PalSet "rumble1", 220, 220, 220
  PalSet "rumble2", 200, 30, 30
  PalSet "road1", 90, 90, 100
  PalSet "road2", 84, 84, 94
  PalSet "lane", 230, 230, 230
  PalSet "start1", 240, 240, 240
  PalSet "start2", 20, 20, 20
  PalSet "floor1", 60, 60, 70
  PalSet "floor2", 42, 42, 50
  PalSet "wall1", 70, 70, 90
  PalSet "wall2", 46, 46, 64
  PalSet "ceil1", 40, 40, 50
  PalSet "ceil2", 24, 24, 32
  PalSet "portal", 120, 120, 130
  PalSet "far", 18, 54, 28
  PalSet "skytop", 20, 40, 120
  PalSet "skybot", 120, 160, 220
  PalSet "hud", 235, 235, 235
  PalSet "hudhi", 250, 220, 40
  PalSet "huddim", 120, 120, 140
  PalSet "menubg", 12, 12, 30
  PalSet "menuhi", 250, 220, 40
  PalSet "player", 230, 230, 240
  PalSet "car1", 200, 40, 40
  PalSet "car2", 40, 120, 220
  PalSet "car3", 60, 190, 70
  PalSet "car4", 230, 140, 30
  PalSet "car5", 170, 60, 200
  PalSet "car6", 40, 200, 200
  PalSet "car7", 230, 230, 230
END SUB

' Logical colour of a name, or -1.
FUNCTION PalFind%(n$)
  LOCAL k%, l$
  l$ = LCASE$(n$)
  FOR k% = 0 TO nPal% - 1
    IF palName$(k%) = l$ THEN
      PalFind% = k%
      EXIT FUNCTION
    END IF
  NEXT k%
  PalFind% = -1
END FUNCTION

' Logical colour of a name; stops with a data error if it was never defined.
FUNCTION PalSlot%(n$)
  LOCAL k%
  k% = PalFind%(n$)
  IF k% < 0 THEN DataError "unknown colour '" + n$ + "' (define it with COLOR first)"
  PalSlot% = k%
END FUNCTION

' Define or redefine a named colour.
SUB PalSet(n$, r%, g%, b%)
  LOCAL k%
  k% = PalFind%(n$)
  IF k% < 0 THEN
    IF LEN(n$) > 12 THEN DataError "colour name '" + n$ + "' is longer than 12 characters"
    IF nPal% > NLOG% THEN DataError "too many colour names (max " + STR$(NLOG% + 1) + ")"
    k% = nPal%
    INC nPal%
    palName$(k%) = LCASE$(n$)
    palFrom%(k%) = palOrigin%
  END IF
  palRGB%(k%) = (MAX(0, MIN(255, r%)) << 16) OR (MAX(0, MIN(255, g%)) << 8) OR MAX(0, MIN(255, b%))
END SUB

' Snapshot the colours after shapes.dat so every track starts from them.
SUB PalSaveBase
  LOCAL k%
  FOR k% = 0 TO nPal% - 1
    palBaseRGB%(k%) = palRGB%(k%)
  NEXT k%
  nPalBase% = nPal%
END SUB

SUB PalRestoreBase
  LOCAL k%
  FOR k% = 0 TO nPalBase% - 1
    palRGB%(k%) = palBaseRGB%(k%)
  NEXT k%
  nPal% = nPalBase%
END SUB

' Drawable value of a named colour (valid after PalBuild).
FUNCTION Col%(n$)
  Col% = logDraw%(PalSlot%(n$))
END FUNCTION

' Squared perceptual distance between two RGB888 colours. With the fixed
' VGA palette (no greys) brightness counts most, so greys go to black or
' white rather than to a green of the same brightness.
FUNCTION ColDist%(a%, b%)
  LOCAL dr%, dg%, db%, dy%
  dr% = ((a% >> 16) AND 255) - ((b% >> 16) AND 255)
  dg% = ((a% >> 8) AND 255) - ((b% >> 8) AND 255)
  db% = (a% AND 255) - (b% AND 255)
  IF fixedPal% THEN
    dy% = (dr% * 30 + dg% * 59 + db% * 11) \ 100
    ColDist% = 3 * dy% * dy% + 4 * ((dr% - dy%) * (dr% - dy%) + (db% - dy%) * (db% - dy%))
  ELSE
    ColDist% = 2 * dr% * dr% + 4 * dg% * dg% + 3 * db% * db%
  END IF
END FUNCTION

' Colour shown for logical colour l in the current style.
FUNCTION StyleRGB%(l%)
  LOCAL r%, g%, b%, y%
  r% = (palRGB%(l%) >> 16) AND 255
  g% = (palRGB%(l%) >> 8) AND 255
  b% = palRGB%(l%) AND 255
  IF optStyle% > 0 AND palName$(l%) <> "hudhi" AND palName$(l%) <> "menuhi" THEN
    ' luminance, lifted (square root) so dark themes keep their detail
    y% = SQR((r% * 30 + g% * 59 + b% * 11) / 25500) * 255
    IF optStyle% = 2 THEN
      StyleRGB% = (y% << 16) OR (y% << 8) OR y%
    ELSEIF fixedPal% THEN
      StyleRGB% = y% << 8
    ELSE
      StyleRGB% = ((y% * 3 \ 10) << 16) OR (y% << 8) OR (y% * 4 \ 10)
    END IF
  ELSE
    StyleRGB% = palRGB%(l%)
  END IF
END FUNCTION

' How much a logical colour matters when choosing the 15 colours: large
' areas (road, ground, sky) most, then text and rumble strips, then the
' rest; 0 if the loaded track cannot show it.
FUNCTION PalWeight%(l%)
  LOCAL n$
  n$ = palName$(l%)
  IF palUse%(l%) = 0 THEN
    PalWeight% = 0
  ELSEIF INSTR(" gra roa flo wal cei sky far ", " " + LEFT$(n$, 3) + " ") > 0 THEN
    PalWeight% = 8
  ELSEIF LEFT$(n$, 3) = "hud" OR LEFT$(n$, 4) = "menu" OR LEFT$(n$, 3) = "rum" OR n$ = "player" THEN
    PalWeight% = 4
  ELSE
    PalWeight% = 1
  END IF
END FUNCTION

' Map every logical colour to a physical one (see the top of this file).
SUB PalBuild
  LOCAL l%, k%, it%, d%, bd%, bk%, n%, c%, t%
  LOCAL lcol%(NLOG%), w%(NLOG%), asg%(NLOG%), cen%(NPHYS% - 1)
  LOCAL sr!(NPHYS% - 1), sg!(NPHYS% - 1), sb!(NPHYS% - 1), swt!(NPHYS% - 1)
  PalMarkUsed
  FOR l% = 0 TO nPal% - 1
    lcol%(l%) = StyleRGB%(l%)
    w%(l%) = PalWeight%(l%)
  NEXT l%
  cen%(0) = 0
  IF fixedPal% THEN
    ' VERIFY: the real VGA levels; only used to choose the nearest colour
    FOR k% = 1 TO NPHYS% - 1
      cen%(k%) = ((((k% >> 3) AND 1) * 255) << 16) OR ((((k% >> 1) AND 3) * 85) << 8) OR ((k% AND 1) * 255)
    NEXT k%
  ELSE
    ' farthest-point start: the heaviest colour first, then each time the
    ' colour worst served (weight x distance) by the centres so far
    n% = 0
    FOR k% = 1 TO NPHYS% - 1
      bd% = 0
      bk% = -1
      FOR l% = 1 TO nPal% - 1
        IF w%(l%) > 0 THEN
          d% = 1
          IF n% > 0 THEN
            d% = 2000000
            FOR c% = 1 TO n%
              d% = MIN(d%, ColDist%(lcol%(l%), cen%(c%)))
            NEXT c%
          END IF
          d% = d% * w%(l%)
          IF d% > bd% THEN
            bd% = d%
            bk% = l%
          END IF
        END IF
      NEXT l%
      IF bk% < 0 THEN EXIT FOR
      INC n%
      cen%(n%) = lcol%(bk%)
    NEXT k%
    FOR k% = n% + 1 TO NPHYS% - 1
      cen%(k%) = cen%(MAX(1, n%))
    NEXT k%
    ' k-means refinement
    FOR it% = 1 TO 5
      FOR k% = 0 TO NPHYS% - 1
        sr!(k%) = 0
        sg!(k%) = 0
        sb!(k%) = 0
        swt!(k%) = 0
      NEXT k%
      FOR l% = 1 TO nPal% - 1
        IF w%(l%) > 0 THEN
          k% = NearestPhys%(lcol%(l%), cen%(), -1)
          sr!(k%) = sr!(k%) + ((lcol%(l%) >> 16) AND 255) * w%(l%)
          sg!(k%) = sg!(k%) + ((lcol%(l%) >> 8) AND 255) * w%(l%)
          sb!(k%) = sb!(k%) + (lcol%(l%) AND 255) * w%(l%)
          swt!(k%) = swt!(k%) + w%(l%)
        END IF
      NEXT l%
      FOR k% = 1 TO NPHYS% - 1
        IF swt!(k%) > 0 THEN cen%(k%) = (INT(sr!(k%) / swt!(k%)) << 16) OR (INT(sg!(k%) / swt!(k%)) << 8) OR INT(sb!(k%) / swt!(k%))
      NEXT k%
    NEXT it%
  END IF
  FOR l% = 0 TO nPal% - 1
    asg%(l%) = NearestPhys%(lcol%(l%), cen%(), -1)
  NEXT l%
  ' keep alternating pairs apart
  FOR t% = 1 TO 7
    l% = PalFind%(FIELD$("road1,grass1,rumble1,floor1,wall1,ceil1,start1", t%, ","))
    k% = PalFind%(FIELD$("road2,grass2,rumble2,floor2,wall2,ceil2,start2", t%, ","))
    IF asg%(l%) = asg%(k%) THEN asg%(k%) = NearestPhys%(lcol%(k%), cen%(), asg%(l%))
  NEXT t%
  FOR l% = 0 TO nPal% - 1
    logDraw%(l%) = cIdx%(asg%(l%))
  NEXT l%
  FOR k% = 0 TO NPHYS% - 1
    physRGB%(k%) = cen%(k%)
  NEXT k%
  IF fixedPal% = 0 THEN
    MAP RESET
    FOR k% = 0 TO NPHYS% - 1
      MAP(k%) = cen%(k%)
    NEXT k%
    MAP SET
  END IF
END SUB

' Nearest physical colour, never 'skip'. With a custom palette only pure
' black gets index 0 (the see-through colour); the fixed VGA palette lets
' any dark colour use black.
FUNCTION NearestPhys%(c%, cen%(), skip%)
  LOCAL k%, d%, bd%, bk%
  IF c% = 0 AND skip% <> 0 THEN
    NearestPhys% = 0
    EXIT FUNCTION
  END IF
  bd% = &H7FFFFFFF
  bk% = 1
  FOR k% = 1 - fixedPal% TO NPHYS% - 1
    IF k% <> skip% THEN
      d% = ColDist%(c%, cen%(k%))
      IF d% < bd% THEN
        bd% = d%
        bk% = k%
      END IF
    END IF
  NEXT k%
  NearestPhys% = bk%
END FUNCTION

' palUse%(l) = 1 for every colour the loaded track can show: engine and
' track colours, the colours of the shapes it places (and the ships), and
' the opponents it races.
SUB PalMarkUsed
  LOCAL l%, s%, o%, p%
  LOCAL shUse%(MAX_SHAPE%)
  FOR l% = 0 TO nPal% - 1
    palUse%(l%) = palFrom%(l%) <> 1
  NEXT l%
  FOR l% = 0 TO MAX_CAR% - 1
    p% = PalFind%("car" + STR$(l% + 1))
    IF p% >= 0 THEN palUse%(p%) = l% < trackCars%
  NEXT l%
  IF shShipC% >= 0 THEN
    shUse%(shShipC%) = 1
    shUse%(shShipL%) = 1
    shUse%(shShipR%) = 1
    shUse%(shRival%) = 1
  END IF
  FOR o% = 0 TO nObj% - 1
    shUse%(oShape%(o%)) = 1
  NEXT o%
  FOR s% = 0 TO nShape% - 1
    IF shUse%(s%) THEN
      FOR p% = shP0%(s%) TO shP0%(s%) + shPN%(s%) - 1
        IF spC%(p%) >= 0 THEN palUse%(spC%(p%)) = 1
      NEXT p%
    END IF
  NEXT s%
END SUB

' Cache the engine colours (call after PalBuild).
SUB ResolveEngineColours
  LOCAL k%
  kGrass1% = Col%("grass1")
  kGrass2% = Col%("grass2")
  kRumble1% = Col%("rumble1")
  kRumble2% = Col%("rumble2")
  kRoad1% = Col%("road1")
  kRoad2% = Col%("road2")
  kLane% = Col%("lane")
  kStart1% = Col%("start1")
  kStart2% = Col%("start2")
  kFloor1% = Col%("floor1")
  kFloor2% = Col%("floor2")
  kWall1% = Col%("wall1")
  kWall2% = Col%("wall2")
  kCeil1% = Col%("ceil1")
  kCeil2% = Col%("ceil2")
  kPortal% = Col%("portal")
  kFar% = Col%("far")
  kPlayer% = Col%("player")
  kHud% = Col%("hud")
  kHudHi% = Col%("hudhi")
  kHudDim% = Col%("huddim")
  kMenuBg% = Col%("menubg")
  kMenuHi% = Col%("menuhi")
  FOR k% = 0 TO MAX_CAR% - 1
    carSlot%(k%) = Col%("car" + STR$(k% + 1))
  NEXT k%
  FOR k% = 0 TO NSKY% - 1
    IF PalFind%("sky" + STR$(k%)) >= 0 THEN skyC%(k%) = Col%("sky" + STR$(k%))
  NEXT k%
END SUB

' Rebuild the physical palette and the cached engine colours.
SUB PalApply
  PalBuild
  ResolveEngineColours
END SUB
