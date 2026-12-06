; POKE, PIOSET, PIOPUT and PASS statement handlers (bank 0Eh) run on an ASCII argument text.
; Like the graphics statements (chapter 3.9), each handler takes IX = the byte
; before its arguments (plain ASCII, ended by 0Dh) and returns Cy = 1 with the
; BASIC error code in ERRCODE (7F34h) on error. GSTMT (g850mac.inc) does this.
; - POKE (0E:FF91h): address, then one or more byte values. Bytes aimed at
;   8000h-FFFFh (ROM) are skipped without error, the address still advances.
; - PIOSET (0E:FFBBh): OUT 62h = 0, then OUT 61h = n (11-pin PIO direction).
; - PIOPUT (0E:FFB8h): needs the PIO opened (78E5h bit 4) and port 60h in
;   PIO mode, else error 85h (not open) or 72h (wrong mode).
; - PASS (0E:FF8Eh): error 14h when there is no BASIC program (no other
;   PASS test here: a password would lock the emulator snapshot's program area).
; Errors are collected at 1F10h: POKE without a value, PIOPUT, PASS.
; @expect mem 1F00 0102034142
; @expect mem 1F10 108514
; @expect out 61
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        GSTMT   V_POKEST, "&H1F00,1,2,3"
        ret     c
        GSTMT   V_POKEST, "7939,&H41,66"    ; decimal 7939 = 1F03h
        ret     c
        GSTMT   V_POKEST, "&HC000,1,2"      ; ROM: ignored, no error
        ret     c

        GSTMT   V_POKEST, "&H1F00"          ; no value: syntax error
        ld      a, (ERRCODE)
        ld      (1F10h), a                  ; 10h

        GSTMT   V_PIOSETST, "&H0F"          ; bits 0-3 out, 4-7 in
        ret     c

        GSTMT   V_PIOPUTST, "5"             ; PIO not opened
        ld      a, (ERRCODE)
        ld      (1F11h), a                  ; 85h

        GSTMT   V_PASSST, "X"           ; no program: checked before the text
        ld      a, (ERRCODE)
        ld      (1F12h), a                  ; 14h
        ret
