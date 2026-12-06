; Error returns of the RAM-disk file routines (all: Cy=1, code in A).
; FOPEN/FCLOSE/FEOF/FLOF return BASIC error codes (also in 7F34h);
; FGETC/FPUTC/FPEEKC return small driver codes instead:
;   0Ah file not open   0Bh wrong mode   0Ch file full   0Dh bad number
;   07h read past the end of a full file without a 1Ah mark
; Each result is stored as two bytes: carry (01) and A.
; @setup w 2019 FC4441544120202020444154000000000026000000000100000000000000000000001A000000FFFFFFFF
; @setup w 7973 3F204020
; @setup w 79E1 41204220
; @expect mem 7000 0194 010A 0185 0186 010B 010C 010D 0000
        include "g850.inc"
        org     0100h

        ld      ix, 7000h
        ld      hl, nofile              ; 1: unknown file -> 94 file not found
        ld      bc, 0200h + F_IN
        call    FOPEN
        call    save
        ld      a, 'X'                  ; 2: write to #2 before opening -> 0Ah
        ld      b, 2
        call    FPUTC
        call    save
        ld      b, 2                    ; 3: FEOF on a file that is not open -> 85
        call    FEOF
        call    save
        ld      hl, name                ; open DATA.DAT (capacity 4) for output
        ld      bc, 0200h + F_OUT
        call    FOPEN
        ld      hl, name                ; 4: open it again as #3 -> 86 in use
        ld      bc, 0300h + F_IN
        call    FOPEN
        call    save
        ld      b, 2                    ; 5: read from an output file -> 0Bh
        call    FGETC
        call    save
        ld      b, 4                    ; fill it: 3 bytes fit (4th is the 1Ah)
fill:   push    bc
        ld      a, '*'
        ld      b, 2
        call    FPUTC
        pop     bc
        djnz    fill                    ; 6: the 4th FPUTC fails -> 0Ch full
        call    save
        ld      a, 'X'                  ; 7: file number 4 -> 0Dh
        ld      b, 4
        call    FPUTC
        call    save
        ld      b, 2
        call    FCLOSE                  ; 8: close is fine
        jr      save

save:   ld      (ix+1), a
        ld      a, 0
        rla
        ld      (ix+0), a
        inc     ix
        inc     ix
        or      a
        ret

name:   defm    "DATA    DAT"
nofile: defm    "NONE    DAT"
