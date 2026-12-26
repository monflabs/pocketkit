;! provides: rt_emit rt_c64_init rt_c64_done
;! needs:
; The Commodore 64's side of a program: EMIT through the KERNAL's CHROUT (FFD2h), and the
; zero page that the program borrows from BASIC, saved at the start and given back at the end.

; EMIT: the ASCII character in A, in PETSCII on the C64's screen, which shows the lower-case
; character set (rt_c64_init): the letters a-z are 41h-5Ah there, A-Z C1h-DAh; CR (0Ah) is
; 0Dh and PAGE (0Ch) 93h, the clear screen. Keeps every register and the zero page that the
; program uses (CHROUT's are above it).
rt_emit:
        php
        pha
        sta     rt_c64_ch
        txa
        pha
        tya
        pha
        lda     rt_c64_ch
        cmp     #10
        bne     rt_emit_1
        lda     #13
        bne     rt_emit_4
rt_emit_1:
        cmp     #12
        bne     rt_emit_2
        lda     #$93
        bne     rt_emit_4
rt_emit_2:
        cmp     #'A'
        bcc     rt_emit_4
        cmp     #'Z'+1
        bcs     rt_emit_3
        ora     #$80                    ; A-Z: C1h-DAh
        bne     rt_emit_4
rt_emit_3:
        cmp     #'a'
        bcc     rt_emit_4
        cmp     #'z'+1
        bcs     rt_emit_4
        and     #$DF                    ; a-z: 41h-5Ah
rt_emit_4:
        jsr     $FFD2
        pla
        tay
        pla
        tax
        pla
        plp
        rts
rt_c64_ch:
        .byte   0

; At the start: BASIC's zero page that the program uses (zr0 to zp_end) saved, and the
; lower-case character set (CHROUT 0Eh). Changes A and Y.
rt_c64_init:
        ldy     #zp_end-zr0-1
rt_c64_init_1:
        lda     zr0,y
        sta     rt_c64_zp,y
        dey
        bpl     rt_c64_init_1
        lda     #$0E
        jmp     $FFD2

; At the end: BASIC's zero page back. Changes A and Y.
rt_c64_done:
        ldy     #zp_end-zr0-1
rt_c64_done_1:
        lda     rt_c64_zp,y
        sta     zr0,y
        dey
        bpl     rt_c64_done_1
        rts
rt_c64_zp:
        .block  zp_end-zr0
