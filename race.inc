' ============================================================================
' race.inc - race state machine: grid, countdown, laps, positions, finish.
' Lap counting: everyone starts behind the line with lap 0; crossing it
' starts lap 1, and crossing it after lap trackLaps% finishes the race.
' Progress (for positions) is lap * trackLen! + z.
' ============================================================================

SUB RaceSetup
  LOCAL c%, row%
  SeedRnd nSeg% + nObj%
  nCar% = trackCars%
  FOR c% = 0 TO nCar% - 1
    row% = c% \ 2
    cZ!(c%) = trackLen! - SEG_LEN! * (2 + row% * 3)
    IF c% AND 1 THEN cX!(c%) = 0.45 ELSE cX!(c%) = -0.45
    cLane!(c%) = cX!(c%)
    cSpd!(c%) = 0
    cLap%(c%) = 0
    cFin!(c%) = 0
    cMax!(c%) = maxSpd! * (aiMin! + aiRng! * Rnd01!())
  NEXT c%
  ' the player starts at the back of the grid
  pZ! = trackLen! - SEG_LEN! * (2 + ((nCar% + 1) \ 2) * 3 + 2)
  pX! = 0
  pSpd! = 0
  pLap% = 0
  pBoost! = 0
  pHit! = 0
  pBank% = 0
  pCrossed% = 0
  camX! = 0
  skyOff! = 0
  raceState% = RS_COUNT%
  countT! = 3.99
  raceT! = 0
  lapT! = 0
  bestLap! = 0
  doneT! = 0
  pFin! = 0
  pPlace% = nCar% + 1
  lastBeep% = 4
  msg$ = ""
  msgT! = 0
  UpdateCamera 0
END SUB

SUB RaceUpdate(dt!)
  LOCAL k%
  SELECT CASE raceState%
    CASE RS_COUNT%
      countT! = countT! - dt!
      k% = INT(countT!)
      IF k% < lastBeep% THEN
        lastBeep% = k%
        IF k% > 0 THEN
          Sfx 1
          ShowMsg STR$(k%), 1
        ELSE
          Sfx 4
          ShowMsg "GO!", 1
          raceState% = RS_RACE%
        END IF
      END IF
      UpdateCars 0
    CASE RS_RACE%
      raceT! = raceT! + dt!
      lapT! = lapT! + dt!
      UpdatePlayer dt!
      UpdateCars dt!
      IF pCrossed% THEN
        pCrossed% = 0
        LapCrossed
      END IF
    CASE RS_DONE%
      ' the ship cruises on under autopilot; the clock keeps running so
      ' opponents finishing now get later times than the player
      raceT! = raceT! + dt!
      doneT! = doneT! + dt!
      inSteer! = -pX! * 2
      inAcc% = pSpd! < maxSpd! * 0.5
      inBrk% = 0
      UpdatePlayer dt!
      UpdateCars dt!
      pCrossed% = 0
  END SELECT
  pPlace% = PlayerPlace%()
  IF msgT! > 0 THEN msgT! = msgT! - dt!
END SUB

SUB LapCrossed
  IF pLap% > 0 AND pLap% <= 10 THEN
    pLapTime!(pLap% - 1) = lapT!
    IF bestLap! = 0 OR lapT! < bestLap! THEN bestLap! = lapT!
  END IF
  INC pLap%
  lapT! = 0
  IF pLap% > trackLaps% THEN
    pFin! = raceT!
    raceState% = RS_DONE%
    ShowMsg Ordinal$(PlayerPlace%()) + " PLACE", 4
  ELSEIF pLap% = trackLaps% AND trackLaps% > 1 THEN
    ShowMsg "FINAL LAP", 2
  ELSEIF pLap% > 1 THEN
    ShowMsg "LAP " + STR$(pLap%), 1.5
  END IF
END SUB

' 1 + number of opponents ahead (finished earlier, or further along).
FUNCTION PlayerPlace%()
  LOCAL c%, n%, pp!
  n% = 1
  pp! = pLap% * trackLen! + pZ!
  FOR c% = 0 TO nCar% - 1
    IF cFin!(c%) > 0 THEN
      IF pFin! = 0 OR cFin!(c%) < pFin! THEN INC n%   ' ties go to the player
    ELSEIF pFin! = 0 THEN
      IF cLap%(c%) * trackLen! + cZ!(c%) > pp! THEN INC n%
    END IF
  NEXT c%
  PlayerPlace% = n%
END FUNCTION

SUB ShowMsg(m$, t!)
  msg$ = m$
  msgT! = t!
END SUB

' Give every opponent still racing an estimated finish time: the
' distance left at its current pace (at least 85% of its top speed).
SUB EstimateFinish
  LOCAL c%, left!, v!
  FOR c% = 0 TO nCar% - 1
    IF cFin!(c%) = 0 THEN
      left! = (trackLaps% + 1) * trackLen! - (cLap%(c%) * trackLen! + cZ!(c%))
      v! = MAX(cSpd!(c%), cMax!(c%) * 0.85)
      cFin!(c%) = raceT! + MAX(0.01, left! / v!)
    END IF
  NEXT c%
END SUB

' Fill carOrd%() with the finishing order of the opponents (by finish time,
' then by progress for those still racing).
SUB SortResults
  LOCAL i%, j%, t%, a!, b!
  FOR i% = 0 TO nCar% - 1
    carOrd%(i%) = i%
  NEXT i%
  FOR i% = 0 TO nCar% - 2
    FOR j% = 0 TO nCar% - 2 - i%
      a! = CarRank!(carOrd%(j%))
      b! = CarRank!(carOrd%(j% + 1))
      IF b! < a! THEN
        t% = carOrd%(j%)
        carOrd%(j%) = carOrd%(j% + 1)
        carOrd%(j% + 1) = t%
      END IF
    NEXT j%
  NEXT i%
END SUB

' Sort key: finish time, or a large number minus progress if not finished.
FUNCTION CarRank!(c%)
  IF cFin!(c%) > 0 THEN
    CarRank! = cFin!(c%)
  ELSE
    CarRank! = 1E9 - (cLap%(c%) * trackLen! + cZ!(c%))
  END IF
END FUNCTION
