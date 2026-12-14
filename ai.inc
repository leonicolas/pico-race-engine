' ============================================================================
' ai.inc - opponent ships.
' Each car has a top speed (skill), slows for curves ahead, is gently
' rubber-banded to the player, steers round slower ships and the player,
' and drifts between lanes.
' ============================================================================

SUB UpdateCars(dt!)
  LOCAL c%, s%, cv!, tgt!, gap!, d%, dz!, dx!, lane!
  FOR c% = 0 TO nCar% - 1
    s% = INT(cZ!(c%) / SEG_LEN!) MOD nSeg%
    ' slow for the curvature 4 and 9 segments ahead
    cv! = ABS(sCurve!((s% + 4) MOD nSeg%)) + ABS(sCurve!((s% + 9) MOD nSeg%))
    tgt! = cMax!(c%) * (1 - cv! * aiCurve!)
    IF cFin!(c%) > 0 THEN tgt! = maxSpd! * 0.5
    IF raceState% = RS_RACE% AND cFin!(c%) = 0 THEN
      gap! = (cLap%(c%) * trackLen! + cZ!(c%)) - (pLap% * trackLen! + pZ!)
      IF gap! > 6000 THEN tgt! = tgt! * aiAhead!
      IF gap! < -6000 THEN tgt! = tgt! * aiBehind!
    END IF
    IF cSpd!(c%) < tgt! THEN
      cSpd!(c%) = MIN(tgt!, cSpd!(c%) + accelRate! * aiAcc! * dt!)
    ELSE
      cSpd!(c%) = MAX(tgt!, cSpd!(c%) - dragRate! * 1.5 * dt!)
    END IF
    ' avoid the player and other ships a little way ahead
    lane! = cLane!(c%)
    dz! = pZ! - cZ!(c%)
    IF dz! < 0 THEN dz! = dz! + trackLen!
    IF dz! < SEG_LEN! * 5 AND ABS(pX! - cX!(c%)) < 0.45 THEN lane! = AvoidLane!(c%, pX!)
    FOR d% = 0 TO nCar% - 1
      IF d% <> c% THEN
        dz! = cZ!(d%) - cZ!(c%)
        IF dz! < 0 THEN dz! = dz! + trackLen!
        IF dz! < SEG_LEN! * 4 AND cSpd!(d%) < cSpd!(c%) AND ABS(cX!(d%) - cX!(c%)) < 0.4 THEN lane! = AvoidLane!(c%, cX!(d%))
      END IF
    NEXT d%
    IF Rnd01!() < dt! * 0.08 THEN cLane!(c%) = LanePos!(INT(Rnd01!() * trackLanes%))
    dx! = lane! - cX!(c%)
    cX!(c%) = cX!(c%) + SGN(dx!) * MIN(ABS(dx!), dt! * 0.9)
    ' advance
    cZ!(c%) = cZ!(c%) + cSpd!(c%) * dt!
    IF cZ!(c%) >= trackLen! THEN
      cZ!(c%) = cZ!(c%) - trackLen!
      INC cLap%(c%)
      IF cLap%(c%) > trackLaps% AND cFin!(c%) = 0 THEN cFin!(c%) = raceT!
    END IF
  NEXT c%
END SUB

' Lateral position to steer to so as to pass something at x!.
FUNCTION AvoidLane!(c%, x!)
  LOCAL a!
  IF x! > 0.2 THEN
    a! = x! - 0.6
  ELSEIF x! < -0.2 THEN
    a! = x! + 0.6
  ELSEIF cX!(c%) >= x! THEN
    a! = x! + 0.6
  ELSE
    a! = x! - 0.6
  END IF
  AvoidLane! = MAX(-0.8, MIN(0.8, a!))
END FUNCTION

' Centre of lane k (0-based) in road half-widths.
FUNCTION LanePos!(k%)
  LanePos! = -1 + (2 * k% + 1) / trackLanes%
END FUNCTION
