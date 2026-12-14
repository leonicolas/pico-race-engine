' ============================================================================
' physics.inc - player ship movement, collisions and the chase camera.
' Positions: pZ! along the track (0..trackLen!), pX! in road half-widths
' (|pX| > 1 is off the road). Speeds are world units per second.
' ============================================================================

SUB UpdatePlayer(dt!)
  LOCAL s%, sp!, maxS!, slope!
  s% = INT(pZ! / SEG_LEN!) MOD nSeg%
  pSeg% = s%
  sp! = pSpd! / maxSpd!
  ' steering, and the drift towards the outside of a curve
  pX! = pX! + inSteer! * dt! * steerRate! * MIN(1, sp! * 1.5)
  pX! = pX! - dt! * steerRate! * sp! * sp! * sCurve!(s%) * driftRate!
  IF inSteer! < -0.2 THEN
    pBank% = -1
  ELSEIF inSteer! > 0.2 THEN
    pBank% = 1
  ELSE
    pBank% = 0
  END IF
  ' throttle
  maxS! = maxSpd!
  IF pBoost! > 0 THEN
    pBoost! = pBoost! - dt!
    maxS! = maxSpd! * boostMul!
    pSpd! = pSpd! + accelRate! * 2 * dt!
  END IF
  IF inAcc% THEN
    pSpd! = pSpd! + accelRate! * dt! * (1.2 - sp! * 0.5)
  ELSEIF inBrk% THEN
    pSpd! = pSpd! - brakeRate! * dt!
  ELSE
    pSpd! = pSpd! - dragRate! * dt!
  END IF
  ' slopes: uphill slows, downhill speeds up
  slope! = (sY!(s% + 1) - sY!(s%)) / SEG_LEN!
  pSpd! = pSpd! - slopeGrav! * slope! * dt!
  ' off the road
  IF ABS(pX!) > 1 AND pSpd! > offMaxSpd! THEN pSpd! = pSpd! - offDrag! * dt!
  ' tunnel walls
  pWall! = 0
  IF sFlag%(s%) AND F_TUNNEL% THEN
    IF ABS(pX!) > TUN_W! - shipHW! THEN
      pX! = SGN(pX!) * (TUN_W! - shipHW!)
      pSpd! = pSpd! * (1 - 1.5 * dt!)
      pWall! = 1
    END IF
  END IF
  pX! = MAX(-3, MIN(3, pX!))
  HitObjects s%
  HitCars
  pSpd! = MAX(0, MIN(maxS!, pSpd!))
  ' advance; crossing the end of the track is a lap
  pZ! = pZ! + pSpd! * dt!
  IF pZ! >= trackLen! THEN
    pZ! = pZ! - trackLen!
    pCrossed% = 1
  END IF
  skyOff! = skyOff! + sCurve!(s%) * pSpd! * dt! / SEG_LEN! * BG_SCROLL!
  IF ABS(skyOff!) > 32000 THEN skyOff! = skyOff! - SGN(skyOff!) * 32000
END SUB

' Solid objects and boost pads on the player's segment.
SUB HitObjects(s%)
  LOCAL k%, o%, o1%, shp%
  o% = sObj%(s%) AND 65535
  o1% = o% + (sObj%(s%) >> 16) - 1
  FOR k% = o% TO o1%
    shp% = oShape%(k%)
    IF shKind%(shp%) <> K_DECO% THEN
      IF ABS(pX! - oX!(k%)) < shipHW! + shW!(shp%) THEN
        IF shKind%(shp%) = K_BOOST% THEN
          IF pBoost! <= 0 THEN Sfx 3
          pBoost! = boostTime!
        ELSEIF pHit! <= 0 THEN
          pSpd! = MIN(pSpd!, maxSpd! * 0.2)
          pX! = pX! - SGN(oX!(k%)) * 0.25
          pHit! = 0.6
          Sfx 2
        END IF
      END IF
    END IF
  NEXT k%
END SUB

' Bump into opponents just ahead: lose speed and get pushed aside.
SUB HitCars
  LOCAL c%, dz!
  FOR c% = 0 TO nCar% - 1
    dz! = cZ!(c%) - pZ!
    IF dz! < -trackLen! / 2 THEN dz! = dz! + trackLen!
    IF dz! > trackLen! / 2 THEN dz! = dz! - trackLen!
    IF dz! > 0 AND dz! < SEG_LEN! * 0.8 AND pSpd! > cSpd!(c%) THEN
      IF ABS(pX! - cX!(c%)) < shipHW! * 2 THEN
        pSpd! = cSpd!(c%) * 0.85
        IF pX! < cX!(c%) THEN pX! = pX! - 0.08 ELSE pX! = pX! + 0.08
        cSpd!(c%) = cSpd!(c%) * 1.05
        IF pHit! <= 0 THEN
          Sfx 2
          pHit! = 0.4
        END IF
      END IF
    END IF
  NEXT c%
END SUB

' Camera: behind the ship, lagging sideways so the ship moves on screen.
SUB UpdateCamera(dt!)
  LOCAL s%, f!, z!
  camX! = camX! + (pX! * 0.75 - camX!) * MIN(1, camFollow! * dt!)
  camZ! = pZ! - playerZ!
  IF camZ! < 0 THEN camZ! = camZ! + trackLen!
  s% = INT(pZ! / SEG_LEN!) MOD nSeg%
  f! = (pZ! - INT(pZ! / SEG_LEN!) * SEG_LEN!) / SEG_LEN!
  camY! = sY!(s%) + (sY!(s% + 1) - sY!(s%)) * f! + camHt!
  IF pHit! > 0 THEN pHit! = pHit! - dt!
END SUB
