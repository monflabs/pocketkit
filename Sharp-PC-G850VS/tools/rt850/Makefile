# Builds rt850 against the Z80 core of the g800 emulator (g800/: z80.c, z80.h and z80memory.h
# from maruhiro's g800, BSD licence). rtbuild.py does the same without make.
G800 ?= g800
# -fsigned-char: z80.h has "typedef char int8", and char is unsigned on ARM Linux
CFLAGS = -O2 -fsigned-char -DZ80_LITTLEENDIAN -DZ80_TRACE -Wall -Wno-unused -Wno-return-mismatch -I$(G800)

# g800's z80.c gets the flags of CPI, CPD, CPIR and CPDR wrong: it sets carry and P/V from the
# subtraction, while a real Z80 leaves carry unchanged and sets P/V when BC <> 0 afterwards
# (code like "cpi / jp pe,loop" stops after one byte; Forth850's parser does this).
# The fix is applied to a copy, z80fix.c; the g800 sources are not changed.
CP_FLAGS_G800 = SET_CYS(_acc) | MASK_N | SET_VS8(_acc, A, MEM8(HL))
CP_FLAGS_Z80  = CY | MASK_N | (BC != 1 ? MASK_PV: 0)

rt850: rt850.c z80fix.c
	$(CC) $(CFLAGS) -o $@ rt850.c z80fix.c

z80fix.c: $(G800)/z80.c Makefile
	LC_ALL=C sed 's/$(CP_FLAGS_G800)/$(CP_FLAGS_Z80)/' $(G800)/z80.c > $@
	test `LC_ALL=C grep -F -c '$(CP_FLAGS_Z80)' $@` = 4 || { rm -f $@; echo "z80.c: CPI/CPD patch did not apply"; exit 1; }

clean:
	rm -f rt850 z80fix.c
