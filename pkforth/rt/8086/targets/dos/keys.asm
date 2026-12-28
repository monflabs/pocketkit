;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear rt_beep
;! needs:
; The keyboard and the bell of a DOS program, through INT 21h. Machine-word convention
; (src/ir/prims.h): results in BX; SI and BP kept.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        mov     ah,0Bh                  ; AL = FFh if a character waits, else 0
        int     21h
        cbw
        mov     bx,ax
        ret

; GETKEY ( -- char ): wait for a key; a key that is no character, such as an arrow, is 256 + the
; code that DOS gives after a 0
rt_getkey:
        mov     ah,8                    ; read a character, without echo
        int     21h
        mov     bl,al
        mov     bh,0
        test    al,al
        jne     rt_getkey_1
        mov     ah,8
        int     21h
        mov     bl,al
        mov     bh,1
rt_getkey_1:
        ret

; INKEY ( -- char ): the key typed, as GETKEY gives it, 0 if none
rt_inkey:
        call    rt_keyq
        test    bx,bx
        jne     rt_getkey
        ret

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        call    rt_keyq
        test    bx,bx
        je      rt_keyclear_1
        call    rt_getkey
        jmp     rt_keyclear
rt_keyclear_1:
        ret

; BEEP ( -- ): the bell
rt_beep:
        mov     dl,7
        mov     ah,2
        int     21h
        ret
