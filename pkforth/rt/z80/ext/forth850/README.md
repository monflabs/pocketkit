# Forth850's floating-point library

`mathr.asm` is the IEEE 754 single-precision floating-point library of Forth850 v1.4 by Robert van Engelen (<https://github.com/Robert-van-Engelen/Forth850>), unchanged. Forth850 uses this file for its floating-point words. `LICENSE.txt` is its licence (BSD 3-Clause); the same notice is at the top of `mathr.asm`.

- **Source:** `https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/mathr.asm`, at commit `f97ade2d953dc921a4b075c73956dd20bd7ea088`
- **SHA-256:** `5a6aaa1fa132dda433edb8d595b01594dd989e99ff33566373eea30f470ac1dc`

pkforth does not assemble this file directly. `pkforth/tools/fmath.py` translates it to z88dk syntax, with the configuration Forth850 uses (round to nearest, ties to even), and splits it into the runtime modules `rt/z80/fmath_*.asm`, so that a program includes only the routines it uses. The code is the same, instruction for instruction, except that the labels get an `rt_m_` prefix and the 4 relative jumps from `fmul` to `fzero`, which is in another module, become absolute jumps. The same script assembles the modules into `src/fmath_code.c`, which the compiler runs on its Z80 emulator, so that float literals and floating-point words at compile time give exactly the results of the code on the machine.
