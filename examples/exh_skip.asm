; Skip over tokenised BASIC text: SKIPSTMT (BF2Bh) and SKIPLINE (BF79h).
; Both start at IX+1 (IX = the byte already consumed) and return IX = HL =
; the byte BEFORE the terminator, A = the terminator, Z = 1.
; SKIPSTMT stops at ':' outside quotes or at 0Dh; SKIPLINE (and SKIPEOL,
; BBD7h, the same code) stops only at 0Dh.  Both step over FEh xx keyword
; tokens and 1Fh hi lo line references, so operand bytes equal to 0Dh,
; 3Ah or 22h do not stop them.  SKIPSTMT counts quotes in C.
; The line below is  A$="X:Y":GOTO 3386:PRINT  (3386 = 0D3Ah, stored by the
; editor as 1F 0D 3A - two bytes that would look like terminators).
; Results at 1F00h (offset of IX from the start of the text, then A):
;   1F00  07 3A   SKIPSTMT from the start: IX on the closing quote
;   1F02  0D 3A   SKIPSTMT after that ':':  IX on the last byte of 1F 0D 3A
;   1F04  10 0D   SKIPLINE from the start:  IX on FE 60's 60 (before 0Dh)
;   1F06  10 0D   SKIPEOL, same
; @expect mem 1F00 073A 0D3A 100D 100D
; @expect reg z 1
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      ix, line-1
        call    SKIPSTMT                ; first statement
        ld      hl, 1F00h
        call    store
        inc     ix                      ; IX on the ':' -> next statement
        call    SKIPSTMT
        ld      hl, 1F02h
        call    store
        ld      ix, line-1
        call    SKIPLINE                ; whole line
        ld      hl, 1F04h
        call    store
        ld      ix, line-1
        call    SKIPEOL
        ld      hl, 1F06h
        ; fall through

; store: (HL) = IX - line, (HL+1) = A.  Keeps IX and the flags.
store:  push    af
        push    ix
        pop     de
        ld      (hl), e                 ; low byte is enough: line is short
        push    hl
        ld      hl, line
        ex      de, hl
        or      a
        sbc     hl, de                  ; HL = IX - line
        ex      de, hl
        pop     hl
        ld      (hl), e
        inc     hl
        pop     af
        ld      (hl), a
        ret

line:   defb    'A', '$', '=', '"', 'X', ':', 'Y', '"'          ; 00-07
        defb    ':', 0FEh, 2Bh, 1Fh, 0Dh, 3Ah                   ; 08-0D  :GOTO 3386
        defb    ':', 0FEh, 60h, 0Dh                             ; 0E-11  :PRINT
