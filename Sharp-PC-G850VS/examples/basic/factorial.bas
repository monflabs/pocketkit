' FACTORIAL: N! exactly, with all its digits: a long number kept in an array, 4 digits an element,
' multiplied by 2, 3, ... N like on paper. N up to 100 (158 digits). 0 ends.
' @type 30
' @type 0
' @expect text 0 "N (0 ENDS)? 30"
' @expect text 1 "30! ="
' @expect text 2 "265252859812191058636308"
' @expect text 3 "480000000"
10 CLS:DIM D(40)
20 INPUT "N (0 ENDS)? ";N:IF N=0 THEN END
30 IF N>100 THEN 20
40 D(0)=1:L=0
50 FOR K=2 TO N
60 C=0
70 FOR I=0 TO L
80 V=D(I)*K+C:C=INT (V/10000):D(I)=V-C*10000
90 NEXT I
100 IF C>0 THEN L=L+1:D(L)=C-INT (C/10000)*10000:C=INT (C/10000):GOTO 100
110 NEXT K
120 PRINT STR$ N;"! =":PRINT STR$ D(L);
130 FOR I=L-1 TO 0 STEP -1
140 PRINT RIGHT$ ("000"+STR$ D(I),4);
150 NEXT I
160 PRINT:GOTO 20
