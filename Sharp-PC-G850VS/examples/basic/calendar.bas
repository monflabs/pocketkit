' CALENDAR: a month's calendar, the weekday of the 1st by Zeller's congruence. Type the year and the
' month; a key ends it. By BALLOON | FU-SEN, MIT licence (lines 1-3; LICENSES/fu-sen.txt), from
' https://gist.github.com/fu-sen/7274264 . Changed here: the prompts YEAR and MONTH were in
' half-width katakana, which a pocket source (ASCII) cannot hold.
' @type 2026
' @type 12
' @max 10000000
' @expect text 0 "SunMonTueWedThuFriSat"
' @expect text 1 "        1  2  3  4  5"
' @expect text 5 " 27 28 29 30 31"
1 ' Calendar | SHARP POCKET COMPUTER PC-E200 / G series BASIC
2 ' Copyright (c) 2006-2009 BALLOON | FU-SEN
3 ' The MIT License (MIT) - https://mit.balloon.net.eu.org/#2006-2009
100 DIM D(12)
110 INPUT "YEAR = ";Y
120 INPUT "MONTH = ";M
130 FOR I=1 TO 12:READ D(I):NEXT I
140 IF Y MOD 4=0 AND (Y MOD 100<>0 OR Y MOD 400=0 ) LET D(2)=D(2)+1
150 IF M<3 LET Y=Y-1:M=M+12
160 O = INT (Y+ INT (Y/4)- INT (Y/100)+ INT (Y/400)+ INT ((13*M+8)/5)+1) MOD 7
170 IF M>12 LET M=M-12
180 CLS :LOCATE 0,0
190 PRINT "SunMonTueWedThuFriSat"
200 IF O>0 FOR I=1 TO O:PRINT "   ";:NEXT I
210 I=O:FOR J=1 TO D(M)
220 PRINT USING "###";J;
230 I=I+1:IF I=7 PRINT :I=0
240 NEXT J
250 IF INKEY$ ="" GOTO 250
260 DATA 31,28,31,30,31,30
270 DATA 31,31,30,31,30,31
