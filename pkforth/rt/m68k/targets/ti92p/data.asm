;! provides: rt_dstack rt_pad rt_tib
;! needs:
; The data stack (1024 cells), PAD and TIB of a TI-92 Plus program: areas of the program
; itself, which AMS loads anywhere.
rt_dstack:
        ds.b    4096
rt_pad:
        ds.b    256
rt_tib:
        ds.b    256
