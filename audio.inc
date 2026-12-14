' ============================================================================
' audio.inc - music and sound effects through the MOD player.
'
' Sound effects are samples inside the MOD file, played with PLAY MODSAMPLE
' on top of the music; that only works while a MOD file is playing. So with
' music switched off the engine plays sfxFile$ instead: the same samples
' with a silent song. The game names both files (musicFile$, sfxFile$);
' without them it runs silently.
'
' Samples: 5 engine loop, 6 crash, 7 boost, 8 beep, 9 go (all 16 kHz).
' Effect channels: 1 engine (looped), 2 crash/scrape, 3 boost, 4 beeps.
' VERIFY: MODSAMPLE channels mix over the song rather than stealing its
' channels, and a long POLYGON batch does not starve the 12 ms mix buffer.
' ============================================================================

SUB AudioStart
  LOCAL f$
  audOn% = 0
  audEngine% = 0
  IF optMusic% AND musicFile$ <> "" THEN f$ = musicFile$ ELSE f$ = sfxFile$
  IF f$ = "" THEN EXIT SUB
  IF MM.INFO(EXISTS FILE f$) <> 1 THEN f$ = sfxFile$
  IF f$ = "" THEN EXIT SUB
  IF MM.INFO(EXISTS FILE f$) <> 1 THEN EXIT SUB
  PLAY MODFILE f$
  audOn% = 1
END SUB

SUB AudioStop
  IF audOn% THEN PLAY STOP
  audOn% = 0
  audEngine% = 0
END SUB

' Engine pitch and volume follow the speed; tunnel-wall scraping.
SUB AudioUpdate
  LOCAL r%, v%
  IF audOn% = 0 THEN EXIT SUB
  r% = 9000 + pSpd! / maxSpd! * 26000
  v% = 22 + pSpd! / maxSpd! * 18
  IF audEngine% = 0 THEN
    PLAY MODSAMPLE 5, 1, v%, r%, 0, LOOP
    audEngine% = 1
  ELSE
    PLAY MODSAMPLE CHANGE 1, v%, r%
  END IF
  IF pWall! > 0 AND pSpd! > 1000 THEN
    PLAY MODSAMPLE 6, 2, 20, 9000
    pWall! = 0
  END IF
END SUB

' One-shot effects: 1 countdown beep, 2 crash, 3 boost, 4 go.
SUB Sfx(n%)
  IF audOn% = 0 THEN EXIT SUB
  SELECT CASE n%
    CASE 1
      PLAY MODSAMPLE 8, 4, 50
    CASE 2
      PLAY MODSAMPLE 6, 2, 60
    CASE 3
      PLAY MODSAMPLE 7, 3, 55
    CASE 4
      PLAY MODSAMPLE 9, 4, 60
  END SELECT
END SUB

' Menu click (only when a MOD is playing).
SUB MenuBeep
  IF audOn% THEN PLAY MODSAMPLE 8, 4, 30, 24000
END SUB
