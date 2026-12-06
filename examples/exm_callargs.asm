; ARGINT / ARGUINT / ARGNUM / ARGSTR / ARGXY: arguments of BASIC CALL addr,...
; The program goes to the BASIC prompt; then this is typed in RUN mode:
;   CALL 259,-5,40000,A*2,"HI",(3,A)   (A = 7; 259 = 0103h = handler)
;   CALL 259,40000                     (40000 is out of range for ARGINT)
; Line 1: every argument is read, then ARGINT reports "no more" (Cy=1, Z=1).
; Line 2: ARGINT fails (Cy=1, Z=0, A=33h); CALLIX is not advanced, so BASIC
; then stops on ",40000" with an error, as for any bad statement.
; 1F00 x=-5  1F02 40000  1F04 len  1F06 3  1F08 7  1F0A A,F&41h (no more)
; 1F0C A,F&41h (error)  1F10 X = 14  1F20 "HI"
; @jump
; @setup w 78C8 0000700000000000
; @keys 13 09 29 29 1E 2D 35 3E 18 2F 35 18 34 24 24 24 24 18 09 37 2D 18 83 0E 31 83 18 46 2E 18 09 40 28 13 09 29 29 1E 2D 35 3E 18 34 24 24 24 24 28
; @expect halt
; @expect mem 1F00 FBFF 409C 0200 0300 0700 0041 3301
; @expect mem 1F10 0010140000000000
; @expect text 4 "ERROR 10"
; @expect mem 1F20 4849
        include "g850.inc"
        include "g850mac.inc"
        org     0100h
        jp      main

; ---- CALL 259,...  (0103h)
handler:
        ARGINT                  ; x
        jp      c, fail
        ld      (1F00h), hl
        ARGUINT                 ; unsigned
        ret     c
        ld      (1F02h), hl
        ARGNUM                  ; any number -> X
        ret     c
        STX     1F10h
        ARGSTR                  ; HL = text, B = length
        ret     c
        ld      a, b
        ld      (1F04h), a
        ld      de, 1F20h
        ld      c, b
        ld      b, 0
        ldir                    ; copy it before the next ARGxxx
        ARGXY                   ; (x,y)
        ret     c
        ld      (1F06h), hl
        ld      (1F08h), de
        ARGINT                  ; no more arguments: Cy = 1, Z = 1
        ld      hl, 1F0Ah
        jr      flags
fail:   ld      hl, 1F0Ch       ; first argument bad: Cy = 1, Z = 0, A = code
flags:  push    af
        ld      (hl), a
        inc     hl
        pop     bc              ; C = F
        ld      a, c
        and     41h             ; Z and Cy
        ld      (hl), a
        ret

main:   ld      hl, 1F00h       ; clear the result area
        ld      de, 1F01h
        ld      bc, 2Fh
        ld      (hl), 0
        ldir
        TOBASIC
