;! provides: rt_exec_de
;! needs:
; EXECUTE: call the execution token in DE (TOS in HL, the rest of the stack at SP).
rt_exec_de:
        push    de
        ret
