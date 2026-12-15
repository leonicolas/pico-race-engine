' ============================================================================
' shapes.inc - vector shape library (shapes.dat) and EmitShape.
' Shapes are polygon lists in lateral units (1.0 = road half-width), y up,
' origin on the ground at the object's position. The format is in README.md
' (Shape file). The shape file names the ship shapes with a SHIPS line;
' SetShips can change them afterwards.
' ============================================================================

SUB LoadShapes(f$)
  LOCAL l$, cmd$, cur%, i%, nvt%, ang!, ca!, sa!, src%, p%, k%, x!, y!, c$
  LOCAL shipP$, shipL$, shipR$, shipV$
  curFile$ = f$
  curLineNo% = 0
  palOrigin% = 1
  cur% = -1
  nShape% = 0
  nSPoly% = 0
  nSVert% = 0
  OPEN f$ FOR INPUT AS #2
  DO WHILE NOT EOF(#2)
    LINE INPUT #2, l$
    INC curLineNo%
    SetLine l$
    IF curN% > 0 THEN
      cmd$ = UCASE$(Fld$(1))
      SELECT CASE cmd$
        CASE "SHIPS"
          NeedFields 5
          shipP$ = Fld$(2)
          shipL$ = Fld$(3)
          shipR$ = Fld$(4)
          shipV$ = Fld$(5)
        CASE "COLOR", "COLOUR"
          NeedFields 5
          PalSet Fld$(2), FldI%(3), FldI%(4), FldI%(5)
        CASE "SHAPE"
          NeedFields 4
          IF nShape% > MAX_SHAPE% THEN DataError "too many shapes"
          IF LEN(Fld$(2)) > 16 THEN DataError "shape name longer than 16 characters"
          cur% = nShape%
          INC nShape%
          shName$(cur%) = LCASE$(Fld$(2))
          SELECT CASE UCASE$(Fld$(3))
            CASE "DECO"
              shKind%(cur%) = K_DECO%
            CASE "SOLID"
              shKind%(cur%) = K_SOLID%
            CASE "BOOST"
              shKind%(cur%) = K_BOOST%
            CASE ELSE
              DataError "shape kind must be DECO, SOLID or BOOST"
          END SELECT
          shW!(cur%) = FldF!(4)
          shP0%(cur%) = nSPoly%
          shPN%(cur%) = 0
          shExt!(cur%) = 0
        CASE "POLY"
          IF cur% < 0 THEN DataError "POLY outside SHAPE"
          nvt% = (curN% - 2) \ 2
          IF nvt% < 3 OR (curN% AND 1) THEN DataError "POLY needs a colour and 3+ x,y pairs"
          IF nSPoly% > MAX_SPOLY% OR nSVert% + nvt% > MAX_SVERT% THEN DataError "shape table full"
          c$ = Fld$(2)
          IF UCASE$(c$) = "BODY" THEN
            spC%(nSPoly%) = -1
          ELSE
            spC%(nSPoly%) = PalSlot%(c$)
          END IF
          spN%(nSPoly%) = nvt%
          spV0%(nSPoly%) = nSVert%
          FOR i% = 0 TO nvt% - 1
            AddShapeVert cur%, FldF!(3 + i% * 2), FldF!(4 + i% * 2)
          NEXT i%
          INC nSPoly%
          INC shPN%(cur%)
        CASE "COPY"
          ' COPY, source, roll_degrees, pivot_y : copy another shape's polys rotated
          IF cur% < 0 THEN DataError "COPY outside SHAPE"
          NeedFields 4
          src% = ShapeId%(Fld$(2))
          ang! = RAD(FldF!(3))
          y! = FldF!(4)
          ca! = COS(ang!)
          sa! = SIN(ang!)
          FOR p% = shP0%(src%) TO shP0%(src%) + shPN%(src%) - 1
            IF nSPoly% > MAX_SPOLY% OR nSVert% + spN%(p%) > MAX_SVERT% THEN DataError "shape table full"
            spC%(nSPoly%) = spC%(p%)
            spN%(nSPoly%) = spN%(p%)
            spV0%(nSPoly%) = nSVert%
            FOR k% = spV0%(p%) TO spV0%(p%) + spN%(p%) - 1
              x! = svX!(k%)
              AddShapeVert cur%, x! * ca! - (svY!(k%) - y!) * sa!, y! + x! * sa! + (svY!(k%) - y!) * ca!
            NEXT k%
            INC nSPoly%
            INC shPN%(cur%)
          NEXT p%
        CASE "END"
          IF cur% >= 0 THEN
            IF shPN%(cur%) = 0 THEN DataError "shape " + shName$(cur%) + " has no polygons"
          END IF
          cur% = -1
        CASE ELSE
          DataError "unknown directive " + cmd$
      END SELECT
    END IF
  LOOP
  CLOSE #2
  ' names resolved at the end, so SHIPS may come before the shapes
  IF shipP$ = "" THEN DataError "no SHIPS line (player, left, right, rival shapes)"
  SetShips shipP$, shipL$, shipR$, shipV$
END SUB

' Which shapes are the ships: the player's (straight, banked left, banked
' right) and the opponents' (drawn in each opponent's colour where the
' shape uses BODY). LoadShapes sets them from the shape file's SHIPS line;
' a game may call this after EngineInit to switch ships, then UseTrack.
SUB SetShips(player$, playerL$, playerR$, rival$)
  shShipC% = ShapeId%(player$)
  shShipL% = ShapeId%(playerL$)
  shShipR% = ShapeId%(playerR$)
  shRival% = ShapeId%(rival$)
END SUB

SUB AddShapeVert(s%, x!, y!)
  svX!(nSVert%) = x!
  svY!(nSVert%) = y!
  IF ABS(x!) > shExt!(s%) THEN shExt!(s%) = ABS(x!)
  IF ABS(y!) > shExt!(s%) THEN shExt!(s%) = ABS(y!)
  INC nSVert%
END SUB

FUNCTION ShapeId%(n$)
  LOCAL i%, l$
  l$ = LCASE$(n$)
  FOR i% = 0 TO nShape% - 1
    IF shName$(i%) = l$ THEN
      ShapeId% = i%
      EXIT FUNCTION
    END IF
  NEXT i%
  DataError "unknown shape '" + n$ + "'"
END FUNCTION

' Append shape s at screen (ox, oy) scaled sc pixels per lateral unit to the
' polygon batch. body% (a drawable colour) replaces BODY-coloured polys;
' other polys hold a logical colour. Hot path: inlined loops.
SUB EmitShape(s%, atX!, atY!, sc!, body%)
  LOCAL p%, p1%, k%, n%, c%, v%, x0!, y0!, x1!, y1!, x2!, y2!
  IF sc! * shExt!(s%) < 1.5 OR sc! > 6000 THEN EXIT SUB
  p1% = shP0%(s%) + shPN%(s%) - 1
  IF sc! < LOD_SC! THEN p1% = shP0%(s%)
  FOR p% = shP0%(s%) TO p1%
    n% = spN%(p%)
    c% = spC%(p%)
    IF c% < 0 THEN c% = body% ELSE c% = logDraw%(c%)
    IF immMode% THEN
      ' fast renderer: draw now as a triangle fan, cut off at row clipY%
      v% = spV0%(p%)
      x0! = atX! + svX!(v%) * sc!
      y0! = MIN(clipY%, atY! - svY!(v%) * sc!)
      x1! = atX! + svX!(v% + 1) * sc!
      y1! = MIN(clipY%, atY! - svY!(v% + 1) * sc!)
      FOR k% = v% + 2 TO v% + n% - 1
        x2! = atX! + svX!(k%) * sc!
        y2! = MIN(clipY%, atY! - svY!(k%) * sc!)
        TRIANGLE x0!, y0!, x1!, y1!, x2!, y2!, c%, c%
        x1! = x2!
        y1! = y2!
      NEXT k%
    ELSE
      IF np% >= MAX_POLY% OR nv% + n% > MAX_VERT% THEN EXIT SUB
      pn%(np%) = n%
      pc%(np%) = c%
      INC np%
      FOR k% = spV0%(p%) TO spV0%(p%) + n% - 1
        vx%(nv%) = atX! + svX!(k%) * sc!
        vy%(nv%) = atY! - svY!(k%) * sc!
        INC nv%
      NEXT k%
    END IF
  NEXT p%
END SUB
