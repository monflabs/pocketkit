' LINES: a box, its diagonals and a circle, with LINE and CIRCLE; it then loops, so that the drawing
' stays on the screen (BREAK stops it). The test looks at the screen after 2000000h T-states.
' @max 2000000
' @expect pixel 0 0 1
' @expect pixel 143 47 1
' @expect pixel 72 24 1
' @expect pixel 72 4 1
' @expect pixel 10 20 0
10 CLS
20 LINE (0,0)-(143,47),S,&HFFFF,B
30 LINE (0,0)-(143,47)
40 LINE (0,47)-(143,0)
50 CIRCLE (72,24),20
60 GOTO 60
