# 5. Words

This chapter lists every word pkforth knows: first a summary in tables, then an entry for each word with its stack effect and, in most cases, an example.

- **Stack effects:** `( before -- after )`, with the top of the stack on the right. `n` is a signed number, `u` an unsigned one, `x` any cell, `d`/`ud` a double, `c-addr u` a string, `xt` an execution token, `flag` 0 or -1, and `( R: ... )` the return stack.
- **Where a word works:** unmarked words work everywhere: in compiled code, and outside definitions at compile time. **(C)** marks a word for compiled code, **(T)** a word for compile time only (see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words)), and **(G)** a word that needs the PC-G850VS screen.
- **Examples** are whole programs that compile with `pkforth --target z80` and print what is shown; `tests/doc_examples.py` checks each of them.

## 5.1 Summary

**[5.2 Stack](#52-stack)**

| Word | Stack | Description |
|---|---|---|
| [`DUP`](#dup) | `( x -- x x )` | Copy the top item. |
| [`DROP`](#drop) | `( x -- )` | Remove the top item. |
| [`SWAP`](#swap) | `( x1 x2 -- x2 x1 )` | Exchange the top two items. |
| [`OVER`](#over) | `( x1 x2 -- x1 x2 x1 )` | Copy the second item to the top. |
| [`ROT`](#rot) | `( x1 x2 x3 -- x2 x3 x1 )` | Bring the third item to the top. |
| [`-ROT`](#minus-rot) | `( x1 x2 x3 -- x3 x1 x2 )` | Move the top item down to third place: the opposite of `ROT`. |
| [`NIP`](#nip) | `( x1 x2 -- x2 )` | Remove the second item. |
| [`TUCK`](#tuck) | `( x1 x2 -- x2 x1 x2 )` | Copy the top item below the second. |
| [`?DUP`](#q-dup) | `( x -- 0 \| x x )` | Copy the top item if it is not zero. |
| [`PICK`](#pick) | `( xu ... x0 u -- xu ... x0 xu )` | Copy the item u places down (`0 PICK` is `DUP`, `1 PICK` is `OVER`). |
| [`ROLL`](#roll) | `( xu ... x0 u -- xu-1 ... x0 xu )` | Move the item u places down to the top (`1 ROLL` is `SWAP`, `2 ROLL` is `ROT`). |
| [`DEPTH`](#depth) | `( -- n )` | The number of items on the stack, not counting n. |
| [`CLEAR`](#clear) | `( ... -- )` | Empty the data stack. |
| [`SP@`](#sp-fetch) (C) | `( -- addr )` | The address of the top of the data stack (in memory, before addr was pushed). |
| [`SP!`](#sp-store) (C) | `( addr -- )` | Set the data-stack pointer to addr, as given by `SP@`. |
| [`.S`](#dot-s) | `( -- )` | Print the whole stack, bottom first, without changing it. |
| [`2DUP`](#2dup) | `( x1 x2 -- x1 x2 x1 x2 )` | Copy the top pair. |
| [`2DROP`](#2drop) | `( x1 x2 -- )` | Remove the top pair. |
| [`2SWAP`](#2swap) | `( x1 x2 x3 x4 -- x3 x4 x1 x2 )` | Exchange the top two pairs. |
| [`2OVER`](#2over) | `( x1 x2 x3 x4 -- x1 x2 x3 x4 x1 x2 )` | Copy the second pair to the top. |
| [`2ROT`](#2rot) | `( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 )` | Bring the third pair to the top. |
| [`>R`](#gt-r) (C) | `( x -- ) ( R: -- x )` | Move the top item to the return stack. |
| [`R>`](#r-gt) (C) | `( -- x ) ( R: x -- )` | Move the top of the return stack to the data stack. |
| [`R@`](#r-fetch) (C) | `( -- x ) ( R: x -- x )` | Copy the top of the return stack. |
| [`RDROP`](#rdrop) (C) | `( R: x -- )` | Remove the top of the return stack. |
| [`DUP>R`](#dup-gt-r) (C) | `( x -- x ) ( R: -- x )` | Copy the top item to the return stack: `DUP >R` in one word. |
| [`2>R`](#2-gt-r) (C) | `( x1 x2 -- ) ( R: -- x1 x2 )` | Move the top pair to the return stack. |
| [`2R>`](#2r-gt) (C) | `( -- x1 x2 ) ( R: x1 x2 -- )` | Move a pair back from the return stack. |
| [`2R@`](#2r-fetch) (C) | `( -- x1 x2 ) ( R: x1 x2 -- x1 x2 )` | Copy the pair on the return stack. |

**[5.3 Arithmetic](#53-arithmetic)**

| Word | Stack | Description |
|---|---|---|
| [`+`](#plus) | `( n1 n2 -- n3 )` | Add. |
| [`-`](#minus) | `( n1 n2 -- n3 )` | Subtract n2 from n1. |
| [`*`](#star) | `( n1 n2 -- n3 )` | Multiply (the low 16 bits of the product). |
| [`/`](#slash) | `( n1 n2 -- n3 )` | Divide, rounding toward zero (symmetric division, as Forth850). |
| [`MOD`](#mod) | `( n1 n2 -- n3 )` | The remainder of `/`; it has the sign of n1. |
| [`/MOD`](#slash-mod) | `( n1 n2 -- rem quot )` | Remainder and quotient, rounded toward zero. |
| [`*/`](#star-slash) | `( n1 n2 n3 -- n4 )` | n1 × n2 / n3, with a 32-bit intermediate product, so no precision is lost. |
| [`*/MOD`](#star-slash-mod) | `( n1 n2 n3 -- rem quot )` | Like `*/`, also giving the remainder. |
| [`NEGATE`](#negate) | `( n -- -n )` | Change the sign. |
| [`ABS`](#abs) | `( n -- u )` | The absolute value. |
| [`MAX`](#max) | `( n1 n2 -- n3 )` | The greater, signed. |
| [`MIN`](#min) | `( n1 n2 -- n3 )` | The smaller, signed. |
| [`UMAX`](#umax) | `( u1 u2 -- u3 )` | The greater, unsigned. |
| [`UMIN`](#umin) | `( u1 u2 -- u3 )` | The smaller, unsigned. |
| [`1+`](#1-plus) | `( n -- n+1 )` | Add 1. |
| [`1-`](#1-minus) | `( n -- n-1 )` | Subtract 1. |
| [`2+`](#2-plus) | `( n -- n+2 )` | Add 2. |
| [`2-`](#2-minus) | `( n -- n-2 )` | Subtract 2. |
| [`2*`](#2-star) | `( x -- x*2 )` | Shift left by one bit. |
| [`2/`](#2-slash) | `( x -- x/2 )` | Shift right by one bit, keeping the sign: rounds toward minus infinity. |
| [`LSHIFT`](#lshift) | `( x u -- x' )` | Shift left by u bits (0 when u is 16 or more). |
| [`RSHIFT`](#rshift) | `( x u -- x' )` | Shift right by u bits, filling with zeros (unsigned). |
| [`CELL+`](#cell-plus) | `( addr -- addr+2 )` | Add the size of a cell. |
| [`CELLS`](#cells) | `( n -- n*2 )` | The size of n cells. |
| [`CHAR+`](#char-plus) | `( addr -- addr+1 )` | Add the size of a character. |
| [`CHARS`](#chars) | `( n -- n )` | The size of n characters: does nothing. |
| [`ALIGNED`](#aligned) | `( addr -- addr )` | The Z80 needs no alignment: does nothing. |
| [`S>D`](#s-gt-d) | `( n -- d )` | Extend a single to a double, keeping the sign. |
| [`D>S`](#d-gt-s) | `( d -- n )` | Convert a double to a single. |
| [`D+`](#d-plus) | `( d1 d2 -- d3 )` | Add doubles. |
| [`D-`](#d-minus) | `( d1 d2 -- d3 )` | Subtract d2 from d1. |
| [`DNEGATE`](#dnegate) | `( d -- -d )` | Change the sign of a double. |
| [`DABS`](#dabs) | `( d -- ud )` | The absolute value of a double. |
| [`D2*`](#d2-star) | `( d -- d*2 )` | Shift a double left by one bit. |
| [`D2/`](#d2-slash) | `( d -- d/2 )` | Shift a double right by one bit, keeping the sign. |
| [`DMAX`](#dmax) | `( d1 d2 -- d3 )` | The greater double. |
| [`DMIN`](#dmin) | `( d1 d2 -- d3 )` | The smaller double. |
| [`M*`](#m-star) | `( n1 n2 -- d )` | Multiply two singles into a double, signed. |
| [`UM*`](#um-star) | `( u1 u2 -- ud )` | Multiply two singles into a double, unsigned. |
| [`UM/MOD`](#um-slash-mod) | `( ud u -- rem quot )` | Divide a double by a single, unsigned. |
| [`SM/REM`](#sm-slash-rem) | `( d n -- rem quot )` | Divide a double by a single, rounding toward zero (symmetric). |
| [`FM/MOD`](#fm-slash-mod) | `( d n -- rem quot )` | Divide a double by a single, rounding toward minus infinity (floored). |
| [`M+`](#m-plus) | `( d n -- d' )` | Add a single to a double; n is sign-extended. |
| [`M*/`](#m-star-slash) | `( d n1 n2 -- d' )` | d × n1 / n2 with a 48-bit intermediate product, rounded toward zero. |
| [`UM*/MOD`](#um-star-slash-mod) | `( ud u1 u2 -- rem ud' )` | ud × u1 / u2, unsigned, with a 48-bit intermediate product, and the remainder. |

**[5.4 Logic and comparison](#54-logic-and-comparison)**

| Word | Stack | Description |
|---|---|---|
| [`AND`](#and) | `( x1 x2 -- x3 )` | Bitwise and. |
| [`OR`](#or) | `( x1 x2 -- x3 )` | Bitwise or. |
| [`XOR`](#xor) | `( x1 x2 -- x3 )` | Bitwise exclusive or. |
| [`INVERT`](#invert) | `( x -- x' )` | Invert every bit. |
| [`=`](#eq) | `( x1 x2 -- flag )` | True if equal. |
| [`<>`](#lt-gt) | `( x1 x2 -- flag )` | True if different. |
| [`<`](#lt) | `( n1 n2 -- flag )` | True if n1 < n2, signed. |
| [`>`](#gt) | `( n1 n2 -- flag )` | True if n1 > n2, signed. |
| [`U<`](#u-lt) | `( u1 u2 -- flag )` | True if u1 < u2, unsigned. |
| [`U>`](#u-gt) | `( u1 u2 -- flag )` | True if u1 > u2, unsigned. |
| [`0=`](#0-eq) | `( x -- flag )` | True if zero. Also inverts a flag. |
| [`0<>`](#0-lt-gt) | `( x -- flag )` | True if not zero. |
| [`0<`](#0-lt) | `( n -- flag )` | True if negative. |
| [`0>`](#0-gt) | `( n -- flag )` | True if positive. |
| [`WITHIN`](#within) | `( n lo hi -- flag )` | True if lo ≤ n < hi (works for signed and unsigned numbers alike). |
| [`D0=`](#d0-eq) | `( d -- flag )` | True if the double is zero. |
| [`D0<`](#d0-lt) | `( d -- flag )` | True if the double is negative. |
| [`D=`](#d-eq) | `( d1 d2 -- flag )` | True if equal. |
| [`D<`](#d-lt) | `( d1 d2 -- flag )` | True if d1 < d2, signed. |
| [`DU<`](#du-lt) | `( ud1 ud2 -- flag )` | True if ud1 < ud2, unsigned. |

**[5.5 Memory](#55-memory)**

| Word | Stack | Description |
|---|---|---|
| [`@`](#fetch) | `( addr -- x )` | Fetch the cell at addr. |
| [`!`](#store) | `( x addr -- )` | Store x at addr. |
| [`C@`](#c-fetch) | `( addr -- char )` | Fetch the byte at addr. |
| [`C!`](#c-store) | `( char addr -- )` | Store the low byte of char at addr. |
| [`2@`](#2-fetch) | `( addr -- x1 x2 )` | Fetch a pair: x2 from addr, x1 from addr+2. Fetches a double stored with `2!`. |
| [`2!`](#2-store) | `( x1 x2 addr -- )` | Store a pair: x2 at addr, x1 at addr+2. |
| [`+!`](#plus-store) | `( n addr -- )` | Add n to the cell at addr. |
| [`ON`](#on) | `( addr -- )` | Store true (-1) at addr. |
| [`OFF`](#off) | `( addr -- )` | Store false (0) at addr. |
| [`CMOVE`](#cmove) | `( from to u -- )` | Copy u bytes, from the first byte up. |
| [`CMOVE>`](#cmove-gt) | `( from to u -- )` | Copy u bytes, from the last byte down: right for overlapping areas when `to` is above `from`. |
| [`MOVE`](#move) | `( from to u -- )` | Copy u bytes, in whichever direction is right when the areas overlap. |
| [`FILL`](#fill) | `( addr u char -- )` | Store char in u bytes from addr. |
| [`ERASE`](#erase) | `( addr u -- )` | Store 0 in u bytes. |
| [`BLANK`](#blank) | `( addr u -- )` | Store spaces in u bytes. |
| [`PAD`](#pad) (C) | `( -- addr )` | A 256-byte scratch buffer. |
| [`TIB`](#tib) (C) | `( -- addr )` | The 256-byte terminal input buffer (used by `ACCEPT` in Forth850). |
| [`BASE`](#base) | `( -- addr )` | The variable that holds the number base for input and output. |

**[5.6 Strings and characters](#56-strings-and-characters)**

| Word | Stack | Description |
|---|---|---|
| [`S"`](#s-quote) | `( "text<">" -- c-addr u )` | The string up to the next `"`, stored with the program. |
| [`C"`](#c-quote) | `( "text<">" -- c-addr )` | The same as a counted string. |
| [`."`](#dot-quote) | `( "text<">" -- )` | Print the string up to the next `"`. |
| [`SLITERAL`](#sliteral) (C) | `( c-addr u -- ) ( run time: -- c-addr u )` | Compile a string that was made at compile time. |
| [`COUNT`](#count) | `( c-addr -- c-addr+1 u )` | The characters and length of a counted string. |
| [`CHAR`](#char) (T) | `( "name" -- char )` | The first character of the next word, outside definitions. |
| <a href="#lbracket-char-rbracket"><code>[CHAR]</code></a> (C) | `( "name" -- ) ( run time: -- char )` | Compile the first character of the next word as a number. |
| [`BL`](#bl) | `( -- 32 )` | The space character. |
| [`TYPE`](#type) | `( c-addr u -- )` | Print u characters. |
| [`COMPARE`](#compare) | `( c-addr1 u1 c-addr2 u2 -- n )` | Compare two strings: -1 if the first sorts before the second, 0 if they are equal, 1 if after. |
| [`S=`](#s-eq) | `( c-addr1 u1 c-addr2 u2 -- flag )` | True if the strings are equal. |
| [`SEARCH`](#search) | `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )` | Look for the second string in the first. If found: the rest of the first string from the match, and true; else the first string unchanged, and false. |
| [`/STRING`](#slash-string) | `( c-addr u n -- c-addr+n u-n )` | Remove n characters from the start. |
| [`-TRAILING`](#minus-trailing) | `( c-addr u -- c-addr u' )` | Remove trailing spaces (and control characters). |
| [`TRIM`](#trim) | `( c-addr u char -- c-addr' u' )` | Remove leading characters equal to char. With `BL`, removes spaces and control characters. |
| [`-TRIM`](#minus-trim) | `( c-addr u char -- c-addr u' )` | Remove trailing characters equal to char (with `BL`: spaces and control characters). |
| [`CHOP`](#chop) | `( c-addr u char -- c-addr u' )` | Cut the string at the first char (with `BL`: the first space or control character). |
| [`NEXT-CHAR`](#next-minus-char) | `( c-addr u -- c-addr+1 u-1 char )` | Take the first character off the string. |
| [`>DIGIT`](#gt-digit) | `( char -- n )` | The value of a digit in the current `BASE`, or -1 if char is not one. |
| [`>NUMBER`](#gt-number) | `( ud c-addr u -- ud' c-addr' u' )` | Add the digits at the start of the string to ud (ud × `BASE` + digit for each), and return the rest of the string from the first non-digit. |

**[5.7 Output](#57-output)**

| Word | Stack | Description |
|---|---|---|
| [`EMIT`](#emit) | `( char -- )` | Print a character. On the PC-G850VS, control codes 8–13 and 28–31 move the cursor, as in Forth850. |
| [`CR`](#cr) | `( -- )` | Go to the start of the next line. |
| [`SPACE`](#space) | `( -- )` | Print a space. |
| [`SPACES`](#spaces) | `( n -- )` | Print n spaces (none if n ≤ 0). |
| [`PAGE`](#page) | `( -- )` | Clear the screen and put the cursor at the top left. With `--target z80`, sends a form feed (0Ch). |
| [`.`](#dot) | `( n -- )` | Print a signed number and a space. |
| [`U.`](#u-dot) | `( u -- )` | Print an unsigned number and a space. |
| [`.R`](#dot-r) | `( n width -- )` | Print a signed number right-aligned in width characters. |
| [`U.R`](#u-dot-r) | `( u width -- )` | Print an unsigned number right-aligned. |
| [`D.`](#d-dot) | `( d -- )` | Print a double and a space. |
| [`D.R`](#d-dot-r) | `( d width -- )` | Print a double right-aligned. |
| [`?`](#q) | `( addr -- )` | Print the number at addr: `@ .`. |
| [`DECIMAL`](#decimal) | `( -- )` | Use base 10 for numbers. |
| [`HEX`](#hex) | `( -- )` | Use base 16 for numbers. |
| [`<#`](#lt-num) | `( -- )` | Start building a number. |
| [`#`](#num) | `( ud -- ud' )` | Add the lowest digit of ud and divide it by `BASE`. |
| [`#S`](#num-s) | `( ud -- 0 0 )` | Add all the remaining digits (at least one). |
| [`HOLD`](#hold) | `( char -- )` | Add a character. |
| [`HOLDS`](#holds) | `( c-addr u -- )` | Add a string. |
| [`SIGN`](#sign) | `( n -- )` | Add a `-` if n is negative. |
| [`#>`](#num-gt) | `( ud -- c-addr u )` | End the number: drop ud and give the text. |
| [`AT-XY`](#at-minus-xy) (G) | `( x y -- )` | Move the cursor to column x, row y. |
| [`X!`](#x-store) (G) | `( x -- )` | Set the cursor column. |
| [`Y!`](#y-store) (G) | `( y -- )` | Set the cursor row. |
| [`X@`](#x-fetch) (G) | `( -- x )` | The cursor column. |
| [`Y@`](#y-fetch) (G) | `( -- y )` | The cursor row. |

**[5.8 Control structures](#58-control-structures)**

| Word | Stack | Description |
|---|---|---|
| [`IF`](#if) (C) | `( flag -- )` | Run the code up to `ELSE` or `THEN` if flag is true (not zero). |
| [`ELSE`](#else) (C) | `( -- )` | Start the code that runs when the `IF` flag is false. |
| [`THEN`](#then) (C) | `( -- )` | End an `IF`. |
| [`AHEAD`](#ahead) (C) | `( -- )` | Jump forward to the matching `THEN`, unconditionally (mostly for defining new control words). |
| [`CASE`](#case) (C) | `( x -- )` | Start a `CASE … ENDCASE` that compares x with each `OF` value. |
| [`OF`](#of) (C) | `( x1 x2 -- \| x1 )` | If x1 = x2, drop both and run the code up to `ENDOF`; else keep x1 and go to the next `OF`. |
| [`ENDOF`](#endof) (C) | `( -- )` | End an `OF` branch: continue after `ENDCASE`. |
| [`ENDCASE`](#endcase) (C) | `( x -- )` | End a `CASE`, dropping x. The code just before it runs when no `OF` matched, with x on the stack. |
| [`BEGIN`](#begin) (C) | `( -- )` | Start a loop that ends with `UNTIL`, `AGAIN` or `WHILE … REPEAT`. |
| [`UNTIL`](#until) (C) | `( flag -- )` | Go back to `BEGIN` while flag is false. |
| [`AGAIN`](#again) (C) | `( -- )` | Go back to `BEGIN` always: leave with `EXIT` or an exception. |
| [`WHILE`](#while) (C) | `( flag -- )` | If flag is false, leave the loop (after `REPEAT`). |
| [`REPEAT`](#repeat) (C) | `( -- )` | Go back to `BEGIN`; ends a `BEGIN … WHILE … REPEAT` loop. |
| [`DO`](#do) (C) | `( limit start -- )` | Start a loop with the index going from start up to limit - 1. It always runs at least once. |
| [`?DO`](#q-do) (C) | `( limit start -- )` | Like `DO`, but skips the loop when start = limit. |
| [`LOOP`](#loop) (C) | `( -- )` | Add 1 to the index; repeat until it reaches the limit. |
| [`+LOOP`](#plus-loop) (C) | `( n -- )` | Add n to the index; repeat until it crosses the boundary between limit - 1 and limit (going down too). |
| [`I`](#i) (C) | `( -- n )` | The index of the innermost loop. |
| [`J`](#j) (C) | `( -- n )` | The index of the next outer loop. |
| [`K`](#k) (C) | `( -- n )` | The index of the third loop out. |
| [`LEAVE`](#leave) (C) | `( -- )` | Leave the loop now: continue after `LOOP` or `+LOOP`. |
| [`UNLOOP`](#unloop) (C) | `( -- )` | Forget the loop parameters, before an `EXIT` from inside the loop. |
| [`EXIT`](#exit) (C) | `( -- )` | Return from the word now. |
| [`RECURSE`](#recurse) (C) | `( -- )` | Call the word being defined. |

**[5.9 Defining words and data](#59-defining-words-and-data)**

| Word | Stack | Description |
|---|---|---|
| [`:`](#colon) (T) | `( "name" -- )` | Start a new word. |
| [`;`](#semi) (T) | `( -- )` | End the definition. |
| [`CONSTANT`](#constant) (T) | `( x "name" -- )` | Define a word that gives x. |
| [`2CONSTANT`](#2constant) (T) | `( x1 x2 "name" -- )` | Define a word that gives a pair or double. |
| [`TRUE`](#true) | `( -- -1 )` | The true flag. |
| [`FALSE`](#false) | `( -- 0 )` | The false flag. |
| [`VARIABLE`](#variable) (T) | `( "name" -- )` | Define a word that gives the address of a cell. |
| [`2VARIABLE`](#2variable) (T) | `( "name" -- )` | Define a word that gives the address of two cells. |
| [`CREATE`](#create) (T) | `( "name" -- )` | Define a word that gives the address of the data space that follows (filled with `,` `C,` `ALLOT`). |
| [`DOES>`](#does-gt) (T) | `( -- )` | In a defining word: the code that words made by it run, with their data address on the stack. |
| [`BUFFER:`](#buffer-colon) (T) | `( u "name" -- )` | Define a word that gives the address of u bytes. |
| [`HERE`](#here) (T) | `( -- addr )` | The next free address of the data space. |
| [`ALLOT`](#allot) (T) | `( n -- )` | Reserve n bytes of data space. |
| [`,`](#comma) (T) | `( x -- )` | Store a cell in the data space. |
| [`C,`](#c-comma) (T) | `( char -- )` | Store a byte in the data space. |
| [`ALIGN`](#align) (T) | `( -- )` | Align the data space: does nothing on the Z80. |
| [`>BODY`](#gt-body) (T) | `( xt -- addr )` | The data address of a word made with `CREATE`. |
| [`VALUE`](#value) (T) | `( x "name" -- )` | Define a word that gives x, which `TO` can change. |
| [`2VALUE`](#2value) (T) | `( x1 x2 "name" -- )` | A value of two cells. |
| [`TO`](#to) | `( x "name" -- )` | Change a `VALUE` or `2VALUE`. |
| [`+TO`](#plus-to) | `( n "name" -- )` | Add n to a `VALUE`. |
| [`DEFER`](#defer) (T) | `( "name" -- )` | Define a deferred word. |
| [`IS`](#is) | `( xt "name" -- )` | Set what a deferred word calls. |
| [`ACTION-OF`](#action-minus-of) | `( "name" -- xt )` | The xt that a deferred word calls. |
| [`DEFER!`](#defer-store) | `( xt2 xt1 -- )` | Set the deferred word whose xt is xt1 to call xt2. |
| [`DEFER@`](#defer-fetch) | `( xt1 -- xt2 )` | The xt that the deferred word xt1 calls. |

**[5.10 Compiler words](#510-compiler-words)**

| Word | Stack | Description |
|---|---|---|
| [`(`](#paren) | `( "text<)>" -- )` | A comment up to `)`; used for stack comments. |
| [`\`](#backslash) | `( "text" -- )` | A comment up to the end of the line. |
| [`.(`](#dot-paren) (T) | `( "text<)>" -- )` | Print text up to `)` while compiling (on the PC, not in the program). |
| <a href="#lbracket"><code>[</code></a> | `( -- )` | Stop compiling: what follows runs at compile time, up to `]`. |
| <a href="#rbracket"><code>]</code></a> (T) | `( -- )` | Start compiling again. |
| [`LITERAL`](#literal) (C) | `( x -- ) ( run time: -- x )` | Compile x, computed at compile time, as a number. |
| [`2LITERAL`](#2literal) (C) | `( x1 x2 -- ) ( run time: -- x1 x2 )` | Compile a pair or double. |
| [`'`](#tick) (T) | `( "name" -- xt )` | The xt of the next word, outside definitions. |
| <a href="#lbracket-tick-rbracket"><code>[']</code></a> (C) | `( "name" -- ) ( run time: -- xt )` | Compile the xt of the next word. |
| [`EXECUTE`](#execute) | `( ... xt -- ... )` | Run the word whose xt is given. |
| [`COMPILE,`](#compile-comma) (T) | `( xt -- )` | Compile a call to xt into the definition being compiled (in an `IMMEDIATE` word). |
| [`IMMEDIATE`](#immediate) (T) | `( -- )` | Make the last word immediate. |
| [`POSTPONE`](#postpone) (T) | `( "name" -- )` | In an immediate word: compile the next word into the definition that uses it, even if it is immediate. |
| <a href="#lbracket-compile-rbracket"><code>[COMPILE]</code></a> (T) | `( "name" -- )` | Compile the next word, even if it is immediate (older form of `POSTPONE`). |
| [`INCLUDE`](#include) (T) | `( "file" -- )` | Compile another source file here. It is looked for in the including file's folder, then in the `-I` folders. |

**[5.11 Exceptions and system](#511-exceptions-and-system)**

| Word | Stack | Description |
|---|---|---|
| [`CATCH`](#catch) (C) | `( ... xt -- ... 0 \| ... n )` | Run xt. If it raises an exception, restore the data stack depth and give the code n; else 0. |
| [`THROW`](#throw) | `( n -- )` | Raise exception n, if n is not 0. |
| [`ABORT`](#abort) (C) | `( -- )` | Raise -1: ends the program without a message, unless it is caught. |
| [`ABORT"`](#abort-quote) (C) | `( flag "text<">" -- )` | If flag is true, raise -2 with the message: shows it and ends the program, unless it is caught. |
| [`UNDEF`](#undef) (C) | `( -- )` | Raise -256: what a deferred word does before `IS`. |
| [`BYE`](#bye) (C) | `( -- )` | End the program now, back to BASIC or the monitor. |
| [`INP`](#inp) (C) | `( port -- char )` | Read a byte from an I/O port. |
| [`OUT`](#out) (C) | `( char port -- )` | Write a byte to an I/O port. (With `--target z80`, port 1 is the console.) |

## 5.2 Stack

The data stack holds 16-bit cells. In the stack comments, the top of the stack is on the right.

<a id="dup"></a>
#### `DUP` `( x -- x x )`

Copy the top item.

```forth
: MAIN  5 DUP . . ;
```
Prints `5 5`.

<a id="drop"></a>
#### `DROP` `( x -- )`

Remove the top item.

```forth
: MAIN  1 2 DROP . ;
```
Prints `1`.

<a id="swap"></a>
#### `SWAP` `( x1 x2 -- x2 x1 )`

Exchange the top two items.

```forth
: MAIN  1 2 SWAP . . ;
```
Prints `1 2`.

<a id="over"></a>
#### `OVER` `( x1 x2 -- x1 x2 x1 )`

Copy the second item to the top.

```forth
: MAIN  1 2 OVER . . . ;
```
Prints `1 2 1`.

<a id="rot"></a>
#### `ROT` `( x1 x2 x3 -- x2 x3 x1 )`

Bring the third item to the top.

```forth
: MAIN  1 2 3 ROT . . . ;
```
Prints `1 3 2`.

<a id="minus-rot"></a>
#### `-ROT` `( x1 x2 x3 -- x3 x1 x2 )`

Move the top item down to third place: the opposite of `ROT`.

```forth
: MAIN  1 2 3 -ROT . . . ;
```
Prints `2 1 3`.

<a id="nip"></a>
#### `NIP` `( x1 x2 -- x2 )`

Remove the second item.

```forth
: MAIN  1 2 NIP . ;
```
Prints `2`.

<a id="tuck"></a>
#### `TUCK` `( x1 x2 -- x2 x1 x2 )`

Copy the top item below the second.

```forth
: MAIN  1 2 TUCK . . . ;
```
Prints `2 1 2`.

<a id="q-dup"></a>
#### `?DUP` `( x -- 0 | x x )`

Copy the top item if it is not zero. Typically used before `IF`, so that the value is there only when it is used.

```forth
: MAIN  0 ?DUP . 5 ?DUP . . ;
```
Prints `0 5 5`.

<a id="pick"></a>
#### `PICK` `( xu ... x0 u -- xu ... x0 xu )`

Copy the item u places down (`0 PICK` is `DUP`, `1 PICK` is `OVER`).

```forth
: MAIN  10 20 30 2 PICK . ;
```
Prints `10`.

<a id="roll"></a>
#### `ROLL` `( xu ... x0 u -- xu-1 ... x0 xu )`

Move the item u places down to the top (`1 ROLL` is `SWAP`, `2 ROLL` is `ROT`). Written in Forth in the prelude, with `RECURSE`: slow for a large u.

```forth
: MAIN  1 2 3 4 5  2 ROLL .S ;
```
Prints `1 2 4 5 3`.

<a id="depth"></a>
#### `DEPTH` `( -- n )`

The number of items on the stack, not counting n.

```forth
: MAIN  1 2 3 DEPTH . ;
```
Prints `3`.

<a id="clear"></a>
#### `CLEAR` `( ... -- )`

Empty the data stack.

```forth
: MAIN  1 2 3 CLEAR DEPTH . ;
```
Prints `0`.

<a id="sp-fetch"></a>
#### `SP@` `( -- addr )` (C)

The address of the top of the data stack (in memory, before addr was pushed). Mostly useful with `SP!`, to save the stack pointer and restore it later.

<a id="sp-store"></a>
#### `SP!` `( addr -- )` (C)

Set the data-stack pointer to addr, as given by `SP@`.

```forth
: MAIN  SP@  1 2  ROT SP!  DEPTH . ;
```
Prints `0`.

<a id="dot-s"></a>
#### `.S` `( -- )`

Print the whole stack, bottom first, without changing it.

```forth
: MAIN  1 2 3 .S ;
```
Prints `1 2 3`.

### Pairs of cells

<a id="2dup"></a>
#### `2DUP` `( x1 x2 -- x1 x2 x1 x2 )`

Copy the top pair.

```forth
: MAIN  1 2 2DUP . . . . ;
```
Prints `2 1 2 1`.

<a id="2drop"></a>
#### `2DROP` `( x1 x2 -- )`

Remove the top pair.

```forth
: MAIN  1 2 3 2DROP . ;
```
Prints `1`.

<a id="2swap"></a>
#### `2SWAP` `( x1 x2 x3 x4 -- x3 x4 x1 x2 )`

Exchange the top two pairs.

```forth
: MAIN  1 2 3 4 2SWAP . . . . ;
```
Prints `2 1 4 3`.

<a id="2over"></a>
#### `2OVER` `( x1 x2 x3 x4 -- x1 x2 x3 x4 x1 x2 )`

Copy the second pair to the top.

```forth
: MAIN  1 2 3 4 2OVER .S ;
```
Prints `1 2 3 4 1 2`.

<a id="2rot"></a>
#### `2ROT` `( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 )`

Bring the third pair to the top.

```forth
: MAIN  1 2 3 4 5 6 2ROT .S ;
```
Prints `3 4 5 6 1 2`.

### Return stack

<a id="gt-r"></a>
#### `>R` `( x -- ) ( R: -- x )` (C)

Move the top item to the return stack. Within one word, every `>R` must be matched by an `R>` (or `RDROP`) on each path, and the paths that meet at a `THEN` must have the same depth. Inside a `DO` loop, values pushed before the loop stay reachable with `R@` (the loop parameters are kept elsewhere; see [chapter 6](06-differences-from-forth850.md)).

```forth
: MAIN  5 >R  1 .  R> . ;
```
Prints `1 5`.

<a id="r-gt"></a>
#### `R>` `( -- x ) ( R: x -- )` (C)

Move the top of the return stack to the data stack.

```forth
: MAIN  1 2 >R . R> . ;
```
Prints `1 2`.

<a id="r-fetch"></a>
#### `R@` `( -- x ) ( R: x -- x )` (C)

Copy the top of the return stack.

```forth
: MAIN  7 >R R@ . R> . ;
```
Prints `7 7`.

<a id="rdrop"></a>
#### `RDROP` `( R: x -- )` (C)

Remove the top of the return stack.

```forth
: MAIN  9 >R RDROP 1 . ;
```
Prints `1`.

<a id="dup-gt-r"></a>
#### `DUP>R` `( x -- x ) ( R: -- x )` (C)

Copy the top item to the return stack: `DUP >R` in one word.

```forth
: MAIN  7 DUP>R . R> . ;
```
Prints `7 7`.

<a id="2-gt-r"></a>
#### `2>R` `( x1 x2 -- ) ( R: -- x1 x2 )` (C)

Move the top pair to the return stack.

```forth
: MAIN  1 2 2>R 2R> . . ;
```
Prints `2 1`.

<a id="2r-gt"></a>
#### `2R>` `( -- x1 x2 ) ( R: x1 x2 -- )` (C)

Move a pair back from the return stack.

```forth
: MAIN  1 2 2>R 3 . 2R> . . ;
```
Prints `3 2 1`.

<a id="2r-fetch"></a>
#### `2R@` `( -- x1 x2 ) ( R: x1 x2 -- x1 x2 )` (C)

Copy the pair on the return stack.

```forth
: MAIN  1 2 2>R 2R@ . . 2R> 2DROP ;
```
Prints `2 1`.

## 5.3 Arithmetic

Numbers are 16-bit two's complement. `+`, `-` and `*` wrap around on overflow; nothing is checked. Division by zero is not checked either: the result is meaningless.

### Single cells

<a id="plus"></a>
#### `+` `( n1 n2 -- n3 )`

Add.

```forth
: MAIN  7 3 + . ;
```
Prints `10`.

<a id="minus"></a>
#### `-` `( n1 n2 -- n3 )`

Subtract n2 from n1.

```forth
: MAIN  7 3 - . ;
```
Prints `4`.

<a id="star"></a>
#### `*` `( n1 n2 -- n3 )`

Multiply (the low 16 bits of the product).

```forth
: MAIN  7 3 * . ;
```
Prints `21`.

<a id="slash"></a>
#### `/` `( n1 n2 -- n3 )`

Divide, rounding toward zero (symmetric division, as Forth850).

```forth
: MAIN  7 2 / .  -7 2 / . ;
```
Prints `3 -3`.

<a id="mod"></a>
#### `MOD` `( n1 n2 -- n3 )`

The remainder of `/`; it has the sign of n1.

```forth
: MAIN  7 2 MOD .  -7 2 MOD . ;
```
Prints `1 -1`.

<a id="slash-mod"></a>
#### `/MOD` `( n1 n2 -- rem quot )`

Remainder and quotient, rounded toward zero.

```forth
: MAIN  7 2 /MOD . . ;
```
Prints `3 1`.

<a id="star-slash"></a>
#### `*/` `( n1 n2 n3 -- n4 )`

n1 × n2 / n3, with a 32-bit intermediate product, so no precision is lost.

```forth
: MAIN  1000 1000 300 */ . ;
```
Prints `3333`.

<a id="star-slash-mod"></a>
#### `*/MOD` `( n1 n2 n3 -- rem quot )`

Like `*/`, also giving the remainder.

```forth
: MAIN  10 3 4 */MOD . . ;
```
Prints `7 2`.

<a id="negate"></a>
#### `NEGATE` `( n -- -n )`

Change the sign.

```forth
: MAIN  5 NEGATE . ;
```
Prints `-5`.

<a id="abs"></a>
#### `ABS` `( n -- u )`

The absolute value.

```forth
: MAIN  -5 ABS . ;
```
Prints `5`.

<a id="max"></a>
#### `MAX` `( n1 n2 -- n3 )`

The greater, signed.

```forth
: MAIN  3 9 MAX .  -1 1 MAX . ;
```
Prints `9 1`.

<a id="min"></a>
#### `MIN` `( n1 n2 -- n3 )`

The smaller, signed.

```forth
: MAIN  3 9 MIN . ;
```
Prints `3`.

<a id="umax"></a>
#### `UMAX` `( u1 u2 -- u3 )`

The greater, unsigned.

```forth
: MAIN  -1 1 UMAX U. ;
```
Prints `65535`.

<a id="umin"></a>
#### `UMIN` `( u1 u2 -- u3 )`

The smaller, unsigned.

```forth
: MAIN  -1 1 UMIN U. ;
```
Prints `1`.

<a id="1-plus"></a>
#### `1+` `( n -- n+1 )`

Add 1.

```forth
: MAIN  5 1+ . ;
```
Prints `6`.

<a id="1-minus"></a>
#### `1-` `( n -- n-1 )`

Subtract 1.

```forth
: MAIN  5 1- . ;
```
Prints `4`.

<a id="2-plus"></a>
#### `2+` `( n -- n+2 )`

Add 2.

```forth
: MAIN  5 2+ . ;
```
Prints `7`.

<a id="2-minus"></a>
#### `2-` `( n -- n-2 )`

Subtract 2.

```forth
: MAIN  5 2- . ;
```
Prints `3`.

<a id="2-star"></a>
#### `2*` `( x -- x*2 )`

Shift left by one bit.

```forth
: MAIN  5 2* . ;
```
Prints `10`.

<a id="2-slash"></a>
#### `2/` `( x -- x/2 )`

Shift right by one bit, keeping the sign: rounds toward minus infinity.

```forth
: MAIN  -7 2/ . ;
```
Prints `-4`.

<a id="lshift"></a>
#### `LSHIFT` `( x u -- x' )`

Shift left by u bits (0 when u is 16 or more).

```forth
: MAIN  1 4 LSHIFT . ;
```
Prints `16`.

<a id="rshift"></a>
#### `RSHIFT` `( x u -- x' )`

Shift right by u bits, filling with zeros (unsigned).

```forth
: MAIN  -16 2 RSHIFT . ;
```
Prints `16380`.

### Cell and character sizes

<a id="cell-plus"></a>
#### `CELL+` `( addr -- addr+2 )`

Add the size of a cell.

```forth
: MAIN  100 CELL+ . ;
```
Prints `102`.

<a id="cells"></a>
#### `CELLS` `( n -- n*2 )`

The size of n cells.

```forth
: MAIN  3 CELLS . ;
```
Prints `6`.

<a id="char-plus"></a>
#### `CHAR+` `( addr -- addr+1 )`

Add the size of a character.

```forth
: MAIN  100 CHAR+ . ;
```
Prints `101`.

<a id="chars"></a>
#### `CHARS` `( n -- n )`

The size of n characters: does nothing.

```forth
: MAIN  3 CHARS . ;
```
Prints `3`.

<a id="aligned"></a>
#### `ALIGNED` `( addr -- addr )`

The Z80 needs no alignment: does nothing.

```forth
: MAIN  5 ALIGNED . ;
```
Prints `5`.

### Double cells and mixed precision

A double (d, ud) is two cells, the high cell on top. A number with a `.` in it is a double: `100000.`.

<a id="s-gt-d"></a>
#### `S>D` `( n -- d )`

Extend a single to a double, keeping the sign.

```forth
: MAIN  -5 S>D D. ;
```
Prints `-5`.

<a id="d-gt-s"></a>
#### `D>S` `( d -- n )`

Convert a double to a single. Raises -11 (result out of range) when d is not in -32768 … 65535, as Forth850 does.

```forth
: MAIN  -5. D>S . ;
```
Prints `-5`.

<a id="d-plus"></a>
#### `D+` `( d1 d2 -- d3 )`

Add doubles.

```forth
: MAIN  100000. 1. D+ D. ;
```
Prints `100001`.

<a id="d-minus"></a>
#### `D-` `( d1 d2 -- d3 )`

Subtract d2 from d1.

```forth
: MAIN  1. 2. D- D. ;
```
Prints `-1`.

<a id="dnegate"></a>
#### `DNEGATE` `( d -- -d )`

Change the sign of a double.

```forth
: MAIN  5. DNEGATE D. ;
```
Prints `-5`.

<a id="dabs"></a>
#### `DABS` `( d -- ud )`

The absolute value of a double.

```forth
: MAIN  -70000. DABS D. ;
```
Prints `70000`.

<a id="d2-star"></a>
#### `D2*` `( d -- d*2 )`

Shift a double left by one bit.

```forth
: MAIN  70000. D2* D. ;
```
Prints `140000`.

<a id="d2-slash"></a>
#### `D2/` `( d -- d/2 )`

Shift a double right by one bit, keeping the sign.

```forth
: MAIN  -5. D2/ D. ;
```
Prints `-3`.

<a id="dmax"></a>
#### `DMAX` `( d1 d2 -- d3 )`

The greater double.

```forth
: MAIN  1. 2. DMAX D. ;
```
Prints `2`.

<a id="dmin"></a>
#### `DMIN` `( d1 d2 -- d3 )`

The smaller double.

```forth
: MAIN  1. 2. DMIN D. ;
```
Prints `1`.

<a id="m-star"></a>
#### `M*` `( n1 n2 -- d )`

Multiply two singles into a double, signed.

```forth
: MAIN  1000 1000 M* D. ;
```
Prints `1000000`.

<a id="um-star"></a>
#### `UM*` `( u1 u2 -- ud )`

Multiply two singles into a double, unsigned.

```forth
: MAIN  60000 3 UM* D. ;
```
Prints `180000`.

<a id="um-slash-mod"></a>
#### `UM/MOD` `( ud u -- rem quot )`

Divide a double by a single, unsigned.

```forth
: MAIN  100000. 7 UM/MOD . . ;
```
Prints `14285 5`.

<a id="sm-slash-rem"></a>
#### `SM/REM` `( d n -- rem quot )`

Divide a double by a single, rounding toward zero (symmetric).

```forth
: MAIN  -7. 2 SM/REM . . ;
```
Prints `-3 -1`.

<a id="fm-slash-mod"></a>
#### `FM/MOD` `( d n -- rem quot )`

Divide a double by a single, rounding toward minus infinity (floored). Follows the standard; Forth850's `FM/MOD` gives wrong results in some cases (see [chapter 6](06-differences-from-forth850.md)).

```forth
: MAIN  -7 S>D 2 FM/MOD . . ;
```
Prints `-4 1`.

<a id="m-plus"></a>
#### `M+` `( d n -- d' )`

Add a single to a double; n is sign-extended.

```forth
: MAIN  1. -1 M+ D. ;
```
Prints `0`.

<a id="m-star-slash"></a>
#### `M*/` `( d n1 n2 -- d' )`

d × n1 / n2 with a 48-bit intermediate product, rounded toward zero.

```forth
: MAIN  100000. 3 2 M*/ D. ;
```
Prints `150000`.

<a id="um-star-slash-mod"></a>
#### `UM*/MOD` `( ud u1 u2 -- rem ud' )`

ud × u1 / u2, unsigned, with a 48-bit intermediate product, and the remainder.

```forth
: MAIN  100000. 3 7 UM*/MOD D. . ;
```
Prints `42857 1`.

## 5.4 Logic and comparison

A true flag is -1 (all bits set) and false is 0. Words that take a flag treat any non-zero value as true.

### Bitwise logic

<a id="and"></a>
#### `AND` `( x1 x2 -- x3 )`

Bitwise and.

```forth
: MAIN  12 10 AND . ;
```
Prints `8`.

<a id="or"></a>
#### `OR` `( x1 x2 -- x3 )`

Bitwise or.

```forth
: MAIN  12 10 OR . ;
```
Prints `14`.

<a id="xor"></a>
#### `XOR` `( x1 x2 -- x3 )`

Bitwise exclusive or.

```forth
: MAIN  12 10 XOR . ;
```
Prints `6`.

<a id="invert"></a>
#### `INVERT` `( x -- x' )`

Invert every bit.

```forth
: MAIN  0 INVERT . ;
```
Prints `-1`.

### Comparing single cells

<a id="eq"></a>
#### `=` `( x1 x2 -- flag )`

True if equal.

```forth
: MAIN  1 1 = .  1 2 = . ;
```
Prints `-1 0`.

<a id="lt-gt"></a>
#### `<>` `( x1 x2 -- flag )`

True if different.

```forth
: MAIN  1 2 <> . ;
```
Prints `-1`.

<a id="lt"></a>
#### `<` `( n1 n2 -- flag )`

True if n1 < n2, signed.

```forth
: MAIN  -1 1 < . ;
```
Prints `-1`.

<a id="gt"></a>
#### `>` `( n1 n2 -- flag )`

True if n1 > n2, signed.

```forth
: MAIN  1 2 > . ;
```
Prints `0`.

<a id="u-lt"></a>
#### `U<` `( u1 u2 -- flag )`

True if u1 < u2, unsigned.

```forth
: MAIN  -1 1 U< . ;
```
Prints `0`.

<a id="u-gt"></a>
#### `U>` `( u1 u2 -- flag )`

True if u1 > u2, unsigned.

```forth
: MAIN  -1 1 U> . ;
```
Prints `-1`.

<a id="0-eq"></a>
#### `0=` `( x -- flag )`

True if zero. Also inverts a flag.

```forth
: MAIN  0 0= .  5 0= . ;
```
Prints `-1 0`.

<a id="0-lt-gt"></a>
#### `0<>` `( x -- flag )`

True if not zero.

```forth
: MAIN  5 0<> . ;
```
Prints `-1`.

<a id="0-lt"></a>
#### `0<` `( n -- flag )`

True if negative.

```forth
: MAIN  -5 0< . ;
```
Prints `-1`.

<a id="0-gt"></a>
#### `0>` `( n -- flag )`

True if positive.

```forth
: MAIN  0 0> . ;
```
Prints `0`.

<a id="within"></a>
#### `WITHIN` `( n lo hi -- flag )`

True if lo ≤ n < hi (works for signed and unsigned numbers alike).

```forth
: MAIN  5 0 10 WITHIN .  10 0 10 WITHIN . ;
```
Prints `-1 0`.

### Comparing doubles

<a id="d0-eq"></a>
#### `D0=` `( d -- flag )`

True if the double is zero.

```forth
: MAIN  0. D0= . ;
```
Prints `-1`.

<a id="d0-lt"></a>
#### `D0<` `( d -- flag )`

True if the double is negative.

```forth
: MAIN  -1. D0< . ;
```
Prints `-1`.

<a id="d-eq"></a>
#### `D=` `( d1 d2 -- flag )`

True if equal.

```forth
: MAIN  70000. 70000. D= . ;
```
Prints `-1`.

<a id="d-lt"></a>
#### `D<` `( d1 d2 -- flag )`

True if d1 < d2, signed.

```forth
: MAIN  -1. 1. D< . ;
```
Prints `-1`.

<a id="du-lt"></a>
#### `DU<` `( ud1 ud2 -- flag )`

True if ud1 < ud2, unsigned.

```forth
: MAIN  -1. 1. DU< . ;
```
Prints `0`.

## 5.5 Memory

Addresses are 16 bits. Cells are stored low byte first, as the Z80 does.

<a id="fetch"></a>
#### `@` `( addr -- x )`

Fetch the cell at addr.

```forth
VARIABLE V
: MAIN  42 V !  V @ . ;
```
Prints `42`.

<a id="store"></a>
#### `!` `( x addr -- )`

Store x at addr.

```forth
VARIABLE V
: MAIN  42 V !  V ? ;
```
Prints `42`.

<a id="c-fetch"></a>
#### `C@` `( addr -- char )`

Fetch the byte at addr.

```forth
CREATE B  65 C,
: MAIN  B C@ . ;
```
Prints `65`.

<a id="c-store"></a>
#### `C!` `( char addr -- )`

Store the low byte of char at addr.

```forth
CREATE B  0 C,
: MAIN  'x' B C!  B 1 TYPE ;
```
Prints `x`.

<a id="2-fetch"></a>
#### `2@` `( addr -- x1 x2 )`

Fetch a pair: x2 from addr, x1 from addr+2. Fetches a double stored with `2!`.

```forth
2VARIABLE DV
: MAIN  123456. DV 2!  DV 2@ D. ;
```
Prints `123456`.

<a id="2-store"></a>
#### `2!` `( x1 x2 addr -- )`

Store a pair: x2 at addr, x1 at addr+2.

```forth
2VARIABLE DV
: MAIN  1 2 DV 2!  DV 2@ . . ;
```
Prints `2 1`.

<a id="plus-store"></a>
#### `+!` `( n addr -- )`

Add n to the cell at addr.

```forth
VARIABLE V
: MAIN  5 V !  3 V +!  V ? ;
```
Prints `8`.

<a id="on"></a>
#### `ON` `( addr -- )`

Store true (-1) at addr.

```forth
VARIABLE V
: MAIN  V ON  V ? ;
```
Prints `-1`.

<a id="off"></a>
#### `OFF` `( addr -- )`

Store false (0) at addr.

```forth
VARIABLE V
: MAIN  V ON V OFF  V ? ;
```
Prints `0`.

<a id="cmove"></a>
#### `CMOVE` `( from to u -- )`

Copy u bytes, from the first byte up. When the areas overlap and `to` is above `from`, the bytes copied first are copied again: this fills.

```forth
CREATE B  'a' C, 'b' C, 'c' C, 'd' C,
: MAIN  B B 1+ 3 CMOVE  B 4 TYPE ;
```
Prints `aaaa`.

<a id="cmove-gt"></a>
#### `CMOVE>` `( from to u -- )`

Copy u bytes, from the last byte down: right for overlapping areas when `to` is above `from`.

```forth
CREATE B  'a' C, 'b' C, 'c' C, 'd' C,
: MAIN  B B 1+ 3 CMOVE>  B 4 TYPE ;
```
Prints `aabc`.

<a id="move"></a>
#### `MOVE` `( from to u -- )`

Copy u bytes, in whichever direction is right when the areas overlap.

```forth
CREATE B  'a' C, 'b' C, 'c' C, 'd' C,
: MAIN  B 1+ B 3 MOVE  B 4 TYPE ;
```
Prints `bcdd`.

<a id="fill"></a>
#### `FILL` `( addr u char -- )`

Store char in u bytes from addr.

```forth
CREATE B  5 ALLOT
: MAIN  B 5 '*' FILL  B 5 TYPE ;
```
Prints `*****`.

<a id="erase"></a>
#### `ERASE` `( addr u -- )`

Store 0 in u bytes.

```forth
CREATE B  5 ALLOT
: MAIN  B 5 ERASE  B C@ . ;
```
Prints `0`.

<a id="blank"></a>
#### `BLANK` `( addr u -- )`

Store spaces in u bytes.

```forth
CREATE B  3 ALLOT
: MAIN  B 3 BLANK  '|' EMIT B 3 TYPE '|' EMIT ;
```
Prints `|   |`.

### Fixed buffers

The addresses are the machine's: 7B00h and 7C00h on the PC-G850VS, as in Forth850; FB00h and FC00h with `--target z80`.

<a id="pad"></a>
#### `PAD` `( -- addr )` (C)

A 256-byte scratch buffer.

```forth
: MAIN  PAD 3 'z' FILL  PAD 3 TYPE ;
```
Prints `zzz`.

<a id="tib"></a>
#### `TIB` `( -- addr )` (C)

The 256-byte terminal input buffer (used by `ACCEPT` in Forth850).

```forth
: MAIN  TIB HEX U. ;
```
Prints `FC00`.

<a id="base"></a>
#### `BASE` `( -- addr )`

The variable that holds the number base for input and output.

```forth
: MAIN  2 BASE !  5 .  DECIMAL ;
```
Prints `101`.

## 5.6 Strings and characters

A string is usually given by its address and length, `( c-addr u )`. A counted string is a length byte followed by the characters.

### String literals

<a id="s-quote"></a>
#### `S"` `( "text<">" -- c-addr u )`

The string up to the next `"`, stored with the program.

```forth
: MAIN  S" hello" TYPE ;
```
Prints `hello`.

<a id="c-quote"></a>
#### `C"` `( "text<">" -- c-addr )`

The same as a counted string.

```forth
: MAIN  C" hello" COUNT TYPE ;
```
Prints `hello`.

<a id="dot-quote"></a>
#### `."` `( "text<">" -- )`

Print the string up to the next `"`.

```forth
: MAIN  ." Hello" ;
```
Prints `Hello`.

<a id="sliteral"></a>
#### `SLITERAL` `( c-addr u -- ) ( run time: -- c-addr u )` (C)

Compile a string that was made at compile time.

```forth
: MAIN  [ S" abc" ] SLITERAL TYPE ;
```
Prints `abc`.

<a id="count"></a>
#### `COUNT` `( c-addr -- c-addr+1 u )`

The characters and length of a counted string.

```forth
: MAIN  C" four" COUNT . DROP ;
```
Prints `4`.

### Characters

<a id="char"></a>
#### `CHAR` `( "name" -- char )` (T)

The first character of the next word, outside definitions. In a definition, use `[CHAR]` or a character literal (`'A'`).

```forth
CHAR A CONSTANT LETTER
: MAIN  LETTER EMIT ;
```
Prints `A`.

<a id="lbracket-char-rbracket"></a>
#### `[CHAR]` `( "name" -- ) ( run time: -- char )` (C)

Compile the first character of the next word as a number.

```forth
: MAIN  [CHAR] B EMIT ;
```
Prints `B`.

<a id="bl"></a>
#### `BL` `( -- 32 )`

The space character.

```forth
: MAIN  BL . ;
```
Prints `32`.

### Working with strings

<a id="type"></a>
#### `TYPE` `( c-addr u -- )`

Print u characters.

```forth
: MAIN  S" hello" DROP 3 TYPE ;
```
Prints `hel`.

<a id="compare"></a>
#### `COMPARE` `( c-addr1 u1 c-addr2 u2 -- n )`

Compare two strings: -1 if the first sorts before the second, 0 if they are equal, 1 if after.

```forth
: MAIN  S" abc" S" abd" COMPARE .  S" b" S" a" COMPARE . ;
```
Prints `-1 1`.

<a id="s-eq"></a>
#### `S=` `( c-addr1 u1 c-addr2 u2 -- flag )`

True if the strings are equal.

```forth
: MAIN  S" abc" S" abc" S= . ;
```
Prints `-1`.

<a id="search"></a>
#### `SEARCH` `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )`

Look for the second string in the first. If found: the rest of the first string from the match, and true; else the first string unchanged, and false.

```forth
: MAIN  S" hello world" S" wor" SEARCH . TYPE ;
```
Prints `-1 world`.

<a id="slash-string"></a>
#### `/STRING` `( c-addr u n -- c-addr+n u-n )`

Remove n characters from the start.

```forth
: MAIN  S" hello" 2 /STRING TYPE ;
```
Prints `llo`.

<a id="minus-trailing"></a>
#### `-TRAILING` `( c-addr u -- c-addr u' )`

Remove trailing spaces (and control characters).

```forth
: MAIN  S" hi   " -TRAILING TYPE '|' EMIT ;
```
Prints `hi|`.

<a id="trim"></a>
#### `TRIM` `( c-addr u char -- c-addr' u' )`

Remove leading characters equal to char. With `BL`, removes spaces and control characters.

```forth
: MAIN  S"   hi" BL TRIM TYPE ;
```
Prints `hi`.

<a id="minus-trim"></a>
#### `-TRIM` `( c-addr u char -- c-addr u' )`

Remove trailing characters equal to char (with `BL`: spaces and control characters).

```forth
: MAIN  S" 500000" '0' -TRIM TYPE ;
```
Prints `5`.

<a id="chop"></a>
#### `CHOP` `( c-addr u char -- c-addr u' )`

Cut the string at the first char (with `BL`: the first space or control character).

```forth
: MAIN  S" key=value" '=' CHOP TYPE ;
```
Prints `key`.

<a id="next-minus-char"></a>
#### `NEXT-CHAR` `( c-addr u -- c-addr+1 u-1 char )`

Take the first character off the string.

```forth
: MAIN  S" abc" NEXT-CHAR EMIT '/' EMIT TYPE ;
```
Prints `a/bc`.

### Converting numbers

<a id="gt-digit"></a>
#### `>DIGIT` `( char -- n )`

The value of a digit in the current `BASE`, or -1 if char is not one.

```forth
: MAIN  '7' >DIGIT .  'z' >DIGIT .  HEX 'f' >DIGIT DECIMAL . ;
```
Prints `7 -1 15`.

<a id="gt-number"></a>
#### `>NUMBER` `( ud c-addr u -- ud' c-addr' u' )`

Add the digits at the start of the string to ud (ud × `BASE` + digit for each), and return the rest of the string from the first non-digit.

```forth
: MAIN  0. S" 123x" >NUMBER TYPE '/' EMIT D. ;
```
Prints `x/123`.

## 5.7 Output

Output goes to the screen on the PC-G850VS (24 × 6 characters, with Forth850's cursor, wrapping and scrolling) and to the console with `--target z80`.

### Characters and text

<a id="emit"></a>
#### `EMIT` `( char -- )`

Print a character. On the PC-G850VS, control codes 8–13 and 28–31 move the cursor, as in Forth850.

```forth
: MAIN  72 EMIT 'i' EMIT ;
```
Prints `Hi`.

<a id="cr"></a>
#### `CR` `( -- )`

Go to the start of the next line.

```forth
: MAIN  1 . CR 2 . ;
```
Prints:

```text
1
2
```

<a id="space"></a>
#### `SPACE` `( -- )`

Print a space.

```forth
: MAIN  'a' EMIT SPACE 'b' EMIT ;
```
Prints `a b`.

<a id="spaces"></a>
#### `SPACES` `( n -- )`

Print n spaces (none if n ≤ 0).

```forth
: MAIN  'a' EMIT 3 SPACES 'b' EMIT ;
```
Prints `a   b`.

<a id="page"></a>
#### `PAGE` `( -- )`

Clear the screen and put the cursor at the top left. With `--target z80`, sends a form feed (0Ch).

### Numbers

<a id="dot"></a>
#### `.` `( n -- )`

Print a signed number and a space.

```forth
: MAIN  -42 . ;
```
Prints `-42`.

<a id="u-dot"></a>
#### `U.` `( u -- )`

Print an unsigned number and a space.

```forth
: MAIN  -1 U. ;
```
Prints `65535`.

<a id="dot-r"></a>
#### `.R` `( n width -- )`

Print a signed number right-aligned in width characters.

```forth
: MAIN  42 5 .R '|' EMIT ;
```
Prints `   42|`.

<a id="u-dot-r"></a>
#### `U.R` `( u width -- )`

Print an unsigned number right-aligned.

```forth
: MAIN  -1 7 U.R ;
```
Prints `  65535`.

<a id="d-dot"></a>
#### `D.` `( d -- )`

Print a double and a space.

```forth
: MAIN  123456. D. ;
```
Prints `123456`.

<a id="d-dot-r"></a>
#### `D.R` `( d width -- )`

Print a double right-aligned.

```forth
: MAIN  -5. 4 D.R ;
```
Prints `  -5`.

<a id="q"></a>
#### `?` `( addr -- )`

Print the number at addr: `@ .`.

```forth
VARIABLE V
: MAIN  17 V !  V ? ;
```
Prints `17`.

<a id="decimal"></a>
#### `DECIMAL` `( -- )`

Use base 10 for numbers.

```forth
: MAIN  HEX 255 .  DECIMAL 255 . ;
```
Prints `FF 255`.

<a id="hex"></a>
#### `HEX` `( -- )`

Use base 16 for numbers.

```forth
: MAIN  HEX 255 . DECIMAL ;
```
Prints `FF`.

### Pictured numbers

`<#` … `#>` builds the text of a number from the right, in a 40-byte hold area of its own; `#>` gives it as a string for `TYPE`.

<a id="lt-num"></a>
#### `<#` `( -- )`

Start building a number.

```forth
: MAIN  1234 0 <# # # '.' HOLD #S #> TYPE ;
```
Prints `12.34`.

<a id="num"></a>
#### `#` `( ud -- ud' )`

Add the lowest digit of ud and divide it by `BASE`.

```forth
: MAIN  7 0 <# # # # #> TYPE ;
```
Prints `007`.

<a id="num-s"></a>
#### `#S` `( ud -- 0 0 )`

Add all the remaining digits (at least one).

```forth
: MAIN  0 0 <# #S #> TYPE ;
```
Prints `0`.

<a id="hold"></a>
#### `HOLD` `( char -- )`

Add a character.

```forth
: MAIN  5 0 <# # '$' HOLD #> TYPE ;
```
Prints `$5`.

<a id="holds"></a>
#### `HOLDS` `( c-addr u -- )`

Add a string.

```forth
: MAIN  42 0 <# S" kg" HOLDS #S #> TYPE ;
```
Prints `42kg`.

<a id="sign"></a>
#### `SIGN` `( n -- )`

Add a `-` if n is negative.

```forth
: MAIN  -42 DUP ABS 0 <# #S ROT SIGN #> TYPE ;
```
Prints `-42`.

<a id="num-gt"></a>
#### `#>` `( ud -- c-addr u )`

End the number: drop ud and give the text.

```forth
: MAIN  99 0 <# #S #> . DROP ;
```
Prints `2`.

### Cursor

The PC-G850VS screen has 24 columns (x 0–23) and 6 rows (y 0–5). With `--target z80`, which has no screen, these words are a compile error.

<a id="at-minus-xy"></a>
#### `AT-XY` `( x y -- )` (G)

Move the cursor to column x, row y.

```forth
: MAIN  PAGE 10 2 AT-XY ." here" ;
```

<a id="x-store"></a>
#### `X!` `( x -- )` (G)

Set the cursor column.

<a id="y-store"></a>
#### `Y!` `( y -- )` (G)

Set the cursor row.

<a id="x-fetch"></a>
#### `X@` `( -- x )` (G)

The cursor column.

<a id="y-fetch"></a>
#### `Y@` `( -- y )` (G)

The cursor row.

## 5.8 Control structures

These words work only inside definitions.

### Conditionals

<a id="if"></a>
#### `IF` `( flag -- )` (C)

Run the code up to `ELSE` or `THEN` if flag is true (not zero).

```forth
: SIGN? ( n -- ) 0< IF ." negative" ELSE ." positive" THEN ;
: MAIN  -3 SIGN? SPACE 3 SIGN? ;
```
Prints `negative positive`.

<a id="else"></a>
#### `ELSE` `( -- )` (C)

Start the code that runs when the `IF` flag is false.

<a id="then"></a>
#### `THEN` `( -- )` (C)

End an `IF`.

<a id="ahead"></a>
#### `AHEAD` `( -- )` (C)

Jump forward to the matching `THEN`, unconditionally (mostly for defining new control words).

```forth
: MAIN  AHEAD 1 . THEN 2 . ;
```
Prints `2`.

<a id="case"></a>
#### `CASE` `( x -- )` (C)

Start a `CASE … ENDCASE` that compares x with each `OF` value.

```forth
: NAME ( n -- )
  CASE  1 OF ." one" ENDOF  2 OF ." two" ENDOF  ." many"  ENDCASE ;
: MAIN  1 NAME SPACE 2 NAME SPACE 7 NAME ;
```
Prints `one two many`.

<a id="of"></a>
#### `OF` `( x1 x2 -- | x1 )` (C)

If x1 = x2, drop both and run the code up to `ENDOF`; else keep x1 and go to the next `OF`.

<a id="endof"></a>
#### `ENDOF` `( -- )` (C)

End an `OF` branch: continue after `ENDCASE`.

<a id="endcase"></a>
#### `ENDCASE` `( x -- )` (C)

End a `CASE`, dropping x. The code just before it runs when no `OF` matched, with x on the stack.

### Loops

<a id="begin"></a>
#### `BEGIN` `( -- )` (C)

Start a loop that ends with `UNTIL`, `AGAIN` or `WHILE … REPEAT`.

<a id="until"></a>
#### `UNTIL` `( flag -- )` (C)

Go back to `BEGIN` while flag is false.

```forth
: MAIN  8 BEGIN DUP . 2/ DUP 0= UNTIL DROP ;
```
Prints `8 4 2 1`.

<a id="again"></a>
#### `AGAIN` `( -- )` (C)

Go back to `BEGIN` always: leave with `EXIT` or an exception.

```forth
: MAIN  0 BEGIN 1+ DUP 3 = IF . EXIT THEN AGAIN ;
```
Prints `3`.

<a id="while"></a>
#### `WHILE` `( flag -- )` (C)

If flag is false, leave the loop (after `REPEAT`).

```forth
: MAIN  0 BEGIN DUP 3 < WHILE DUP . 1+ REPEAT DROP ;
```
Prints `0 1 2`.

<a id="repeat"></a>
#### `REPEAT` `( -- )` (C)

Go back to `BEGIN`; ends a `BEGIN … WHILE … REPEAT` loop.

### Counted loops

The index and limit are kept in registers or memory cells chosen by the compiler, not on the return stack.

<a id="do"></a>
#### `DO` `( limit start -- )` (C)

Start a loop with the index going from start up to limit - 1. It always runs at least once.

```forth
: MAIN  3 0 DO I . LOOP ;
```
Prints `0 1 2`.

<a id="q-do"></a>
#### `?DO` `( limit start -- )` (C)

Like `DO`, but skips the loop when start = limit.

```forth
: MAIN  0 0 ?DO 1 . LOOP  ." none" ;
```
Prints `none`.

<a id="loop"></a>
#### `LOOP` `( -- )` (C)

Add 1 to the index; repeat until it reaches the limit.

<a id="plus-loop"></a>
#### `+LOOP` `( n -- )` (C)

Add n to the index; repeat until it crosses the boundary between limit - 1 and limit (going down too).

```forth
: MAIN  10 0 DO I . 3 +LOOP  0 10 DO I . -4 +LOOP ;
```
Prints `0 3 6 9 10 6 2`.

<a id="i"></a>
#### `I` `( -- n )` (C)

The index of the innermost loop.

<a id="j"></a>
#### `J` `( -- n )` (C)

The index of the next outer loop.

```forth
: MAIN  2 0 DO 2 0 DO J . I . LOOP LOOP ;
```
Prints `0 0 0 1 1 0 1 1`.

<a id="k"></a>
#### `K` `( -- n )` (C)

The index of the third loop out.

```forth
: MAIN  2 0 DO 1 0 DO 1 0 DO K . LOOP LOOP LOOP ;
```
Prints `0 1`.

<a id="leave"></a>
#### `LEAVE` `( -- )` (C)

Leave the loop now: continue after `LOOP` or `+LOOP`.

```forth
: MAIN  10 0 DO I . I 3 = IF LEAVE THEN LOOP ;
```
Prints `0 1 2 3`.

<a id="unloop"></a>
#### `UNLOOP` `( -- )` (C)

Forget the loop parameters, before an `EXIT` from inside the loop.

```forth
: FIND3 ( -- ) 10 0 DO I 3 = IF I . UNLOOP EXIT THEN LOOP ;
: MAIN  FIND3 ." found" ;
```
Prints `3 found`.

### Leaving a word

<a id="exit"></a>
#### `EXIT` `( -- )` (C)

Return from the word now.

```forth
: T ( n -- ) DUP 0= IF DROP EXIT THEN . ;
: MAIN  0 T 5 T ;
```
Prints `5`.

<a id="recurse"></a>
#### `RECURSE` `( -- )` (C)

Call the word being defined.

```forth
: FACT ( n -- n! ) DUP 1 > IF DUP 1- RECURSE * THEN ;
: MAIN  5 FACT . ;
```
Prints `120`.

## 5.9 Defining words and data

These words run outside definitions, at compile time; what they create is used by the program on the machine.

### Words and constants

<a id="colon"></a>
#### `:` `( "name" -- )` (T)

Start a new word.

```forth
: SQUARE ( n -- n*n ) DUP * ;
: MAIN  7 SQUARE . ;
```
Prints `49`.

<a id="semi"></a>
#### `;` `( -- )` (T)

End the definition.

<a id="constant"></a>
#### `CONSTANT` `( x "name" -- )` (T)

Define a word that gives x.

```forth
100 CONSTANT LIMIT
: MAIN  LIMIT . ;
```
Prints `100`.

<a id="2constant"></a>
#### `2CONSTANT` `( x1 x2 "name" -- )` (T)

Define a word that gives a pair or double.

```forth
100000. 2CONSTANT BIG
: MAIN  BIG D. ;
```
Prints `100000`.

<a id="true"></a>
#### `TRUE` `( -- -1 )`

The true flag.

```forth
: MAIN  TRUE . ;
```
Prints `-1`.

<a id="false"></a>
#### `FALSE` `( -- 0 )`

The false flag.

```forth
: MAIN  FALSE . ;
```
Prints `0`.

### Variables and data

<a id="variable"></a>
#### `VARIABLE` `( "name" -- )` (T)

Define a word that gives the address of a cell.

```forth
VARIABLE COUNTER
: MAIN  5 COUNTER !  COUNTER ? ;
```
Prints `5`.

<a id="2variable"></a>
#### `2VARIABLE` `( "name" -- )` (T)

Define a word that gives the address of two cells.

```forth
2VARIABLE TOTAL
: MAIN  70000. TOTAL 2!  TOTAL 2@ D. ;
```
Prints `70000`.

<a id="create"></a>
#### `CREATE` `( "name" -- )` (T)

Define a word that gives the address of the data space that follows (filled with `,` `C,` `ALLOT`).

```forth
CREATE PRIMES  2 , 3 , 5 , 7 ,
: MAIN  PRIMES 3 CELLS + ? ;
```
Prints `7`.

<a id="does-gt"></a>
#### `DOES>` `( -- )` (T)

In a defining word: the code that words made by it run, with their data address on the stack. The defining word itself runs at compile time; the words it defines run on the machine.

```forth
: ARRAY ( n "name" -- ) CREATE CELLS ALLOT  DOES> ( i -- addr ) SWAP CELLS + ;
4 ARRAY A
: MAIN  7 2 A !  2 A ? ;
```
Prints `7`.

<a id="buffer-colon"></a>
#### `BUFFER:` `( u "name" -- )` (T)

Define a word that gives the address of u bytes.

```forth
10 BUFFER: LINE
: MAIN  LINE 10 '-' FILL  LINE 10 TYPE ;
```
Prints `----------`.

<a id="here"></a>
#### `HERE` `( -- addr )` (T)

The next free address of the data space.

```forth
HERE 3 , 4 , CONSTANT PAIR
: MAIN  PAIR @ PAIR CELL+ @ + . ;
```
Prints `7`.

<a id="allot"></a>
#### `ALLOT` `( n -- )` (T)

Reserve n bytes of data space.

```forth
CREATE BUF 4 ALLOT
: MAIN  BUF 4 'x' FILL BUF 4 TYPE ;
```
Prints `xxxx`.

<a id="comma"></a>
#### `,` `( x -- )` (T)

Store a cell in the data space.

```forth
CREATE T  10 , 20 ,
: MAIN  T CELL+ ? ;
```
Prints `20`.

<a id="c-comma"></a>
#### `C,` `( char -- )` (T)

Store a byte in the data space.

```forth
CREATE T  'o' C, 'k' C,
: MAIN  T 2 TYPE ;
```
Prints `ok`.

<a id="align"></a>
#### `ALIGN` `( -- )` (T)

Align the data space: does nothing on the Z80.

<a id="gt-body"></a>
#### `>BODY` `( xt -- addr )` (T)

The data address of a word made with `CREATE`.

```forth
CREATE X  5 ,
: MAIN  [ ' X >BODY ] LITERAL ? ;
```
Prints `5`.

### Values

<a id="value"></a>
#### `VALUE` `( x "name" -- )` (T)

Define a word that gives x, which `TO` can change.

```forth
10 VALUE SPEED
: MAIN  SPEED .  20 TO SPEED  SPEED . ;
```
Prints `10 20`.

<a id="2value"></a>
#### `2VALUE` `( x1 x2 "name" -- )` (T)

A value of two cells.

```forth
1. 2VALUE TOTAL
: MAIN  TOTAL D.  70000. TO TOTAL  TOTAL D. ;
```
Prints `1 70000`.

<a id="to"></a>
#### `TO` `( x "name" -- )`

Change a `VALUE` or `2VALUE`.

```forth
0 VALUE V
: MAIN  5 TO V  V . ;
```
Prints `5`.

<a id="plus-to"></a>
#### `+TO` `( n "name" -- )`

Add n to a `VALUE`.

```forth
10 VALUE V
: MAIN  5 +TO V  V . ;
```
Prints `15`.

### Deferred words

A deferred word calls the word that was last set with `IS` or `DEFER!`. One that was never set raises -256 (`UNDEF`).

<a id="defer"></a>
#### `DEFER` `( "name" -- )` (T)

Define a deferred word.

```forth
DEFER GREET
: HELLO ." hello" ;
' HELLO IS GREET
: MAIN  GREET ;
```
Prints `hello`.

<a id="is"></a>
#### `IS` `( xt "name" -- )`

Set what a deferred word calls.

```forth
DEFER ACTION
: A ." A" ;  : B ." B" ;
: MAIN  ['] A IS ACTION ACTION  ['] B IS ACTION ACTION ;
```
Prints `AB`.

<a id="action-minus-of"></a>
#### `ACTION-OF` `( "name" -- xt )`

The xt that a deferred word calls.

```forth
DEFER D  : A 7 . ;  ' A IS D
: MAIN  ACTION-OF D EXECUTE ;
```
Prints `7`.

<a id="defer-store"></a>
#### `DEFER!` `( xt2 xt1 -- )`

Set the deferred word whose xt is xt1 to call xt2.

```forth
DEFER D  : B 8 . ;
: MAIN  ['] B ['] D DEFER!  D ;
```
Prints `8`.

<a id="defer-fetch"></a>
#### `DEFER@` `( xt1 -- xt2 )`

The xt that the deferred word xt1 calls.

```forth
DEFER D  : B 8 . ;  ' B IS D
: MAIN  ['] D DEFER@ EXECUTE ;
```
Prints `8`.

## 5.10 Compiler words

### Comments

<a id="paren"></a>
#### `(` `( "text<)>" -- )`

A comment up to `)`; used for stack comments.

```forth
: MAIN  3 ( a comment ) . ;
```
Prints `3`.

<a id="backslash"></a>
#### `\` `( "text" -- )`

A comment up to the end of the line.

```forth
: MAIN  3 .  \ prints 3
;
```
Prints `3`.

<a id="dot-paren"></a>
#### `.(` `( "text<)>" -- )` (T)

Print text up to `)` while compiling (on the PC, not in the program).

### Compile state and literals

<a id="lbracket"></a>
#### `[` `( -- )`

Stop compiling: what follows runs at compile time, up to `]`.

```forth
: MAIN  [ 6 7 * ] LITERAL . ;
```
Prints `42`.

<a id="rbracket"></a>
#### `]` `( -- )` (T)

Start compiling again.

<a id="literal"></a>
#### `LITERAL` `( x -- ) ( run time: -- x )` (C)

Compile x, computed at compile time, as a number.

```forth
10 CONSTANT N
: MAIN  [ N N * ] LITERAL . ;
```
Prints `100`.

<a id="2literal"></a>
#### `2LITERAL` `( x1 x2 -- ) ( run time: -- x1 x2 )` (C)

Compile a pair or double.

```forth
: MAIN  [ 1000 1000 M* ] 2LITERAL D. ;
```
Prints `1000000`.

### Execution tokens

An execution token (xt) is the address of a word's code on the machine. Any word can be executed through it.

<a id="tick"></a>
#### `'` `( "name" -- xt )` (T)

The xt of the next word, outside definitions.

```forth
: HI ." hi" ;
' HI CONSTANT HI-XT
: MAIN  HI-XT EXECUTE ;
```
Prints `hi`.

<a id="lbracket-tick-rbracket"></a>
#### `[']` `( "name" -- ) ( run time: -- xt )` (C)

Compile the xt of the next word.

```forth
: SQ DUP * ;
: MAIN  4 ['] SQ EXECUTE . ;
```
Prints `16`.

<a id="execute"></a>
#### `EXECUTE` `( ... xt -- ... )`

Run the word whose xt is given.

```forth
: MAIN  3 ['] . EXECUTE ;
```
Prints `3`.

<a id="compile-comma"></a>
#### `COMPILE,` `( xt -- )` (T)

Compile a call to xt into the definition being compiled (in an `IMMEDIATE` word).

```forth
: SQ DUP * ;
: [SQ] ['] SQ COMPILE, ; IMMEDIATE
: MAIN  3 [SQ] . ;
```
Prints `9`.

### Immediate words

An `IMMEDIATE` word runs at compile time when it appears in a definition: it can compile code or compute values.

<a id="immediate"></a>
#### `IMMEDIATE` `( -- )` (T)

Make the last word immediate.

```forth
: [FIVE] 5 ; IMMEDIATE
: MAIN  [FIVE] LITERAL . ;
```
Prints `5`.

<a id="postpone"></a>
#### `POSTPONE` `( "name" -- )` (T)

In an immediate word: compile the next word into the definition that uses it, even if it is immediate.

```forth
: ENDIF POSTPONE THEN ; IMMEDIATE
: MAIN  1 IF ." yes" ENDIF ;
```
Prints `yes`.

<a id="lbracket-compile-rbracket"></a>
#### `[COMPILE]` `( "name" -- )` (T)

Compile the next word, even if it is immediate (older form of `POSTPONE`).

### Source files

<a id="include"></a>
#### `INCLUDE` `( "file" -- )` (T)

Compile another source file here. It is looked for in the including file's folder, then in the `-I` folders.

## 5.11 Exceptions and system

### Exceptions

Codes are Forth850's: -1 `ABORT`, -2 `ABORT"`, -11 result out of range, -28 BREAK pressed, -256 unset `DEFER`. An exception that nothing catches ends the program with `ERROR n` (nothing for -1 and -2; `ABORT"` shows its message).

<a id="catch"></a>
#### `CATCH` `( ... xt -- ... 0 | ... n )` (C)

Run xt. If it raises an exception, restore the data stack depth and give the code n; else 0.

```forth
: F ( n -- ) DUP 0< IF 99 THROW THEN . ;
: MAIN  5 ['] F CATCH .  -5 ['] F CATCH . DROP ;
```
Prints `5 0 99`.

<a id="throw"></a>
#### `THROW` `( n -- )`

Raise exception n, if n is not 0.

```forth
: MAIN  0 THROW  5 THROW ;
```
Prints `ERROR 5`.

<a id="abort"></a>
#### `ABORT` `( -- )` (C)

Raise -1: ends the program without a message, unless it is caught.

```forth
: MAIN  1 . ABORT 2 . ;
```
Prints `1`.

<a id="abort-quote"></a>
#### `ABORT"` `( flag "text<">" -- )` (C)

If flag is true, raise -2 with the message: shows it and ends the program, unless it is caught.

```forth
: MAIN  0 ABORT" not shown"  1 ABORT" failed" ;
```
Prints `failed`.

<a id="undef"></a>
#### `UNDEF` `( -- )` (C)

Raise -256: what a deferred word does before `IS`.

```forth
: MAIN  UNDEF ;
```
Prints `ERROR -256`.

### System

<a id="bye"></a>
#### `BYE` `( -- )` (C)

End the program now, back to BASIC or the monitor.

```forth
: MAIN  1 . BYE 2 . ;
```
Prints `1`.

<a id="inp"></a>
#### `INP` `( port -- char )` (C)

Read a byte from an I/O port.

```forth
: MAIN  5 INP . ;
```
Prints `255`.

<a id="out"></a>
#### `OUT` `( char port -- )` (C)

Write a byte to an I/O port. (With `--target z80`, port 1 is the console.)

```forth
: MAIN  72 1 OUT  105 1 OUT ;
```
Prints `Hi`.
## 5.12 Number syntax

As in Forth850:
- **Base prefixes:** `$FF` (hex), `#99` (decimal), `%1010` (binary). Without a prefix the current `BASE` is used.
- **Characters:** `'A'` is a character literal.
- **Doubles:** a `.` anywhere in the number makes it a double, so `1.` and `100.000` are doubles.
- **Case:** names are not case-sensitive.

```forth
: MAIN  $FF .  #99 .  %1010 .  'A' .  100.000 D. ;
```
Prints `255 99 10 65 100000`.

## 5.13 Not available yet

These Forth850 words are planned. They are recognised, but compiled code that uses them fails with "not implemented in the Z80 back end yet":

- `KEY` `KEY?` `GETKEY` `INKEY` `KEY-CLEAR` `BEEP` `TMP` `UMD*` `MD*`

These words do not exist yet: `ACCEPT` `EDIT` `DRAW` `VIEW` `REVERSE` `N>R` `NR>` `D*` `D/` `D/MOD` `DMOD` `UD/MOD`, and the floating-point words.
