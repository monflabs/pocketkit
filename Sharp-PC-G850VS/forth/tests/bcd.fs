\ BASIC's numbers on the B-stack: literals, the operators (through BASIC's own APPLYOP), the
\ functions, the angle unit, comparisons (rounded to 10 digits, as BASIC), S>B B>S, STR>B, the
\ stack words, and B. printing as BASIC does. The data stack is untouched (the 7 of L5).
\ bfuzz.py checks the same words against BASIC's EVAL on random expressions.
\ expect text 0 "3.375 3.333333333 1024"
\ expect text 1 "1.414213562 0 -2"
\ expect text 2 "-1234 32767 -32768"
\ expect text 3 "-3 -2 0.5 1"
\ expect text 4 "-1 0 -1 -1 -1"
\ expect text 5 "12.5 62 7"
: L0  B# 1.5 B# 2.25 B* B.  B# 10 B# 3 B/ B.  B# 2 B# 10 B^ B. ;
: L1  B# 2 BSQR B.  B# 1 B# 3 B/ B# 3 B* B# 1 B- B.  B# -17 B# 5 BMOD B. ;
: L2  -1234 S>B B.  32767 S>B B.  -32768 S>B B. ;
: L3  B# -2.7 BDUP BINT B. B>S .  DEGREE B# 30 BSIN B.  RADIAN B# 0 BCOS B. ;
: L4  B# 1 B# 2 B< .  B# 1 B# 2 B> .  BPI B# 3.141592654 B= .  B# -0 B0= .  B# -1E-99 B0< . ;
: L5  7 S" 12.5" STR>B B.  S" &H1F" STR>B BDUP BOVER B+ BSWAP BDROP B. . ;
: MAIN  PAGE L0 CR L1 CR L2 CR L3 CR L4 CR L5 ;
