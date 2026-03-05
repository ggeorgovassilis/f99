' FPSAVG.BAS
' Computes average FPS and average min-FPS directly from F99.LOG
' using lines like: FPS: <avg> (min: <min>, max: <max>)

logFile$ = "F99.LOG"

ON ERROR GOTO OpenError
OPEN logFile$ FOR INPUT AS #1
ON ERROR GOTO 0

DO WHILE NOT EOF(1)
    LINE INPUT #1, line$
    pFps% = INSTR(UCASE$(line$), "FPS:")
    IF pFps% > 0 THEN
        pMin% = INSTR(UCASE$(line$), "MIN:")
        IF pMin% > 0 THEN
            fpsText$ = MID$(line$, pFps% + 4)
            minText$ = MID$(line$, pMin% + 4)

            sumAvg# = sumAvg# + VAL(fpsText$)
            sumMin# = sumMin# + VAL(minText$)
            n& = n& + 1
        END IF
    END IF
LOOP

CLOSE #1

IF n& = 0 THEN
    PRINT "Average FPS (avg, min): n/a n/a"
    END
END IF

PRINT "Average FPS (avg, min): ";
PRINT LTRIM$(STR$(sumAvg# / n&)); " "; LTRIM$(STR$(sumMin# / n&))
END

OpenError:
PRINT "Error: input file not found: "; logFile$
END
