' ============================================================================
' bg.inc - background atlas (framebuffer "2") and per-frame sky + parallax.
'
' At track load each BG layer is drawn once into its own band of rows of
' buffer 2 (stacked from row 0), on colour 0 = transparent. Every layer is
' periodic over 320 px so FRAMEBUFFER WARPH can scroll it with wrap-around.
' Each frame: sky gradient (a BOX per band), far ground (one BOX), then one
' WARPH per layer that copies its band to its screen rows, shifted sideways.
' ============================================================================

SUB BuildAtlas
  LOCAL i%, src%
  FRAMEBUFFER WRITE 2
  CLS 0
  src% = 0
  FOR i% = 0 TO nBg% - 1
    bgSrc%(i%) = src%
    SeedRnd bgSeed%(i%)
    SELECT CASE bgKind%(i%)
      CASE 1
        BgRidge i%, 1
      CASE 2
        BgRidge i%, 0
      CASE 3
        BgCity i%
      CASE 4
        ' LOAD PNG picks the nearest RGB121 index; with a custom (HDMI)
        ' palette that index shows the track's colour, so PNG layers only
        ' look right on VGA or with matching colours.
        LOAD PNG bgFile$(i%), 0, src%, -1
    END SELECT
    src% = src% + bgH%(i%)
  NEXT i%
  FRAMEBUFFER WRITE F
  ' the fast renderer's road texture and sprites share the atlas
  BuildRoadTex
  BuildSprites
END SUB

' Mountain range (jag% = 1) or rolling hills (jag% = 0) with a rim of colour B.
SUB BgRidge(b%, jag%)
  LOCAL x%(42), y%(42), ctl!(8), i%, k%, t!, h!, top%, bandH%, ph1!, ph2!
  top% = bgSrc%(b%)
  bandH% = bgH%(b%)
  FOR k% = 0 TO 7
    ctl!(k%) = 0.35 + 0.65 * Rnd01!()
  NEXT k%
  ctl!(8) = ctl!(0)
  ph1! = Rnd01!() * 2 * PI
  ph2! = Rnd01!() * 2 * PI
  FOR i% = 0 TO 40
    IF jag% THEN
      k% = MIN(7, i% \ 5)
      t! = (i% - k% * 5) / 5
      h! = ctl!(k%) + (ctl!(k% + 1) - ctl!(k%)) * t!
      IF i% < 40 THEN h! = h! + (Rnd01!() - 0.5) * 0.18
    ELSE
      h! = 0.6 + 0.22 * SIN(i% * 2 * PI / 20 + ph1!) + 0.14 * SIN(i% * 5 * PI / 20 + ph2!)
    END IF
    h! = MAX(0.05, MIN(1, h!))
    x%(i%) = i% * 8
    y%(i%) = top% + bandH% - 1 - h! * (bandH% - 1)
  NEXT i%
  y%(40) = y%(0)
  x%(41) = 319
  y%(41) = top% + bandH% - 1
  x%(42) = 0
  y%(42) = top% + bandH% - 1
  ' rim: whole silhouette in colour B, then colour A two rows lower
  POLYGON 43, x%(), y%(), logDraw%(bgColB%(b%)), logDraw%(bgColB%(b%))
  FOR i% = 0 TO 40
    y%(i%) = MIN(top% + bandH% - 1, y%(i%) + 2)
  NEXT i%
  POLYGON 43, x%(), y%(), logDraw%(bgColA%(b%)), logDraw%(bgColA%(b%))
END SUB

' Skyline: random blocks in colour A with lit windows in colour B.
SUB BgCity(b%)
  LOCAL x%, w%, h%, top%, bot%, cA%, cB%, wx%, wy%
  top% = bgSrc%(b%)
  bot% = top% + bgH%(b%)
  cA% = logDraw%(bgColA%(b%))
  cB% = logDraw%(bgColB%(b%))
  x% = 0
  DO WHILE x% < 320
    w% = 8 + INT(Rnd01!() * 22)
    h% = (0.25 + 0.75 * Rnd01!()) * bgH%(b%)
    IF x% + w% > 320 THEN w% = 320 - x%
    BOX x%, bot% - h%, w%, h%, 0, cA%, cA%
    FOR wy% = bot% - h% + 3 TO bot% - 4 STEP 4
      FOR wx% = x% + 2 TO x% + w% - 3 STEP 3
        IF Rnd01!() < 0.3 THEN PIXEL wx%, wy%, cB%
      NEXT wx%
    NEXT wy%
    x% = x% + w% + INT(Rnd01!() * 3)
  LOOP
END SUB

' Sky, far ground and parallax layers into F (hot: a few array commands).
SUB DrawBackground
  LOCAL i%, x%
  ' one BOX per band: the array form of BOX does not draw into F on the
  ' user's firmware (like batched POLYGON), which left the sky unpainted
  FOR i% = 0 TO NSKY% - 1
    BOX 0, skyY%(i%), SW%, skyH%(i%), 0, skyC%(i%), skyC%(i%)
  NEXT i%
  BOX 0, HH%, SW%, SH% - HH%, 0, kFar%, kFar%
  FOR i% = 0 TO nBg% - 1
    x% = INT(-skyOff! * bgPar!(i%)) MOD SW%
    IF x% < 0 THEN x% = x% + SW%
    bgX%(0) = x%
    bgR%(0) = bgSrc%(i%)
    ' VERIFY: an empty 'edge' argument means "wrap", as when it is omitted.
    FRAMEBUFFER WARPH 2, F, bgX%(), bgH%(i%), bgDst%(i%), 0, , 0, bgR%()
  NEXT i%
END SUB
