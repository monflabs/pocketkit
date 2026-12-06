; Show the RAM layout seen by a program: read the area pointers kept by
; the ROM and print them in hex.  On build/user.ram (MON "USER1FFF", no
; files, no program, no variables) every area is empty, so each one is just
; its FFh marker byte.
;   (7FFEh) start of the file area   (7973h)/(7975h) TEXT start/end
;   (79E1h)/(79E3h) BASIC start/end  (79FCh) bottom of the variables
; Free memory = (79FCh) - (79E3h) - 1.
; @expect text 0 "USER  0100-1FFF"
; @expect text 1 "FILES 2000"
; @expect text 2 "TEXT  2019-201A"
; @expect text 3 "BASIC 201B-201C"
; @expect text 4 "VARS  7700"
; @expect text 5 "FREE  56E3"
        include "g850.inc"
        org     0100h

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR                  ; clear the screen
        ld      hl, labels
        ld      de, 0000h               ; row 0, column 0
lab:    push    de
        push    hl
        ld      b, 6
        call    PUTSTR                  ; one 6-character label
        pop     hl
        ld      bc, 6
        add     hl, bc                  ; next label
        pop     de
        inc     d                       ; next row
        ld      a, d
        cp      6
        jr      nz, lab

        ld      de, 0006h               ; row 0: USER area 0100 .. (7FFE)-1
        ld      hl, 0100h
        call    hex4
        ld      a, '-'
        call    putc
        ld      hl, (FILETOP)
        dec     hl
        call    hex4
        ld      de, 0106h               ; row 1: file area
        ld      hl, (FILETOP)
        call    hex4
        ld      de, 0206h               ; row 2: TEXT area
        ld      hl, (TEXTSTART)
        call    hex4
        ld      a, '-'
        call    putc
        ld      hl, (TEXTEND)
        call    hex4
        ld      de, 0306h               ; row 3: BASIC program
        ld      hl, (BASSTART)
        call    hex4
        ld      a, '-'
        call    putc
        ld      hl, (BASEND)
        call    hex4
        ld      de, 0406h               ; row 4: variables
        ld      hl, (VARBOTTOM)
        call    hex4
        ld      de, 0506h               ; row 5: free bytes
        ld      hl, (VARBOTTOM)
        ld      bc, (BASEND)
        scf
        sbc     hl, bc                  ; HL = (79FC) - (79E3) - 1
        call    hex4
        ret

; hex4: print HL as 4 hex digits at row D, column E; E advances.
hex4:   ld      a, h
        call    hex2
        ld      a, l
hex2:   push    af
        rrca
        rrca
        rrca
        rrca
        call    hex1
        pop     af
hex1:   and     0Fh
        add     a, 90h                  ; classic DAA trick: 0-15 -> '0'-'9','A'-'F'
        daa
        adc     a, 40h
        daa
putc:   push    hl
        push    de
        call    PUTCHR                  ; A = char, D = row, E = column
        pop     de
        pop     hl
        inc     e
        ret

labels: defm    "USER  FILES TEXT  BASIC VARS  FREE  "
