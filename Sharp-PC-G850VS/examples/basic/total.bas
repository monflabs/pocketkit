' TOTAL: adds the numbers typed until 0, then prints how many and their total.
' @type 12
' @type 30
' @type 0
' @expect text 3 "2 NUMBERS, TOTAL 42"
10 CLS:N=0:T=0
20 INPUT "NUMBER (0 ENDS)? ";X
30 IF X=0 THEN 60
40 N=N+1:T=T+X
50 GOTO 20
60 PRINT STR$ N;" NUMBERS, TOTAL ";STR$ T
70 END
