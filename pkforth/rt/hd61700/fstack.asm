;! provides: rt_fsplus rt_fsminus rt_fsstar rt_fsslash rt_fstrunc rt_fsfloor rt_fsround
;! needs: rt_fplus rt_fminus rt_fstar rt_fslash rt_ftrunc rt_floor rt_fround rt_execute
; --float f32-stack's arithmetic, in place on the float stack (lib/float/float-stack.fs):
; (FS+) (FS-) (FS*) (FS/) (FSTRUNC) (FSFLOOR) (FSROUND) ( a -- ). $0 = a, the cell that
; points at the top float. A float is two cells as 2! stores them, the high one first: the top
; float and the one under it are loaded as A and B. The data stack's routines keep $18.
rt_fsplus:
        LDW     $12,rt_fplus
        JR      rt_fsop2
rt_fsminus:
        LDW     $12,rt_fminus
        JR      rt_fsop2
rt_fsstar:
        LDW     $12,rt_fstar
        JR      rt_fsop2
rt_fsslash:
        LDW     $12,rt_fslash
rt_fsop2:
        LDW     $18,$0
        LDW     $0,($0)
        PRE     IX,$0
        LDM     $0,(IX+$31),8
        CAL     rt_execute
        LDW     $4,($18)
        LDW     $6,4
        ADW     $4,$6                   ; one float less
        STW     $4,($18)
        PRE     IX,$4
        STM     $0,(IX+$31),4
        RTN
rt_fstrunc:
        LDW     $12,rt_ftrunc
        JR      rt_fsop1
rt_fsfloor:
        LDW     $12,rt_floor
        JR      rt_fsop1
rt_fsround:
        LDW     $12,rt_fround
rt_fsop1:
        LDW     $18,$0
        LDW     $0,($0)
        PRE     IX,$0
        LDM     $0,(IX+$31),4
        CAL     rt_execute
        LDW     $4,($18)
        PRE     IX,$4
        STM     $0,(IX+$31),4
        RTN
