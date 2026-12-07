# 5. Words

`(C)` marks a word that works in compiled code. `(T)` marks a word for compile time only (see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words)). Unmarked words work in both.

## 5.1 Stack

`DUP` `DROP` `SWAP` `OVER` `ROT` `-ROT` `NIP` `TUCK` `?DUP` `2DUP` `2DROP` `2SWAP` `2OVER` `2ROT` `PICK` `ROLL` `DEPTH` `CLEAR` `SP@` `SP!` `.S`

Return stack: `>R` `R>` `R@` `RDROP` `DUP>R` `2>R` `2R>` `2R@`. Each branch of an `IF … ELSE … THEN` may do its own `R>`, as long as the paths that meet at `THEN` have the same depth.

## 5.2 Arithmetic

- **Single:** `+` `-` `*` `/` `MOD` `/MOD` `*/` `*/MOD` `NEGATE` `ABS` `MAX` `MIN` `UMAX` `UMIN` `1+` `1-` `2+` `2-` `2*` `2/` `LSHIFT` `RSHIFT`
- **Mixed and double:** `M*` `UM*` `UM/MOD` `SM/REM` `FM/MOD` `M+` `M*/` `UM*/MOD` `S>D` `D>S` `D+` `D-` `DNEGATE` `DABS` `D2*` `D2/` `DMAX` `DMIN`
- **Cell sizes:** `CELL+` `CELLS` `CHAR+` `CHARS` `ALIGNED`

`/`, `MOD`, `/MOD`, `*/` and `*/MOD` round toward zero, using `SM/REM`, as Forth850 does.

## 5.3 Logic and comparison

- **Logic:** `AND` `OR` `XOR` `INVERT`
- **Single compare:** `=` `<>` `<` `>` `U<` `U>` `0=` `0<>` `0<` `0>` `WITHIN`
- **Double compare:** `D0=` `D0<` `D=` `D<` `DU<`

## 5.4 Memory and strings

- **Memory:** `@` `!` `C@` `C!` `2@` `2!` `+!` `ON` `OFF` `COUNT` `CMOVE` `CMOVE>` `MOVE` `FILL`
- **Buffers:** `PAD` `TIB` `BASE`
- **String literals:** `S"` `C"` `."` `SLITERAL`
- **Strings:** `COMPARE` `S=` `SEARCH` `/STRING` `-TRAILING` `TRIM` `-TRIM` `CHOP` `NEXT-CHAR` `ERASE` `BLANK`
- **Numbers:** `>NUMBER` `>DIGIT`
- **Characters:** `CHAR` `[CHAR]`

## 5.5 Output

- **Characters and text:** `EMIT` `TYPE` `CR` `SPACE` `SPACES` `PAGE` `BL`
- **Cursor:** `AT-XY` `X!` `Y!` `X@` `Y@`
- **Numbers:** `.` `U.` `.R` `U.R` `D.` `D.R` `?` `DECIMAL` `HEX`
- **Pictured numbers:** `<#` `#` `#S` `HOLD` `HOLDS` `SIGN` `#>`
- **Compile time:** `.(` prints at compile time.

## 5.6 Control structures

- **Branches:** `IF` `ELSE` `THEN` `AHEAD` `CASE` `OF` `ENDOF` `ENDCASE`
- **Indefinite loops:** `BEGIN` `UNTIL` `AGAIN` `WHILE` `REPEAT`
- **Counted loops:** `DO` `?DO` `LOOP` `+LOOP` `LEAVE` `UNLOOP` `I` `J` `K`
- **Leaving a word:** `EXIT` `RECURSE`

## 5.7 Defining words and data

- **Defining:** `:` `;` `CONSTANT` `2CONSTANT` `VARIABLE` `2VARIABLE` `CREATE` `DOES>` `BUFFER:`
- **Values:** `VALUE` `2VALUE` `TO` `+TO`
- **Deferred words:** `DEFER` `IS` `ACTION-OF` `DEFER!` `DEFER@`
- **Compile-time data (T):** `HERE` `ALLOT` `,` `C,` `ALIGN` `>BODY`
- **Constants from the prelude:** `TRUE` `FALSE`

## 5.8 Compiler words

- **Comments:** `(` `\`
- **Literals:** `LITERAL` `2LITERAL`
- **Compile state:** `[` `]`
- **Execution tokens:** `'` `[']` `EXECUTE` `COMPILE,`
- **Immediate words:** `IMMEDIATE` `POSTPONE` `[COMPILE]`
- **Files:** `INCLUDE file`

## 5.9 Exceptions and system

`CATCH` `THROW` `ABORT` `ABORT"` `UNDEF` `BYE`, plus `INP` and `OUT` for ports.

## 5.10 Number syntax

As in Forth850:
- **Base prefixes:** `$FF` (hex), `#99` (decimal), `%1010` (binary). Without a prefix the current `BASE` is used.
- **Characters:** `'A'` is a character literal.
- **Doubles:** a `.` anywhere in the number makes it a double, so `1.` and `100.000` are doubles.
- **Case:** names are not case-sensitive.

## 5.11 Not available yet

These Forth850 words are planned. They are recognised, but compiled code that uses them fails with "not implemented in the Z80 back end yet":

- `KEY` `KEY?` `GETKEY` `INKEY` `KEY-CLEAR` `BEEP` `TMP` `UMD*` `MD*`

These words do not exist yet: `ACCEPT` `EDIT` `DRAW` `VIEW` `REVERSE` `N>R` `NR>` `D*` `D/` `D/MOD` `DMOD` `UD/MOD`, and the floating-point words.
