\ The keyboard: ACCEPT with BS and CLS, KEY? and GETKEY, INKEY while a key is down and after,
\ BRK in a loop and in KEY (THROW -28), KEY-CLEAR.
\ setup run 200
\ setup key a b c bs d
\ setup key exe
\ setup run 100
\ setup key x y cls z exe
\ setup run 100
\ setup key q
\ setup run 100
\ setup hold left
\ setup run 200
\ setup release
\ setup run 200
\ setup key brk
\ setup run 200
\ setup key brk
\ setup run 200
\ setup key up
\ setup run 100
\ expect text 0 "abd|z|113 0"
\ expect text 1 "29 0"
\ expect text 2 "-28 -28 30"
CREATE B 20 ALLOT
: SPIN BEGIN AGAIN ;
: WAIT KEY DROP ;
CREATE FIRST 20 ALLOT
: MAIN
  PAGE B 20 ACCEPT >R B FIRST R@ CMOVE R>
  B 20 ACCEPT PAGE SWAP FIRST SWAP TYPE [CHAR] | EMIT B SWAP TYPE [CHAR] | EMIT
  BEGIN KEY? UNTIL GETKEY . KEY? . CR KEY-CLEAR
  BEGIN INKEY ?DUP UNTIL . BEGIN INKEY 0= UNTIL INKEY . CR
  ['] SPIN CATCH . ['] WAIT CATCH . KEY-CLEAR KEY . CR ;
