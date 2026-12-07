; DIRFIRST / DIRNEXT / DIRPREV: page through the RAM-disk file list (TEXT-mode file menu).
; DIRFIRST (BDD5h) fills 7E00h with up to six 24-character lines "      NAME    .EXT  size"
; (143 characters, 0 at 7E8Fh), selects file 1 (790Eh = 1, row 790Fh = 0); Cy = 1 if the
; list is empty. DIRNEXT (BDB7h) / DIRPREV (BDB1h) move the selection one file:
;   NZ, Cy=0 : A = new screen row (just move your highlight)
;   Z,  Cy=0 : the list must scroll; HL = 7E00h holds the new line (0 at 7E18h)
;   Cy=1     : already at the last / first file (nothing changed)
; Pitfall: outside TEXT mode DIRFIRST jumps to the LAST file when bit 0 of (7911h) is set
; (it is a header address left by earlier file calls), so clear 7911h first.
; Pitfall: the size is written one byte too far, so column 0 of rows 1-5 shows the
; last digit of the size above ("0" here), and the 0 at 7E8Fh hides the last
; character of the sixth line.
; Here: 7 DAT files A..G of capacity 10; page 1 printed, then DIRNEXT x6 (scroll on Z,
; print HL at row 5), one more DIRNEXT (Cy=1), then DIRPREV x6 back to file 1.
; @expect text 0 "0     B       .DAT    10"
; @expect text 5 "      G       .DAT    10"
; @expect mem 1F00 07 05 01 01 00 01
; @expect text 4 "0     F       .DAT    1"
        include "g850.inc"
        include "g850mac.inc"
        org     0100h

        ld      hl, names               ; FINIT "A.DAT".. "G.DAT", 10 bytes each
mk:     ld      a, (hl)
        or      a
        jr      z, made
        push    hl
        dec     hl
        push    hl
        pop     ix                      ; IX = byte before the quoted name
        ld      bc, 10
        call    FINIT
        pop     hl
        ld      bc, 8
        add     hl, bc
        jr      mk
made:   ld      hl, 0
        ld      (SELHDR), hl            ; bit 0 clear: start at the first file
        ld      hl, DATMODE
        set     0, (hl)                 ; the DAT list
        call    DIRFIRST
        ret     c                       ; no files
        ld      hl, 7E00h
        ld      b, 8Fh
        ld      de, 0
        call    PUTSTR                  ; the first page: A..F

        ld      b, 6
down:   push    bc
        call    DIRNEXT
        call    z, newbot               ; Z: scroll, new line at row 5
        pop     bc
        djnz    down
        ld      a, (SELFILE)
        ld      (1F00h), a              ; 7 = G
        ld      a, (790Fh)
        ld      (1F01h), a              ; row 5
        call    DIRNEXT                 ; past the end
        ld      a, 0
        rla
        ld      (1F02h), a              ; Cy = 1
        ld      b, 6
up:     push    bc
        call    DIRPREV                 ; rows 4,3,2,1,0, then Z (scroll) at file 1
        pop     bc
        djnz    up
        ld      a, (SELFILE)
        ld      (1F03h), a              ; back at file 1
        ld      a, (790Fh)
        ld      (1F04h), a              ; row 0
        call    DIRPREV                 ; before the first
        ld      a, 0
        rla
        ld      (1F05h), a              ; Cy = 1
        ret

newbot: call    SCROLL
        ld      hl, 7E00h
        ld      b, 18h
        ld      de, 0500h
        jp      PUTSTR

names:  defm    "\"A.DAT\"", 0Dh
        defm    "\"B.DAT\"", 0Dh
        defm    "\"C.DAT\"", 0Dh
        defm    "\"D.DAT\"", 0Dh
        defm    "\"E.DAT\"", 0Dh
        defm    "\"F.DAT\"", 0Dh
        defm    "\"G.DAT\"", 0Dh
        defb    0
