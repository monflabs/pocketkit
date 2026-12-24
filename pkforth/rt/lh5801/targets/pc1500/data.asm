;! provides: rt_dstack rt_rstack rt_rstack_top rt_pad rt_tib
;! needs:
; The PC-1500's areas, inside the program: its CPU stack (7800h-784Fh) is too small for a
; Forth return stack, and its RAM has no free area of its own.
rt_dstack:      .block      128             ; the data stack (U), growing up: 64 cells
rt_rstack:      .block      191             ; the return stack (S), growing down
rt_rstack_top:  .block      1
rt_pad:         .block      84              ; PAD
rt_tib:         .block      80              ; TIB
