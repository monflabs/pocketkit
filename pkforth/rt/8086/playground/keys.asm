;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear
;! needs:
; The keyboard of the plain 8086 machine with --playground: pkforth's i86sim with --keys, and the
; playground's page. Port 1 gives the next byte typed; port 2 reads 1 if there is one, else 0;
; port 3 is the same, and tells the machine that the program waits if there is none. Machine-word
; convention (src/ir/prims.h): results in BX; SI and BP kept.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        in      al,2
        neg     al
        cbw
        mov     bx,ax
        ret

; GETKEY ( -- char ): wait for a key, without echo
rt_getkey:
        in      al,3
        test    al,al
        je      rt_getkey
        in      al,1
        mov     ah,0
        mov     bx,ax
        ret

; INKEY ( -- char ): the key typed, 0 if none
rt_inkey:
        in      al,2
        test    al,al
        je      rt_inkey_1
        in      al,1
rt_inkey_1:
        mov     ah,0
        mov     bx,ax
        ret

; KEY-CLEAR ( -- ): forget the keys typed before
rt_keyclear:
        in      al,2
        test    al,al
        je      rt_keyclear_1
        in      al,1
        jmp     rt_keyclear
rt_keyclear_1:
        ret
