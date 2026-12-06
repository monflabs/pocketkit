; LFILES statement handler 04:FFF7 (LFILESST): print the file names (no printer -> silently nothing)
; Far call 04:FFF7h (-> 04:C649h), the handler of LFILES (token 3Bh).
; IX = argument text - 1; only 0Dh may follow (else Cy = 1, ERRCODE = 10h).
; PRTOPEN (BEB3h) first: without a printer LFILES ends at once with Cy = 0
; (04:C681h turns PRTOPEN's Cy = 1 into Cy = 0): no error is reported.
; With a printer, each file of the TXT/BAS list (DAT list if 77ABh bit 0)
; is sent as one PRTLINE (BDE1h) line from 7F10h:
; the 12-character "NAME    .EXT" + 0Dh; ON/BREAK (BRKCHK) stops the list.
; Here (no printer in the emulator): LFILES -> Cy = 0, ERRCODE = 0;
; LFILES X -> Cy = 1, ERRCODE = 10h.
; @expect mem 1F00 00 00 01 10
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        xor     a
        ld      (ERRCODE), a
        ld      ix, arg0-1
        FAR     V_LFILESST              ; LFILES
        ld      a, 0
        rla
        ld      (1F00h), a
        ld      a, (ERRCODE)
        ld      (1F01h), a
        ld      ix, argx-1
        FAR     V_LFILESST              ; LFILES X
        ld      a, 0
        rla
        ld      (1F02h), a
        ld      a, (ERRCODE)
        ld      (1F03h), a
        ret
arg0:   defb    0Dh
argx:   defm    "X", 0Dh
