\ c1 c2 OR IF and c1 c2 AND IF, with c1 a flag (-1 or 0) and c2 a condition in the flags,
\ jump on c2's flags (v_flag_branch); with c1 not a flag, the byte form is used. Conditions
\ in Z, carry and sign, and signed compares; every combination and value is folded into a
\ hash, computed in Python.
\ expect text 0 "-21822"
\ expect cells=24 text 0 "699074"
\ expect cells=32 text 0 "-2146784574"
VARIABLE H  VARIABLE X  VARIABLE Y
CREATE VALS -300 , -2 , -1 , 0 , 1 , 2 , 255 , 256 , 300 ,
: R, ( flag -- ) 1 AND H @ 2* XOR 7 + H ! ;
: C1 X @ 0= Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C2 X @ 0= Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C3 X @ 0= Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C4 X @ 0= Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C5 X @ 0= Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C6 X @ 0= Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ 0= Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C7 X @ 0< Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C8 X @ 0< Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C9 X @ 0< Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C10 X @ 0< Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C11 X @ 0< Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C12 X @ 0< Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ 0< Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C13 X @ 5 < Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C14 X @ 5 < Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C15 X @ 5 < Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C16 X @ 5 < Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C17 X @ 5 < Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C18 X @ 5 < Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ 5 < Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C19 X @ 2 = Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C20 X @ 2 = Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C21 X @ 2 = Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C22 X @ 2 = Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C23 X @ 2 = Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C24 X @ 2 = Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ 2 = Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C25 X @ 10 U< Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C26 X @ 10 U< Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C27 X @ 10 U< Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C28 X @ 10 U< Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C29 X @ 10 U< Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C30 X @ 10 U< Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ 10 U< Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C31 X @ -1 > Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C32 X @ -1 > Y @ 0< OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ 0< AND IF 1 ELSE 0 THEN R, ;
: C33 X @ -1 > Y @ 5 < OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ 5 < AND IF 1 ELSE 0 THEN R, ;
: C34 X @ -1 > Y @ 2 = OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ 2 = AND IF 1 ELSE 0 THEN R, ;
: C35 X @ -1 > Y @ 10 U< OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ 10 U< AND IF 1 ELSE 0 THEN R, ;
: C36 X @ -1 > Y @ -1 > OR IF 1 ELSE 0 THEN R,  X @ -1 > Y @ -1 > AND IF 1 ELSE 0 THEN R, ;
: C37 X @ Y @ OVER 0= SWAP 3 < OR IF 1 ELSE 0 THEN R, DROP ;
: C38 X @ DUP 0< SWAP ABS 2 = AND IF 1 ELSE 0 THEN R, ;
: C39 X @ Y @ 0= OR IF 1 ELSE 0 THEN R,  X @ Y @ 0= AND IF 1 ELSE 0 THEN R, ;
: C40 0 X @ BEGIN DUP 0> OVER 50 < AND WHILE 7 + SWAP 1+ SWAP REPEAT DROP R, ;
: C41 0 X @ BEGIN SWAP 1+ SWAP 3 + DUP 40 > OVER 0= OR UNTIL DROP R, ;
: ALL C1 C2 C3 C4 C5 C6 C7 C8 C9 C10 C11 C12 C13 C14 C15 C16 C17 C18 C19 C20 C21 C22 C23 C24 C25 C26 C27 C28 C29 C30 C31 C32 C33 C34 C35 C36 C37 C38 C39 C40 C41 ;
: MAIN  0 H !  9 0 DO 9 0 DO  VALS J CELLS + @ X !  VALS I CELLS + @ Y !  ALL  LOOP LOOP  H @ . CR ;
