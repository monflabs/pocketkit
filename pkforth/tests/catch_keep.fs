\ CATCH around a word that throws (T6 = ABORT). Such a word must not keep its return
\ address on the data stack (class keep): CATCH's xt call puts it on the TOS cell, and
\ THROW reads the TOS back from that cell. Before the fix this printed "11 740 1".
\ expect text 0 "11 2 1"
: T6 ABORT ;
: C6 CATCH >R R@ -1 = IF 11 ELSE R@ -2 = IF 12 ELSE R@ -13 = IF 13 THEN THEN THEN R> DROP ;
: MAIN 1 2 ['] T6 C6 . . . ;
