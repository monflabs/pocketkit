; Print a text on the CE-126P style printer: 01:FFC7 (E5DAh).
; IX = text - 1, ended by 0Dh. The text is cut into 24-character lines: each
; is copied to 7F10h, padded with spaces and sent with PRTLINE (BDE1h). With
; 79DAh bit 7 set, continuation lines start with two spaces (LPRLINE does it
; for INBUF). BREAK between lines sets 7F35h bit 5 and stops. The RUN-mode
; key loop (00:AA77h) uses it to echo a calculation when PRINT=LPRINT
; (7904h bit 6). Without a printer PRTLINE fails: Cy = 1, ERRCODE = 84h,
; and the first 24-character line stays in 7F10h.
; @expect mem 7F10 48 45 4C 4C 4F 20 50 52 49 4E 54 45 52 20 4C 49 4E 45 20 4F 4E 45 2E 2E
; @expect mem 1F00 01 84
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, text-1
        FAR     V_LPRTEXT
        sbc     a, a
        and     1
        ld      (1F00h), a              ; 01: Cy = 1 (no printer)
        ld      a, (ERRCODE)
        ld      (1F01h), a              ; 84h printer error
        or      a
        ret

text:   defm    "HELLO PRINTER LINE ONE..AND A SECOND LINE"
        defb    0Dh
