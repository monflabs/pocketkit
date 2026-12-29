;! provides: rt_b_sfetch rt_b_sstore rt_b_sfetchn rt_b_sstoren rt_bv_read rt_bv_write rt_ba1 rt_ba2 rt_b_dim rt_b_clear
;! needs: rt_b_err rt_b_popy rt_popx
; BASIC's variables. A to Z are at fixed addresses, 8 bytes each, and so are A$ to Z$, 16 bytes
; each (the compiler gives the address). The others (AB, A1, AB$) and the arrays are entries of
; an area at the end of RAM, which grows down: from the address at 7899h to the page at 7864h.
; An entry is: the name, 2 bytes (as the compiler encodes it, src/front/compile.c); the size of
; what follows, 2 bytes; the last dimension; the first one (0 for one dimension); the type, the
; length of a string or 88h for a number; then the elements. A string is its characters, with
; 00h after them if it is shorter than its variable.
; Each routine that returns an element's address leaves its size in rt_bv_len, for (B$@N) and
; (B$!N), which always follow it.
; Errors: 5 (DIM of an existing array) -1005, 6 (array without a DIM) -1006, 9 (index above
; DIM) -1009, 10 (no room) -1010, 19 (index outside 0-255) -11.

; X = the entry of the variable Y, at its dimensions, C = 0; or C = 1 if there is none
rt_bv_find:
        LDA     (7899h)
        STA     XH
        LDA     (789Ah)
        STA     XL
rt_bv_find1:
        LDA     XH
        CPA     (7864h)
        BCS     rt_bv_find4
        LIN     X
        CPA     YH
        BZR     rt_bv_find2
        LDA     (X)
        CPA     YL
        BZS     rt_bv_find3
rt_bv_find2:
        INC     X
        LIN     X                       ; past its size
        PSH     A
        LIN     X
        REC
        ADC     XL
        STA     XL
        POP     A
        ADC     XH
        STA     XH
        BCH     rt_bv_find1
rt_bv_find3:
        INC     X
        INC     X
        INC     X
        REC
rt_bv_find4:
        RTN

; (BVR) ( name -- addr ): AB, AB$ to read; a missing one reads as 0 or ""
rt_bv_read:
        SJP     rt_bv_find
        BCR     rt_bv_type
        LDI     XH,rt_bv_zero >> 8
        LDI     XL,rt_bv_zero & $FF
; rt_bv_len and Y from the entry at X
rt_bv_type:
        INC     X
        INC     X
        LIN     X
        ANI     A,7Fh
        STA     (rt_bv_len)
        STX     Y
        RTN
rt_bv_zero:
        .byte   0,0,16,0,0,0,0,0,0,0,0

; (BVW) ( name -- addr ): AB, AB$ to write, created if missing
rt_bv_write:
        SJP     rt_bv_find
        BCR     rt_bv_type
        PSH     U
        LDA     YH
        STA     (7883h)
        LDA     YL
        STA     (7884h)
        SJP     0D371h                  ; Y = the data of the new variable
        BCS     rt_bv_err
        POP     U
        LDA     (7885h)
        ANI     A,7Fh
        STA     (rt_bv_len)
        RTN

; A = the index under the TOS, popped
rt_bv_index:
        SJP     rt_popx
rt_bv_index1:
        CPI     XH,0
        BZR     rt_bv_index2
        LDA     XL
        RTN
rt_bv_index2:
        LDI     UH,19
rt_bv_err:
        JMP     rt_b_err

; (BA1) ( i name -- addr ), (BA2) ( i j name -- addr ): an element of C(i), M(i,j)
rt_ba1:
        SJP     rt_bv_index
        STA     (rt_bv_j)
        LDI     A,0
        BCH     rt_ba
rt_ba2:
        SJP     rt_bv_index
        STA     (rt_bv_j)
        SJP     rt_bv_index
rt_ba:
        STA     (rt_bv_i)
        PSH     U
        SJP     rt_bv_find
        LDI     UH,6
        BCS     rt_bv_err
        LDI     UH,9
        LIN     X                       ; the last dimension
        CPA     (rt_bv_j)
        BCR     rt_bv_err
        STA     YL
        LIN     X
        CPA     (rt_bv_i)
        BCR     rt_bv_err
        LIN     X
        ANI     A,7Fh
        STA     (rt_bv_len)
        PSH     X
        LDI     YH,0
        INC     Y
        LDI     UH,0
        LDA     (rt_bv_i)
        STA     UL
        VMJ     (50h)                   ; Y = Y * U: i * (last + 1)
        LDA     (rt_bv_j)
        ADR     Y
        LDI     UH,0
        LDA     (rt_bv_len)
        STA     UL
        VMJ     (50h)                   ; the element's offset
        POP     X
        REC
        LDA     XL
        ADC     YL
        STA     YL
        LDA     XH
        ADC     YH
        STA     YH
        POP     U
        RTN

; (DIM) ( n m text -- ): DIM name(n,m)*len; m = -1 for one dimension; text = the name, 2 bytes,
; then the type: the length of a string, or 88h
rt_b_dim:
        LDX     Y
        LIN     X
        STA     YH
        STA     (7883h)
        LIN     X
        STA     YL
        STA     (7884h)
        LDA     (X)
        STA     (7885h)
        SJP     rt_bv_find
        BCS     rt_b_dim0
        LDI     UH,5
        BCH     rt_b_dim4
rt_b_dim0:
        SJP     rt_popx
        CPI     XH,0FFh
        BZR     rt_b_dim1
        SJP     rt_bv_index             ; one dimension
        STA     (rt_bv_j)
        LDI     A,0
        BCH     rt_b_dim2
rt_b_dim1:
        SJP     rt_bv_index1
        STA     (rt_bv_j)
        SJP     rt_bv_index
rt_b_dim2:
        STA     (rt_bv_i)
        PSH     U
        LDI     UH,0
        STA     UL
        INC     U
        LDI     YH,0
        LDA     (rt_bv_j)
        STA     YL
        INC     Y
        VMJ     (50h)                   ; Y = Y * U: (n + 1) * (m + 1)
        BCS     rt_b_dim3
        LDI     UH,0
        LDA     (7885h)
        ANI     A,7Fh
        STA     UL
        VMJ     (50h)
        BCS     rt_b_dim3
        LDA     (rt_bv_j)
        STA     UL
        LDA     (rt_bv_i)
        STA     UH
        SJP     0D386h                  ; a new entry: Y = its size, U = its dimensions
        BCS     rt_b_dim4
        POP     U
        JMP     rt_b_popy
rt_b_dim3:
        LDI     UH,10
rt_b_dim4:
        JMP     rt_b_err

; BCLEAR ( -- ): BASIC's CLEAR: A-Z = 0, A$-Z$ = "", the other variables and the arrays deleted
rt_b_clear:
        PSH     Y
        PSH     U
        SJP     0D080h
        POP     U
        POP     Y
        RTN

; (B$@) ( addr -- c-addr u ): the text of A$-Z$
rt_b_sfetch:
        LDI     A,16
        STA     (rt_bv_len)
; (B$@N) ( addr -- c-addr u ): the string of rt_bv_len bytes at most at addr
rt_b_sfetchn:
        LDX     Y
        LDA     YH
        SIN     U
        LDA     YL
        SIN     U
        LDI     YH,0
        LDI     YL,0
rt_b_sfetch1:
        LDA     (rt_bv_len)
        CPA     YL
        BZS     rt_b_sfetch2
        LIN     X
        BZS     rt_b_sfetch2
        INC     YL
        BCH     rt_b_sfetch1
rt_b_sfetch2:
        RTN

; (B$!) ( c-addr u addr -- ): A$-Z$ = the first 16 characters at most
rt_b_sstore:
        LDI     A,16
        STA     (rt_bv_len)
; (B$!N) ( c-addr u addr -- ): the first rt_bv_len characters at most, 00h after them
rt_b_sstoren:
        SJP     rt_popx                 ; u
        CPI     XH,0
        BZR     rt_b_sstore1
        LDA     (rt_bv_len)
        CPA     XL
        BCS     rt_b_sstore2
rt_b_sstore1:
        LDA     (rt_bv_len)
        STA     XL
rt_b_sstore2:
        LDA     XL
        STA     (rt_bv_i)               ; the characters to copy
        SJP     rt_popx                 ; c-addr
        PSH     U
        LDA     (rt_bv_i)
        STA     UH
        LDA     (rt_bv_len)
        STA     UL
rt_b_sstore3:
        CPI     UH,0
        BZS     rt_b_sstore4
        DEC     UH
        TIN
        BCH     rt_b_sstore5
rt_b_sstore4:
        LDI     A,0
        SIN     Y
rt_b_sstore5:
        DEC     UL
        BZR     rt_b_sstore3
        POP     U
        JMP     rt_b_popy

rt_bv_len:
        .byte   0
rt_bv_i:
        .byte   0
rt_bv_j:
        .byte   0
