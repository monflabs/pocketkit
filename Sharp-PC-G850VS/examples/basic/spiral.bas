' SPIRAL: an Archimedean spiral, R = A*T, plotted with PSET; a key ends it. By Mike Hogsett, MIT
' licence (LICENSES/mcgrude.txt), ARCHI.BAS from https://github.com/McGrude/sharp-pc-g850v-programs .
' Changed here: line 40 was PI = 3.141593, a syntax error (PI is BASIC's own), and is RADIAN now:
' the machine starts in degrees, and COS(T) and SIN(T) take T in radians.
' The licence of this program:
' MIT License
'
' Copyright (c) 2025 Mike Hogsett
'
' Permission is hereby granted, free of charge, to any person obtaining a copy
' of this software and associated documentation files (the "Software"), to deal
' in the Software without restriction, including without limitation the rights
' to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
' copies of the Software, and to permit persons to whom the Software is
' furnished to do so, subject to the following conditions:
'
' The above copyright notice and this permission notice shall be included in all
' copies or substantial portions of the Software.
'
' THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
' IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
' FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
' AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
' LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
' OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
' SOFTWARE.
' @max 60000000
' @expect pixel 72 24 1
' @expect pixel 66 1 1
' @expect pixel 0 0 0
' @expect pixel 140 24 0
10 REM Archimedes Spiral
20 REM PC-G850V version
30 CLS
40 RADIAN
50 A = 0.1
60 REM Screen center and scale
70 CX = 72
80 CY = 24
90 SC = 5
100 REM Draw spiral
110 FOR T = 0 TO 16 * PI STEP 0.1
120   R = A * T
130   X = R * COS(T)
140   Y = R * SIN(T)
150   REM Convert to screen coordinates
160   SX = INT(CX + X * SC)
170   SY = INT(CY - Y * SC)
180   REM Check bounds and plot
190   IF SX >= 0 AND SX <= 143 AND SY >= 0 AND SY <= 47 THEN PSET (SX, SY)
200 NEXT T
210 REM Wait for keypress
220 IF INKEY$ = "" THEN GOTO 220
230 END
