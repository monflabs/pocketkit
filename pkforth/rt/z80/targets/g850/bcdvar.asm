;! provides: rt_bv_read rt_bv_write rt_ba1 rt_ba2 rt_b_sfetchn rt_b_sstoren rt_b_dim rt_b_erase rt_b_clear
;! needs: rt_b_err rt_throw
; (FARCALL and ERRCODE are defined in bcd.asm, which rt_b_err brings)
; BASIC's variables of the dynamic table (kit chapter 5): AB, AB$ and the arrays, below
; VARBOTTOM (79FCh) down from 7700h. The compiler passes BASIC's 2-byte name (low byte first,
; the type bits in the second byte). An entry is: name (2), size (2, big-endian), last
; dimension, first dimension, element size, then the elements; a number is 8 bytes, a string
; its characters, 00h-padded and without 00h when full.
; Each routine that returns an element's address also leaves its size in rt_bv_len, for
; (B$@N) and (B$!N), which always follow it. Keeps IX.
; Errors: 31h (array not DIMed) -1049, 32h (index above DIM) -1050, 33h (index outside
; 0-255) -11, 30h (DIM of an existing array) -1048, others -(1000+e), as bcd.asm.

VNAME   equ     7F0Ah                   ; the name, for VARFIND, VARADDR, ARRADDR
VFLAGS  equ     7F33h                   ; bit 1 create, bit 2 string
ARRIDX  equ     79D0h                   ; last index, then first index
VARFIND equ     0BF13h                  ; Cy = 1 if missing; else HL = entry + 1
VARADDR equ     0BE9Bh                  ; find or create
ARRADDR equ     0BEEFh                  ; IY = element - 1, A = element size
CLRVARS equ     0BE95h

; HL = name: find it; Cy = 1 if missing, else HL = its first element, rt_bv_len set
rt_bv_find:
        ld      (VNAME), hl
        push    ix
        call    VARFIND
        pop     ix
        ret     c
        ld      de, 5
        add     hl, de
        ld      a, (hl)
        ld      (rt_bv_len), a
        inc     hl
        ret

; (BVR) ( name -- addr ): AB, AB$ to read; a missing one reads as 0 or "", as in BASIC
rt_bv_read:
        call    rt_bv_find
        ret     nc
        ld      a, 16
        ld      (rt_bv_len), a
        ld      hl, rt_bv_zero
        ret

; (BVW) ( name -- addr ): AB, AB$ to write, created if missing
rt_bv_write:
        push    hl
        call    rt_bv_find
        pop     de
        ret     nc
        ld      a, d                    ; a string has 40h added to its second character
        cp      60h
        ld      a, 2
        jr      c, rt_bv_write1
        ld      a, 6
rt_bv_write1:
        ld      (VFLAGS), a
        push    de
        push    ix
        call    VARADDR
        pop     ix
        pop     hl
        jp      c, rt_b_err             ; out of memory
        jr      rt_bv_find

; (BA1) ( i name -- addr ), (BA2) ( i j name -- addr ): an element of C(i), M(i,j)
rt_ba1:
        ld      bc, 0
rt_ba2:
        ld      a, b                    ; ARRADDR takes bytes: outside 0-255 is BASIC's 33h
        or      d
        jr      nz, rt_ba_range
        ld      (VNAME), hl
        ld      a, e
        ld      (ARRIDX), a
        ld      a, c
        ld      (ARRIDX + 1), a
        xor     a
        ld      (VFLAGS), a
        push    ix
        call    ARRADDR
        pop     ix
        jp      c, rt_b_err
        ld      (rt_bv_len), a
        push    iy
        pop     hl
        inc     hl
        ret
rt_ba_range:
        ld      hl, -11
        jp      rt_throw

; (B$@N) ( addr -- c-addr u ): the string of rt_bv_len bytes at addr, up to the first 00h
rt_b_sfetchn:
        ld      d, h
        ld      e, l
        ld      a, (rt_bv_len)
        ld      b, a
        ld      c, 0
rt_b_sfetchn1:
        ld      a, (hl)
        or      a
        jr      z, rt_b_sfetchn2
        inc     hl
        inc     c
        djnz    rt_b_sfetchn1
rt_b_sfetchn2:
        ld      h, 0
        ld      l, c
        ret

; (B$!N) ( c-addr u addr -- ): store at most rt_bv_len characters, 00h-padded
rt_b_sstoren:
        ex      de, hl                  ; HL = u, DE = destination
        push    bc                      ; c-addr
        ld      a, (rt_bv_len)
        ld      b, a                    ; B = C = size
        ld      c, a
        ld      a, h
        or      a
        jr      nz, rt_b_sstoren1       ; u > 255
        ld      a, l
        cp      c
        jr      c, rt_b_sstoren2        ; u < size: A = u
rt_b_sstoren1:
        ld      a, c                    ; else the size
rt_b_sstoren2:
        pop     hl
        ld      c, a                    ; C = characters left to copy
rt_b_sstoren3:
        ld      a, c
        or      a
        jr      z, rt_b_sstoren4        ; then 00h
        dec     c
        ld      a, (hl)
        inc     hl
rt_b_sstoren4:
        ld      (de), a
        inc     de
        djnz    rt_b_sstoren3
        ret

; (DIM) ( n m text -- ): DIM name(n,m)*len, through BASIC's own DIM (01:FFC4). m = -1 for
; one dimension; text = length, the name (C, AB$), the string length (0 = BASIC's default)
rt_b_dim:
        push    de
        push    bc
        ld      de, rt_bv_buf
        call    rt_bv_name              ; HL = the string length byte
        ld      a, '('
        ld      (de), a
        inc     de
        ex      (sp), hl                ; n
        call    rt_bv_num
        pop     bc                      ; the string length byte
        pop     hl                      ; m
        ld      a, h
        and     l
        inc     a
        jr      z, rt_b_dim1            ; -1: one dimension
        ld      a, ','
        ld      (de), a
        inc     de
        call    rt_bv_num
rt_b_dim1:
        ld      a, ')'
        ld      (de), a
        inc     de
        ld      a, (bc)
        or      a
        jr      z, rt_b_dim2
        ld      l, a
        ld      h, 0
        ld      a, '*'
        ld      (de), a
        inc     de
        call    rt_bv_num
rt_b_dim2:
        call    rt_bv_run
        call    rt_bv_dimst
        jr      rt_bv_done

; (BERASE) ( text -- ): ERASE name, through BASIC's ERASE (0E:FFDC)
rt_b_erase:
        ld      de, rt_bv_buf
        call    rt_bv_name
        call    rt_bv_run
        call    rt_bv_erasest
rt_bv_done:
        pop     ix
        jp      c, rt_b_err
        ret

; BCLEAR ( -- ): BASIC's CLEAR: A-Z and A$-Z$ = 0, the dynamic variables and arrays deleted
rt_b_clear:
        push    ix
        call    CLRVARS
        pop     ix
        ret

; end the text at DE with 0Dh, IX = text - 1, 79xx flags cleared; the caller pops IX
rt_bv_run:
        ld      a, 0Dh
        ld      (de), a
        pop     hl
        push    ix
        push    hl
        ld      ix, rt_bv_buf - 1
        xor     a
        ld      (ERRCODE), a
        ret

; copy the name of text HL to DE; HL = the byte after it
rt_bv_name:
        ld      c, (hl)
        ld      b, 0
        inc     hl
        ldir
        ret

; HL (0-65535) in decimal at DE, DE moved past it; keeps BC
rt_bv_num:
        push    bc
        xor     a
        ld      (rt_bv_lz), a
        ld      bc, -10000
        call    rt_bv_digit
        ld      bc, -1000
        call    rt_bv_digit
        ld      bc, -100
        call    rt_bv_digit
        ld      bc, -10
        call    rt_bv_digit
        ld      a, l
        add     a, '0'
        ld      (de), a
        inc     de
        pop     bc
        ret
rt_bv_digit:                            ; the digit of power -BC; HL = HL mod power
        ld      a, '0' - 1
rt_bv_digit1:
        inc     a
        add     hl, bc
        jr      c, rt_bv_digit1
        sbc     hl, bc                  ; Cy = 0 here: undo the last add
        cp      '0'
        jr      nz, rt_bv_digit2
        ld      a, (rt_bv_lz)
        or      a
        ret     z                       ; no leading zero
        ld      a, '0'
rt_bv_digit2:
        ld      (de), a
        inc     de
        ld      (rt_bv_lz), a           ; not 0 once a digit is written
        ret

rt_bv_dimst:                            ; FARCALL returns to the caller of the stub
        call    FARCALL
        defb    01h
        defw    0FFC4h
rt_bv_erasest:
        call    FARCALL
        defb    0Eh
        defw    0FFDCh

rt_bv_len:
        defb    0
rt_bv_lz:
        defb    0
rt_bv_zero:
        defs    16
rt_bv_buf:
        defs    24
