; LCOPY statement handler (0F:FFDFh): copy BASIC program lines.
; LCOPY start,end,target copies the lines start..end to new lines numbered
; target + (n - start), inserted in order; GOTO targets are not adjusted.
; Called like the graphics handlers: IX = byte before the ASCII arguments, 0Dh
; at the end. It runs only in PRO mode (7902h bit 5, else error 12h), so this
; example sets the bit around the calls. Other errors: 40h start/end line not
; found, 41h target + range above FEFFh, 43h a line already exists in the
; target range, 44h start > end, 60h out of memory, 10h syntax. After a copy
; it runs CLRRUNFL and IORESET. A password (79D9h bit 4) or an empty program
; makes it skip the statement without error.
; Program: 10 A=5 / 20 PRINT A / 30 GOTO 10. LCOPY 10,20,100 adds 100 A=5
; and 110 PRINT A. Errors at 1F00: RUN mode, 30,10,200 and 10,20,25.
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect mem 2033 006404413D350D006E04FE60410DFF
; @expect mem 79E3 4120
; @expect mem 1F00 124443
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      ix, a1 - 1      ; RUN mode (7902h = 40h): error 12h
        FAR     V_LCOPYST
        ld      a, (ERRCODE)
        ld      (1F00h), a

        ld      hl, 7902h
        set     5, (hl)         ; pretend PRO mode
        ld      ix, a1 - 1
        FAR     V_LCOPYST
        jr      c, done
        ld      ix, a2 - 1      ; start > end
        FAR     V_LCOPYST
        ld      a, (ERRCODE)
        ld      (1F01h), a
        ld      ix, a3 - 1      ; 25..35 would contain line 30
        FAR     V_LCOPYST
        ld      a, (ERRCODE)
        ld      (1F02h), a
done:   ld      hl, 7902h
        res     5, (hl)
        ret

a1:     defb    "10,20,100", 0Dh
a2:     defb    "30,10,200", 0Dh
a3:     defb    "10,20,25", 0Dh
