; PRTCLRBUF (BE29h): empty the LPRINT line buffer without printing it.
; The buffer is 24 bytes at 7938h, its length is in 796Bh. Here it is filled
; with 25 'A's (7938h-7950h) and length 5; PRTCLRBUF writes 24 spaces,
; sets the length to 0 and clears bits 0-2 of 797Dh. 7950h is not touched.
; It keeps C and DE; B = 0 and HL = 796Bh afterwards.
; @expect mem 7938 202020202020202020202020202020202020202020202020
; @expect mem 7950 41
; @expect mem 796B 00
; @expect mem 797D F8
; @expect reg c 34
; @expect reg de 5678
; @expect reg hl 796B
        include "g850.inc"
        org     0100h

        ld      hl, 7938h
        ld      de, 7939h
        ld      bc, 24
        ld      (hl), 'A'
        ldir                    ; 25 x 'A' at 7938h-7950h
        ld      a, 5
        ld      (796Bh), a      ; buffer length
        ld      a, 0FFh
        ld      (797Dh), a
        ld      bc, 1234h
        ld      de, 5678h
        call    PRTCLRBUF
        ret
