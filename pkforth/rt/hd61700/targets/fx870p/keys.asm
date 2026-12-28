;! provides: rt_keyq rt_getkey rt_inkey rt_keyclear rt_beep rt_vx_key
;! needs: rt_rom rt_break rt_vx_break
; The keyboard and the buzzer of Casio's FX-870P and VX-4. Machine-word convention
; (src/ir/prims.h): results in $0. The ROM's interrupt puts the keys in a buffer: 111Bh is how many
; there are. BRK is one of them, code 3; the ROM's routines that meet it go to the address at 165Ch,
; which is one in the ROM (UA is 54h there): during a call it is a routine that returns to the
; program.

; KEY? ( -- flag ): is there a key for KEY?
rt_keyq:
        XRW     $0,$0
        LDW     $2,&H111B
        LD      $2,($2)
        SBC     $2,$31
        RTN     Z
        CMPW    $0
        SBW     $0,$30
        RTN

; GETKEY ( -- char ): wait for a key, without a cursor
rt_getkey:
        CAL     rt_break
        LDW     $2,&H111B
        LD      $2,($2)
        SBC     $2,$31
        JR      Z,rt_getkey

; Wait for a key as BASIC does, with its cursor: $0 = its code. BRK is THROW -28.
rt_vx_key:
        LDW     $18,&H17B5              ; for BRK: PPSW $17 : RTN, past the ROM's own return address
        CAL     rt_vx_brk
        XRW     $17,$17
        LDW     $12,&H23C8              ; CRTKY
        CAL     rt_rom
        CAL     rt_vx_unbrk
        LD      $1,$31
        ANCW    $17,$17
        RTN     Z
        JP      rt_vx_break

; The address at 165Ch = $18, and back
rt_vx_brk:
        PRE     IX,&H165C
        LDW     $2,(IX+$31)
        STW     $18,(IX+$31)
        PRE     IX,rt_vx_old
        STW     $2,(IX+$31)
        RTN
rt_vx_unbrk:
        PRE     IX,rt_vx_old
        LDW     $2,(IX+$31)
        PRE     IX,&H165C
        STW     $2,(IX+$31)
        RTN
rt_vx_old: DW   0

; INKEY ( -- char ): the key held down, 0 if none
rt_inkey:
        CAL     rt_break
        LDW     $18,&H5327              ; for BRK: RTN
        CAL     rt_vx_brk
        LDW     $12,&H191D              ; $17 = 1: a key, its code at $15
        XRW     $17,$17
        CAL     rt_rom
        CAL     rt_vx_unbrk
        CAL     rt_break
        XRW     $0,$0
        SBC     $17,$31
        RTN     Z
        LDW     $2,&H165E
        LD      $0,($2)
        RTN

; KEY-CLEAR ( -- ): wait until no key is down, and forget the keys pressed before
rt_keyclear:
        PRE     IX,&H1115
        SBC     (IX+$31),$31            ; the state of the key that is down
        JR      NZ,rt_keyclear
        PRE     IX,&H111B
        ST      $31,(IX+$31)
        STW     $31,(IX+$30)            ; as the ROM's routine at 0379h
        RTN

; BEEP ( -- ): BASIC's BEEP
rt_beep:
        LDW     $12,&H33BA
        JP      rt_rom
