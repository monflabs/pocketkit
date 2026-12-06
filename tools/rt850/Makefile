# Builds rt850 against the Z80 core of the g800 emulator (unpacked in ~/tools/g800/g800).
G800 ?= $(HOME)/tools/g800/g800
CFLAGS = -O2 -DZ80_LITTLEENDIAN -DZ80_TRACE -Wall -Wno-unused -Wno-return-mismatch -I$(G800)

rt850: rt850.c $(G800)/z80.c
	$(CC) $(CFLAGS) -o $@ rt850.c $(G800)/z80.c

clean:
	rm -f rt850
