\ BREAK is checked on backward branches: an endless loop ends with THROW -28.
\ setup brk 1
\ expect text 0 "GO CAUGHT"
: SPIN BEGIN AGAIN ;
: MAIN ." GO " ['] SPIN CATCH -28 = IF ." CAUGHT" THEN ;
