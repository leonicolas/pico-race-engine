' ============================================================================
' util.inc - data-file line parsing, easing, seeded random numbers.
' ============================================================================

' Remove leading/trailing spaces and tabs.
FUNCTION Trim$(s$)
  LOCAL a%, b%
  a% = 1
  b% = LEN(s$)
  DO WHILE a% <= b%
    IF MID$(s$, a%, 1) <> " " AND MID$(s$, a%, 1) <> CHR$(9) THEN EXIT DO
    INC a%
  LOOP
  DO WHILE b% >= a%
    IF MID$(s$, b%, 1) <> " " AND MID$(s$, b%, 1) <> CHR$(9) THEN EXIT DO
    INC b%, -1
  LOOP
  Trim$ = MID$(s$, a%, b% - a% + 1)
END FUNCTION

' Make l$ the current data line: strip the ' comment, count the comma fields.
' curN% = 0 for a blank/comment line.
SUB SetLine(l$)
  LOCAL p%, i%
  p% = INSTR(l$, "'")
  IF p% > 0 THEN
    curLine$ = Trim$(LEFT$(l$, p% - 1))
  ELSE
    curLine$ = Trim$(l$)
  END IF
  IF curLine$ = "" THEN
    curN% = 0
  ELSE
    curN% = 1
    FOR i% = 1 TO LEN(curLine$)
      IF MID$(curLine$, i%, 1) = "," THEN INC curN%
    NEXT i%
  END IF
END SUB

' Field n (1-based) of the current line, trimmed.
FUNCTION Fld$(n%)
  IF n% > curN% THEN
    Fld$ = ""
  ELSE
    Fld$ = Trim$(FIELD$(curLine$, n%, ","))
  END IF
END FUNCTION

FUNCTION FldF!(n%)
  FldF! = VAL(Fld$(n%))
END FUNCTION

FUNCTION FldI%(n%)
  FldI% = INT(VAL(Fld$(n%)))
END FUNCTION

' Stop with a message that names the data file and line.
SUB DataError(m$)
  ERROR curFile$ + " line " + STR$(curLineNo%) + ": " + m$
END SUB

' Require at least n fields on the current line.
SUB NeedFields(n%)
  IF curN% < n% THEN DataError UCASE$(Fld$(1)) + " needs " + STR$(n% - 1) + " values"
END SUB

FUNCTION EaseIn!(a!, b!, p!)
  EaseIn! = a! + (b! - a!) * p! * p!
END FUNCTION

FUNCTION EaseInOut!(a!, b!, p!)
  EaseInOut! = a! + (b! - a!) * (0.5 - COS(p! * PI) / 2)
END FUNCTION

' Deterministic PRNG (RND is hardware-random on the RP2350, so it can't be seeded).
SUB SeedRnd(s%)
  rngState% = (s% * 7919 + 13) AND &H7FFFFFFF
END SUB

FUNCTION Rnd01!()
  rngState% = (rngState% * 1103515245 + 12345) AND &H7FFFFFFF
  Rnd01! = rngState% / 2147483648
END FUNCTION

' Lap/race time as m:ss.t
FUNCTION FmtTime$(t!)
  LOCAL m%, s!
  m% = INT(t! / 60)
  s! = t! - m% * 60
  FmtTime$ = STR$(m%) + ":" + STR$(INT(s!), 2, 0, "0") + "." + STR$(INT((s! - INT(s!)) * 10))
END FUNCTION

FUNCTION Ordinal$(n%)
  SELECT CASE n%
    CASE 1
      Ordinal$ = "1ST"
    CASE 2
      Ordinal$ = "2ND"
    CASE 3
      Ordinal$ = "3RD"
    CASE ELSE
      Ordinal$ = STR$(n%) + "TH"
  END SELECT
END FUNCTION
