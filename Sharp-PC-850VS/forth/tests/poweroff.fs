\ POWER-OFF does not return: rt850 ends in HALT, with the resume marker 5Ah at 7F20h.
\ expect halt
\ expect mem 7F20 5AA5
: MAIN  POWER-OFF ;
