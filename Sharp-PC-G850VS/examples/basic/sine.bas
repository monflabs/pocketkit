' SINE: SIN (solid) and COS (every other dot) from 0 to 360 degrees across the screen, 2.5
' degrees a dot, with the X axis. A key ends the program.
' @max 8000000
' @expect pixel 36 4 1
' @expect pixel 108 44 1
' @expect pixel 72 44 1
' @expect pixel 100 24 1
' @expect pixel 36 44 0
10 CLS:DEGREE
20 LINE (0,24)-(143,24)
30 FOR X=0 TO 143
40 A=X*2.5
50 PSET (X,24-INT (20*SIN A+.5))
60 IF X-INT (X/2)*2=0 THEN PSET (X,24-INT (20*COS A+.5))
70 NEXT X
80 IF INKEY$="" THEN 80
90 CLS:END
