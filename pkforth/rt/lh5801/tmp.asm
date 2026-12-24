;! provides: rt_t rt_d rt_v rt_sd rt_sq rt_fn rt_sgn
;! needs:
; Scratch memory of the runtime routines (the LH5801 has few registers).
rt_t:   ds      8                       ; any routine's
rt_d:   ds      4                       ; the dividend or product of rt_udiv32 and rt_umul32
rt_v:   ds      2                       ; their divisor or multiplicand
rt_sd:  ds      1                       ; signs, for the signed division and multiplication
rt_sq:  ds      1
rt_fn:  ds      2
rt_sgn: ds      1
