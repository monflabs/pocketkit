' MELODY: the start of Beethoven's Ode to Joy, with BEEP. BEEP's tone goes from 0 (about 7 kHz) to
' 255 (about 230 Hz); 60650/F-9 gives roughly the tone of frequency F. Each note is shown as it plays.
' @expect beeps
' @expect text 0 "ODE TO JOY"
' The notes wrap at 24 characters, so the last three are on the next row.
' @expect text 2 "E E F G G F E D C C D E"
' @expect text 3 "E D D"
10 CLS:PRINT "ODE TO JOY":PRINT
20 DIM F(7):DIM N$(7)*1
30 FOR I=1 TO 7:READ N$(I),F(I):NEXT I
40 DATA C,523,D,587,E,659,F,698,G,784,A,880,B,988
50 RESTORE 100
60 READ K,D:IF K=0 THEN 90
70 PRINT N$(K);" ";:BEEP 1,INT (60650/F(K)-9),D
80 GOTO 60
90 PRINT:END
100 DATA 3,300,3,300,4,300,5,300,5,300,4,300,3,300,2,300
110 DATA 1,300,1,300,2,300,3,300,3,450,2,150,2,600,0,0
