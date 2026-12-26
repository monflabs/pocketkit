;! provides: rt_dlo rt_dhi
;! needs:
; The data stack of a C64 program, in the free RAM at C000h-CFFFh: its low bytes at C000h,
; its high bytes at C100h, indexed by X (the stack grows down, X = 0 when it is empty: 256
; cells). PAD is at C200h, the TIB at C300h, the frames of recursive words below D000h
; (src/platform.c).
rt_dlo: .equ    $C000
rt_dhi: .equ    $C100
