\ The operator comes after its numbers: 7 2 - is 7 minus 2.

: MAIN ( -- )
  ." 7 + 2 = " 7 2 + . CR
  ." 7 - 2 = " 7 2 - . CR
  ." 7 * 2 = " 7 2 * . CR
  ." 7 / 2 = " 7 2 / . ." and " 7 2 MOD . ." is left" CR
  ." (1 + 2) * (3 + 4) = " 1 2 + 3 4 + * . CR
  ." 15 % of 2000 = " 2000 15 100 */ . CR          \ 2000 * 15 / 100, without overflow
  ." 255 in hex is " HEX 255 . DECIMAL CR
  ." the smaller of 3 and 8 is " 3 8 MIN . CR ;
