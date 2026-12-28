# Arithmetic

Numbers are whole, and as wide as the processor's addresses: 16 bits on most targets, 24 on the eZ80, 32 on the 68000. `*/` multiplies, then divides, and keeps the product in double width: 2000 × 15 would fit here, but 2000 × 60 would not in 16 bits.

There are no parentheses: the order of the words says what is computed first.

Most of this program is computed by the compiler: look for the results in the assembly.
