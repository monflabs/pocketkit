' PRIMES: the primes below 100, by trial division. A FOR loop always runs once, so 2 and 3 skip it.
' The output wraps at 24 characters, so the third row starts with the 1 of 61.
' @expect text 0 "2 3 5 7 11 13 17 19 23 2"
' @expect text 2 "1 67 71 73 79 83 89 97"
10 CLS
20 FOR N=2 TO 99
25 IF N<4 THEN 60
30 FOR D=2 TO SQR N
40 IF N-INT (N/D)*D=0 THEN 70
50 NEXT D
60 PRINT STR$ N;" ";
70 NEXT N
80 END
