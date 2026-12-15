' ============================================================================
' fast.inc - the fast renderer: pre-rendered road and sprites.
'
' On the user's firmware the batched POLYGON/BOX forms do not draw into F,
' so every polygon costs one interpreted command. This renderer replaces most
' of them with a few firmware commands that do the work in C:
'
'   road     The road, rumble strips, lane marks and start line are drawn
'            once per track into TEX_ROWS% rows at the bottom of atlas 2.
'            Each frame one FRAMEBUFFER AFFINE draws every road row of the
'            screen from one of those rows, scaled to that row's road width
'            and shifted to its centre (per-row u/du arrays). Ground bands
'            are one BOX per slice.
'   sprites  Every shape the track uses, the player ship (3 banks) and each
'            opponent's ship (own body colour) are drawn once into atlas 2
'            below the background layers. Each frame a shape is one
'            BLIT RESIZE (scaled, colour 0 see-through) instead of 2-8
'            polygons. Shapes magnified more than SPR_UP! fall back to
'            polygons, so near objects stay sharp - except shapes made only
'            of axis-aligned rectangles (buildings...), which scale cleanly.
'   tunnels  Each slice is 3 BOXes (ceiling strip, two wall strips): a
'            nested-rectangle tunnel instead of 3 polygons.
'   other    Portals and magnified shapes are still polygons, drawn at once
'            (immMode%) as TRIANGLEs - no batch, no vertex copying.
'
' Order: background, ground + road (pass 1), then tunnels, objects, ships
' far->near (pass 2). Shapes behind a hill crest are cut off at the crest row
' (qClip%), since the road is no longer painted over them.
' DetectFast enables all this only if both commands exist and draw into F.
' ============================================================================

' Test AFFINE and BLIT RESIZE on this firmware: draw into F, show, read back.
SUB DetectFast
  LOCAL e1%, e2%, bg%, k%
  fastMode% = 0
  FOR k% = 0 TO SH% - 1
    rRamp!(k%) = k%
  NEXT k%
  MATH SET 65536 * HW% / (1 + RUMBLE_W!), rTk!()
  FRAMEBUFFER WRITE 2
  CLS 0
  BOX 0, TEX_Y%, SW%, 1, 0, RGB(255, 255, 255), RGB(255, 255, 255)
  BOX 0, 0, 16, 16, 0, RGB(255, 0, 0), RGB(255, 0, 0)
  FRAMEBUFFER WRITE F
  CLS 0
  ARRAY SET -262144, aU%()
  ARRAY SET 0, aDU%()
  ARRAY SET 0, aDV%()
  ARRAY SET TEX_Y% * 65536, aV%()
  aU%(200) = 0
  aDU%(200) = 65536
  ON ERROR SKIP 1
  FRAMEBUFFER AFFINE 2, F, aU%(), aV%(), aDU%(), aDV%(), 1, 0, 0, SW%, -1
  e1% = MM.ERRNO
  ON ERROR SKIP 1
  BLIT RESIZE 2, F, 0, 0, 16, 16, 100, 50, 32, 32, 0
  e2% = MM.ERRNO
  IF e1% = 0 AND e2% = 0 THEN
    FRAMEBUFFER COPY F, N
    FRAMEBUFFER WRITE N
    bg% = PIXEL(160, 100)
    IF PIXEL(160, 200) <> bg% AND PIXEL(120, 70) <> bg% AND PIXEL(160, 199) = bg% THEN fastMode% = 1
    CLS 0
  END IF
  FRAMEBUFFER WRITE 2
  CLS 0
  FRAMEBUFFER WRITE F
  CLS 0
END SUB

' Road texture rows (after PalApply; part of BuildAtlas):
'   0 road1/rumble1   1 road2/rumble2 + lane marks   2,3 start chequer
SUB BuildRoadTex
  LOCAL c%, r%, k%, q%, pc1%, lane%, l!, u!
  FRAMEBUFFER WRITE 2
  FOR c% = 0 TO SW% - 1
    l! = (c% + 0.5 - HW%) / HW% * (1 + RUMBLE_W!)
    lane% = 0
    FOR k% = 1 TO trackLanes% - 1
      u! = -1 + 2 * k% / trackLanes%
      IF ABS(l! - u!) < LANE_W! THEN lane% = 1
    NEXT k%
    q% = INT((l! + 1) * 4)
    FOR r% = 0 TO TEX_ROWS% - 1
      IF ABS(l!) > 1 THEN
        IF r% = 1 THEN pc1% = kRumble2% ELSE pc1% = kRumble1%
      ELSEIF r% >= 2 THEN
        IF (q% + r%) AND 1 THEN pc1% = kStart1% ELSE pc1% = kStart2%
      ELSEIF r% = 1 THEN
        IF lane% THEN pc1% = kLane% ELSE pc1% = kRoad2%
      ELSE
        pc1% = kRoad1%
      END IF
      PIXEL c%, TEX_Y% + r%, pc1%
    NEXT r%
  NEXT c%
  FRAMEBUFFER WRITE F
END SUB

' Add a sprite to the list: shape s% with body colour b% at sc! px per unit,
' or, if sc! < 0, scaled so that its larger side is -sc! pixels.
SUB AddSprite(s%, b%, sc!)
  LOCAL p%, k%, v%, ok%, x0!, x1!, y0!, y1!, rect%
  IF nSpr% > MAX_SPR% THEN EXIT SUB
  rect% = 1
  x0! = 1E9
  x1! = -1E9
  y0! = 1E9
  y1! = -1E9
  FOR p% = shP0%(s%) TO shP0%(s%) + shPN%(s%) - 1
    FOR k% = spV0%(p%) TO spV0%(p%) + spN%(p%) - 1
      x0! = MIN(x0!, svX!(k%))
      x1! = MAX(x1!, svX!(k%))
      y0! = MIN(y0!, svY!(k%))
      y1! = MAX(y1!, svY!(k%))
    NEXT k%
    ' an axis-aligned rectangle? (shapes of rectangles magnify without jaggies)
    v% = spV0%(p%)
    IF spN%(p%) <> 4 THEN
      rect% = 0
    ELSE
      ' first edge vertical, or first edge horizontal
      ok% = (svX!(v%) = svX!(v% + 1)) AND (svX!(v% + 2) = svX!(v% + 3)) AND (svY!(v% + 1) = svY!(v% + 2)) AND (svY!(v% + 3) = svY!(v%))
      IF ok% = 0 THEN ok% = (svY!(v%) = svY!(v% + 1)) AND (svY!(v% + 2) = svY!(v% + 3)) AND (svX!(v% + 1) = svX!(v% + 2)) AND (svX!(v% + 3) = svX!(v%))
      IF ok% = 0 THEN rect% = 0
    END IF
  NEXT p%
  IF sc! < 0 THEN sc! = -sc! / MAX(0.01, MAX(x1! - x0!, y1! - y0!))
  sprShp%(nSpr%) = s%
  sprBody%(nSpr%) = b%
  sprS!(nSpr%) = sc!
  IF rect% THEN sprUp!(nSpr%) = 1000 ELSE sprUp!(nSpr%) = SPR_UP!
  sprW%(nSpr%) = INT((x1! - x0!) * sc!) + 3
  sprH%(nSpr%) = INT((y1! - y0!) * sc!) + 3
  sprOx%(nSpr%) = INT(-x0! * sc! + 1.5)
  sprOy%(nSpr%) = INT(y1! * sc! + 1.5)
  INC nSpr%
END SUB

' Shelf-pack the sprite list into atlas rows top%..TEX_Y%-1, tallest first.
' Returns 0 if it does not fit.
FUNCTION PackSprites%(top%)
  LOCAL ord%(MAX_SPR%), i%, j%, t%, x%, y%, shelfH%, n%
  FOR i% = 0 TO nSpr% - 1
    ord%(i%) = i%
  NEXT i%
  FOR i% = 0 TO nSpr% - 2
    FOR j% = i% + 1 TO nSpr% - 1
      IF sprH%(ord%(j%)) > sprH%(ord%(i%)) THEN
        t% = ord%(i%)
        ord%(i%) = ord%(j%)
        ord%(j%) = t%
      END IF
    NEXT j%
  NEXT i%
  x% = 0
  y% = top%
  shelfH% = 0
  FOR i% = 0 TO nSpr% - 1
    n% = ord%(i%)
    IF sprW%(n%) > SW% THEN EXIT FUNCTION
    IF x% + sprW%(n%) > SW% THEN
      INC y%, shelfH%
      x% = 0
      shelfH% = 0
    END IF
    IF y% + sprH%(n%) > TEX_Y% THEN EXIT FUNCTION
    sprX%(n%) = x%
    sprY%(n%) = y%
    INC x%, sprW%(n%)
    shelfH% = MAX(shelfH%, sprH%(n%))
  NEXT i%
  PackSprites% = 1
END FUNCTION

' Build the sprite list for the loaded track, pack it into the free atlas
' rows (shrinking the scenery sprites until it fits) and draw it.
SUB BuildSprites
  LOCAL used%(MAX_SHAPE%), k%, s%, top%, d%, ok%, sc!
  MATH SET -1, shSpr%()
  MATH SET -1, carSpr%()
  MATH SET -1, plSpr%()
  FOR k% = 0 TO nObj% - 1
    used%(oShape%(k%)) = 1
  NEXT k%
  top% = 0
  FOR k% = 0 TO nBg% - 1
    top% = MAX(top%, bgSrc%(k%) + bgH%(k%))
  NEXT k%
  ' the player's ship always at its on-screen size; opponents at SPR_CAR!
  sc! = camDepth! * HW% / playerZ! * ROAD_W!
  ok% = 0
  FOR d% = 40 TO 16 STEP -8
    nSpr% = 0
    AddSprite shShipL%, kPlayer%, sc!
    AddSprite shShipC%, kPlayer%, sc!
    AddSprite shShipR%, kPlayer%, sc!
    FOR k% = 0 TO nCar% - 1
      AddSprite shRival%, carSlot%(k%), SPR_CAR! * d% / 40
    NEXT k%
    FOR s% = 0 TO nShape% - 1
      IF used%(s%) THEN AddSprite s%, 0, -d%
    NEXT s%
    ok% = PackSprites%(top%)
    IF ok% THEN EXIT FOR
  NEXT d%
  IF ok% = 0 THEN
    nSpr% = 0
    EXIT SUB
  END IF
  FRAMEBUFFER WRITE 2
  BOX 0, top%, SW%, TEX_Y% - top%, 0, 0, 0
  FOR k% = 0 TO nSpr% - 1
    DrawSpriteShape k%
  NEXT k%
  FRAMEBUFFER WRITE F
  plSpr%(0) = 0
  plSpr%(1) = 1
  plSpr%(2) = 2
  FOR k% = 0 TO nCar% - 1
    carSpr%(k%) = 3 + k%
  NEXT k%
  FOR k% = 3 + nCar% TO nSpr% - 1
    shSpr%(sprShp%(k%)) = k%
  NEXT k%
END SUB

' Draw sprite k%'s shape into its atlas cell (one POLYGON per polygon).
SUB DrawSpriteShape(k%)
  LOCAL p%, v%, n%, c%, x%(15), y%(15), bx!, by!, sc!
  bx! = sprX%(k%) + sprOx%(k%)
  by! = sprY%(k%) + sprOy%(k%)
  sc! = sprS!(k%)
  FOR p% = shP0%(sprShp%(k%)) TO shP0%(sprShp%(k%)) + shPN%(sprShp%(k%)) - 1
    n% = spN%(p%)
    FOR v% = 0 TO n% - 1
      x%(v%) = bx! + svX!(spV0%(p%) + v%) * sc!
      y%(v%) = by! - svY!(spV0%(p%) + v%) * sc!
    NEXT v%
    c% = spC%(p%)
    IF c% < 0 THEN c% = sprBody%(k%) ELSE c% = logDraw%(c%)
    POLYGON n%, x%(), y%(), c%, c%
  NEXT p%
END SUB

' Draw sprite sp% for a shape at screen (x!, y!) (its origin on the ground)
' at sc! pixels per unit, cut off below row clipY%.
SUB DrawSprite(sp%, x!, y!, sc!)
  LOCAL k!, dw%, dh%, dx%, dy%, srcH%
  k! = sc! / sprS!(sp%)
  dw% = sprW%(sp%) * k!
  dh% = sprH%(sp%) * k!
  IF dw% < 1 OR dh% < 1 THEN EXIT SUB
  dx% = x! - sprOx%(sp%) * k!
  dy% = y! - sprOy%(sp%) * k!
  srcH% = sprH%(sp%)
  IF dy% + dh% > clipY% THEN
    IF dy% >= clipY% THEN
      INC nClipped%
      EXIT SUB
    END IF
    srcH% = MAX(1, (sprH%(sp%) * (clipY% - dy%)) \ dh%)
    dh% = clipY% - dy%
  END IF
  IF dx% >= SW% OR dx% + dw% <= 0 OR dy% >= SH% OR dy% + dh% <= 0 THEN EXIT SUB
  BLIT RESIZE 2, F, sprX%(sp%), sprY%(sp%), sprW%(sp%), srcH%, dx%, dy%, dw%, dh%, 0
  INC nBlit%
END SUB

' Filled box between corners (x0!, y0!) and (x1!, y1!), in either order,
' clipped to the screen.
SUB FastBox(c%, x0!, y0!, x1!, y1!)
  LOCAL a%, b%, e%, f%
  a% = MAX(0, MIN(x0!, x1!))
  b% = MIN(SW%, MAX(x0!, x1!))
  e% = MAX(0, MIN(y0!, y1!))
  f% = MIN(SH%, MAX(y0!, y1!))
  IF b% > a% AND f% > e% THEN BOX a%, e%, b% - a%, f% - e%, 0, c%, c%
END SUB

' A shape at (x!, y!), sc! px per unit: its sprite if there is one and it is
' not magnified too much, else its polygons drawn at once.
SUB DrawThing(sp%, s%, x!, y!, sc!, body%)
  ' too small to see (same cut-off as EmitShape)
  IF sc! * shExt!(s%) < 1.5 THEN EXIT SUB
  IF sp% >= 0 THEN
    IF sc! <= sprS!(sp%) * sprUp!(sp%) THEN
      DrawSprite sp%, x!, y!, sc!
      EXIT SUB
    END IF
  END IF
  EmitShape s%, x!, y!, sc!, body%
END SUB

SUB RenderFast
  LOCAL base%, camOff!, ip%, pf!
  base% = INT(camZ! / SEG_LEN!)
  camOff! = camZ! - base% * SEG_LEN!
  ProjectTrack base%, camOff!
  PlaceCars camOff!
  ' segment holding the player ship, and how far into it
  pf! = (playerZ! + camOff!) / SEG_LEN!
  ip% = INT(pf!)
  INC pf!, -ip%
  nBlit% = 0
  nClipped% = 0
  FRAMEBUFFER WRITE F
  DrawBackground
  RoadRows
  FRAMEBUFFER AFFINE 2, F, aU%(), aV%(), aDU%(), aDV%(), 1, 0, 0, SW%, -1
  DrawThings ip%, pf!
END SUB

' Pass 1, far->near: one ground BOX per slice, and the road width/centre of
' every screen row it covers (rW!, rX!) plus its texture row (aV%). Then the
' AFFINE steps for all rows at once:
'   du = tk / w            (0 on rows with no road: w < 0.5 or not covered)
'   u0 = HW*65536 - x * du (-262144 on rows with no road: off the texture)
SUB RoadRows
  LOCAL i%, s%, f%, alt%, c%, n0%, ya%, yb%, y0%, y1%, r%, v%, n%
  LOCAL xc!, w!, dX!, dW!, h!
  MATH SET 0, rW!()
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
        n% = y1% - y0%
        IF n% < ROW_VEC% THEN
          FOR r% = y0% TO y1% - 1
            rW!(r%) = w!
            rX!(r%) = xc!
            aV%(r%) = v%
            INC xc!, dX!
            INC w!, dW!
          NEXT r%
        ELSE
          ' tall slice: both ramps in C, copied into rows y0..y1-1
          MATH SCALE rRamp!(), dW!, rTmp!()
          MATH ADD rTmp!(), w!, rTmp!()
          MEMORY COPY FLOAT PEEK(VARADDR rTmp!()), PEEK(VARADDR rW!()) + y0% * 8, n%
          MATH SCALE rRamp!(), dX!, rTmp!()
          MATH ADD rTmp!(), xc!, rTmp!()
          MEMORY COPY FLOAT PEEK(VARADDR rTmp!()), PEEK(VARADDR rX!()) + y0% * 8, n%
          MEMORY SET INTEGER PEEK(VARADDR aV%()) + y0% * 8, v%, n%
        END IF
      END IF
    END IF
  NEXT i%
  ' rMask! = 1 where there is road (w >= 0.5), else 0
  MATH ADD rW!(), -0.5, rMask!()
  MATH SCALE rMask!(), 1E9, rMask!()
  MATH CLAMP rMask!(), 0, 1, rMask!()
  ' du = tk / w, zeroed where there is no road
  MATH CLAMP rW!(), 0.5, 1E9, rTmp!()
  MATH C_DIV rTk!(), rTmp!(), rTmp!()
  MATH C_MUL rTmp!(), rMask!(), rTmp!()
  MATH SCALE rTmp!(), 1, aDU%()
  ' u0 = HW*65536 - x * du on road rows, -262144 elsewhere
  MATH C_MUL rX!(), rTmp!(), rTmp2!()
  MATH SCALE rMask!(), HW% * 65536 + 262144, rTmp!()
  MATH ADD rTmp!(), -262144, rTmp!()
  MATH C_SUB rTmp!(), rTmp2!(), rTmp!()
  MATH SCALE rTmp!(), 1, aU%()
END SUB

' Pass 2, far->near: tunnels, objects, ships, portals (drawn at once).
SUB DrawThings(ip%, pf!)
  LOCAL i%, s%, f%, alt%, k%, c%, o%, o1%, n0%
  LOCAL ya%, yb%, xa!, xb!, wa!, wb!, u!, fr!, yca!, ycb!, ex!, la!, lb!, ra!, rb!
  immMode% = 1
  FOR i% = dd% - 1 TO 0 STEP -1
    IF qS!(i%) > 0 THEN
      s% = qSeg%(i%)
      f% = sFlag%(s%)
      clipY% = qClip%(i%)
      yb% = qY%(i% + 1)
      xb! = qX%(i% + 1)
      wb! = qW%(i% + 1)
      IF qRun%(i%) > 0 AND (f% AND F_TUNNEL%) <> 0 THEN
        n0% = i% - qRun%(i%) + 1
        ya% = qY%(n0%)
        xa! = qX%(n0%)
        wa! = qW%(n0%)
        alt% = (s% \ RUMBLE_LEN%) AND 1
        yca! = ya% - qS!(n0%) * TUN_H!
        ycb! = yb% - qS!(i% + 1) * TUN_H!
        ' nested-rectangle tunnel: ceiling strip, then the wall strips
        la! = xa! - TUN_W! * wa!
        lb! = xb! - TUN_W! * wb!
        ra! = xa! + TUN_W! * wa!
        rb! = xb! + TUN_W! * wb!
        IF alt% THEN c% = kCeil1% ELSE c% = kCeil2%
        FastBox c%, la!, yca!, ra!, ycb!
        IF alt% THEN c% = kWall1% ELSE c% = kWall2%
        FastBox c%, la!, yca!, lb!, ya%
        FastBox c%, rb!, yca!, ra!, ya%
      END IF
      ya% = qY%(i%)
      xa! = qX%(i%)
      wa! = qW%(i%)
      o% = sObj%(s%) AND 65535
      o1% = o% + (sObj%(s%) >> 16) - 1
      FOR k% = o% TO o1%
        IF (f% AND F_TUNNEL%) = 0 OR ABS(oX!(k%)) < TUN_W! THEN
          DrawThing shSpr%(oShape%(k%)), oShape%(k%), xa! + oX!(k%) * wa!, ya%, wa!, 0
        END IF
      NEXT k%
      c% = qCar%(i%)
      DO WHILE c% >= 0
        fr! = carF!(c%)
        u! = wa! + (wb! - wa!) * fr!
        DrawThing carSpr%(c%), shRival%, xa! + (xb! - xa!) * fr! + cX!(c%) * u!, ya% + (yb% - ya%) * fr!, u!, carSlot%(c%)
        c% = carNx%(c%)
      LOOP
      IF i% = ip% THEN
        u! = wa! + (wb! - wa!) * pf!
        IF pBank% < 0 THEN
          k% = 0
          o% = shShipL%
        ELSEIF pBank% > 0 THEN
          k% = 2
          o% = shShipR%
        ELSE
          k% = 1
          o% = shShipC%
        END IF
        DrawThing plSpr%(k%), o%, xa! + (xb! - xa!) * pf! + pX! * u!, ya% + (yb% - ya%) * pf!, u!, kPlayer%
      END IF
      IF f% AND F_PORTAL% THEN
        yca! = ya% - qS!(i%) * TUN_H!
        ycb! = ya% - qS!(i%) * PORTAL_H!
        ex! = PORTAL_W! * wa!
        u! = TUN_W! * wa!
        Quad kPortal%, xa! - ex!, ycb!, xa! - u!, ycb!, xa! - u!, ya%, xa! - ex!, ya%
        Quad kPortal%, xa! + u!, ycb!, xa! + ex!, ycb!, xa! + ex!, ya%, xa! + u!, ya%
        Quad kPortal%, xa! - u!, ycb!, xa! + u!, ycb!, xa! + u!, yca!, xa! - u!, yca!
      END IF
    END IF
  NEXT i%
  immMode% = 0
END SUB
