; Degrees-minutes-seconds conversions through the bank-02 vectors FEE3/FEE6/FEE9/FF04.
; 02:FEE3 DMS2DEG: X = dd.mmss -> decimal degrees, no flag test (raw core of DEG).
; 02:FEE6 DEG2DMS: X = decimal degrees -> dd.mmss (raw core of DMS$/DMS).
; 02:FF04 = DEG function (02:C0F9), 02:FEE9 = DMS function (02:C11B). DMS only
; sets the DMS flag (sign-nibble bit 2) on a plain value; DEG of a flagged value
; just clears the flag. All packed; the result keeps 12 digits (not rounded).
; Here: DMS2DEG 30.5230 = 30.875, DEG2DMS -30.875 = -30.5230,
;       DMS 2.5 -> 2.5 flagged (byte 1 = 04h), DEG of that -> 2.5 unflagged.
; @expect mem 1F00 0010308750000000
; @expect mem 1F08 0018305230000000
; @expect mem 1F10 0004250000000000
; @expect mem 1F18 0000250000000000
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, n1
        call    getx
        FAR     V_DMS2DEG
        ld      de, 1F00h
        call    putx
        ld      hl, n2
        call    getx
        FAR     V_DEG2DMS
        ld      de, 1F08h
        call    putx
        ld      hl, n3
        call    getx
        FAR     V_DMSFN
        ld      de, 1F10h
        call    putx
        FAR     V_DEGFN
        ld      de, 1F18h
        jr      putx

getx:   ld      de, REG_X       ; X = 8 bytes at HL
        ld      bc, 8
        ldir
        ret
putx:   ld      hl, REG_X       ; 8 bytes at DE = X
        ld      bc, 8
        ldir
        ret

n1:     defb    00h, 10h, 30h, 52h, 30h, 00h, 00h, 00h  ; 30.5230
n2:     defb    00h, 18h, 30h, 87h, 50h, 00h, 00h, 00h  ; -30.875
n3:     defb    00h, 00h, 25h, 00h, 00h, 00h, 00h, 00h  ; 2.5
