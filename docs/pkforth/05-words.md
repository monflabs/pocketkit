# 5. Words

This chapter lists every word pkforth knows on every target: first a summary in tables, then an entry for each word with its stack effect and, in most cases, an example. The words of one machine only, such as the PC-G850VS's keyboard, graphics and file words, are in their own chapter: [8.a-1 PC-G850VS words](08a-1-g850-words.md). DOS ([8.l.4](08l-dos.md#8l4-console)) and the Casio FX-890P, Z-1 and Z-1GR ([8.m.5](08m-fx890p.md#8m5-words-of-its-own)), FX-870P and VX-4 ([8.o.5](08o-fx870p.md#8o5-words-of-its-own)) have some of them too, listed on their pages.

- **Stack effects:** `( before -- after )`, with the top of the stack on the right. `n` is a signed number, `u` an unsigned one, `x` any cell, `d`/`ud` a double, `c-addr u` a string, `xt` an execution token, `flag` 0 or -1, and `( R: ... )` the return stack.
- **Where a word works:** unmarked words work everywhere: in compiled code, and outside definitions at compile time. **(C)** marks a word for compiled code, **(T)** a word for compile time only (see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words)). The machine words of the PC-G850VS, marked **(G)**, are in [chapter 8.a-1](08a-1-g850-words.md). **(8086)** marks the words that only the 8086 family has.
- **Examples** are whole programs that compile with `pkforth --target z80` (`--target 8086` for the words marked (8086)) and print what is shown; `tests/doc_examples.py` checks each of them.
- **Cells:** the descriptions and the outputs shown are those of 16-bit cells (the Z80, the LH5801, the 6502, the 6809, the 8086 and the HD61700). A cell is as wide as the processor's addresses: 16, 24 or 32 bits. Its width, byte order and alignment, and what changes with them (the range of numbers, `-1 U.`, `CELLS`, the doubles), are in [4.2](04-runtime-model.md#42-cells-and-addresses).

## 5.1 Summary

**[5.2 Stack](#52-stack)**

| Word | Stack | Description |
|---|---|---|
| [`-ROT`](#minus-rot) | `( x1 x2 x3 -- x3 x1 x2 )` | Move the top item down to third place: the opposite of `ROT`. |
| [`.S`](#dot-s) | `( -- )` | Print the whole stack, bottom first, without changing it. |
| [`2>R`](#2-gt-r) (C) | `( x1 x2 -- ) ( R: -- x1 x2 )` | Move the top pair to the return stack. |
| [`2DROP`](#2drop) | `( x1 x2 -- )` | Remove the top pair. |
| [`2DUP`](#2dup) | `( x1 x2 -- x1 x2 x1 x2 )` | Copy the top pair. |
| [`2OVER`](#2over) | `( x1 x2 x3 x4 -- x1 x2 x3 x4 x1 x2 )` | Copy the second pair to the top. |
| [`2R>`](#2r-gt) (C) | `( -- x1 x2 ) ( R: x1 x2 -- )` | Move a pair back from the return stack. |
| [`2R@`](#2r-fetch) (C) | `( -- x1 x2 ) ( R: x1 x2 -- x1 x2 )` | Copy the pair on the return stack. |
| [`2ROT`](#2rot) | `( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 )` | Bring the third pair to the top. |
| [`2SWAP`](#2swap) | `( x1 x2 x3 x4 -- x3 x4 x1 x2 )` | Exchange the top two pairs. |
| [`>R`](#gt-r) (C) | `( x -- ) ( R: -- x )` | Move the top item to the return stack. |
| [`?DUP`](#q-dup) | `( x -- 0 \| x x )` | Copy the top item if it is not zero. |
| [`CLEAR`](#clear) | `( ... -- )` | Empty the data stack. |
| [`DEPTH`](#depth) | `( -- n )` | The number of items on the stack, not counting n. |
| [`DROP`](#drop) | `( x -- )` | Remove the top item. |
| [`DUP`](#dup) | `( x -- x x )` | Copy the top item. |
| [`DUP>R`](#dup-gt-r) (C) | `( x -- x ) ( R: -- x )` | Copy the top item to the return stack: `DUP >R` in one word. |
| [`NIP`](#nip) | `( x1 x2 -- x2 )` | Remove the second item. |
| [`OVER`](#over) | `( x1 x2 -- x1 x2 x1 )` | Copy the second item to the top. |
| [`PICK`](#pick) | `( xu ... x0 u -- xu ... x0 xu )` | Copy the item u places down (`0 PICK` is `DUP`, `1 PICK` is `OVER`). |
| [`R>`](#r-gt) (C) | `( -- x ) ( R: x -- )` | Move the top of the return stack to the data stack. |
| [`R@`](#r-fetch) (C) | `( -- x ) ( R: x -- x )` | Copy the top of the return stack. |
| [`RDROP`](#rdrop) (C) | `( R: x -- )` | Remove the top of the return stack. |
| [`ROLL`](#roll) | `( xu ... x0 u -- xu-1 ... x0 xu )` | Move the item u places down to the top (`1 ROLL` is `SWAP`, `2 ROLL` is `ROT`). |
| [`ROT`](#rot) | `( x1 x2 x3 -- x2 x3 x1 )` | Bring the third item to the top. |
| [`SP!`](#sp-store) (C) | `( addr -- )` | Set the data-stack pointer to addr, as given by `SP@`. |
| [`SP@`](#sp-fetch) (C) | `( -- addr )` | The address of the top of the data stack (in memory, before addr was pushed). |
| [`SWAP`](#swap) | `( x1 x2 -- x2 x1 )` | Exchange the top two items. |
| [`TUCK`](#tuck) | `( x1 x2 -- x2 x1 x2 )` | Copy the top item below the second. |

**[5.3 Arithmetic](#53-arithmetic)**

| Word | Stack | Description |
|---|---|---|
| [`*`](#star) | `( n1 n2 -- n3 )` | Multiply (the low cell of the product). |
| [`*/`](#star-slash) | `( n1 n2 n3 -- n4 )` | n1 × n2 / n3, with a double-cell intermediate product, so no precision is lost. |
| [`*/MOD`](#star-slash-mod) | `( n1 n2 n3 -- rem quot )` | Like `*/`, also giving the remainder. |
| [`+`](#plus) | `( n1 n2 -- n3 )` | Add. |
| [`-`](#minus) | `( n1 n2 -- n3 )` | Subtract n2 from n1. |
| [`/`](#slash) | `( n1 n2 -- n3 )` | Divide, rounding toward zero (symmetric division, as Forth850). |
| [`/MOD`](#slash-mod) | `( n1 n2 -- rem quot )` | Remainder and quotient, rounded toward zero. |
| [`1+`](#1-plus) | `( n -- n+1 )` | Add 1. |
| [`1-`](#1-minus) | `( n -- n-1 )` | Subtract 1. |
| [`2*`](#2-star) | `( x -- x*2 )` | Shift left by one bit. |
| [`2+`](#2-plus) | `( n -- n+2 )` | Add 2. |
| [`2-`](#2-minus) | `( n -- n-2 )` | Subtract 2. |
| [`2/`](#2-slash) | `( x -- x/2 )` | Shift right by one bit, keeping the sign: rounds toward minus infinity. |
| [`ABS`](#abs) | `( n -- u )` | The absolute value. |
| [`ALIGNED`](#aligned) | `( addr -- addr' )` | Round addr up to the processor's alignment: 2 on the 68000; does nothing elsewhere. |
| [`CELL+`](#cell-plus) | `( addr -- addr+cell )` | Add the size of a cell. |
| [`CELLS`](#cells) | `( n -- n*cell )` | The size of n cells. |
| [`CHAR+`](#char-plus) | `( addr -- addr+1 )` | Add the size of a character. |
| [`CHARS`](#chars) | `( n -- n )` | The size of n characters: does nothing. |
| [`D+`](#d-plus) | `( d1 d2 -- d3 )` | Add doubles. |
| [`D-`](#d-minus) | `( d1 d2 -- d3 )` | Subtract d2 from d1. |
| [`D2*`](#d2-star) | `( d -- d*2 )` | Shift a double left by one bit. |
| [`D2/`](#d2-slash) | `( d -- d/2 )` | Shift a double right by one bit, keeping the sign. |
| [`D>S`](#d-gt-s) | `( d -- n )` | Convert a double to a single. |
| [`DABS`](#dabs) | `( d -- ud )` | The absolute value of a double. |
| [`DMAX`](#dmax) | `( d1 d2 -- d3 )` | The greater double. |
| [`DMIN`](#dmin) | `( d1 d2 -- d3 )` | The smaller double. |
| [`DNEGATE`](#dnegate) | `( d -- -d )` | Change the sign of a double. |
| [`FM/MOD`](#fm-slash-mod) | `( d n -- rem quot )` | Divide a double by a single, rounding toward minus infinity (floored). |
| [`LSHIFT`](#lshift) | `( x u -- x' )` | Shift left by u bits (0 when u is the cell width or more). |
| [`M*`](#m-star) | `( n1 n2 -- d )` | Multiply two singles into a double, signed. |
| [`M*/`](#m-star-slash) | `( d n1 n2 -- d' )` | d × n1 / n2 with a triple-cell intermediate product, rounded toward zero. |
| [`M+`](#m-plus) | `( d n -- d' )` | Add a single to a double; n is sign-extended. |
| [`MAX`](#max) | `( n1 n2 -- n3 )` | The greater, signed. |
| [`MIN`](#min) | `( n1 n2 -- n3 )` | The smaller, signed. |
| [`MOD`](#mod) | `( n1 n2 -- n3 )` | The remainder of `/`; it has the sign of n1. |
| [`NEGATE`](#negate) | `( n -- -n )` | Change the sign. |
| [`RSHIFT`](#rshift) | `( x u -- x' )` | Shift right by u bits, filling with zeros (unsigned). |
| [`S>D`](#s-gt-d) | `( n -- d )` | Extend a single to a double, keeping the sign. |
| [`SM/REM`](#sm-slash-rem) | `( d n -- rem quot )` | Divide a double by a single, rounding toward zero (symmetric). |
| [`UM*`](#um-star) | `( u1 u2 -- ud )` | Multiply two singles into a double, unsigned. |
| [`UM*/MOD`](#um-star-slash-mod) | `( ud u1 u2 -- rem ud' )` | ud × u1 / u2, unsigned, with a triple-cell intermediate product, and the remainder. |
| [`UM/MOD`](#um-slash-mod) | `( ud u -- rem quot )` | Divide a double by a single, unsigned. |
| [`UMAX`](#umax) | `( u1 u2 -- u3 )` | The greater, unsigned. |
| [`UMIN`](#umin) | `( u1 u2 -- u3 )` | The smaller, unsigned. |

**[5.4 Logic and comparison](#54-logic-and-comparison)**

| Word | Stack | Description |
|---|---|---|
| [`0<`](#0-lt) | `( n -- flag )` | True if negative. |
| [`0<>`](#0-lt-gt) | `( x -- flag )` | True if not zero. |
| [`0=`](#0-eq) | `( x -- flag )` | True if zero. Also inverts a flag. |
| [`0>`](#0-gt) | `( n -- flag )` | True if positive. |
| [`<`](#lt) | `( n1 n2 -- flag )` | True if n1 < n2, signed. |
| [`<>`](#lt-gt) | `( x1 x2 -- flag )` | True if different. |
| [`=`](#eq) | `( x1 x2 -- flag )` | True if equal. |
| [`>`](#gt) | `( n1 n2 -- flag )` | True if n1 > n2, signed. |
| [`AND`](#and) | `( x1 x2 -- x3 )` | Bitwise and. |
| [`D0<`](#d0-lt) | `( d -- flag )` | True if the double is negative. |
| [`D0=`](#d0-eq) | `( d -- flag )` | True if the double is zero. |
| [`D<`](#d-lt) | `( d1 d2 -- flag )` | True if d1 < d2, signed. |
| [`D=`](#d-eq) | `( d1 d2 -- flag )` | True if equal. |
| [`DU<`](#du-lt) | `( ud1 ud2 -- flag )` | True if ud1 < ud2, unsigned. |
| [`INVERT`](#invert) | `( x -- x' )` | Invert every bit. |
| [`OR`](#or) | `( x1 x2 -- x3 )` | Bitwise or. |
| [`U<`](#u-lt) | `( u1 u2 -- flag )` | True if u1 < u2, unsigned. |
| [`U>`](#u-gt) | `( u1 u2 -- flag )` | True if u1 > u2, unsigned. |
| [`WITHIN`](#within) | `( n lo hi -- flag )` | True if lo ≤ n < hi (works for signed and unsigned numbers alike). |
| [`XOR`](#xor) | `( x1 x2 -- x3 )` | Bitwise exclusive or. |

**[5.5 Memory](#55-memory)**

| Word | Stack | Description |
|---|---|---|
| [`!`](#store) | `( x addr -- )` | Store x at addr. |
| [`+!`](#plus-store) | `( n addr -- )` | Add n to the cell at addr. |
| [`2!`](#2-store) | `( x1 x2 addr -- )` | Store a pair: x2 at addr, x1 at the next cell. |
| [`2@`](#2-fetch) | `( addr -- x1 x2 )` | Fetch a pair: x2 from addr, x1 from the next cell. Fetches a double stored with `2!`. |
| [`@`](#fetch) | `( addr -- x )` | Fetch the cell at addr. |
| [`BASE`](#base) | `( -- addr )` | The variable that holds the number base for input and output. |
| [`BLANK`](#blank) | `( addr u -- )` | Store spaces in u bytes. |
| [`C!`](#c-store) | `( char addr -- )` | Store the low byte of char at addr. |
| [`C@`](#c-fetch) | `( addr -- char )` | Fetch the byte at addr. |
| [`CMOVE`](#cmove) | `( from to u -- )` | Copy u bytes, from the first byte up. |
| [`CMOVE>`](#cmove-gt) | `( from to u -- )` | Copy u bytes, from the last byte down: right for overlapping areas when `to` is above `from`. |
| [`ERASE`](#erase) | `( addr u -- )` | Store 0 in u bytes. |
| [`FILL`](#fill) | `( addr u char -- )` | Store char in u bytes from addr. |
| [`MOVE`](#move) | `( from to u -- )` | Copy u bytes, in whichever direction is right when the areas overlap. |
| [`OFF`](#off) | `( addr -- )` | Store false (0) at addr. |
| [`ON`](#on) | `( addr -- )` | Store true (-1) at addr. |
| [`PAD`](#pad) (C) | `( -- addr )` | A 256-byte scratch buffer. |
| [`TIB`](#tib) (C) | `( -- addr )` | The 256-byte terminal input buffer of Forth850, free for the program. |

Long addresses, on the 8086 family only ([below](#long-addresses-8086)):

| Word | Stack | Description |
|---|---|---|
| [`!L`](#store-l) (C) (8086) | `( x seg off -- )` | Store a cell at seg:off. |
| [`@L`](#fetch-l) (C) (8086) | `( seg off -- x )` | Fetch the cell at seg:off. |
| [`C!L`](#c-store-l) (C) (8086) | `( char seg off -- )` | Store a byte at seg:off. |
| [`C@L`](#c-fetch-l) (C) (8086) | `( seg off -- char )` | Fetch the byte at seg:off. |
| [`CS`](#cs) (C) (8086) | `( -- seg )` | The segment of the code. |
| [`DS`](#ds) (C) (8086) | `( -- seg )` | The segment of the data. |
| [`MOVEL`](#movel) (C) (8086) | `( seg1 off1 seg2 off2 u -- )` | Copy u bytes between segments. |
| [`NORML`](#norml) (C) (8086) | `( seg1 off1 -- seg2 off2 )` | The same address with an offset below 16. |

**[5.6 Strings and characters](#56-strings-and-characters)**

| Word | Stack | Description |
|---|---|---|
| [`-TRAILING`](#minus-trailing) | `( c-addr u -- c-addr u' )` | Remove trailing spaces (and control characters). |
| [`-TRIM`](#minus-trim) | `( c-addr u char -- c-addr u' )` | Remove trailing characters equal to char (with `BL`: spaces and control characters). |
| [`."`](#dot-quote) (C) | `( "text<">" -- )` | Print the string up to the next `"`. |
| [`/STRING`](#slash-string) | `( c-addr u n -- c-addr+n u-n )` | Remove n characters from the start. |
| [`>DIGIT`](#gt-digit) | `( char -- n )` | The value of a digit in the current `BASE`, or -1 if char is not one. |
| [`>NUMBER`](#gt-number) | `( ud c-addr u -- ud' c-addr' u' )` | Add the digits at the start of the string to ud (ud × `BASE` + digit for each), and return the rest of the string from the first non-digit. |
| [`BL`](#bl) | `( -- 32 )` | The space character. |
| [`C"`](#c-quote) | `( "text<">" -- c-addr )` | The same as a counted string. |
| [`CHAR`](#char) (T) | `( "name" -- char )` | The first character of the next word, outside definitions. |
| [`CHOP`](#chop) | `( c-addr u char -- c-addr u' )` | Cut the string at the first char (with `BL`: the first space or control character). |
| [`COMPARE`](#compare) | `( c-addr1 u1 c-addr2 u2 -- n )` | Compare two strings: -1 if the first sorts before the second, 0 if they are equal, 1 if after. |
| [`COUNT`](#count) | `( c-addr -- c-addr+1 u )` | The characters and length of a counted string. |
| [`NEXT-CHAR`](#next-minus-char) | `( c-addr u -- c-addr+1 u-1 char )` | Take the first character off the string. |
| [`S"`](#s-quote) | `( "text<">" -- c-addr u )` | The string up to the next `"`, stored with the program. |
| [`S=`](#s-eq) | `( c-addr1 u1 c-addr2 u2 -- flag )` | True if the strings are equal. |
| [`SEARCH`](#search) | `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )` | Look for the second string in the first. If found: the rest of the first string from the match, and true; else the first string unchanged, and false. |
| [`SLITERAL`](#sliteral) (C) | `( c-addr u -- ) ( run time: -- c-addr u )` | Compile a string that was made at compile time. |
| [`TRIM`](#trim) | `( c-addr u char -- c-addr' u' )` | Remove leading characters equal to char. With `BL`, removes spaces and control characters. |
| [`TYPE`](#type) | `( c-addr u -- )` | Print u characters. |
| <a href="#lbracket-char-rbracket"><code>[CHAR]</code></a> (C) | `( "name" -- ) ( run time: -- char )` | Compile the first character of the next word as a number. |

**[5.7 Output](#57-output)**

| Word | Stack | Description |
|---|---|---|
| [`#`](#num) | `( ud -- ud' )` | Add the lowest digit of ud and divide it by `BASE`. |
| [`#>`](#num-gt) | `( ud -- c-addr u )` | End the number: drop ud and give the text. |
| [`#S`](#num-s) | `( ud -- 0 0 )` | Add all the remaining digits (at least one). |
| [`.`](#dot) | `( n -- )` | Print a signed number and a space. |
| [`.R`](#dot-r) | `( n width -- )` | Print a signed number right-aligned in width characters. |
| [`<#`](#lt-num) | `( -- )` | Start building a number. |
| [`?`](#q) | `( addr -- )` | Print the number at addr: `@ .`. |
| [`CR`](#cr) | `( -- )` | Go to the start of the next line. |
| [`D.`](#d-dot) | `( d -- )` | Print a double and a space. |
| [`D.R`](#d-dot-r) | `( d width -- )` | Print a double right-aligned. |
| [`DECIMAL`](#decimal) | `( -- )` | Use base 10 for numbers. |
| [`EMIT`](#emit) | `( char -- )` | Print a character. On the PC-G850VS, control codes 8–13 and 28–31 move the cursor, as in Forth850. |
| [`HEX`](#hex) | `( -- )` | Use base 16 for numbers. |
| [`HOLD`](#hold) | `( char -- )` | Add a character. |
| [`HOLDS`](#holds) | `( c-addr u -- )` | Add a string. |
| [`PAGE`](#page) | `( -- )` | Clear the screen and put the cursor at the top left. With `--target z80`, sends a form feed (0Ch). |
| [`SIGN`](#sign) | `( n -- )` | Add a `-` if n is negative. |
| [`SPACE`](#space) | `( -- )` | Print a space. |
| [`SPACES`](#spaces) | `( n -- )` | Print n spaces (none if n ≤ 0). |
| [`U.`](#u-dot) | `( u -- )` | Print an unsigned number and a space. |
| [`U.R`](#u-dot-r) | `( u width -- )` | Print an unsigned number right-aligned. |

**[5.8 Control structures](#58-control-structures)**

| Word | Stack | Description |
|---|---|---|
| [`+LOOP`](#plus-loop) (C) | `( n -- )` | Add n to the index; repeat until it crosses the boundary between limit - 1 and limit (going down too). |
| [`?DO`](#q-do) (C) | `( limit start -- )` | Like `DO`, but skips the loop when start = limit. |
| [`AGAIN`](#again) (C) | `( -- )` | Go back to `BEGIN` always: leave with `EXIT` or an exception. |
| [`AHEAD`](#ahead) (C) | `( -- )` | Jump forward to the matching `THEN`, unconditionally (mostly for defining new control words). |
| [`BEGIN`](#begin) (C) | `( -- )` | Start a loop that ends with `UNTIL`, `AGAIN` or `WHILE … REPEAT`. |
| [`CASE`](#case) (C) | `( x -- )` | Start a `CASE … ENDCASE` that compares x with each `OF` value. |
| [`DO`](#do) (C) | `( limit start -- )` | Start a loop with the index going from start up to limit - 1. It always runs at least once. |
| [`ELSE`](#else) (C) | `( -- )` | Start the code that runs when the `IF` flag is false. |
| [`ENDCASE`](#endcase) (C) | `( x -- )` | End a `CASE`, dropping x. The code just before it runs when no `OF` matched, with x on the stack. |
| [`ENDOF`](#endof) (C) | `( -- )` | End an `OF` branch: continue after `ENDCASE`. |
| [`EXIT`](#exit) (C) | `( -- )` | Return from the word now. |
| [`I`](#i) (C) | `( -- n )` | The index of the innermost loop. |
| [`IF`](#if) (C) | `( flag -- )` | Run the code up to `ELSE` or `THEN` if flag is true (not zero). |
| [`J`](#j) (C) | `( -- n )` | The index of the next outer loop. |
| [`K`](#k) (C) | `( -- n )` | The index of the third loop out. |
| [`LEAVE`](#leave) (C) | `( -- )` | Leave the loop now: continue after `LOOP` or `+LOOP`. |
| [`LOOP`](#loop) (C) | `( -- )` | Add 1 to the index; repeat until it reaches the limit. |
| [`OF`](#of) (C) | `( x1 x2 -- \| x1 )` | If x1 = x2, drop both and run the code up to `ENDOF`; else keep x1 and go to the next `OF`. |
| [`RECURSE`](#recurse) (C) | `( -- )` | Call the word being defined. |
| [`REPEAT`](#repeat) (C) | `( -- )` | Go back to `BEGIN`; ends a `BEGIN … WHILE … REPEAT` loop. |
| [`THEN`](#then) (C) | `( -- )` | End an `IF`. |
| [`UNLOOP`](#unloop) (C) | `( -- )` | Forget the loop parameters, before an `EXIT` from inside the loop. |
| [`UNTIL`](#until) (C) | `( flag -- )` | Go back to `BEGIN` while flag is false. |
| [`WHILE`](#while) (C) | `( flag -- )` | If flag is false, leave the loop (after `REPEAT`). |

**[5.9 Defining words and data](#59-defining-words-and-data)**

| Word | Stack | Description |
|---|---|---|
| [`+TO`](#plus-to) | `( n "name" -- )` | Add n to a `VALUE`. |
| [`,`](#comma) (T) | `( x -- )` | Store a cell in the data space. |
| [`2CONSTANT`](#2constant) (T) | `( x1 x2 "name" -- )` | Define a word that gives a pair or double. |
| [`2VALUE`](#2value) (T) | `( x1 x2 "name" -- )` | A value of two cells. |
| [`2VARIABLE`](#2variable) (T) | `( "name" -- )` | Define a word that gives the address of two cells. |
| [`:`](#colon) (T) | `( "name" -- )` | Start a new word. |
| [`;`](#semi) (T) | `( -- )` | End the definition. |
| [`>BODY`](#gt-body) (T) | `( xt -- addr )` | The data address of a word made with `CREATE`. |
| [`ACTION-OF`](#action-minus-of) | `( "name" -- xt )` | The xt that a deferred word calls. |
| [`ALIGN`](#align) (T) | `( -- )` | Align the data space to the processor's alignment: 2 on the 68000; does nothing elsewhere. |
| [`ALLOT`](#allot) (T) | `( n -- )` | Reserve n bytes of data space. |
| [`BUFFER:`](#buffer-colon) (T) | `( u "name" -- )` | Define a word that gives the address of u bytes. |
| [`C,`](#c-comma) (T) | `( char -- )` | Store a byte in the data space. |
| [`CONSTANT`](#constant) (T) | `( x "name" -- )` | Define a word that gives x. |
| [`CREATE`](#create) (T) | `( "name" -- )` | Define a word that gives the address of the data space that follows (filled with `,` `C,` `ALLOT`). |
| [`DEFER`](#defer) (T) | `( "name" -- )` | Define a deferred word. |
| [`DEFER!`](#defer-store) | `( xt2 xt1 -- )` | Set the deferred word whose xt is xt1 to call xt2. |
| [`DEFER@`](#defer-fetch) | `( xt1 -- xt2 )` | The xt that the deferred word xt1 calls. |
| [`DOES>`](#does-gt) (T) | `( -- )` | In a defining word: the code that words made by it run, with their data address on the stack. |
| [`FALSE`](#false) | `( -- 0 )` | The false flag. |
| [`HERE`](#here) (T) | `( -- addr )` | The next free address of the data space. |
| [`IS`](#is) | `( xt "name" -- )` | Set what a deferred word calls. |
| [`TO`](#to) | `( x "name" -- )` | Change a `VALUE` or `2VALUE`. |
| [`TRUE`](#true) | `( -- -1 )` | The true flag. |
| [`VALUE`](#value) (T) | `( x "name" -- )` | Define a word that gives x, which `TO` can change. |
| [`VARIABLE`](#variable) (T) | `( "name" -- )` | Define a word that gives the address of a cell. |

**[5.10 Compiler words](#510-compiler-words)**

| Word | Stack | Description |
|---|---|---|
| [`'`](#tick) (T) | `( "name" -- xt )` | The xt of the next word, outside definitions. |
| [`(`](#paren) | `( "text<)>" -- )` | A comment up to `)`; used for stack comments. |
| [`.(`](#dot-paren) (T) | `( "text<)>" -- )` | Print text up to `)` while compiling, to pkforth's standard error (not in the program). |
| [`2LITERAL`](#2literal) (C) | `( x1 x2 -- ) ( run time: -- x1 x2 )` | Compile a pair or double. |
| [`CODE`](05b-embedded-assembler.md#code) | `( -- )` | Assembly lines, up to `END-CODE`, inserted as they are: in a definition, with its stack effect, `CODE ( a b -- c )`; outside definitions, global code ([5.b](05b-embedded-assembler.md)). |
| [`COMPILE,`](#compile-comma) (T) | `( xt -- )` | Compile a call to xt into the definition being compiled (in an `IMMEDIATE` word). |
| [`END-CODE`](05b-embedded-assembler.md#end-code) | `( -- )` | End a `CODE` block; the Forth source goes on after it ([5.b](05b-embedded-assembler.md)). |
| [`EXECUTE`](#execute) | `( ... xt -- ... )` | Run the word whose xt is given. |
| [`IMMEDIATE`](#immediate) (T) | `( -- )` | Make the last word immediate. |
| [`INCLUDE`](#include) (T) | `( "file" -- )` | Compile another Forth source here: a path, relative to the including file, or a URL (`file://`, `http://`, `https://`). |
| [`LITERAL`](#literal) (C) | `( x -- ) ( run time: -- x )` | Compile x, computed at compile time, as a number. |
| [`POSTPONE`](#postpone) (T) | `( "name" -- )` | In an immediate word: compile the next word into the definition that uses it, even if it is immediate. |
| <a href="#lbracket"><code>[</code></a> (C) | `( -- )` | Stop compiling: what follows runs at compile time, up to `]`. |
| <a href="#lbracket-tick-rbracket"><code>[']</code></a> (C) | `( "name" -- ) ( run time: -- xt )` | Compile the xt of the next word. |
| <a href="#lbracket-compile-rbracket"><code>[COMPILE]</code></a> (T) | `( "name" -- )` | Compile the next word, even if it is immediate (older form of `POSTPONE`). |
| <code>[DEFINED]</code> | `( "name" -- flag )` | True if the word exists on this target, for `[IF]` ([5.a](05a-conditional-compilation.md#lbracket-defined-rbracket)). |
| <code>[ELSE]</code> | `( -- )` | Begin the part of `[IF]` that is compiled when its flag is false ([5.a](05a-conditional-compilation.md#lbracket-else-rbracket)). |
| <code>[IF]</code> | `( flag -- )` | Compile what follows only if flag is true, up to `[ELSE]` or `[THEN]` ([5.a](05a-conditional-compilation.md#lbracket-if-rbracket)). |
| <code>[THEN]</code> | `( -- )` | End an `[IF]` ([5.a](05a-conditional-compilation.md#lbracket-then-rbracket)). |
| <code>[UNDEFINED]</code> | `( "name" -- flag )` | True if the word does not exist on this target ([5.a](05a-conditional-compilation.md#lbracket-undefined-rbracket)). |
| [`\`](#backslash) | `( "text" -- )` | A comment up to the end of the line. |
| <a href="#rbracket"><code>]</code></a> (T) | `( -- )` | Start compiling again. |
| [`/CELL`](05a-conditional-compilation.md#slash-cell) | `( -- n )` | The size of a cell in bytes: 2, 3 on the eZ80, 4 on the 68000. |
| [`/FLOAT`](05a-conditional-compilation.md#slash-float) | `( -- n )` | The size of a float in bytes, with `--float`. |
| [`BIG-ENDIAN`](05a-conditional-compilation.md#big-endian) | `( -- flag )` | True if cells are stored high byte first (the 68000, the LH5801). |
| [`CPU-Z80`](05a-conditional-compilation.md#cpu-flags) … | `( -- flag )` | True for the processor compiled for: `CPU-Z80`, `CPU-EZ80`, `CPU-68000`, `CPU-LH5801`, `CPU-6502`, `CPU-6809`, `CPU-8086`, `CPU-80186`, `CPU-HD61700`. |
| [`FLOAT-BCD`](05a-conditional-compilation.md#float-flags) | `( -- flag )` | True with `--float bcd`. |
| [`FLOAT-F32`](05a-conditional-compilation.md#float-flags) | `( -- flag )` | True with `--float f32` (the default) or `f32-stack`. |
| [`FLOAT-F64`](05a-conditional-compilation.md#float-flags) | `( -- flag )` | True with `--float f64` or `f64-stack`. |
| [`FLOAT-STACK`](05a-conditional-compilation.md#float-flags) | `( -- flag )` | True if floats have a stack of their own: `--float f32-stack`, `f64-stack` or `bcd`. |
| [`PKFORTH`](05a-conditional-compilation.md#pkforth) | `( -- n )` | pkforth's version, 100 × major + minor; defined only by pkforth. |
| [`TARGET-G850`](05a-conditional-compilation.md#target-flags) … | `( -- flag )` | True for the platform compiled for: one for each `--target`, such as `TARGET-G850`, `TARGET-C64`. |

**[5.11 Exceptions and system](#511-exceptions-and-system)**

| Word | Stack | Description |
|---|---|---|
| [`ABORT`](#abort) (C) | `( -- )` | Raise -1: ends the program without a message, unless it is caught. |
| [`ABORT"`](#abort-quote) (C) | `( flag "text<">" -- )` | If flag is true, raise -2 with the message: shows it and ends the program, unless it is caught. |
| [`BYE`](#bye) (C) | `( -- )` | End the program now, back to its caller (BASIC, the calculator's OS, or the emulator). |
| [`CATCH`](#catch) (C) | `( ... xt -- ... 0 \| ... n )` | Run xt. If it raises an exception, restore the data stack depth and give the code n; else 0. |
| [`INP`](#inp) (C) | `( port -- char )` | Read a byte from an I/O port (Z80, eZ80 and 8086 only). |
| [`OUT`](#out) (C) | `( char port -- )` | Write a byte to an I/O port (Z80 and eZ80 only). (With `--target z80` and `ez80`, port 1 is the console.) |
| [`THROW`](#throw) | `( n -- )` | Raise exception n, if n is not 0. |
| [`UNDEF`](#undef) (C) | `( -- )` | Raise -256: what a deferred word does before `IS`. |

**[5.12 Floating point](#512-floating-point)**

| Word | Stack | Description |
|---|---|---|
| [`>FLOAT`](#gt-float) | `( c-addr u -- r true \| false )` | Convert a string to a float. |
| [`D>F`](#d-gt-f) | `( d -- r )` | Convert a double to a float. |
| [`F!`](#f-store) | `( r a-addr -- )` | Store a float. |
| [`F*`](#f-star) | `( r1 r2 -- r3 )` | Multiply. |
| [`F+`](#f-plus) | `( r1 r2 -- r3 )` | Add. |
| [`F,`](#f-comma) (T) | `( r -- )` | Store a float at `HERE`. |
| [`F-`](#f-minus) | `( r1 r2 -- r3 )` | Subtract r2 from r1. |
| [`F.`](#f-dot) | `( r -- )` | Print a float and a space. |
| [`F/`](#f-slash) | `( r1 r2 -- r3 )` | Divide r1 by r2. |
| [`F0<`](#f0-lt) | `( r -- flag )` | True if r is negative. |
| [`F0=`](#f0-eq) | `( r -- flag )` | True if r is zero. |
| [`F<`](#f-lt) | `( r1 r2 -- flag )` | True if r1 < r2. |
| [`F<=`](#f-lt-eq) | `( r1 r2 -- flag )` | True if r1 ≤ r2. |
| [`F<>`](#f-lt-gt) | `( r1 r2 -- flag )` | True if r1 ≠ r2. |
| [`F=`](#f-eq) | `( r1 r2 -- flag )` | True if equal. |
| [`F>`](#f-gt) | `( r1 r2 -- flag )` | True if r1 > r2. |
| [`F>=`](#f-gt-eq) | `( r1 r2 -- flag )` | True if r1 ≥ r2. |
| [`F>D`](#f-gt-d) | `( r -- d )` | Convert a float to a double, rounding toward zero. |
| [`F>S`](#f-gt-s) | `( r -- n )` | Convert a float to a single, rounding toward zero. |
| [`F@`](#f-fetch) | `( a-addr -- r )` | Fetch a float. |
| [`FABS`](#fabs) | `( r1 -- r2 )` | The absolute value. |
| [`FALIGN`](#falign) | `( -- )` | Nothing: floats need no alignment. |
| [`FALIGNED`](#faligned) | `( addr -- a-addr )` | The address itself. |
| [`FCONSTANT`](#fconstant) (T) | `( r "name" -- )` | Define a float constant. |
| [`FDEPTH`](#fdepth) | `( -- +n )` | The number of floats on the float stack. |
| [`FDROP`](#fdrop) | `( r -- )` | Drop the top float. |
| [`FDUP`](#fdup) | `( r -- r r )` | Duplicate the top float. |
| [`FLITERAL`](#fliteral) (C) | `( r -- )` | Compile a float literal. |
| [`FLOAT+`](#float-plus) | `( a-addr1 -- a-addr2 )` | The address of the next float. |
| [`FLOATS`](#floats) | `( n1 -- n2 )` | The size of n1 floats. |
| [`FLOOR`](#floor) | `( r1 -- r2 )` | Round down, to an integer value. |
| [`FMAX`](#fmax) | `( r1 r2 -- r3 )` | The greater of the two. |
| [`FMIN`](#fmin) | `( r1 r2 -- r3 )` | The smaller of the two. |
| [`FNEGATE`](#fnegate) | `( r1 -- r2 )` | Change the sign. |
| [`FNIP`](#fnip) | `( r1 r2 -- r2 )` | Drop the second float. |
| [`FOVER`](#fover) | `( r1 r2 -- r1 r2 r1 )` | Copy the second float on top. |
| [`FROT`](#frot) | `( r1 r2 r3 -- r2 r3 r1 )` | Rotate the third float to the top. |
| [`FROUND`](#fround) | `( r1 -- r2 )` | Round to the nearest integer value; halves to even. |
| [`FSWAP`](#fswap) | `( r1 r2 -- r2 r1 )` | Exchange the top two floats. |
| [`FTRUNC`](#ftrunc) | `( r1 -- r2 )` | Round toward zero, to an integer value. |
| [`FTUCK`](#ftuck) | `( r1 r2 -- r2 r1 r2 )` | Copy the top float below the second. |
| [`FVARIABLE`](#fvariable) (T) | `( "name" -- )` | Define a float variable. |
| [`PRECISION`](#precision) | `( -- u )` | The number of digits `F.` prints: 7 (16 with `--float f64`, 10 with `bcd`) unless changed. |
| [`REPRESENT`](#represent) | `( r c-addr u -- n flag1 flag2 )` | The first u digits of r, its decimal exponent and its sign. |
| [`S>F`](#s-gt-f) | `( n -- r )` | Convert a single to a float. |
| [`SET-PRECISION`](#set-precision) | `( u -- )` | Set `PRECISION`. |

## 5.2 Stack

The data stack holds cells ([4.2](04-runtime-model.md#42-cells-and-addresses)). In the stack comments, the top of the stack is on the right.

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

```forth
: MAIN  1 2 SP@ @ .  2DROP ;
```
Prints `2`.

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

Move the top item to the return stack. Within one word, every `>R` must be matched by an `R>` (or `RDROP`) on each path, and the paths that meet at a `THEN` must have the same depth. Inside a `DO` loop, values pushed before the loop stay reachable with `R@` (the loop parameters are kept elsewhere; see [8.a.11](08a-g850.md#8a11-differences-from-forth850)).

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

Numbers are two's complement, as wide as a cell. `+`, `-` and `*` wrap around on overflow; nothing is checked. Division by zero is not checked either: the result is meaningless.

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

Multiply (the low cell of the product).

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

n1 × n2 / n3, with a double-cell intermediate product, so no precision is lost.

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

Shift left by u bits (0 when u is the cell width or more).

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
#### `CELL+` `( addr -- addr+cell )`

Add the size of a cell.

```forth
: MAIN  100 CELL+ . ;
```
Prints `102`.

<a id="cells"></a>
#### `CELLS` `( n -- n*cell )`

The size of n cells: 2 bytes each with 16-bit cells, 3 on the eZ80, 4 on the 68000.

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
#### `ALIGNED` `( addr -- addr' )`

Round addr up to the processor's alignment: to an even address on the 68000; elsewhere cells need no alignment and it does nothing.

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

Convert a double to a single. Raises -11 (result out of range) when d does not fit in a cell, signed or unsigned (-32768 … 65535 with 16-bit cells), as Forth850 does.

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

Divide a double by a single, rounding toward minus infinity (floored). Follows the standard; Forth850's `FM/MOD` gives wrong results in some cases (see [8.a.11](08a-g850.md#8a11-differences-from-forth850)).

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

d × n1 / n2 with a triple-cell intermediate product (48 bits with 16-bit cells), rounded toward zero.

```forth
: MAIN  100000. 3 2 M*/ D. ;
```
Prints `150000`.

<a id="um-star-slash-mod"></a>
#### `UM*/MOD` `( ud u1 u2 -- rem ud' )`

ud × u1 / u2, unsigned, with a triple-cell intermediate product (48 bits with 16-bit cells), and the remainder.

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

An address is one cell. The byte order of a cell in memory depends on the processor: low byte first on the Z80, the eZ80, the 6502, the 8086 and the HD61700, high byte first on the 68000, the LH5801 and the 6809 ([4.2](04-runtime-model.md#42-cells-and-addresses)).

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

Fetch a pair: x2 from addr, x1 from the next cell (`addr CELL+`). Fetches a double stored with `2!`.

```forth
2VARIABLE DV
: MAIN  123456. DV 2!  DV 2@ D. ;
```
Prints `123456`.

<a id="2-store"></a>
#### `2!` `( x1 x2 addr -- )`

Store a pair: x2 at addr, x1 at the next cell (`addr CELL+`).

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

### Long addresses (8086)

On the 8086 family, an address is an offset in the program's data segment. These words reach any of the processor's 1 MB with a **long address**, two cells: a segment, and an offset in it on top ([4.f.2](04f-8086.md#4f2-segments-and-addresses)). On another processor, a program that uses one does not compile. They run in compiled code only.

<a id="fetch-l"></a>
#### `@L` `( seg off -- x )` (C) (8086)

Fetch the cell at seg:off.

```forth
VARIABLE V
: MAIN  42 V !  DS V @L . ;
```
Prints `42`.

<a id="store-l"></a>
#### `!L` `( x seg off -- )` (C) (8086)

Store x at seg:off.

```forth
: MAIN  1234 $3000 16 !L  $3001 0 @L . ;
```
Prints `1234`: segment 3000h, offset 16, is segment 3001h, offset 0.

<a id="c-fetch-l"></a>
#### `C@L` `( seg off -- char )` (C) (8086)

Fetch the byte at seg:off.

<a id="c-store-l"></a>
#### `C!L` `( char seg off -- )` (C) (8086)

Store the low byte of char at seg:off.

```forth
: MAIN  'x' $3000 0 C!L  $3000 0 C@L EMIT ;
```
Prints `x`.

<a id="movel"></a>
#### `MOVEL` `( seg1 off1 seg2 off2 u -- )` (C) (8086)

Copy u bytes from seg1:off1 to seg2:off2, from the first to the last, as `CMOVE`.

```forth
CREATE B 5 ALLOT
: MAIN  S" HELLO" DROP DS SWAP $3000 0 5 MOVEL  $3000 0 DS B 5 MOVEL  B 5 TYPE ;
```
Prints `HELLO`.

<a id="norml"></a>
#### `NORML` `( seg1 off1 -- seg2 off2 )` (C) (8086)

The same address with an offset from 0 to 15: a program that walks through more than 64 KB keeps its offset small with it.

```forth
: MAIN  $3000 $1234 NORML SWAP HEX U. U. ;
```
Prints `3123 4`.

<a id="ds"></a>
#### `DS` `( -- seg )` (C) (8086)

The segment of the program's data: `DS V` is the long address of V.

<a id="cs"></a>
#### `CS` `( -- seg )` (C) (8086)

The segment of the program's code, the same as `DS` unless `--model small`.

```forth
: MAIN  CS DS = . ;
```
Prints `-1`.

### Fixed buffers

Their addresses are the platform's (see its page in [chapter 8](08-platforms.md)): on the PC-G850VS, 7B00h and 7C00h, as in Forth850. On a machine that loads programs anywhere, they are inside the program.

<a id="pad"></a>
#### `PAD` `( -- addr )` (C)

A 256-byte scratch buffer. On the PC-G850VS, the serial port receives into it while it is open ([`SIO-OPEN`](08a-1-g850-words.md#sio-minus-open)).

```forth
: MAIN  PAD 3 'z' FILL  PAD 3 TYPE ;
```
Prints `zzz`.

<a id="tib"></a>
#### `TIB` `( -- addr )` (C)

The 256-byte terminal input buffer of Forth850, where its `ACCEPT` puts a line typed at the prompt. pkforth's [`ACCEPT`](08a-1-g850-words.md#accept) takes its buffer as an argument, so `TIB` is free for the program (it has 128 bytes only on `dos`, `fx890p` and `z1gr`), but on the PC-G850VS [`CIRCLE`](08a-1-g850-words.md#circle) and [`PAINT`](08a-1-g850-words.md#paint) use its first 112 bytes (7C00h–7C6Fh).

```forth
: MAIN  TIB HEX U. ;
```
Prints `FC00`, its address with `--target z80`.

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
#### `."` `( "text<">" -- )` (C)

Print the string up to the next `"`. Only inside a definition: outside, it is a compile error (to print while compiling, use [`.(`](#dot-paren)).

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

Output goes to the platform's console ([4.6](04-runtime-model.md#46-output), and its page in [chapter 8](08-platforms.md)). On the PC-G850VS it is the screen (24 × 6 characters, with Forth850's cursor, wrapping and scrolling: see [Screen output](08a-g850.md#8a5-screen-output), and the cursor words in [8.a-1.2](08a-1-g850-words.md#8a-12-cursor)).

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

```forth
: PARITY ( n -- ) 2 MOD IF ." odd" ELSE ." even" THEN ;
: MAIN  3 PARITY SPACE 4 PARITY ;
```
Prints `odd even`.

<a id="then"></a>
#### `THEN` `( -- )` (C)

End an `IF`.

```forth
: CLIP ( n -- n' ) DUP 100 > IF DROP 100 THEN ;
: MAIN  50 CLIP .  500 CLIP . ;
```
Prints `50 100`.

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

```forth
: KIND ( char -- )
  CASE  'a' OF ." letter" ENDOF  '0' OF ." digit" ENDOF  ." other"  ENDCASE ;
: MAIN  '0' KIND ;
```
Prints `digit`.

<a id="endof"></a>
#### `ENDOF` `( -- )` (C)

End an `OF` branch: continue after `ENDCASE`.

```forth
: T ( n -- )  CASE  1 OF ." one" ENDOF  2 OF ." two" ENDOF  ENDCASE  ." ." ;
: MAIN  1 T  2 T  3 T ;
```
Prints `one.two..`.

<a id="endcase"></a>
#### `ENDCASE` `( x -- )` (C)

End a `CASE`, dropping x. The code just before it runs when no `OF` matched, with x on the stack.

```forth
: SHOW ( n -- )  CASE  0 OF ." zero" ENDOF  DUP .  ENDCASE ;
: MAIN  0 SHOW SPACE  42 SHOW  DEPTH . ;
```
Prints `zero 42 0`.

### Loops

<a id="begin"></a>
#### `BEGIN` `( -- )` (C)

Start a loop that ends with `UNTIL`, `AGAIN` or `WHILE … REPEAT`.

```forth
: MAIN  1 BEGIN DUP . 2* DUP 100 > UNTIL DROP ;
```
Prints `1 2 4 8 16 32 64`.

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

```forth
: DIGITS ( u -- n ) 0 SWAP BEGIN DUP WHILE 10 / SWAP 1+ SWAP REPEAT DROP ;
: MAIN  12345 DIGITS . ;
```
Prints `5`.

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

```forth
: MAIN  0  5 0 DO I + LOOP . ;
```
Prints `10`.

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

```forth
: MAIN  5 1 DO I DUP * . LOOP ;
```
Prints `1 4 9 16`.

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

```forth
: GREET ." hi" ;
: MAIN  GREET GREET ;
```
Prints `hihi`.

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

Align the data space to the processor's alignment: to an even address on the 68000; elsewhere it does nothing.

```forth
CREATE T  'a' C, ALIGN 'b' C,
: MAIN  T 2 TYPE ;
```
Prints `ab`.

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

Print text up to `)` while compiling, to pkforth's standard error: the program does not print it. It is immediate, so it also works inside a definition. Compiling this file prints `compiling...inside` (tested by hand: the example checker only sees the program's output):

```forth
.( compiling...)
: MAIN  [ .( inside) ] ;
```

### Compile state and literals

<a id="lbracket"></a>
#### `[` `( -- )` (C)

Stop compiling: what follows runs at compile time, up to `]`. Only inside a definition.

```forth
: MAIN  [ 6 7 * ] LITERAL . ;
```
Prints `42`.

<a id="rbracket"></a>
#### `]` `( -- )` (T)

Start compiling again.

```forth
: MAIN  [ 1 2 + ] LITERAL  [ 3 4 * ] LITERAL  + . ;
```
Prints `15`.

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

```forth
: ENDIF [COMPILE] THEN ; IMMEDIATE
: MAIN  0 IF ." yes" ENDIF ." done" ;
```
Prints `done`.

### Conditional compilation

`[IF]` `[ELSE]` `[THEN]` compile a part of the source or skip it, by a flag known at compile time; `[DEFINED]` and `[UNDEFINED]` tell whether a word exists, and constants such as `CPU-Z80`, `TARGET-G850`, `/CELL` or `FLOAT-F64` say what the program is compiled for. They are in the summary of [5.1](#51-summary), and described in [5.a Conditional compilation](05a-conditional-compilation.md).

### Assembly

`CODE` … `END-CODE` inserts the processor's assembly, as it is written: in a definition, run between the words around it, with the data stack in a form fixed for each processor (the top item in HL on the Z80); outside definitions, global routines and data that the blocks reach by their labels. They are in the summary of [5.1](#51-summary), and described in [5.b Embedded assembler](05b-embedded-assembler.md).

### Source files

<a id="include"></a>
#### `INCLUDE` `( "file" -- )` (T)

Compile another Forth source here, as if its text stood in place of `INCLUDE file`. The included file may include others, each found from the file that includes it. `INCLUDE` works outside definitions, and in an `[IF]` part, where it is skipped with the rest when the flag is false.

`file` is one word, a path or a URL:

- **A relative path**, such as `util.fs` or `../lib/strings.fs`, is looked for in the folder of the file that holds the `INCLUDE`, then in each `-I` folder, in the order given on the command line ([chapter 2](02-command-line.md)). In a file read from a URL, it is relative to that URL: `INCLUDE util.fs` in `https://example.com/lib/main.fs` reads `https://example.com/lib/util.fs`.
- **An absolute path**, `/home/me/lib/util.fs`, or `C:\lib\util.fs` on Windows, is read as it is.
- **A URL:** `file:///home/me/lib/util.fs` (a file of this machine, with `%20` for a space), `http://…` or `https://…`. pkforth reads `http` and `https` with the `curl` command, which macOS, Linux and Windows 10 and later have; following redirections, but only to `http` and `https`.

A name without an extension, `INCLUDE util`, is tried as it is, then as `util.fs`. `INCLUDE` reads Forth source only: an `.asm` file is an error. Assembly goes between `CODE` and `END-CODE` ([5.b](05b-embedded-assembler.md)), in a `.fs` file that can itself be included.

An error in an included file is given at its own name and line, `https://example.com/lib/util.fs:12:5: error: …`. A file that is not found anywhere is an error that lists every name tried; so is a URL that cannot be read, with the reason (unknown host, no `curl`, …).

```forth
\ prog.fs
INCLUDE lib/strings           \ lib/strings.fs, next to prog.fs
INCLUDE https://example.com/forth/random.fs
: MAIN  ... ;
```

## 5.11 Exceptions and system

### Exceptions

Codes are Forth850's: -1 `ABORT`, -2 `ABORT"`, -11 result out of range (`D>S`, `F>S`, `F>D`), -28 BREAK pressed (PC-G850VS), -256 unset `DEFER`. With the IEEE formats, the float words raise no exception of their own: they give infinities and NaNs (see [5.12](#512-floating-point)); with `--float bcd`, they raise BASIC's errors ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers), [8.h.8](08h-pc1500.md#8h8-basics-numbers)). Some PC-G850VS words raise others: see [chapter 8.a-1](08a-1-g850-words.md). An exception that nothing catches ends the program with `ERROR n` (nothing for -1 and -2; `ABORT"` shows its message).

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

End the program now, back to its caller (BASIC, the calculator's OS, or the emulator).


```forth
: MAIN  1 . BYE 2 . ;
```
Prints `1`.

<a id="inp"></a>
#### `INP` `( port -- char )` (C)

Read a byte from an I/O port. Only on the Z80, the eZ80 and the 8086: the 68000, the 6502, the 6809, and pkforth's LH5801 and HD61700 machines have no I/O ports, and a program that uses `INP` or `OUT` does not compile for them.

```forth
: MAIN  5 INP . ;
```
Prints `255`.

<a id="out"></a>
#### `OUT` `( char port -- )` (C)

Write a byte to an I/O port, on the Z80, the eZ80 and the 8086 only, as `INP`. (With `--target z80`, `ez80` and `8086`, port 1 is the console.)


```forth
: MAIN  72 1 OUT  105 1 OUT ;
```
Prints `Hi`.
## 5.12 Floating point

pkforth has five float formats, chosen with `--float` ([2](02-command-line.md)): `f32` (the default) and `f64`, IEEE 754 single and double precision on the data stack; `f32-stack` and `f64-stack`, the same on a float stack; and `bcd`, the decimal numbers of the machine's BASIC (`--target g850` and `pc1500` only). [Chapter 6](06-float.md) describes them: their precision and range, how a float is laid out on the stacks and in memory ([6.3](06-float.md#63-how-a-float-is-laid-out)), the IEEE rules ([6.2](06-float.md#62-ieee-754)), and their speed and size. The float words of this section work with each format, and give the same results where the formats can represent them.

- **Stack comments.** `r` is a float, on the data stack or on the float stack according to the format. Where the two stacks meet, the float stack is shown as `F:`: `F>S` is `( -- n ) ( F: r -- )`. A program that uses the float words only (`FDUP` and not `2DUP`, `F@` and not `2@`, `FCONSTANT` and not `2CONSTANT`) works with each format.
- **On the data stack.** With `f32`, a float is two cells, like a double, so the double-cell words work on floats too: `2DUP` `2DROP` `2SWAP` `2OVER` `2@` `2!` `2VARIABLE` `2CONSTANT` `2LITERAL`. With `f64`, it is four cells.
- **The float stack** of `f32-stack`, `f64-stack` and `bcd` holds 16 floats; `--fstack N` changes that. Nothing checks its depth at run time.
- **Exceptions.** With the IEEE formats, the float words raise none, except [`F>D`](#f-gt-d) and [`F>S`](#f-gt-s) (-11) for a float that is not in their range; `F.` prints `inf`, `-inf` and `nan`. With `bcd`, an overflow throws -43 and a division by zero -42, and BASIC's functions are there too (`FSQRT` `FSIN` `FLN` `F**`…) ([8.a-1.10](08a-1-g850-words.md#8a-110-basics-numbers), and [8.h.8](08h-pc1500.md#8h8-basics-numbers) on the PC-1500).
- **Literals.** `1E`, `1.5E3`, `-2.5e-3`: see [5.13](#513-number-syntax). `1.5` without an `E` is a double, not a float.

<a id="fdup"></a>
#### `FDUP` `( r -- r r )`

Duplicate the top float.

<a id="fdrop"></a>
#### `FDROP` `( r -- )`

Drop the top float.

<a id="fswap"></a>
#### `FSWAP` `( r1 r2 -- r2 r1 )`

Exchange the top two floats.

<a id="fover"></a>
#### `FOVER` `( r1 r2 -- r1 r2 r1 )`

Copy the second float on top.

```forth
: MAIN  1E 2E FSWAP F. F.  3E FDUP F* F.  1E 2E FOVER F- F* F.  4E 5E FDROP F. ;
```
Prints `1. 2. 9. 1. 4.`.

<a id="frot"></a>
#### `FROT` `( r1 r2 r3 -- r2 r3 r1 )`

Rotate the third float to the top.

<a id="fnip"></a>
#### `FNIP` `( r1 r2 -- r2 )`

Drop the second float.

<a id="ftuck"></a>
#### `FTUCK` `( r1 r2 -- r2 r1 r2 )`

Copy the top float below the second.

```forth
: MAIN  1E 2E 3E FROT F. F. F.  1E 2E FNIP F.  1E 2E FTUCK F. F. F. ;
```
Prints `1. 3. 2. 2. 2. 1. 2.`.

<a id="fdepth"></a>
#### `FDEPTH` `( -- +n )`

The number of floats on the float stack. With `--float f32` and `f64`, which have none, the number of cells on the data stack divided by 2 or 4.

```forth
: MAIN  1E 2E FDEPTH . FDROP FDROP ;
```
Prints `2`.

<a id="f-fetch"></a>
#### `F@` `( a-addr -- r )`

The float stored at a-addr.

<a id="f-store"></a>
#### `F!` `( r a-addr -- )`

Store r at a-addr.

<a id="floats"></a>
#### `FLOATS` `( n1 -- n2 )`

The size of n1 floats in bytes: two cells per float (4 bytes with 16-bit cells), four with `--float f64` and `f64-stack`, 8 bytes with `--float bcd`.

<a id="float-plus"></a>
#### `FLOAT+` `( a-addr1 -- a-addr2 )`

The address of the next float: `1 FLOATS +`.

<a id="faligned"></a>
#### `FALIGNED` `( addr -- a-addr )`

The address itself: floats need no alignment.

<a id="falign"></a>
#### `FALIGN` `( -- )`

Nothing: floats need no alignment.

```forth
CREATE T  3 FLOATS ALLOT
: MAIN  1.5E T F!  2.5E T FLOAT+ F!  T F@ T FLOAT+ F@ F+ F. ;
```
Prints `4.`.

<a id="fconstant"></a>
#### `FCONSTANT` `( r "name" -- )` (T)

Define name, which pushes r. With `--float f32`, the same as `2CONSTANT`.

<a id="fvariable"></a>
#### `FVARIABLE` `( "name" -- )` (T)

Define name, which pushes the address of room for one float, set to 0.

<a id="f-comma"></a>
#### `F,` `( r -- )` (T)

Reserve the room of a float at `HERE`, and store r in it.

```forth
3E FCONSTANT THREE
FVARIABLE V
CREATE PAIR  1E F, 2E F,
: MAIN  THREE V F!  V F@ PAIR FLOAT+ F@ F* F. ;
```
Prints `6.`.

<a id="fliteral"></a>
#### `FLITERAL` `( r -- ) ( run time: -- r )` (C)

Compile r as a literal in the definition being compiled, as `LITERAL` does for a cell.

```forth
: MAIN  [ 1E 4E F/ ] FLITERAL F. ;
```
Prints `.25`.

<a id="f-plus"></a>
#### `F+` `( r1 r2 -- r3 )`

Add.

```forth
: MAIN  1.5E 2.25E F+ F. ;
```
Prints `3.75`.

<a id="f-minus"></a>
#### `F-` `( r1 r2 -- r3 )`

Subtract r2 from r1.

```forth
: MAIN  1E 0.25E F- F. ;
```
Prints `.75`.

<a id="f-star"></a>
#### `F*` `( r1 r2 -- r3 )`

Multiply. A result too large for a float is an infinity.

```forth
: MAIN  1.5E -4E F* F.  3E38 3E38 F* F. ;
```
Prints `-6. inf`.

<a id="f-slash"></a>
#### `F/` `( r1 r2 -- r3 )`

Divide r1 by r2. Dividing by zero gives an infinity, with the sign of the result, or a NaN for 0 divided by 0.

```forth
: MAIN  1E 3E F/ F.  -1E 0E F/ F.  0E 0E F/ F. ;
```
Prints `.3333333 -inf nan`.

<a id="fnegate"></a>
#### `FNEGATE` `( r1 -- r2 )`

Change the sign. Zero gives -0, which prints as `-0.` and equals 0.

```forth
: MAIN  1.5E FNEGATE F.  0E FNEGATE F. ;
```
Prints `-1.5 -0.`.

<a id="fabs"></a>
#### `FABS` `( r1 -- r2 )`

The absolute value.

```forth
: MAIN  -1.5E FABS F. ;
```
Prints `1.5`.

<a id="ftrunc"></a>
#### `FTRUNC` `( r1 -- r2 )`

Round toward zero, to an integer value.

```forth
: MAIN  2.7E FTRUNC F.  -2.7E FTRUNC F. ;
```
Prints `2. -2.`.

<a id="floor"></a>
#### `FLOOR` `( r1 -- r2 )`

Round down, toward minus infinity, to an integer value.

```forth
: MAIN  2.7E FLOOR F.  -2.3E FLOOR F. ;
```
Prints `2. -3.`.

<a id="fround"></a>
#### `FROUND` `( r1 -- r2 )`

Round to the nearest integer value. Halves go to the even one, as the standard asks: 2.5 gives 2, 3.5 gives 4. (Forth850 rounds halves up.)

```forth
: MAIN  2.4E FROUND F.  2.5E FROUND F.  3.5E FROUND F.  -2.6E FROUND F. ;
```
Prints `2. 2. 4. -3.`.

<a id="fmax"></a>
#### `FMAX` `( r1 r2 -- r3 )`

The greater of the two: r2 if r1 < r2, otherwise r1 (so r1 if one of them is a NaN).

```forth
: MAIN  1E -2E FMAX F. ;
```
Prints `1.`.

<a id="fmin"></a>
#### `FMIN` `( r1 r2 -- r3 )`

The smaller of the two: r1 if r1 < r2, otherwise r2.

```forth
: MAIN  1E -2E FMIN F. ;
```
Prints `-2.`.

<a id="f-eq"></a>
#### `F=` `( r1 r2 -- flag )`

True if equal. -0 equals 0, and a NaN equals nothing, not even itself.

```forth
: MAIN  1E 2E F/ 0.5E F= .  0E 0E FNEGATE F= .  0E 0E F/ 2DUP F= . ;
```
Prints `-1 -1 0`.

<a id="f-lt"></a>
#### `F<` `( r1 r2 -- flag )`

True if r1 < r2. False when either is a NaN.

```forth
: MAIN  -2E 1E F< .  -1E -2E F< . ;
```
Prints `-1 0`.

<a id="f-lt-gt"></a>
#### `F<>` `( r1 r2 -- flag )`

True if r1 ≠ r2. True when either is a NaN.

<a id="f-gt"></a>
#### `F>` `( r1 r2 -- flag )`

True if r1 > r2.

<a id="f-lt-eq"></a>
#### `F<=` `( r1 r2 -- flag )`

True if r1 ≤ r2.

<a id="f-gt-eq"></a>
#### `F>=` `( r1 r2 -- flag )`

True if r1 ≥ r2. `F>`, `F<=` and `F>=` are false when either is a NaN.

```forth
: MAIN  1E 2E F<> .  1E 2E F> .  2E 2E F<= .  1E 2E F>= . ;
```
Prints `-1 0 -1 0`.

<a id="f0-eq"></a>
#### `F0=` `( r -- flag )`

True if r is zero (0 or -0).

```forth
: MAIN  0E F0= .  1E-50 F0= . ;
```
Prints `-1 -1`.

`1E-50` is too small even for a subnormal float and is read as 0.

<a id="f0-lt"></a>
#### `F0<` `( r -- flag )`

True if r is negative: false for -0 and a NaN.

```forth
: MAIN  -0.5E F0< .  0E FNEGATE F0< . ;
```
Prints `-1 0`.

<a id="s-gt-f"></a>
#### `S>F` `( n -- r )`

Convert a single to a float.

```forth
: MAIN  -5 S>F F. ;
```
Prints `-5.`.

<a id="d-gt-f"></a>
#### `D>F` `( d -- r )`

Convert a double to a float, rounded to the nearest float when it has more than 24 bits (53 in double precision). The double has two cells, so 32 bits with 16-bit cells, 48 with the eZ80's and 64 with the 68000's.

```forth
: MAIN  100000. D>F F.  123456789. D>F F>D D. ;
```
Prints `100000. 123456792`.

<a id="f-gt-s"></a>
#### `F>S` `( r -- n )`

Convert a float to a single, rounding toward zero. Raises -11 ("result out of range") if it does not fit in a cell, signed or unsigned (-32768 … 65535 with 16-bit cells), as `D>S` does, or if r is an infinity or a NaN.

```forth
: MAIN  7.9E F>S .  -7.9E F>S .  1E5 ['] F>S CATCH . 2DROP ;
```
Prints `7 -7 -11`.

<a id="f-gt-d"></a>
#### `F>D` `( r -- d )`

Convert a float to a double, rounding toward zero. Raises -11 if it does not fit in a double (-2147483648 … 2147483647 with 16-bit cells), or if r is an infinity or a NaN.

```forth
: MAIN  1E9 F>D D.  -2.5E F>D D.  1E30 ['] F>D CATCH . 2DROP ;
```
Prints `1000000000 -2 -11`.

<a id="gt-float"></a>
#### `>FLOAT` `( c-addr u -- r true | false )`

Convert the string to a float, in decimal whatever `BASE` is. It accepts the forms of float literals, and also numbers without an exponent (`7`, `1.5`, `.5`). The result is the float nearest to the number made of the first 9 significant digits (19 in double precision; the others count as zeros), ties to even, so `F.` with 9 digits (17 in double precision) and `>FLOAT` give back the same float. It gives false for anything else, including an empty string, spaces, `inf`, `nan`, and a number too large for a float. A number too small becomes 0.

```forth
: MAIN  S" 1.5" >FLOAT . F.  S" 2.5e-3" >FLOAT . F.  S" 1E39" >FLOAT .  S" abc" >FLOAT . ;
```
Prints `-1 1.5 -1 2.5E-3 0 0`.

<a id="represent"></a>
#### `REPRESENT` `( r c-addr u -- n flag1 flag2 )`

Write the first u significant digits of r at c-addr (u from 1 to 255; 0 counts as 256): r rounded to the nearest, ties to even, at most 9 significant digits (17 in double precision), then zeros. n is the decimal exponent: r = 0.d1d2d3… × 10ⁿ. flag1 is true if r is negative (-0 included). Zero gives digits 0, n = 1 and flag2 true. An infinity or a NaN writes `inf` or `nan` then spaces, with n = 0 and flag2 false; otherwise flag2 is true.

```forth
CREATE DIGITS 7 ALLOT
: MAIN  -1234.5E DIGITS 7 REPRESENT . . .  DIGITS 7 TYPE ;
```
Prints `-1 -1 4 1234500`.

<a id="precision"></a>
#### `PRECISION` `( -- u )`

The number of significant digits that `F.` prints: a `VALUE`, 7 unless changed with `TO` (16 with `--float f64` and `f64-stack`, 10 with `bcd`). `F.` uses it between 1 and 32; beyond 9 (17 in double precision), the digits after the 9th are zeros, which it does not print.

```forth
: MAIN  2E 3E F/ F.  3 TO PRECISION 2E 3E F/ F. ;
```
Prints `.6666667 .667`.

<a id="set-precision"></a>
#### `SET-PRECISION` `( u -- )`

Set `PRECISION`: `u TO PRECISION`.

```forth
: MAIN  4 SET-PRECISION  2E 3E F/ F. ;
```
Prints `.6667`.

<a id="f-dot"></a>
#### `F.` `( r -- )`

Print r with `PRECISION` significant digits, rounded to the nearest, without trailing zeros, then a space. It uses fixed notation when 0.1 ≤ |r| < 10^`PRECISION`, and scientific notation otherwise. As in Forth850, there is no 0 before the point: 0.5 prints as `.5`. An infinity prints as `inf` or `-inf`, and a NaN as `nan`.

```forth
: MAIN  0.5E F.  100E F.  1E7 F.  12345678E F.  -2.5E-3 F.  0E F.  1E 0E F/ F. ;
```
Prints `.5 100. 1.E7 1.234568E7 -2.5E-3 0. inf`.

With `--float f64`, 16 digits by default:

```forth
\ pkforth --float f64
: MAIN  1E 3E F/ F.  1E300 F.  0.1E 0.2E F+ F.  17 SET-PRECISION 0.1E 0.2E F+ F. ;
```
Prints `.3333333333333333 1.E300 .3 .30000000000000004`: 0.1 + 0.2 is not quite 0.3 in binary, which 17 digits show.

## 5.13 Number syntax

As in Forth850:
- **Base prefixes:** `$FF` (hex), `#99` (decimal), `%1010` (binary). Without a prefix the current `BASE` is used.
- **Characters:** `'A'` is a character literal.
- **Doubles:** a `.` anywhere in the number makes it a double, so `1.` and `100.000` are doubles.
- **Floats:** a word that is not a number in `BASE` is read as a float if [`>FLOAT`](#gt-float) accepts it: `1E`, `1.5E3`, `-2.5e-3`, `1E+2`. Floats are always decimal. Because doubles come first, `1.5` is the double 15 and needs an `E` to be a float. In `HEX`, `1E` is the number 30.
- **Case:** names are not case-sensitive.

```forth
: MAIN  $FF .  #99 .  %1010 .  'A' .  100.000 D. ;
```
Prints `255 99 10 65 100000`.

```forth
HEX 1E DECIMAL CONSTANT THIRTY
: MAIN  1.5E3 F.  1.5 D.  THIRTY . ;
```
Prints `1500. 15 30`.

## 5.14 Not available yet

These Forth850 words are planned. They are recognised, but compiled code that uses them fails with "not implemented in the … back end yet":


- `TMP` `UMD*` `MD*`

These words do not exist yet: `N>R` `NR>` `D*` `D/` `D/MOD` `DMOD` `UD/MOD`.

The interpreter words of Forth850 (`EVALUATE`, `FIND`, `WORDS`, `STATE`, `:NONAME`, `MARKER` and about 40 others) are recognised but rejected, in compiled code and at compile time: see [3.2](03-how-a-program-is-compiled.md#32-compile-time-only-words) for the list.

## 5.15 Internal names

The prelude and the compiler use these names for their own work. A program can see them, but they are not meant to be used, and they may change:

- `HP` and `HOLD-AREA`: the pointer and the 40-byte buffer of pictured numbers (`<#` … `#>`).
- `(.)` `( n u -- )`: prints u, after a minus if n is negative, and a space; `.` and `U.` are made of it. It uses the same buffer.
- `F.DIGITS` and `F.PRECISION`: the 32-byte digit buffer of `F.`, and `PRECISION` limited to 1 … 32.
- `F.SCALE` `( r n -- ud flag )`: \|r\| × 10^n rounded to the nearest integer (ties to even), and true if it was rounded up; 2^32 or more gives 2^32 − 1 and false. The exact scaling of `REPRESENT`, a primitive: the processor's code (`rt/CPU/fscale.asm`) and, at compile time, `f32_scale10()` in `src/fmath.c`.
- `(CMATCH)` `( c char -- flag )`: the character test of `TRIM`, `-TRIM` and `CHOP`.
- With `--float f64` and `f64-stack`, the words of `lib/float/f64*.fs` whose names are in parentheses (`(X)`, `(PACK)`, `(KD)`…), and with a float stack those of `lib/float/float-stack.fs` (`(FSP)`, `(>F)`, `(F>)`…).
- The primitives of `f32-stack`'s arithmetic in place, with every `--float`: `(FS+)` `(FS-)` `(FS*)` `(FS/)` `(FSTRUNC)` `(FSFLOOR)` `(FSROUND)` `( a -- )`, where a is the address of the cell that points at the top float (`(FSP)`), each float two cells as `2!` stores them; `lib/float/float-stack-f32.fs` defines `F+` and the others with them.
- f32's comparison: `(FCMP)` `( r1 r2 -- n )` and, on the two top floats of the float stack, which stay there, `(FSCMP)` `( a -- n )`: n is -1, 0 or 1 as r1 is below, equal to or above r2, and 2 if one of them is a NaN (-0 equals 0). The comparisons of `f32` and `f32-stack`, `FMAX` and `FMIN` are built on them.
- Double precision's arithmetic and comparison as routines, with every `--float`: `(F64+)` `(F64-)` `(F64*)` `(F64/)` `( r1 r2 -- r3 )` and `(F64CMP)` `( r1 r2 -- n )`, each double four cells. They are `F+` `F-` `F*` `F/` and `(CMP)` with `--float f64` on the 68000; the 68000 alone compiles them ([6.4](06-float.md#64-where-the-code-is)).
- The primitives of double precision's pieces, with every `--float`: `(N+)` `(N-)` `(N*S)` `(N*+)` `(N*-)` `(NSHL)` `(NSHR)` `(NCMP)` `(N/S)` `(CLZ)`. Each works on n 16-bit numbers in cells, the lowest first (`src/ir/prims.h` gives their stack effects, `src/front/eval.c` what they do). On the Z80, the eZ80 and the LH5801, `(N/S)` divides by a u below 256 a byte at a time, as `F.` does by 10.
- `(CATCHING)` `( -- x )`: not zero while a `CATCH` is active; `ABORT"` uses it to decide whether to show its message.

Defining a word with one of these names does not change the prelude words, which were compiled before it.
