;! provides: rt_dlo rt_dhi
;! needs:
; The data stack of the plain 6502 machine: its low bytes in page 2, its high bytes in page 3,
; indexed by X (the stack grows down, X = 0 when it is empty: 256 cells).
rt_dlo: .equ    $0200
rt_dhi: .equ    $0300
