# Forth850's floating-point library

`mathr.asm` is the IEEE 754 single-precision floating-point library of Forth850 v1.4 by Robert van Engelen (<https://github.com/Robert-van-Engelen/Forth850>), unchanged. Forth850 uses this file for its floating-point words. `LICENSE.txt` is its licence (BSD 3-Clause); the same notice is at the top of `mathr.asm`.

- **Source:** `https://raw.githubusercontent.com/Robert-van-Engelen/Forth850/main/mathr.asm`, at commit `f97ade2d953dc921a4b075c73956dd20bd7ea088`
- **SHA-256:** `5a6aaa1fa132dda433edb8d595b01594dd989e99ff33566373eea30f470ac1dc`

pkforth does not assemble this file. Its floating-point runtime, `rt/z80/fmath_*.asm`, is complete IEEE 754 single precision (infinities, NaN, -0, subnormal numbers), which `mathr.asm` is not; the loops that add, multiply and divide the significands in `fmath_fadd.asm`, `fmath_fmul.asm` and `fmath_fdiv.asm` are those of `mathr.asm`, and those files name the author and the licence in their headers.
