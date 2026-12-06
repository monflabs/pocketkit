; RAM hooks. At cold start the ROM puts RET (C9h) at 78F7h, 78FAh, 78FDh.
;  78FDh is called at the start of every GETKEY (BCFDh) call;
;  78FAh is called by KEY2ASC (BE56h) with A = key code; the code it
;        returns in A is the one converted (so a hook can remap keys);
;  78F7h is jumped to by INKEY when 78F0h bit 5 (key input from the
;        serial port) is set.
; Here a 78FAh hook turns the 'A' key (09h) into 'S' (0Ah).
; Always put RET back before returning to BASIC.
; @keys 09
; @expect reg a 53
; @expect mem 78FA C9
        include "g850.inc"
        org     0100h
        ld      a, 0C3h         ; JP remap
        ld      (78FAh), a
        ld      hl, remap
        ld      (78FBh), hl
        call    GETCHR          ; key 'A' -> hook -> 'S'
        push    af
        ld      a, 0C9h         ; remove the hook
        ld      (78FAh), a
        pop     af
        ret
remap:  cp      09h             ; A = key code; keep all other registers
        ret     nz
        ld      a, 0Ah          ; key code of 'S'
        ret
