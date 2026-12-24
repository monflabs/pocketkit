# Musashi, in pkforth

Karl Stenerud's Musashi, a 68000 emulator in C (MIT licence: `readme.txt`), copied unchanged
from https://github.com/kstenerud/Musashi at commit 313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd.
pkforth's 68000 machine, `tools/m68ksim.c`, is built around it, configured by
`tools/m68ksim_conf.h` in place of `m68kconf.h` (`-DMUSASHI_CNF="m68ksim_conf.h"`).
`build.py` (or the Makefile) first builds `m68kmake`, which writes the opcode tables
(`m68kops.c`, `m68kops.h`) into `build/musashi/`.
