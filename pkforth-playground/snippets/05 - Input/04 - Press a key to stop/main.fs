\ KEY? tells whether a key has been typed, and does not wait for one.

: MAIN ( -- )
  ." Press a key to stop." CR
  0 BEGIN
    1+  13 EMIT DUP U.                  \ 13: back to the start of the line
  KEY? UNTIL
  CR ." Stopped by " KEY . CR DROP ;
