' ============================================================================
' render.inc - segment projection and the per-frame polygon batch.
'
' Pass 1 (near->far) projects the dd%+1 segment boundaries ahead of the
' camera into qX%/qY%/qW%/qS! and marks which segments rise above the hill
' line (qVis%). Pass 2 (far->near, painter's algorithm) appends every
' polygon to one batch: ground band or tunnel slice, rumble strips, road,
' lane marks, then the segment's objects, cars, the player ship and a tunnel
' portal. RenderFrame draws the whole batch with a single POLYGON command.
'
' Performance: this file is the hot path. Vertex writes are inlined; a SUB
' call per polygon would cost more than the polygon. Only the rarer polygons
' (tunnels, portals, start line) go through Quad.
'
' Drawing the batch: the firmware's batched POLYGON (an array of vertex
' counts) does not draw on every build, so DetectDrawMode tries the batched
' forms at startup and FlushBatch uses the first that really draws:
'   0 one POLYGON call for the whole batch (fastest)
'   1 one TRIANGLE call, each polygon split into a fan of triangles
'   2 one POLYGON call per polygon (always works, slowest)
' ============================================================================

' Draw the current view into F.
SUB RenderScene
  IF fastMode% THEN
    RenderFast
  ELSE
    FRAMEBUFFER WRITE F
    DrawBackground
    RenderTrack
    FlushBatch
  END IF
END SUB

' Draw the polygon batch with the method DetectDrawMode chose.
SUB FlushBatch
  LOCAL i%, k%, v%, t%, n%, x0%, y0%
  IF np% = 0 THEN EXIT SUB
  SELECT CASE drawMode%
    CASE 0
      pn%(np%) = 0
      POLYGON pn%(), vx%(), vy%(), pc%(), pc%()
    CASE 1
      v% = 0
      t% = 0
      FOR i% = 0 TO np% - 1
        n% = pn%(i%)
        IF t% + n% - 2 >= MAX_TRI% THEN EXIT FOR
        x0% = vx%(v%)
        y0% = vy%(v%)
        FOR k% = v% + 1 TO v% + n% - 2
          tx1%(t%) = x0%
          ty1%(t%) = y0%
          tx2%(t%) = vx%(k%)
          ty2%(t%) = vy%(k%)
          tx3%(t%) = vx%(k% + 1)
          ty3%(t%) = vy%(k% + 1)
          tc%(t%) = pc%(i%)
          INC t%
        NEXT k%
        INC v%, n%
      NEXT i%
      ' all six -1 ends the batch
      tx1%(t%) = -1
      ty1%(t%) = -1
      tx2%(t%) = -1
      ty2%(t%) = -1
      tx3%(t%) = -1
      ty3%(t%) = -1
      TRIANGLE tx1%(), ty1%(), tx2%(), ty2%(), tx3%(), ty3%(), tc%(), tc%()
    CASE ELSE
      v% = 0
      FOR i% = 0 TO np% - 1
        n% = pn%(i%)
        FOR k% = 0 TO n% - 1
          p1x%(k%) = vx%(v% + k%)
          p1y%(k%) = vy%(v% + k%)
        NEXT k%
        POLYGON n%, p1x%(), p1y%(), pc%(i%), pc%(i%)
        INC v%, n%
      NEXT i%
  END SELECT
END SUB

' Find the fastest way of drawing the batch that works on this firmware:
' draw a test batch into F with each method (exactly as frames are drawn),
' copy it to the display and read it back. The test includes a polygon with
' off-screen corners, as real frames do.
SUB DetectDrawMode
  LOCAL m%, ok%
  FOR m% = 0 TO 1
    FRAMEBUFFER WRITE F
    CLS 0
    np% = 0
    nv% = 0
    Quad RGB(255, 0, 0), 20, 20, 60, 20, 60, 60, 20, 60
    Quad RGB(0, 255, 0), -500, 100, 800, 100, 800, 140, -500, 140
    drawMode% = m%
    FlushBatch
    FRAMEBUFFER COPY F, N
    FRAMEBUFFER WRITE N
    ok% = (PIXEL(40, 40) <> PIXEL(2, 230)) AND (PIXEL(160, 120) <> PIXEL(2, 230))
    IF ok% THEN EXIT FOR
    drawMode% = 2
  NEXT m%
  FRAMEBUFFER WRITE N
  CLS 0
  FRAMEBUFFER WRITE F
  CLS 0
  np% = 0
  nv% = 0
END SUB

' Draw and show one frame (the copy waits for frame blanking: no tearing).
SUB RenderFrame
  RenderScene
  FRAMEBUFFER COPY F, N, B
END SUB

' Append a 4-point polygon to the batch (clamped coordinates).
SUB Quad(c%, x1!, y1!, x2!, y2!, x3!, y3!, x4!, y4!)
  IF immMode% THEN
    ' fast renderer: draw now (two triangles)
    TRIANGLE x1!, y1!, x2!, y2!, x3!, y3!, c%, c%
    TRIANGLE x1!, y1!, x3!, y3!, x4!, y4!, c%, c%
    EXIT SUB
  END IF
  IF np% >= MAX_POLY% OR nv% + 4 > MAX_VERT% THEN EXIT SUB
  pn%(np%) = 4
  pc%(np%) = c%
  INC np%
  vx%(nv%) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, x1!))
  vy%(nv%) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, y1!))
  vx%(nv% + 1) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, x2!))
  vy%(nv% + 1) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, y2!))
  vx%(nv% + 2) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, x3!))
  vy%(nv% + 2) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, y3!))
  vx%(nv% + 3) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, x4!))
  vy%(nv% + 3) = MAX(-PIX_CLAMP%, MIN(PIX_CLAMP%, y4!))
  INC nv%, 4
END SUB

' Per-boundary tables for ProjectTrack (see globals.inc). Run after a track
' loads: every flag and height must be final.
SUB BuildProjTables
  LOCAL e%, s%, c1!, c2!
  FOR e% = 0 TO nSeg% + MAX_DD% + 1
    s% = e% MOD nSeg%
    xSeg%(e%) = s%
    xFlag%(e%) = sFlag%(s%)
    xY!(e%) = sY!(s%)
    xC1!(e%) = c1!
    xC2!(e%) = c2!
    INC c2!, c1!
    INC c1!, sCurve!(s%)
  NEXT e%
  FOR e% = 0 TO MAX_DD% + 1
    qIota!(e%) = e%
  NEXT e%
END SUB

' Project the boundaries ahead of the camera and decide segment visibility.
' Boundary i is i segments ahead of the camera's segment base%; all of them
' are projected at once with whole-array MATH:
'   sc = camDepth * HW / dz           dz = i * SEG_LEN - camOff
'   x  = C2(base+i) - C2(base) + i * (dx0 - C1(base))   road centre offset
'   qX = HW + sc * (x - camX * ROAD_W)     qY = HH - sc * (y - camY)
'   qW = sc * ROAD_W
' Only the crest test (a running minimum) is a BASIC loop.
SUB ProjectTrack(base%, camOff!)
  LOCAL i%, maxy%, b%
  b% = base% MOD nSeg%
  MEMORY COPY INTEGER PEEK(VARADDR xSeg%()) + b% * 8, PEEK(VARADDR qSeg%()), NQ%
  MEMORY COPY INTEGER PEEK(VARADDR xFlag%()) + b% * 8, PEEK(VARADDR qFlag%()), NQ%
  ' scale per boundary; the ones behind the near plane get 0
  MATH SCALE qIota!(), SEG_LEN!, qT1!()
  MATH ADD qT1!(), -camOff!, qT1!()
  IF qT1!(0) <= NEAR_Z! THEN qT1!(0) = 1
  MATH SET camDepth! * HW%, qS!()
  MATH C_DIV qS!(), qT1!(), qS!()
  i% = 0
  DO WHILE i% * SEG_LEN! - camOff! <= NEAR_Z!
    qS!(i%) = 0
    INC i%
  LOOP
  ' screen x of the road centre
  MEMORY COPY FLOAT PEEK(VARADDR xC2!()) + b% * 8, PEEK(VARADDR qT1!()), NQ%
  MATH SCALE qIota!(), -sCurve!(b%) * camOff! / SEG_LEN! - xC1!(b%), qT2!()
  MATH C_ADD qT1!(), qT2!(), qT1!()
  MATH ADD qT1!(), -xC2!(b%) - camX! * ROAD_W!, qT1!()
  MATH C_MUL qT1!(), qS!(), qT1!()
  MATH ADD qT1!(), HW%, qT1!()
  MATH CLAMP qT1!(), -PIX_CLAMP%, PIX_CLAMP%, qX%()
  ' screen y of the road surface
  MEMORY COPY FLOAT PEEK(VARADDR xY!()) + b% * 8, PEEK(VARADDR qT1!()), NQ%
  MATH ADD qT1!(), -camY!, qT1!()
  MATH C_MUL qT1!(), qS!(), qT1!()
  MATH SCALE qT1!(), -1, qT1!()
  MATH ADD qT1!(), HH%, qT1!()
  MATH CLAMP qT1!(), -PIX_CLAMP%, PIX_CLAMP%, qY%()
  ' road half-width in pixels
  MATH SCALE qS!(), ROAD_W!, qT1!()
  MATH CLAMP qT1!(), 0, PIX_CLAMP%, qW%()
  MATH SET 0, qVis%()
  MATH SET -1, qCar%()
  ' segment i-1 spans boundaries i-1 and i; it is visible if it is in a
  ' tunnel or rises above every nearer segment (maxy%, the crest line)
  maxy% = SH%
  FOR i% = 1 TO dd%
    qClip%(i% - 1) = maxy%
    IF qS!(i% - 1) > 0 THEN
      IF qFlag%(i% - 1) AND F_TUNNEL% THEN
        qVis%(i% - 1) = 1
        IF qY%(i%) < maxy% THEN maxy% = qY%(i%)
      ELSEIF qY%(i%) < qY%(i% - 1) AND qY%(i%) < maxy% THEN
        qVis%(i% - 1) = 1
        maxy% = qY%(i%)
      END IF
    END IF
  NEXT i%
  MergeRuns
END SUB

' Group visible segments into runs drawn as one slice of road/ground/tunnel:
' far away a segment is only a few pixels tall, so up to RUMBLE_LEN% of them
' with the same colour band and flags become one set of polygons. qRun%(i)
' is the run length at its far end i, 0 elsewhere (and for hidden segments).
SUB MergeRuns
  LOCAL i%, j%, k%, mx%, f%, a%
  i% = 0
  DO WHILE i% < dd%
    qRun%(i%) = 0
    IF qVis%(i%) = 0 OR qS!(i%) <= 0 THEN
      INC i%
    ELSE
      IF i% < MERGE2% THEN
        mx% = 1
      ELSEIF i% < MERGE3% THEN
        mx% = 2
      ELSE
        mx% = RUMBLE_LEN%
      END IF
      f% = qFlag%(i%) AND (F_TUNNEL% OR F_START%)
      ' start-line segments keep their own chequer row
      IF (f% AND F_START%) <> 0 THEN mx% = 1
      a% = (qSeg%(i%) \ RUMBLE_LEN%) AND 1
      j% = i% + 1
      DO WHILE j% < dd% AND j% - i% < mx%
        IF qVis%(j%) = 0 THEN EXIT DO
        IF (qFlag%(j%) AND (F_TUNNEL% OR F_START%)) <> f% THEN EXIT DO
        IF ((qSeg%(j%) \ RUMBLE_LEN%) AND 1) <> a% THEN EXIT DO
        INC j%
      LOOP
      FOR k% = i% TO j% - 2
        qRun%(k%) = 0
      NEXT k%
      qRun%(j% - 1) = j% - i%
      i% = j%
    END IF
  LOOP
END SUB

' Put each opponent on the visible segment it occupies (qCar% chains).
SUB PlaceCars(camOff!)
  LOCAL c%, dz!, i%
  FOR c% = 0 TO nCar% - 1
    dz! = cZ!(c%) - camZ!
    IF dz! < 0 THEN INC dz!, trackLen!
    i% = INT((dz! + camOff!) / SEG_LEN!)
    IF dz! > NEAR_Z! AND i% < dd% THEN
      carF!(c%) = (dz! + camOff!) / SEG_LEN! - i%
      carNx%(c%) = qCar%(i%)
      qCar%(i%) = c%
    END IF
  NEXT c%
END SUB

SUB RenderTrack
  LOCAL base%, camOff!, i%, s%, f%, alt%, k%, c%, o%, o1%, lanes%, ip%
  LOCAL ya%, yb%, xa!, xb!, wa!, wb!, ra!, rb!, la!, lb!, u!, fr!, yca!, ycb!, ex!
  LOCAL cRoad%, cRum%, cGnd%, pf!, n0%
  base% = INT(camZ! / SEG_LEN!)
  camOff! = camZ! - base% * SEG_LEN!
  ProjectTrack base%, camOff!
  PlaceCars camOff!
  ' segment holding the player ship, and how far into it
  pf! = (playerZ! + camOff!) / SEG_LEN!
  ip% = INT(pf!)
  INC pf!, -ip%
  lanes% = trackLanes%
  np% = 0
  nv% = 0
  FOR i% = dd% - 1 TO 0 STEP -1
    IF qS!(i%) > 0 THEN
      s% = qSeg%(i%)
      f% = qFlag%(i%)
      ya% = qY%(i%)
      yb% = qY%(i% + 1)
      xa! = qX%(i%)
      xb! = qX%(i% + 1)
      wa! = qW%(i%)
      wb! = qW%(i% + 1)
      IF qRun%(i%) > 0 AND np% < MAX_POLY% - 24 AND nv% < MAX_VERT% - 96 THEN
        ' this slice spans boundaries n0% (near) .. i%+1 (far)
        n0% = i% - qRun%(i%) + 1
        ya% = qY%(n0%)
        xa! = qX%(n0%)
        wa! = qW%(n0%)
        alt% = (s% \ RUMBLE_LEN%) AND 1
        IF alt% THEN
          cRoad% = kRoad1%
          cRum% = kRumble1%
          cGnd% = kGrass1%
        ELSE
          cRoad% = kRoad2%
          cRum% = kRumble2%
          cGnd% = kGrass2%
        END IF
        IF f% AND F_TUNNEL% THEN
          ' tunnel slice: floor, two walls, ceiling
          IF alt% THEN cGnd% = kFloor1% ELSE cGnd% = kFloor2%
          yca! = ya% - qS!(n0%) * TUN_H!
          ycb! = yb% - qS!(i% + 1) * TUN_H!
          Quad cGnd%, 0, yb%, SW%, yb%, SW%, ya%, 0, ya%
          IF alt% THEN c% = kWall1% ELSE c% = kWall2%
          Quad c%, xa! - TUN_W! * wa!, ya%, xb! - TUN_W! * wb!, yb%, xb! - TUN_W! * wb!, ycb!, xa! - TUN_W! * wa!, yca!
          Quad c%, xa! + TUN_W! * wa!, ya%, xb! + TUN_W! * wb!, yb%, xb! + TUN_W! * wb!, ycb!, xa! + TUN_W! * wa!, yca!
          IF alt% THEN c% = kCeil1% ELSE c% = kCeil2%
          Quad c%, xa! - TUN_W! * wa!, yca!, xa! + TUN_W! * wa!, yca!, xb! + TUN_W! * wb!, ycb!, xb! - TUN_W! * wb!, ycb!
        ELSE
          ' ground band (inlined)
          pn%(np%) = 4
          pc%(np%) = cGnd%
          INC np%
          vx%(nv%) = 0
          vy%(nv%) = yb%
          vx%(nv% + 1) = SW%
          vy%(nv% + 1) = yb%
          vx%(nv% + 2) = SW%
          vy%(nv% + 2) = ya%
          vx%(nv% + 3) = 0
          vy%(nv% + 3) = ya%
          INC nv%, 4
        END IF
        ' rumble strips and road (inlined): three trapezoids between ya and yb
        ra! = wa! * (1 + RUMBLE_W!)
        rb! = wb! * (1 + RUMBLE_W!)
        pn%(np%) = 4
        pc%(np%) = cRum%
        pn%(np% + 1) = 4
        pc%(np% + 1) = cRum%
        pn%(np% + 2) = 4
        pc%(np% + 2) = cRoad%
        INC np%, 3
        vx%(nv%) = xa! - ra!
        vy%(nv%) = ya%
        vx%(nv% + 1) = xa! - wa!
        vy%(nv% + 1) = ya%
        vx%(nv% + 2) = xb! - wb!
        vy%(nv% + 2) = yb%
        vx%(nv% + 3) = xb! - rb!
        vy%(nv% + 3) = yb%
        vx%(nv% + 4) = xa! + wa!
        vy%(nv% + 4) = ya%
        vx%(nv% + 5) = xa! + ra!
        vy%(nv% + 5) = ya%
        vx%(nv% + 6) = xb! + rb!
        vy%(nv% + 6) = yb%
        vx%(nv% + 7) = xb! + wb!
        vy%(nv% + 7) = yb%
        vx%(nv% + 8) = xa! - wa!
        vy%(nv% + 8) = ya%
        vx%(nv% + 9) = xa! + wa!
        vy%(nv% + 9) = ya%
        vx%(nv% + 10) = xb! + wb!
        vy%(nv% + 10) = yb%
        vx%(nv% + 11) = xb! - wb!
        vy%(nv% + 11) = yb%
        INC nv%, 12
        IF f% AND F_START% THEN
          ' chequered start line: 8 squares across, alternating per segment
          FOR k% = 0 TO 7
            IF ((k% + s%) AND 1) THEN c% = kStart1% ELSE c% = kStart2%
            la! = -1 + k% / 4
            lb! = la! + 0.25
            Quad c%, xa! + la! * wa!, ya%, xa! + lb! * wa!, ya%, xb! + lb! * wb!, yb%, xb! + la! * wb!, yb%
          NEXT k%
        ELSEIF alt% = 0 AND lanes% > 1 AND wa! > 6 THEN
          FOR k% = 1 TO lanes% - 1
            u! = -1 + 2 * k% / lanes%
            Quad kLane%, xa! + (u! - LANE_W!) * wa!, ya%, xa! + (u! + LANE_W!) * wa!, ya%, xb! + (u! + LANE_W!) * wb!, yb%, xb! + (u! - LANE_W!) * wb!, yb%
          NEXT k%
        END IF
        ' back to this segment's own near edge for objects and cars
        ya% = qY%(i%)
        xa! = qX%(i%)
        wa! = qW%(i%)
      END IF
      ' trackside objects at the segment's near edge (drawn even behind a
      ' crest: the nearer ground painted afterwards hides what it should)
      o% = sObj%(s%) AND 65535
      o1% = o% + (sObj%(s%) >> 16) - 1
      FOR k% = o% TO o1%
        IF f% AND F_TUNNEL% THEN
          IF ABS(oX!(k%)) < TUN_W! THEN EmitShape oShape%(k%), xa! + oX!(k%) * wa!, ya%, wa!, 0
        ELSE
          EmitShape oShape%(k%), xa! + oX!(k%) * wa!, ya%, wa!, 0
        END IF
      NEXT k%
      ' opponents on this segment
      c% = qCar%(i%)
      DO WHILE c% >= 0
        fr! = carF!(c%)
        u! = wa! + (wb! - wa!) * fr!
        EmitShape shRival%, xa! + (xb! - xa!) * fr! + cX!(c%) * u!, ya% + (yb% - ya%) * fr!, u!, carSlot%(c%)
        c% = carNx%(c%)
      LOOP
      ' the player ship
      IF i% = ip% THEN
        u! = wa! + (wb! - wa!) * pf!
        IF pBank% < 0 THEN
          k% = shShipL%
        ELSEIF pBank% > 0 THEN
          k% = shShipR%
        ELSE
          k% = shShipC%
        END IF
        EmitShape k%, xa! + (xb! - xa!) * pf! + pX! * u!, ya% + (yb% - ya%) * pf!, u!, kPlayer%
      END IF
      ' tunnel portal: a cliff face with the opening cut out, at the near edge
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
END SUB
