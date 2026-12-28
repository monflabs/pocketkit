# Double numbers

A 16-bit cell holds numbers up to 32,767, or 65,535 without a sign. A double takes two cells and goes beyond 2,000,000,000. The words that work on them start with `D`, or with `M` when they mix both sizes.

`<# ... #>` builds a number's text from its last digit to its first: `#` adds a digit, `#S` all those that are left, and `HOLD` any character. `SIXTIETHS` changes `BASE` in the middle: a digit in base 10, then one in base 6.
