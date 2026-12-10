' BOUNCE: a ball bounces in a box, with a beep on each wall (a higher one on the top and bottom).
' A key ends the program.
' @max 20000000
' @expect beeps
' @expect pixel 0 0 1
' @expect pixel 143 47 1
' @expect pixel 70 0 1
10 CLS:LINE (0,0)-(143,47),S,&HFFFF,B
20 X=10:Y=10:DX=2:DY=1
30 PSET (X,Y)
40 IF INKEY$<>"" THEN CLS:END
50 PRESET (X,Y)
60 X=X+DX:Y=Y+DY
70 IF X<2 OR X>141 THEN DX=-DX:X=X+2*DX:BEEP 1,100,20
80 IF Y<2 OR Y>45 THEN DY=-DY:Y=Y+2*DY:BEEP 1,60,20
90 GOTO 30
