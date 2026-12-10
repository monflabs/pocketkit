' QUADRATIC: the roots of A*X^2+B*X+C=0: two real roots, a double root, or two complex ones.
' A=0 ends. The screen keeps 6 rows, so the test checks the last of its three equations:
' X^2+2X+5 (X=-1 +- 2 I), X^2-3X+2 (X1=2  X2=1), then 2X^2+4X+2.
' @type 1
' @type 2
' @type 5
' @type 1
' @type -3
' @type 2
' @type 2
' @type 4
' @type 2
' @type 0
' @expect text 0 "A? 2"
' @expect text 3 "X=-1 (DOUBLE)"
10 CLS
20 INPUT "A? ";A:IF A=0 THEN END
30 INPUT "B? ";B,"C? ";C
40 D=B*B-4*A*C
50 IF D<0 THEN 90
60 IF D=0 THEN PRINT "X=";STR$ (-B/(2*A));" (DOUBLE)":GOTO 20
70 R=SQR D:PRINT "X1=";STR$ ((-B+R)/(2*A));"  X2=";STR$ ((-B-R)/(2*A))
80 GOTO 20
90 PRINT "X=";STR$ (-B/(2*A));" +- ";STR$ (SQR (-D)/(2*A));" I"
100 GOTO 20
