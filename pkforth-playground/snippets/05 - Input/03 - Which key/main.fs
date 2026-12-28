\ The code of each key, until Return.

: SHOW ( char -- )
  DUP 5 .R ."  $" DUP HEX 0 <# # # #> TYPE DECIMAL
  DUP BL 127 WITHIN IF ."   " EMIT ELSE DROP THEN CR ;

: MAIN ( -- )
  ." Press some keys, then Return." CR
  BEGIN KEY DUP 13 <> WHILE SHOW REPEAT DROP
  ." Bye" CR ;
