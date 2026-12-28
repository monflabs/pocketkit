;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear rt_beep
;! needs:
; The keyboard and the buzzer of Casio's Z-1 family, through INT 41h. Machine-word convention
; (src/ir/prims.h): results in BX; SI and BP kept.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        mov     ah,1Ah                  ; DH = 1 if a key waits
        int     41h
        mov     bl,dh
        mov     bh,0
        neg     bx
        ret

; GETKEY ( -- char ): wait for a key, without a cursor
rt_getkey:
        push    si
        push    bp
        mov     ah,4
        int     41h
        pop     bp
        pop     si
        mov     bl,dl
        mov     bh,0
        ret

; INKEY ( -- char ): the key held down, 0 if none. The ROM gives each key once, when it is
; pressed (function 1Dh); the byte at 178Ch is 0 when no key is down.
rt_inkey:
        push    si
        push    bp
        mov     ah,1Dh                  ; DH = 1: a new key, DL
        int     41h
        pop     bp
        pop     si
        test    dh,dh
        jne     rt_inkey_1
        cmp     byte [178Ch],0
        jne     rt_inkey_2
        mov     dl,0
rt_inkey_1:
        mov     [rt_inkey_last],dl
rt_inkey_2:
        mov     bl,[rt_inkey_last]
        mov     bh,0
        ret
rt_inkey_last: db 0

; KEY-CLEAR ( -- ): wait until no key is down, and forget the keys pressed before
rt_keyclear:
        cmp     byte [178Ch],0
        jne     rt_keyclear
        push    si
        push    bp
        mov     ah,1Bh
        int     41h
        pop     bp
        pop     si
        ret

; BEEP ( -- ): BASIC's BEEP
rt_beep:
        push    si
        push    bp
        mov     dl,0
        mov     ah,28h
        int     41h
        pop     bp
        pop     si
        ret
