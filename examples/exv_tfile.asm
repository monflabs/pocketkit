; Two RAM-disk helpers of bank 0Fh used by the file menus of bank 04h.
; 0F:FFD0h (D6D0h) formats a file's data size for the file list: HL = file
; header + 0Ch (just after the extension), DE = output - 1. The size is the
; 3-byte value at header + 11h (word) and + 13h (high byte) minus the 22h-byte
; header. It writes 5 decimal digits at DE+1..DE+5 with up to 4 leading zeros
; turned into spaces, and (quirk) the last digit again at DE+6. 100000 or more
; gives "999999". IX is kept; AF, BC, DE, HL are destroyed.
; 0F:FFCDh (D762h) tests the selected file (header address in 7911h): Z = 1
; when its "bytes used" (+16h..+18h) is exactly 1, i.e. a DAT file holding only
; the 1Ah end mark (the file loader skips "FILE OVERWRITE OK?" then).
; Header at 1F80h: total size 0122h -> 256 data bytes; used = 1.
; @setup w 1F91 220100
; @setup w 1F96 010000
; @expect mem 1F41 202032353636
; @expect mem 1F50 01
        include "g850.inc"
        include "g850mac.inc"
        org     0100h


        ld      hl, 1F80h + 0Ch
        ld      de, 1F40h       ; text goes to 1F41h
        FAR     V_FSIZESTR

        ld      hl, 1F80h
        ld      (SELHDR), hl    ; 7911h: the "selected file"
        FAR     V_DATEMPTY
        ld      a, 0
        jr      nz, st
        inc     a
st:     ld      (1F50h), a      ; 1 = empty
        ret
