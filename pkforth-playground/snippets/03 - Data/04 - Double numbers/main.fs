\ A number with a point is a double: two cells, for numbers that one cell cannot hold.

: .MONEY ( d -- )                       \ an amount in cents
  <#  # #  '.' HOLD  #S  '$' HOLD  #> TYPE ;

: SIXTIETHS ( d -- d' )                 \ two digits of minutes or seconds, and a colon
  #  6 BASE !  #  DECIMAL  ':' HOLD ;

: .TIME ( d -- )                        \ an amount in seconds
  <#  SIXTIETHS SIXTIETHS  #S  #> TYPE ;

: MAIN ( -- )
  1000000. D. CR
  1000000. 234567. D+ D. CR
  30000 30000 M* D. CR                  \ one cell times one cell
  1000000. 22 7 M*/ D. CR               \ a double times 22 / 7
  1234567. .MONEY CR
  86399. .TIME CR ;
