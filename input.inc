' ============================================================================
' input.inc - USB keyboard + USB/Bluetooth gamepad -> normalised controls.
'
' Race:  steer = arrows / d-pad / left stick, accelerate = Up / Space /
'        pad A(cross) or R2, brake = Down / Z / pad B(circle) or L2,
'        pause = Esc / P / pad Start.
' Menus: arrows / d-pad, OK = Enter / Space / pad A, back = Esc / pad B.
' ...P% variables are 1 only on the frame a button goes down.
' ============================================================================

CONST PAD_DEAD% = 40            ' stick dead zone around the centre (0-255 scale)

SUB InputInit
  padCh% = 0
  padCheckT! = 0
  FindPad
  inUp% = 1
  inDown% = 1
  inLeft% = 1
  inRight% = 1
  inOK% = 1
  inBack% = 1
  inPause% = 1
END SUB

' Look for a gamepad on USB channels 3 and 4 (codes 128-132 and 135;
' 133/134 are touch screens).
' VERIFY: Bluetooth pads may report on other channels.
SUB FindPad
  LOCAL ch%, k%
  padCh% = 0
  FOR ch% = 3 TO 4
    k% = MM.INFO(USB ch%)
    IF (k% >= 128 AND k% <= 132) OR k% = 135 THEN
      padCh% = ch%
      EXIT SUB
    END IF
  NEXT ch%
END SUB

SUB ReadInput
  LOCAL n%, i%, k%, b%, lx%, up%, dn%, lf%, rt%, ok%, bk%, ps%, acc%, brk%
  ' keyboard: every key that is held down
  n% = KEYDOWN(0)
  FOR i% = 1 TO n%
    k% = KEYDOWN(i%)
    SELECT CASE k%
      CASE 128
        up% = 1
      CASE 129
        dn% = 1
      CASE 130
        lf% = 1
      CASE 131
        rt% = 1
      CASE 13, 10
        ok% = 1
      CASE 32
        ok% = 1
        acc% = 1
      CASE 27
        bk% = 1
        ps% = 1
      CASE 112, 80
        ps% = 1
      CASE 122, 90
        brk% = 1
      CASE 120, 88
        acc% = 1
    END SELECT
  NEXT i%
  ' gamepad (re-detected every 2 seconds so it can be plugged in late)
  IF TIMER > padCheckT! THEN
    FindPad
    padCheckT! = TIMER + 2000
  END IF
  inSteer! = rt% - lf%
  IF padCh% THEN
    b% = DEVICE(GAMEPAD padCh%, B)
    IF b% AND (1 << 7) THEN up% = 1
    IF b% AND (1 << 5) THEN dn% = 1
    IF b% AND (1 << 8) THEN lf% = 1
    IF b% AND (1 << 6) THEN rt% = 1
    IF b% AND (1 << 13) THEN
      ok% = 1
      acc% = 1
    END IF
    IF b% AND (1 << 9) THEN acc% = 1
    IF b% AND (1 << 11) THEN
      bk% = 1
      brk% = 1
    END IF
    IF b% AND (1 << 14) THEN brk% = 1
    IF b% AND (1 << 1) THEN ps% = 1
    ' VERIFY: stick range assumed 0-255 with 128 at the centre.
    lx% = DEVICE(GAMEPAD padCh%, LX) - 128
    IF ABS(lx%) > PAD_DEAD% THEN inSteer! = MAX(-1, MIN(1, (lx% - SGN(lx%) * PAD_DEAD%) / (127 - PAD_DEAD%)))
    IF b% AND (1 << 8) THEN inSteer! = -1
    IF b% AND (1 << 6) THEN inSteer! = 1
  END IF
  inAcc% = acc% OR up%
  inBrk% = brk% OR dn%
  ' edges for menus
  inUpP% = up% AND NOT inUp%
  inDownP% = dn% AND NOT inDown%
  inLeftP% = lf% AND NOT inLeft%
  inRightP% = rt% AND NOT inRight%
  inOKP% = ok% AND NOT inOK%
  inBackP% = bk% AND NOT inBack%
  inPauseP% = ps% AND NOT inPause%
  inUp% = up%
  inDown% = dn%
  inLeft% = lf%
  inRight% = rt%
  inOK% = ok%
  inBack% = bk%
  inPause% = ps%
END SUB
