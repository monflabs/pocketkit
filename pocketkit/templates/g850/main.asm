; {{NAME}}: clears the screen and prints a greeting. Test: pocket test {{FILE}}
; @expect text 0 "HELLO FROM {{UNAME}}"
        include "g850.inc"      ; ROM entry points, RAM variables, ports: always first
        include "g850mac.inc"   ; macros: no code until used
        org     0100h

        CLRSCR
        PRINTAT 0, 0, "HELLO FROM {{UNAME}}"
        ret                     ; back to the monitor (G100) or BASIC (CALL &H100)
