' BASE: a whole number in hexadecimal (with HEX$) and in binary (by dividing by 2). 0 ends.
' A plain string variable holds 16 characters at most: B$(0), from DIM, holds 40.
' @type 2026
' @type 0
' @expect text 0 "NUMBER (0 ENDS)? 2026"
' @expect text 1 "HEX: &H7EA"
' @expect text 2 "BIN: 11111101010"
10 CLS:DIM B$(0)*40
20 INPUT "NUMBER (0 ENDS)? ";X
30 IF X=0 THEN END
40 X=INT ABS X:B$(0)="":Y=X
50 B$(0)=STR$ (Y-INT (Y/2)*2)+B$(0):Y=INT (Y/2)
60 IF Y>0 THEN 50
70 PRINT "HEX: &H";HEX$ X
80 PRINT "BIN: ";B$(0)
90 GOTO 20
