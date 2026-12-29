# Assembler

`CODE ... END-CODE` puts machine code in a word, in the processor's own syntax. The comment on its line, such as `( n -- 2n )`, tells the compiler how many items the code takes and leaves.

When a block starts, the top of the stack is in a register:

| Processor | Top of the stack | The items under it |
|---|---|---|
| Z80 | HL | SP |
| eZ80 | HL | IX |
| 68000 | D7 | A6 |
| LH5801 | Y | U, upwards |
| 6502 | `zr0` | `rt_dlo,X` and `rt_dhi,X` |
| 6809 | D | U |
| 8086 | BX | SI |
| HD61700 | $0 | US |

The guide has [the rules](https://monflabs.github.io/pocketkit/#/pkforth/05b-embedded-assembler), with the registers that a block may change.
