' ============================================================================
' track.inc - .trk loader: sections -> segments, objects, tunnels, backdrop.
' The format is documented in README.md (Track files).
' Directives act at the build cursor (the next segment to be created), so a
' track never contains absolute segment numbers.
' ============================================================================

SUB LoadTrack(f$)
  LOCAL l$, cmd$, i%, k%, e%, h%, lv%, n%, cv!, y0!, y1!, curY!, drift!
  LOCAL skyA$, skyB$
  PalRestoreBase
  palOrigin% = 2
  curFile$ = f$
  curLineNo% = 0
  nSeg% = 0
  nObj% = 0
  nBg% = 0
  trackName$ = f$
  trackLaps% = 3
  trackCars% = 5
  trackLanes% = 3
  skyA$ = "skytop"
  skyB$ = "skybot"
  curY! = 0
  ldTun% = 0
  ldPortal% = 0
  FOR k% = 0 TO MAX_DECO%
    dcOn%(k%) = 0
  NEXT k%
  FOR i% = 0 TO MAX_SEG%
    sObj%(i%) = 0
    sFlag%(i%) = 0
  NEXT i%
  OPEN f$ FOR INPUT AS #2
  DO WHILE NOT EOF(#2)
    LINE INPUT #2, l$
    INC curLineNo%
    SetLine l$
    IF curN% > 0 THEN
      cmd$ = UCASE$(Fld$(1))
      SELECT CASE cmd$
        CASE "NAME"
          NeedFields 2
          trackName$ = LEFT$(Fld$(2), 40)
        CASE "LAPS"
          NeedFields 2
          trackLaps% = MAX(1, MIN(9, FldI%(2)))
        CASE "CARS"
          NeedFields 2
          trackCars% = MAX(0, MIN(MAX_CAR%, FldI%(2)))
        CASE "LANES"
          NeedFields 2
          trackLanes% = MAX(1, MIN(6, FldI%(2)))
        CASE "COLOR", "COLOUR"
          NeedFields 5
          PalSet Fld$(2), FldI%(3), FldI%(4), FldI%(5)
        CASE "SKY"
          NeedFields 3
          k% = PalSlot%(Fld$(2))
          k% = PalSlot%(Fld$(3))
          skyA$ = Fld$(2)
          skyB$ = Fld$(3)
        CASE "BG"
          ParseBg
        CASE "SEG"
          NeedFields 6
          e% = FldI%(2)
          h% = FldI%(3)
          lv% = FldI%(4)
          cv! = FldF!(5)
          n% = e% + h% + lv%
          IF e% < 0 OR h% < 0 OR lv% < 0 OR n% < 1 THEN DataError "SEG lengths must be >= 0 and add up to 1 or more"
          y0! = curY!
          y1! = curY! + FldF!(6) * SEG_LEN!
          FOR i% = 0 TO n% - 1
            IF i% < e% THEN
              AddSeg EaseIn!(0, cv!, i% / e%), EaseInOut!(y0!, y1!, i% / n%)
            ELSEIF i% < e% + h% THEN
              AddSeg cv!, EaseInOut!(y0!, y1!, i% / n%)
            ELSE
              AddSeg EaseInOut!(cv!, 0, (i% - e% - h%) / lv%), EaseInOut!(y0!, y1!, i% / n%)
            END IF
          NEXT i%
          curY! = y1!
        CASE "STRAIGHT"
          NeedFields 2
          n% = FldI%(2)
          IF n% < 1 THEN DataError "STRAIGHT needs 1 or more segments"
          FOR i% = 1 TO n%
            AddSeg 0, curY!
          NEXT i%
        CASE "TUNNEL"
          NeedFields 2
          SELECT CASE UCASE$(Fld$(2))
            CASE "ON"
              IF ldTun% = 0 THEN ldPortal% = 1
              ldTun% = 1
            CASE "OFF"
              ldTun% = 0
              ldPortal% = 0
            CASE ELSE
              DataError "TUNNEL needs ON or OFF"
          END SELECT
        CASE "DECO"
          NeedFields 3
          k% = FldI%(2)
          IF k% < 0 OR k% > MAX_DECO% THEN DataError "DECO slot must be 0 to " + STR$(MAX_DECO%)
          IF UCASE$(Fld$(3)) = "OFF" THEN
            dcOn%(k%) = 0
          ELSE
            NeedFields 5
            dcShape%(k%) = ShapeId%(Fld$(3))
            dcX!(k%) = FldF!(4)
            dcEvery%(k%) = MAX(1, FldI%(5))
            dcStart%(k%) = nSeg%
            dcOn%(k%) = 1
          END IF
        CASE "OBJ"
          NeedFields 3
          AddObj ShapeId%(Fld$(2)), FldF!(3)
        CASE "BOOST"
          NeedFields 2
          AddObj ShapeId%("boostpad"), FldF!(2)
        CASE ELSE
          DataError "unknown directive " + cmd$
      END SELECT
    END IF
  LOOP
  CLOSE #2
  IF nSeg% < MAX_DD% + 2 THEN DataError "track too short: " + STR$(nSeg%) + " segments, needs " + STR$(MAX_DD% + 2)
  IF (sObj%(nSeg%) >> 16) > 0 THEN DataError "OBJ/BOOST after the last segment"
  ' close the loop: spread any height difference over the whole lap
  drift! = curY! - sY!(0)
  FOR i% = 0 TO nSeg% - 1
    sY!(i%) = sY!(i%) - drift! * i% / nSeg%
  NEXT i%
  sY!(nSeg%) = sY!(0)
  sFlag%(0) = sFlag%(0) OR F_START%
  sFlag%(1) = sFlag%(1) OR F_START%
  trackLen! = nSeg% * SEG_LEN!
  MakeSky skyA$, skyB$
  PalApply
END SUB

' Append one segment at the cursor, with any repeating trackside objects.
SUB AddSeg(cv!, y!)
  LOCAL k%
  IF nSeg% >= MAX_SEG% THEN DataError "track too long (max " + STR$(MAX_SEG%) + " segments)"
  sCurve!(nSeg%) = cv!
  sY!(nSeg%) = y!
  IF ldTun% THEN
    sFlag%(nSeg%) = sFlag%(nSeg%) OR F_TUNNEL%
    IF ldPortal% THEN
      sFlag%(nSeg%) = sFlag%(nSeg%) OR F_PORTAL%
      ldPortal% = 0
    END IF
  END IF
  FOR k% = 0 TO MAX_DECO%
    IF dcOn%(k%) THEN
      IF (nSeg% - dcStart%(k%)) MOD dcEvery%(k%) = 0 THEN AddObj dcShape%(k%), dcX!(k%)
    END IF
  NEXT k%
  INC nSeg%
END SUB

' Attach an object to the segment at the cursor. Objects are appended in
' segment order, so each segment's objects are one contiguous run.
SUB AddObj(s%, x!)
  IF nObj% > MAX_OBJ% THEN DataError "too many objects (max " + STR$(MAX_OBJ% + 1) + ")"
  IF (sObj%(nSeg%) >> 16) = 0 THEN sObj%(nSeg%) = nObj%
  oShape%(nObj%) = s%
  oX!(nObj%) = x!
  sObj%(nSeg%) = sObj%(nSeg%) + 65536
  INC nObj%
END SUB

' BG, MOUNTAINS|HILLS|CITY, top, height, parallax, seed, colourA, colourB
' BG, PNG, top, height, parallax, file
SUB ParseBg
  LOCAL k$, b%, used%, i%
  NeedFields 6
  IF nBg% > MAX_BG% THEN DataError "too many BG layers (max " + STR$(MAX_BG% + 1) + ")"
  b% = nBg%
  k$ = UCASE$(Fld$(2))
  bgDst%(b%) = FldI%(3)
  bgH%(b%) = FldI%(4)
  bgPar!(b%) = FldF!(5)
  IF bgH%(b%) < 1 OR bgDst%(b%) < 0 OR bgDst%(b%) + bgH%(b%) > SH% THEN DataError "BG layer must fit on the screen"
  used% = bgH%(b%)
  FOR i% = 0 TO nBg% - 1
    used% = used% + bgH%(i%)
  NEXT i%
  IF used% > SH% THEN DataError "BG layers are taller than " + STR$(SH%) + " rows in total"
  SELECT CASE k$
    CASE "MOUNTAINS", "HILLS", "CITY"
      NeedFields 8
      IF k$ = "MOUNTAINS" THEN bgKind%(b%) = 1
      IF k$ = "HILLS" THEN bgKind%(b%) = 2
      IF k$ = "CITY" THEN bgKind%(b%) = 3
      bgSeed%(b%) = FldI%(6)
      bgColA%(b%) = PalSlot%(Fld$(7))
      bgColB%(b%) = PalSlot%(Fld$(8))
    CASE "PNG"
      bgKind%(b%) = 4
      IF LEN(Fld$(6)) > 64 THEN DataError "file name longer than 64 characters"
      bgFile$(b%) = Fld$(6)
      IF MM.INFO(EXISTS FILE bgFile$(b%)) <> 1 THEN DataError "file not found: " + bgFile$(b%)
    CASE ELSE
      DataError "BG kind must be MOUNTAINS, HILLS, CITY or PNG"
  END SELECT
  INC nBg%
END SUB

' Sky gradient: NSKY% bands from colour a$ (top) to b$ (horizon).
SUB MakeSky(a$, b$)
  LOCAL k%, ra%, ga%, ba%, rb%, gb%, bb%, t!
  ra% = (palRGB%(PalSlot%(a$)) >> 16) AND 255
  ga% = (palRGB%(PalSlot%(a$)) >> 8) AND 255
  ba% = palRGB%(PalSlot%(a$)) AND 255
  rb% = (palRGB%(PalSlot%(b$)) >> 16) AND 255
  gb% = (palRGB%(PalSlot%(b$)) >> 8) AND 255
  bb% = palRGB%(PalSlot%(b$)) AND 255
  FOR k% = 0 TO NSKY% - 1
    t! = k% / (NSKY% - 1)
    PalSet "sky" + STR$(k%), ra% + (rb% - ra%) * t!, ga% + (gb% - ga%) * t!, ba% + (bb% - ba%) * t!
    skyX%(k%) = 0
    skyY%(k%) = (k% * HH%) \ NSKY%
    skyH%(k%) = ((k% + 1) * HH%) \ NSKY% - skyY%(k%)
  NEXT k%
END SUB

' Track NAME from a .trk file without loading it (for the track list).
FUNCTION TrackTitle$(f$)
  LOCAL l$
  TrackTitle$ = f$
  OPEN f$ FOR INPUT AS #2
  DO WHILE NOT EOF(#2)
    LINE INPUT #2, l$
    SetLine l$
    IF curN% >= 2 THEN
      IF UCASE$(Fld$(1)) = "NAME" THEN
        TrackTitle$ = LEFT$(Fld$(2), 40)
        EXIT DO
      END IF
    END IF
  LOOP
  CLOSE #2
END FUNCTION

' Fill trkFile$()/trkName$() from folder$/*.trk (folder$ relative to the
' current folder, e.g. "tracks").
SUB ScanTracks(folder$)
  LOCAL f$, i%, curDir$
  nTrk% = 0
  curDir$ = CWD$
  CHDIR folder$
  f$ = DIR$("*.trk", FILE)
  DO WHILE f$ <> "" AND nTrk% <= MAX_TRK%
    IF LEN(folder$) + LEN(f$) < 64 THEN
      trkFile$(nTrk%) = folder$ + "/" + f$
      INC nTrk%
    END IF
    f$ = DIR$()
  LOOP
  CHDIR curDir$
  FOR i% = 0 TO nTrk% - 1
    trkName$(i%) = TrackTitle$(trkFile$(i%))
  NEXT i%
  IF nTrk% = 0 THEN ERROR "no tracks found in " + folder$
END SUB
