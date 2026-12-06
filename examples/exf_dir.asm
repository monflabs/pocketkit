; List the RAM-disk directory by walking the file headers.
; The file area starts with a 19h-byte volume header at (7FFEh).  Then come
; the TXT/BAS files (type FBh) up to (77B9h), then the DAT files (type FCh)
; up to the FFh marker that starts the TEXT area at (7973h).  Each header
; holds at +11h the distance to the next header.
; (DIRFIRST BDD5h / DIRNEXT / DIRPREV fill a 7E00h display buffer for the
; file menu; they depend on menu state, so walking the headers is simpler.)
; Here: SAVE "PROG", INIT "LOG.DAT",10, then list "NAME.EXT T" per file.
; (FILESAVE does nothing when there is no program, hence the @setup lines.)
; @setup w 201C 000A04413D350D001404FE60410D001E06FE2B1F000A0DFF
; @setup w 79E3 3320
; @expect text 0 "PROG    .BAS B"
; @expect text 1 "LOG     .DAT D"
; @expect text 2 ""
        include "g850.inc"
        org     0100h

        ld      ix, prog-1
        call    FILESAVE                ; a BAS file
        ret     c
        ld      ix, log-1
        ld      bc, 10
        call    FINIT                   ; a DAT file
        ret     c

        ld      a, ' '
        ld      b, 144
        ld      de, 0000h
        call    RPTCHR
        ld      hl, (FILETOP)
        ld      bc, VOLHDR
        add     hl, bc                  ; first header
        ld      d, 0                    ; row
entry:  ld      a, (hl)
        cp      0FBh
        ld      c, 'B'
        jr      z, show
        cp      0FCh
        ld      c, 'D'
        ret     nz                      ; FFh: end of the files
show:   push    hl
        push    bc
        inc     hl                      ; name
        ld      b, 8
        ld      e, 0
        call    print
        ld      a, '.'
        call    putc
        ld      b, 3                    ; extension
        call    print
        ld      a, ' '
        call    putc
        pop     bc
        ld      a, c                    ; type letter
        call    putc
        pop     hl                      ; header address
        push    hl
        ld      bc, F_SIZE
        add     hl, bc
        ld      c, (hl)                 ; distance to the next header
        inc     hl
        ld      b, (hl)
        pop     hl
        add     hl, bc                  ; next header
        inc     d                       ; next row
        jr      entry

; print B characters from HL at row D, column E (HL, E advance)
print:  ld      a, (hl)
        inc     hl
        call    putc
        djnz    print
        ret
putc:   push    hl
        push    de
        push    bc
        call    PUTCHR
        pop     bc
        pop     de
        pop     hl
        inc     e
        ret

prog:   defm    "\"PROG\""
        defb    0Dh
log:    defm    "\"LOG.DAT\""
        defb    0Dh
