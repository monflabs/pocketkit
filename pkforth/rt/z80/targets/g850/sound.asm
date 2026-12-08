;! provides: rt_sound
;! needs: rt_throw
; SOUND ( n tone length -- ): n beeps of length tone cycles, as BASIC's BEEP n,tone,length,
; through the ROM's BEEP core (far call 0E:FF9A). tone 0-255, 0 the highest; one cycle lasts
; about 1017 + 136*tone T-states. BREAK stops it: THROW -28 (also when BREAK is down as it
; ends).
; In: BC = n, DE = tone, HL = length (machine-word convention, src/ir/prims.h). Keeps IX.
rt_sound:
        ld      a, e                    ; tone
        ld      d, b
        ld      e, c                    ; DE = number of beeps
        ld      b, h
        ld      c, l                    ; BC = cycles per beep
        push    ix
        call    rt_sound_far
        pop     ix
        in      a, (1Fh)                ; the ROM returns Cy = 0 even when BREAK stopped it
        add     a, a                    ; (its exit path at D107h ends with AND 3Fh), but the
        ret     nc                      ; key is still down: bit 7 of port 1Fh
        ld      hl, -28                 ; user interrupt
        jp      rt_throw
rt_sound_far:
        call    0BB6Bh
        defb    0Eh
        defw    0FF9Ah
