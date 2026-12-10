' HANOI: the towers of Hanoi, 4 disks from the left peg to the right one, drawn and moved on the
' screen. BASIC's GOSUB has no local variables, so the recursion is a stack of its own: each entry
' is "move NN disks from peg A to peg C, by way of B". A key ends the program.
' @max 30000000
' @expect text 0 "DONE IN 15 MOVES"
' @expect pixel 102 41 1
' @expect pixel 138 41 1
' @expect pixel 6 41 0
' @expect pixel 72 30 1
10 CLS:N=4:DIM P(2,4),T(2),SN(20),SA(20),SB(20),SC(20)
20 LINE (0,44)-(143,44)
30 FOR I=0 TO 2:LINE (24+48*I,14)-(24+48*I,43):NEXT I
40 FOR K=N TO 1 STEP -1:Q=0:V=N-K:P(0,V)=K:Z=1:GOSUB 300:NEXT K
50 T(0)=N:M=0
100 SP=1:SN(1)=N:SA(1)=0:SB(1)=1:SC(1)=2
110 IF SP=0 THEN 200
120 NN=SN(SP):A=SA(SP):B=SB(SP):C=SC(SP):SP=SP-1
130 IF NN=1 THEN GOSUB 250:GOTO 110
140 SP=SP+1:SN(SP)=NN-1:SA(SP)=B:SB(SP)=A:SC(SP)=C
150 SP=SP+1:SN(SP)=1:SA(SP)=A:SB(SP)=B:SC(SP)=C
160 SP=SP+1:SN(SP)=NN-1:SA(SP)=A:SB(SP)=C:SC(SP)=B:GOTO 110
200 LOCATE 0,0:PRINT "DONE IN ";STR$ M;" MOVES";
210 IF INKEY$="" THEN 210
220 CLS:END
250 T(A)=T(A)-1:K=P(A,T(A)):Q=A:V=T(A):Z=0:GOSUB 300
260 Q=C:V=T(C):P(C,V)=K:Z=1:GOSUB 300:T(C)=T(C)+1
270 M=M+1:LOCATE 0,0:PRINT "MOVE ";STR$ M;" ";
280 RETURN
300 X=24+48*Q:Y=40-5*V:W=3+4*K
310 IF Z THEN LINE (X-W,Y)-(X+W,Y+3),S,&HFFFF,BF:RETURN
320 LINE (X-W,Y)-(X+W,Y+3),R,&HFFFF,BF:LINE (X,Y)-(X,Y+3):RETURN
