; EDCLRLN (BFDCh): clear the editable part of the current input line (the ROM's CLS in INPUT).
; Fills 7C00h+(7927h) .. 7C00h+(7925h) with 0Dh, sets cursor 7924h and end 7925h to the
; first editable index 7927h, rebuilds the row table 7913h+, blanks the old text on the
; screen and redraws the cursor. With 7927h = 0 (as left by INPROMPT) it prints the
; INPUT prompt "?" at the line start (792Bh) instead of "<" or ">". All bank-0 code, no
; bank needed. Destroys AF, BC, DE, HL.
; INPSTART (BB71h) is INPROMPT with the prompt "<" (TEXT-mode style); used here.
; Here: type HELLO, EDCLRLN, then type AB: the buffer holds "AB" only.
; @keys 0E 04 29 29 32 09 15
; @expect mem 7C00 41420D0D0D0D
; @expect mem 1F00 00 00
; @expect text 0 "AB_"
        include "g850.inc"
        org     0100h

        ld      a, 0FFh
        ld      (7923h), a              ; input line on row 0
        call    INPSTART                ; like INPROMPT, prompt "<"
        ld      b, 5
        call    typeb                   ; HELLO
        call    EDCLRLN
        ld      a, (7924h)
        ld      (1F00h), a              ; cursor index 0
        ld      a, (7925h)
        ld      (1F01h), a              ; end index 0
        ld      b, 2                    ; AB
typeb:  push    bc
        call    EDGETKEY
        call    EDKEY
        pop     bc
        djnz    typeb
        ret
