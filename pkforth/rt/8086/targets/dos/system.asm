;! provides: rt_pad rt_tib
;! needs:
; PAD and the TIB of a DOS program, after its own bytes: the stacks are at the end of the segment.
rt_pad: equ     forth_end               ; 256 bytes
rt_tib: equ     forth_end+256           ; 128 bytes
