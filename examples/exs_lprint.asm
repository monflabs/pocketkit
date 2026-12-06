; Printer helpers of BASIC LPRINT/LLIST, run without a printer (the emulator has none).
; LPRLINE (BD75h): print the text at 7C00h (ends with 0Dh) in 24-character lines via
;   PRTLINE; continuation lines start with 2 spaces. BREAK between lines stops it.
; PRTLIST (BDFFh): detokenise the program line at 7D00h into 7C00h, then print it the
;   same way but without the indent (LLIST of one line). IX and IY are destroyed.
; LPRSTR (BD4Bh): PRTLINE (24 characters at 7F10h; HL and B are ignored) with codes
;   10h-1Fh translated through the table 01:E6E2h.
; PRTFLUSH (BE05h): print and clear the LPRINT buffer 7938h (length 796Bh, 0 = do
;   nothing). The buffer is cleared even when printing fails, and Cy is always 0.
; PNPTOGGLE (BE74h): the P<->NP key: PRTOPEN, then clear 7904h bit 6 (PRINT = LPRINT)
;   if set, else set it only if the printer answered (79BDh bit 2); redraw the symbols.
; HDCOPY (BBA4h): screen hard copy (SHIFT+0 / SHIFT+1 in WAITK, A = 0 / 1). Only with
;   port 60h mode 0, no 11-pin I/O open and IN (1Fh) = 05h; otherwise it returns at once.
; No printer: LPRLINE, PRTLIST and LPRSTR return Cy = 1 with 7F34h = 84h.
; @expect mem 1F00 01 84 01 84 01 84 00 84 00 00 00 00 00
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, text
        ld      de, INBUF
        ld      bc, 6
        ldir
        call    LPRLINE                 ; "HELLO"
        call    log
        ld      ix, cmd-1
        ld      iy, TOKBUF-1
        call    TOKENIZE                ; 7D00h = tokenised "PRINT 1"
        call    PRTLIST
        call    log
        call    LPRSTR
        call    log
        ld      a, 3                    ; LPRINT buffer "ABC"
        ld      (796Bh), a
        ld      hl, 4241h
        ld      (7938h), hl
        call    PRTFLUSH
        call    log                     ; Cy = 0 although nothing was printed
        ld      a, (796Bh)
        ld      (1F08h), a              ; buffer emptied
        ld      hl, 7904h
        set     6, (hl)                 ; PRINT = LPRINT on
        call    PNPTOGGLE               ; -> off
        ld      a, 0
        rla
        ld      (1F0Ah), a              ; flags are not meaningful here
        ld      a, (7904h)
        and     40h
        ld      (1F0Bh), a              ; bit 6 cleared
        call    PNPTOGGLE               ; no printer: stays off
        ld      a, (7904h)
        and     40h
        ld      (1F0Ch), a
        ld      a, 0
        ld      (1F09h), a
        ret
log:    ld      a, 0                    ; store Cy and 7F34h at (logp), advance
        rla
        ld      hl, (logp)
        ld      (hl), a
        inc     hl
        ld      a, (ERRCODE)
        ld      (hl), a
        inc     hl
        ld      (logp), hl
        ret
logp:   defw    1F00h
text:   defm    "HELLO", 0Dh
cmd:    defm    "PRINT 1", 0Dh
