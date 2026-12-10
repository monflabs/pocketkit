# 9.2 PC-G850VS words

The words that only the PC-G850V and PC-G850VS have: the cursor, keyboard, screen, sound, graphics, time and system, file, serial-port and printer words, and BASIC's numbers. The words of [chapter 5](../05-words.md) work on every target; the machine itself (memory map, screen, BREAK, the ROM, errors) is described on its platform page, [9.1](g850.md).

These words exist only on this machine. They are **(G)**: with `--target z80` a program that uses one does not compile, and the error points at the use (`LINE is only available with --target g850`). A machine word runs only in compiled code: outside definitions, at compile time, it is an error (`BEEP is a machine word: it runs only in compiled code, not at compile time`). A definition that is never called is not compiled, so the words of this page that are primitives (`X!`, `BEEP`, `B+`…) are not checked in it; those written in Forth in `lib/targets/g850.fs` (`LINE`, `PSET`, `OPEN-FILE`, `LEFT$`…) are reported at once, even there ([4.8](../04-runtime-model.md#machine-words)).

Those that also exist in Forth850 (the cursor and keyboard words, `BEEP`, `DRAW`, `VIEW`, `REVERSE`, `EDIT`, `ACCEPT`) behave as in Forth850: `Sharp-PC-G850VS/forth/machinecheck.py` runs the same programs, with the same keys, in both and compares the screens. The others are new. **They keep the names of the machine's BASIC**, so that whoever knows the PC-G850's BASIC, or its manual, finds them at once: `PSET`, `PRESET`, `POINT`, `LINE`, `CIRCLE`, `PAINT`, `GCURSOR` and `GPRINT` are BASIC's commands, and they draw the same thing, since they call the same routines in ROM. The arguments are BASIC's, in Forth's order: `PSET (10,20)` becomes `10 20 PSET`. Where Forth needs one word per form, the name says which form of BASIC's command it is: `BOX` and `BOXF` are `LINE` with its `B` and `BF` options, and `GMODE` and `GPATTERN` set what BASIC passes as the mode and pattern arguments (they are the ROM's names for these two settings). `SOUND` is BASIC's `BEEP n,tone,length`, renamed because `BEEP` already exists in Forth850 with no arguments. The file words keep the Forth 2012 names (`OPEN-FILE`, `READ-LINE`…), which Forth programmers already know. The table in [9.2.6](#926-graphics) gives the BASIC form of each graphics word. Names in parentheses, such as `(PSET)` or `(FINIT)`, are internal parts of these words.

The examples compile with `--target g850`; those that say what they print are run on rt850, which compares the screen ([Testing](g850.md#testing)).

## 9.2.1 Summary

**[9.2.2 Cursor](#922-cursor)**

| Word | Stack | Description |
|---|---|---|
| [`AT-XY`](#at-minus-xy) (G) | `( x y -- )` | Move the cursor to column x, row y. |
| [`X!`](#x-store) (G) | `( x -- )` | Set the cursor column. |
| [`X@`](#x-fetch) (G) | `( -- x )` | The cursor column. |
| [`Y!`](#y-store) (G) | `( y -- )` | Set the cursor row. |
| [`Y@`](#y-fetch) (G) | `( -- y )` | The cursor row. |

**[9.2.3 Keyboard](#923-keyboard)**

| Word | Stack | Description |
|---|---|---|
| [`ACCEPT`](#accept) (G) | `( c-addr +n1 -- +n2 )` | Let the user type a line of at most +n1 characters into c-addr, with Forth850's line editor (see `EDIT`), and give its length. |
| [`EDIT`](#edit) (G) | `( c-addr +n1 n2 n3 n4 -- c-addr +n5 )` | Forth850's line editor. |
| [`GETKEY`](#getkey) (G) | `( -- char )` | Wait for a key and give its character, through the ROM's GETCHR, without showing the cursor. |
| [`INKEY`](#inkey) (G) | `( -- x )` | The code of the key that is down now, without waiting. |
| [`KEY`](#key) (G) | `( -- char )` | Show the cursor at the cursor position, wait for a key and give its character, or a special key code as `GETKEY`. |
| [`KEY-CLEAR`](#key-minus-clear) (G) | `( -- )` | Wait until no key is down. |
| [`KEY?`](#key-q) (G) | `( -- flag )` | True if a key is down now. |

**[9.2.4 Screen](#924-screen)**

| Word | Stack | Description |
|---|---|---|
| [`DRAW`](#draw) (G) | `( c-addr u -- )` | Draw u columns of 8 dots at the cursor position. |
| [`REVERSE`](#reverse) (G) | `( +n -- )` | Invert the +n characters at the cursor position (as `KEY` does to show the cursor). |
| [`VIEW`](#view) (G) | `( c-addr u -- )` | Copy u columns of the screen at the cursor position into c-addr, one byte per column, as `DRAW` takes them. |

**[9.2.5 Sound](#925-sound)**

| Word | Stack | Description |
|---|---|---|
| [`BEEP`](#beep) (G) | `( -- )` | A short beep, as Forth850's. |
| [`SOUND`](#sound) (G) | `( n tone length -- )` | n beeps, as BASIC's `BEEP n,tone,length`. |

**[9.2.6 Graphics](#926-graphics)**

| Word | Stack | Description |
|---|---|---|
| [`BOX`](#box) (G) | `( x1 y1 x2 y2 -- )` | A rectangle with corners (x1, y1) and (x2, y2). |
| [`BOXF`](#boxf) (G) | `( x1 y1 x2 y2 -- )` | A filled rectangle. |
| [`CIRCLE`](#circle) (G) | `( x y r -- )` | A circle of centre (x, y) and radius r. |
| [`GCURSOR`](#gcursor) (G) | `( x y -- )` | Where `GPRINT` draws. |
| [`GMODE`](#gmode) (G) | `( n -- )` | How the next `PSET`, `LINE`, `BOX`, `BOXF` and `CIRCLE` draw. |
| [`GPATTERN`](#gpattern) (G) | `( u -- )` | The dash pattern of `LINE`, `BOX`, `BOXF` and `CIRCLE`. |
| [`GPRINT`](#gprint) (G) | `( c-addr u -- )` | Draw u columns of 8 dots at `GCURSOR`, as `DRAW` but at any dot position, and move `GCURSOR` right. |
| [`LINE`](#line) (G) | `( x1 y1 x2 y2 -- )` | A line from (x1, y1) to (x2, y2). |
| [`PAINT`](#paint) (G) | `( x y n -- )` | Fill the area around (x, y), up to the set dots, with the pattern n. |
| [`POINT`](#point) (G) | `( x y -- n )` | The point (x, y). |
| [`PRESET`](#preset) (G) | `( x y -- )` | Clear the point (x, y). |
| [`PSET`](#pset) (G) | `( x y -- )` | Draw the point (x, y), with `GMODE`. |

**[9.2.7 Time and system](#927-time-and-system)**

| Word | Stack | Description |
|---|---|---|
| [`BATTERY?`](#battery-q) (G) | `( -- flag )` | True if the battery is low. |
| [`PIN!`](#pin-store) (G) | `( u -- )` | Set the 3 output lines of the 11-pin port to bits 0–2 of u. |
| [`PIN@`](#pin-fetch) (G) | `( -- u )` | The 3 input lines of the 11-pin port, in bits 0–2. |
| [`POWER-OFF`](#power-minus-off) (G) | `( -- )` | Switch the machine off, as the OFF key. |
| [`WAITSEC`](#waitsec) (G) | `( u -- flag )` | Wait u seconds (0–255), or until a key is pressed. |

**[9.2.8 Files](#928-files)**

| Word | Stack | Description |
|---|---|---|
| [`A/O`](#a-slash-o) (G) | `( -- fam )` | Open for writing at the end (append). |
| [`BIN`](#bin) (G) | `( fam1 -- fam2 )` | No effect. |
| [`CLOSE-FILE`](#close-minus-file) (G) | `( fileid -- ior )` | Close the file. |
| [`CREATE-FILE`](#create-minus-file) (G) | `( c-addr u fam -- fileid ior )` | Make the file named c-addr u with room for `FILE-SIZE-NEW` bytes, replacing a file of that name, and open it with fam. |
| [`DELETE-FILE`](#delete-minus-file) (G) | `( c-addr u -- ior )` | Delete the file named c-addr u. |
| [`FILE-SIZE-NEW`](#file-minus-size-minus-new) (G) | `( -- u )` | A `VALUE`. |
| [`OPEN-FILE`](#open-minus-file) (G) | `( c-addr u fam -- fileid ior )` | Open the file named c-addr u. |
| [`R/O`](#r-slash-o) (G) | `( -- fam )` | Open for reading. |
| [`READ-FILE`](#read-minus-file) (G) | `( c-addr u1 fileid -- u2 ior )` | Read at most u1 bytes into c-addr; u2 is the number read, less than u1 at the end of the file. |
| [`READ-LINE`](#read-minus-line) (G) | `( c-addr u1 fileid -- u2 flag ior )` | Read a line, without its end, into c-addr. |
| [`W/O`](#w-slash-o) (G) | `( -- fam )` | Open for writing, from the start. |
| [`WRITE-FILE`](#write-minus-file) (G) | `( c-addr u fileid -- ior )` | Write u bytes. |
| [`WRITE-LINE`](#write-minus-line) (G) | `( c-addr u fileid -- ior )` | Write the line and CR LF. |

**[9.2.9 Serial port and printer](#929-serial-port-and-printer)**

| Word | Stack | Description |
|---|---|---|
| [`PRT-CR`](#prt-minus-cr) (G) | `( -- ior )` | End the line. |
| [`PRT-EMIT`](#prt-minus-emit) (G) | `( char -- ior )` | Print a character. |
| [`PRT-OPEN`](#prt-minus-open) (G) | `( -- ior )` | Get the printer of the 11-pin port ready (the CE-126P, for example). |
| [`PRT-TYPE`](#prt-minus-type) (G) | `( c-addr u -- ior )` | Print a string. |
| [`SIO-BAUD`](#sio-minus-baud) (G) | `( n -- )` | The speed for `SIO-OPEN`. |
| [`SIO-CLOSE`](#sio-minus-close) (G) | `( -- ior )` | Send the end-of-file character, then stop the port. |
| [`SIO-EMIT`](#sio-minus-emit) (G) | `( char -- ior )` | Send a byte. |
| [`SIO-KEY`](#sio-minus-key) (G) | `( -- char ior )` | Wait for a byte, at most the timeout. |
| [`SIO-KEY?`](#sio-minus-key-q) (G) | `( -- flag )` | True if a byte was received. |
| [`SIO-OPEN`](#sio-minus-open) (G) | `( -- ior )` | Start the port. |
| [`SIO-TYPE`](#sio-minus-type) (G) | `( c-addr u -- ior )` | Send a string. |

**[9.2.10 BASIC's numbers](#9210-basics-numbers)**

| Word | Stack | Description |
|---|---|---|
| [`B!`](#b-store) (G) | `( "name" -- ) ( B: r -- )  or  ( c-addr u "name$" -- )`, with indexes for an array element | Write the BASIC variable or array element that follows. |
| [`B#`](#b-num) (G) | `( "number" -- ) ( B: -- r )` | Push the number that follows, as BASIC reads it. |
| [`B*`](#b-star) (G) | `( B: r1 r2 -- r3 )` | r1 × r2. |
| [`B+`](#b-plus) (G) | `( B: r1 r2 -- r3 )` | r1 + r2. |
| [`B-`](#b-minus) (G) | `( B: r1 r2 -- r3 )` | r1 − r2. |
| [`B.`](#b-dot) (G) | `( B: r -- )` | Print r as BASIC prints it, then a space. |
| [`B/`](#b-slash) (G) | `( B: r1 r2 -- r3 )` | r1 / r2. |
| [`B0<`](#b0-lt) (G) | `( -- flag ) ( B: r -- )` | True if r is negative. |
| [`B0=`](#b0-eq) (G) | `( -- flag ) ( B: r -- )` | True if r is 0. |
| [`B<`](#b-lt) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 < r2. |
| [`B<=`](#b-lt-eq) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 ≤ r2. |
| [`B<>`](#b-lt-gt) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 ≠ r2. |
| [`B=`](#b-eq) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 = r2. |
| [`B>`](#b-gt) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 > r2. |
| [`B>=`](#b-gt-eq) (G) | `( -- flag ) ( B: r1 r2 -- )` | True if r1 ≥ r2. |
| [`B>S`](#b-gt-s) (G) | `( -- n ) ( B: r -- )` | r as an integer, truncated toward zero. |
| [`B>STR`](#b-gt-str) (G) | `( -- c-addr u ) ( B: r -- )` | The text that `B.` prints, without the space (BASIC's `STR$`). |
| [`B@`](#b-fetch) (G) | `( "name" -- ) ( B: -- r )  or  ( "name$" -- c-addr u )`, with indexes for an array element | Read the BASIC variable or array element that follows. |
| [`BABS`](#babs) (G) | `( B: r -- \|r\| )` | The absolute value (BASIC's `ABS`). |
| [`BACS`](#bacs) (G) | `( B: r1 -- r2 )` | The arc cosine (`ACS`). |
| [`BAHC`](#bahc) (G) | `( B: r1 -- r2 )` | The inverse hyperbolic cosine (`AHC`). |
| [`BAHS`](#bahs) (G) | `( B: r1 -- r2 )` | The inverse hyperbolic sine (`AHS`). |
| [`BAHT`](#baht) (G) | `( B: r1 -- r2 )` | The inverse hyperbolic tangent (`AHT`). |
| [`BASN`](#basn) (G) | `( B: r1 -- r2 )` | The arc sine, in the angle unit (`ASN`). |
| [`BATN`](#batn) (G) | `( B: r1 -- r2 )` | The arc tangent (`ATN`). |
| [`BCLEAR`](#bclear) (G) | `( -- )` | Clear BASIC's variables and delete its arrays (BASIC's `CLEAR`). |
| [`BCOS`](#bcos) (G) | `( B: r1 -- r2 )` | The cosine (`COS`). |
| [`BCUB`](#bcub) (G) | `( B: r1 -- r2 )` | r³ (`CUB`). |
| [`BCUR`](#bcur) (G) | `( B: r1 -- r2 )` | ∛r (`CUR`). |
| [`BDEG`](#bdeg) (G) | `( B: r1 -- r2 )` | Degrees, minutes and seconds written dd.mmss, as decimal degrees (`DEG`). |
| [`BDMS`](#bdms) (G) | `( B: r1 -- r2 )` | Decimal degrees as degrees, minutes and seconds (`DMS`). |
| [`BDROP`](#bdrop) (G) | `( B: r -- )` | Drop the top number. |
| [`BDUP`](#bdup) (G) | `( B: r -- r r )` | Duplicate the top number. |
| [`BERASE`](#berase) (G) | `( "name()" -- )` | Delete a BASIC array (BASIC's `ERASE`). |
| [`BEXP`](#bexp) (G) | `( B: r1 -- r2 )` | eʳ (`EXP`). |
| [`BFACT`](#bfact) (G) | `( B: r1 -- r2 )` | r! (`FACT`). |
| [`BHCS`](#bhcs) (G) | `( B: r1 -- r2 )` | The hyperbolic cosine (`HCS`). |
| [`BHSN`](#bhsn) (G) | `( B: r1 -- r2 )` | The hyperbolic sine (`HSN`). |
| [`BHTN`](#bhtn) (G) | `( B: r1 -- r2 )` | The hyperbolic tangent (`HTN`). |
| [`BINT`](#bint) (G) | `( B: r1 -- r2 )` | The largest integer not above r1 (BASIC's `INT`). |
| [`BLN`](#bln) (G) | `( B: r1 -- r2 )` | The natural logarithm (`LN`). |
| [`BLOG`](#blog) (G) | `( B: r1 -- r2 )` | The base-10 logarithm (`LOG`). |
| [`BMOD`](#bmod) (G) | `( B: r1 r2 -- r3 )` | The remainder of r1 / r2, with the sign of r1 (BASIC's `MOD`). |
| [`BNEGATE`](#bnegate) (G) | `( B: r -- −r )` | Change the sign. |
| [`BOVER`](#bover) (G) | `( B: r1 r2 -- r1 r2 r1 )` | Copy the second number on top. |
| [`BPI`](#bpi) (G) | `( B: -- π )` | π, with BASIC's 12 digits (BASIC's `PI`). |
| [`BRCP`](#brcp) (G) | `( B: r1 -- r2 )` | 1 / r (`RCP`). |
| [`BRND`](#brnd) (G) | `( B: r1 -- r2 )` | A random number (`RND`): between 0 and 1 for r < 1, an integer from 1 to r otherwise. |
| [`BSGN`](#bsgn) (G) | `( B: r -- -1\|0\|1 )` | The sign: −1, 0 or 1 (BASIC's `SGN`). |
| [`BSIN`](#bsin) (G) | `( B: r1 -- r2 )` | The sine, in the angle unit (`SIN`). |
| [`BSQR`](#bsqr) (G) | `( B: r1 -- r2 )` | √r (`SQR`). |
| [`BSQU`](#bsqu) (G) | `( B: r1 -- r2 )` | r² (`SQU`). |
| [`BSWAP`](#bswap) (G) | `( B: r1 r2 -- r2 r1 )` | Exchange the top two numbers. |
| [`BTAN`](#btan) (G) | `( B: r1 -- r2 )` | The tangent (`TAN`). |
| [`BTEN`](#bten) (G) | `( B: r1 -- r2 )` | 10ʳ (`TEN`). |
| [`B^`](#b-caret) (G) | `( B: r1 r2 -- r3 )` | r1 to the power r2 (BASIC's `^`). |
| [`DEGREE`](#degree) (G) | `( -- )` | Angles in degrees, for the trigonometric functions (BASIC's `DEGREE`). |
| [`DIM`](#dim) (G) | `( n "name()" -- )  or  ( n m "name(,)" -- )` | Create a BASIC array (BASIC's `DIM`). |
| [`GRAD`](#grad) (G) | `( -- )` | Angles in grads (BASIC's `GRAD`). |
| [`RADIAN`](#radian) (G) | `( -- )` | Angles in radians (BASIC's `RADIAN`). |
| [`S>B`](#s-gt-b) (G) | `( n -- ) ( B: -- r )` | The integer n as a BASIC number. |
| [`STR>B`](#str-gt-b) (G) | `( c-addr u -- ) ( B: -- r )` | The number in the string c-addr u (BASIC's `VAL`). |

**[9.2.11 BASIC's strings](#9211-basics-strings)**

| Word | Stack | Description |
|---|---|---|
| [`ASC`](#asc) (G) | `( c-addr u -- char )` | Its first character, 0 for the empty string. |
| [`CHR$`](#chr-dollar) (G) | `( char -- c-addr u )` | A string of one character. |
| [`DMS$`](#dms-dollar) (G) | `( -- c-addr u ) ( B: r -- )` | Decimal degrees as degrees, minutes and seconds. |
| [`HEX$`](#hex-dollar) (G) | `( -- c-addr u ) ( B: r -- )` | The integer part of r in hexadecimal. |
| [`INKEY$`](#inkey-dollar) (G) | `( -- c-addr u )` | The character of the key held down, or the empty string. |
| [`LEFT$`](#left-dollar) (G) | `( c-addr u n -- c-addr u' )` | Its first n characters. |
| [`LEN`](#len) (G) | `( c-addr u -- u )` | The length of a string. |
| [`MID$`](#mid-dollar) (G) | `( c-addr u n m -- c-addr' u' )` | m characters from the n-th. |
| [`RIGHT$`](#right-dollar) (G) | `( c-addr u n -- c-addr' u' )` | Its last n characters. |
| [`S+`](#s-plus) (G) | `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 )` | The two strings joined (BASIC's `+`). |
| [`STR$`](#str-dollar) (G) | `( -- c-addr u ) ( B: r -- )` | r as text, as BASIC prints it. |
| [`VAL`](#val) (G) | `( c-addr u -- ) ( B: -- r )` | `STR>B` under its BASIC name. |

## 9.2.2 Cursor

The PC-G850VS screen has 24 columns (x 0–23) and 6 rows (y 0–5). They are the cursor of `EMIT` ([Screen output](g850.md#screen-output)).

<a id="at-minus-xy"></a>
### `AT-XY` `( x y -- )` (G)

Move the cursor to column x, row y.

```forth
: MAIN  PAGE 10 2 AT-XY ." here" ;
```

<a id="x-store"></a>
### `X!` `( x -- )` (G)

Set the cursor column.

<a id="y-store"></a>
### `Y!` `( y -- )` (G)

Set the cursor row.

<a id="x-fetch"></a>
### `X@` `( -- x )` (G)

The cursor column.

<a id="y-fetch"></a>
### `Y@` `( -- y )` (G)

The cursor row.

```forth
: MAIN  PAGE ." AB" X@ .  10 X! ." *"  2 Y! 0 X! Y@ . ;
```
Prints:

```text
AB2       *

2
```

## 9.2.3 Keyboard

<a id="key"></a>
### `KEY` `( -- char )` (G)

Show the cursor at the cursor position, wait for a key and give its character, or a special key code as `GETKEY`. The cursor is the character at the cursor position in reverse video; it is put back as it was when the key comes. Mode keys and OFF act as for `GETKEY`.

```forth
: MAIN  PAGE ." Continue (Y/N)? " KEY DUP EMIT  [CHAR] Y = IF CR ." Yes" THEN ;
```

<a id="getkey"></a>
### `GETKEY` `( -- char )` (G)

Wait for a key and give its character, through the ROM's GETCHR, without showing the cursor. Special keys give codes: BS 08h, DEL 09h, CLS 0Ch, ENTER 0Dh, INS 12h, right 1Ch, left 1Dh, up 1Eh, down 1Fh (Forth850's list). CAPS, 2ndF and the kana key are handled by the ROM and give no code; TAB gives a space. As in Forth850, the mode keys (BASIC, TEXT…) leave the program, and OFF switches the machine off.

```forth
: MAIN  PAGE ." Press a key: " GETKEY DUP EMIT ."  = " . ;
```

<a id="inkey"></a>
### `INKEY` `( -- x )` (G)

The code of the key that is down now, without waiting: 0 if none, 52h if several. These are key codes (the position of the key), not characters.

<a id="key-q"></a>
### `KEY?` `( -- flag )` (G)

True if a key is down now. Like `INKEY`, it reads the keyboard once and does not wait.

```forth
: MAIN  INKEY .  KEY? . ;
```

Prints `0 0` when no key is down.

<a id="key-minus-clear"></a>
### `KEY-CLEAR` `( -- )` (G)

Wait until no key is down.

```forth
: MAIN  PAGE ." Hold a key" BEGIN KEY? UNTIL KEY-CLEAR ."  released" ;
```

<a id="accept"></a>
### `ACCEPT` `( c-addr +n1 -- +n2 )` (G)

Let the user type a line of at most +n1 characters into c-addr, with Forth850's line editor (see `EDIT`), and give its length. ENTER ends it.

```forth
CREATE NAME 20 ALLOT
: MAIN  PAGE ." Name? " NAME 20 ACCEPT CR ." Hello " NAME SWAP TYPE ;
```

<a id="edit"></a>
### `EDIT` `( c-addr +n1 n2 n3 n4 -- c-addr +n5 )` (G)

Forth850's line editor: edit the string of length n2 in the buffer c-addr of size +n1, with the cursor at position n3 and the first n4 characters protected (a prompt). Gives the buffer and the new length. Characters are inserted at the cursor. The keys, as in Forth850: left and right move, BS deletes the character before the cursor, CLS empties the line (not the protected part), up and down move a row in a line longer than the screen, ENTER ends. The others are ignored.

```forth
CREATE BUF 30 ALLOT
: MAIN  PAGE S" Name: Bob" BUF SWAP CMOVE  BUF 30 9 9 6 EDIT CR TYPE ;
```
The line starts as `Name: Bob` with the cursor at its end, and `Name: ` cannot be changed.

## 9.2.4 Screen

<a id="draw"></a>
### `DRAW` `( c-addr u -- )` (G)

Draw u columns of 8 dots at the cursor position: each byte is one column, bit 0 at the top. The cursor does not move.

```forth
CREATE ARROW 8 C, 8 C, 8 C, 8 C, 62 C, 28 C, 8 C,
: MAIN  PAGE 5 2 AT-XY ARROW 7 DRAW ;
```

<a id="view"></a>
### `VIEW` `( c-addr u -- )` (G)

Copy u columns of the screen at the cursor position into c-addr, one byte per column, as `DRAW` takes them. The cursor does not move.

```forth
CREATE ARROW 8 C, 8 C, 8 C, 8 C, 62 C, 28 C, 8 C,
CREATE COPY 7 ALLOT
: MAIN  PAGE ARROW 7 DRAW  COPY 7 VIEW  PAGE COPY 7 0 DO DUP I + C@ . LOOP DROP ;
```

Prints `8 8 8 8 62 28 8`.

<a id="reverse"></a>
### `REVERSE` `( +n -- )` (G)

Invert the +n characters at the cursor position (as `KEY` does to show the cursor).

```forth
: MAIN  PAGE ." HELLO WORLD" 6 0 AT-XY 5 REVERSE ;
```

## 9.2.5 Sound

<a id="beep"></a>
### `BEEP` `( -- )` (G)

A short beep, as Forth850's: about 2 kHz on the speaker, with interrupts off while it sounds (read from code: rt850 does not play sound).

```forth
: MAIN  PAGE ." Done" BEEP ;
```

<a id="sound"></a>
### `SOUND` `( n tone length -- )` (G)

n beeps, as BASIC's `BEEP n,tone,length`: tone 0–255, 0 the highest (one cycle lasts about 1017 + 136 × tone T-states), length in cycles of the tone, with a pause of about 0.1 s between beeps. BREAK stops it and throws -28.

```forth
: MAIN  1 30 400 SOUND  3 0 1000 SOUND ;
```

## 9.2.6 Graphics

The screen is 144 × 48 dots: x 0–143 from the left, y 0–47 from the top. Points outside are clipped. These words use BASIC's graphics engine in ROM, so they draw what BASIC's commands draw.

| BASIC | pkforth |
|---|---|
| `PSET (x,y)` | `x y PSET` |
| `PSET (x,y),X` | `2 GMODE x y PSET 1 GMODE` |
| `PRESET (x,y)` | `x y PRESET` |
| `POINT (x,y)` | `x y POINT` |
| `LINE (x1,y1)-(x2,y2)` | `x1 y1 x2 y2 LINE` |
| `LINE (x1,y1)-(x2,y2),&HF0F0,B` | `$F0F0 GPATTERN x1 y1 x2 y2 BOX` |
| `LINE` with its `BF` option | `x1 y1 x2 y2 BOXF` |
| `CIRCLE (x,y),r` | `x y r CIRCLE` |
| `PAINT (x,y),n` | `x y n PAINT` |
| `GCURSOR (x,y)` | `x y GCURSOR` |
| `GPRINT` | `c-addr u GPRINT` (the column bytes, from memory) |

A mode or pattern set with `GMODE` or `GPATTERN` stays until it is changed, where BASIC's argument applies to one command.

<a id="gmode"></a>
### `GMODE` `( n -- )` (G)

How the next `PSET`, `LINE`, `BOX`, `BOXF` and `CIRCLE` draw: 1 sets the dots (at the start), 0 clears them, 2 (or more) inverts them. `PRESET` and `GPRINT` do not use it.

The examples of this section draw, read dots back with `POINT`, then clear the screen with `PAGE` to print what they read, so that rt850 can check the text.

```forth
: MAIN  PAGE  10 10 PSET 10 10 POINT
  0 GMODE 10 10 PSET 10 10 POINT
  2 GMODE 10 10 PSET 10 10 POINT  1 GMODE
  PAGE ROT . SWAP . . ;
```

Prints `1 0 1`: set, cleared, then inverted.

<a id="gpattern"></a>
### `GPATTERN` `( u -- )` (G)

The dash pattern of `LINE`, `BOX`, `BOXF` and `CIRCLE`: 16 bits, bit 15 first; -1 (at the start) draws a solid line. `$F0F0 GPATTERN` gives dashes of 4 dots. `PSET` always draws its point.

```forth
: MAIN  PAGE  $F0F0 GPATTERN 0 0 20 0 LINE  -1 GPATTERN
  3 0 POINT  4 0 POINT  8 0 POINT  PAGE ROT . SWAP . . ;
```

Prints `1 0 1`: dots 0–3 are drawn, 4–7 are not, 8–11 are.

<a id="pset"></a>
### `PSET` `( x y -- )` (G)

Draw the point (x, y), with `GMODE`.

<a id="preset"></a>
### `PRESET` `( x y -- )` (G)

Clear the point (x, y), whatever `GMODE` is.

```forth
: MAIN  PAGE  10 10 PSET 10 10 POINT  10 10 PRESET 10 10 POINT  PAGE SWAP . . ;
```

Prints `1 0`.

<a id="point"></a>
### `POINT` `( x y -- n )` (G)

The point (x, y): 1 if set, 0 if clear, -1 if it is off the screen.

```forth
: MAIN  PAGE 10 40 PSET  10 40 POINT .  11 40 POINT .  200 0 POINT .  10 40 PRESET ;
```
Prints `1 0 -1`.

<a id="line"></a>
### `LINE` `( x1 y1 x2 y2 -- )` (G)

A line from (x1, y1) to (x2, y2).

```forth
: MAIN  PAGE  0 0 143 47 LINE  2 GMODE 0 47 143 0 LINE 1 GMODE  $F0F0 GPATTERN 0 24 143 24 LINE ;
```

<a id="box"></a>
### `BOX` `( x1 y1 x2 y2 -- )` (G)

A rectangle with corners (x1, y1) and (x2, y2): its four sides only.

```forth
: MAIN  PAGE  10 5 20 15 BOX  10 10 POINT 15 10 POINT  PAGE SWAP . . ;
```

Prints `1 0`: a dot of the left side is set, one inside is not.

<a id="boxf"></a>
### `BOXF` `( x1 y1 x2 y2 -- )` (G)

A filled rectangle.

```forth
: MAIN  PAGE  10 5 60 40 BOX  20 10 50 35 BOXF  2 GMODE 30 0 40 47 BOXF ;
```

<a id="circle"></a>
### `CIRCLE` `( x y r -- )` (G)

A circle of centre (x, y) and radius r. It needs 1440 bytes free after the BASIC program, else it throws -1096; it uses `TIB`.

```forth
: MAIN  PAGE  72 24 10 CIRCLE  82 24 POINT 72 24 POINT  PAGE SWAP . . ;
```

Prints `1 0`: a dot of the circle is set, its centre is not.

<a id="paint"></a>
### `PAINT` `( x y n -- )` (G)

Fill the area around (x, y), up to the set dots, with the pattern n: 1–6, as BASIC's `PAINT` (6 is solid). Another n throws -24. It needs 1440 bytes free after the BASIC program, else it throws -1096; it uses `TIB`.

```forth
: MAIN  PAGE  72 24 20 CIRCLE  72 24 6 PAINT  110 24 15 CIRCLE  110 24 2 PAINT ;
```

<a id="gcursor"></a>
### `GCURSOR` `( x y -- )` (G)

Where `GPRINT` draws: x is the left column, y the lowest of the 8 dots, so the column covers y − 7 to y.

```forth
CREATE BAR 255 C,
: MAIN  PAGE  50 20 GCURSOR BAR 1 GPRINT
  50 13 POINT 50 20 POINT 50 21 POINT  PAGE ROT . SWAP . . ;
```

Prints `1 1 0`: the 8 dots are at y 13 to 20.

<a id="gprint"></a>
### `GPRINT` `( c-addr u -- )` (G)

Draw u columns of 8 dots at `GCURSOR`, as `DRAW` but at any dot position, and move `GCURSOR` right. Each byte is one column, bit 0 at the top. The dots replace what was there.

```forth
CREATE SHIP 24 C, 60 C, 126 C, 219 C, 126 C, 60 C, 24 C,
: MAIN  PAGE  50 20 GCURSOR SHIP 7 GPRINT  SHIP 7 GPRINT ;
```

## 9.2.7 Time and system

<a id="waitsec"></a>
### `WAITSEC` `( u -- flag )` (G)

Wait u seconds (0–255), or until a key is pressed: true if a key ended the wait. It first waits until no key is down.

```forth
: MAIN  PAGE ." Wait 5 s or press a key" 5 WAITSEC CR IF ." key" ELSE ." time" THEN ;
```

<a id="battery-q"></a>
### `BATTERY?` `( -- flag )` (G)

True if the battery is low.

```forth
: MAIN  BATTERY? IF ." Battery low" ELSE ." Battery OK" THEN ;
```

Prints `Battery OK` on rt850.

<a id="power-minus-off"></a>
### `POWER-OFF` `( -- )` (G)

Switch the machine off, as the OFF key. It does not return: at power-on the machine starts in BASIC. Read from code: rt850 cannot show it.

```forth
: MAIN  PAGE ." Bye" 2 WAITSEC DROP POWER-OFF ;
```

<a id="pin-store"></a>
### `PIN!` `( u -- )` (G)

Set the 3 output lines of the 11-pin port to bits 0–2 of u.

<a id="pin-fetch"></a>
### `PIN@` `( -- u )` (G)

The 3 input lines of the 11-pin port, in bits 0–2. The other bits are 0.

```forth
: MAIN  1 PIN!  PIN@ .  0 PIN! ;
```

Prints `0` on rt850, where nothing is connected to the port. Which pins these lines are is in the developer guide ([chapter 4](../../g850/04-keyboard-system.md)); the effect on the pins was not tested.

## 9.2.8 Files

The RAM disk's data files (the DAT files of BASIC's `OPEN`, `PRINT #` and `INPUT #`), with the Forth 2012 File-Access words. As in BASIC:
- **Names** are `NAME.EXT`: 1–8 characters, then at most 3 (`.BAS` when there is no extension). Another name gives the ior 10h.
- **Two files** at most can be open; a fileid is the ROM's file number, 2 or 3.
- **A file does not grow:** its room is fixed when it is created, by `FILE-SIZE-NEW`. Writing past it gives the ior 77h.
- `CREATE-FILE` and `DELETE-FILE` close the open files (the ROM moves the RAM disk). Create the files first, then open the others.
- **An ior** is 0 on success, else the ROM's error code, the one BASIC would report. These were seen on rt850:

  | ior | When |
  |---|---|
  | 10h | a bad name |
  | 12h | reading a file open for writing, or writing a file open for reading |
  | 60h | `CREATE-FILE`: not enough memory |
  | 77h | writing past the room of the file |
  | 85h | the file is not open (for example after a `CREATE-FILE` closed it) |
  | 86h | `OPEN-FILE`: the file is open already, or two files are open |
  | 94h | `OPEN-FILE`, `DELETE-FILE`: no such data file |

<a id="r-slash-o"></a>
### `R/O` `( -- fam )` (G)

Open for reading.

<a id="w-slash-o"></a>
### `W/O` `( -- fam )` (G)

Open for writing, from the start: the old contents are lost.

<a id="a-slash-o"></a>
### `A/O` `( -- fam )` (G)

Open for writing at the end (append). Not standard.

```forth
VARIABLE F
: ADD ( c-addr u -- ) S" LOG.DAT" A/O OPEN-FILE THROW F !  F @ WRITE-FILE THROW  F @ CLOSE-FILE THROW ;
: MAIN  PAGE  S" LOG.DAT" W/O CREATE-FILE THROW CLOSE-FILE THROW
  S" AB" ADD  S" CD" ADD
  S" LOG.DAT" R/O OPEN-FILE THROW F !  PAD 10 F @ READ-FILE THROW PAD SWAP TYPE
  F @ CLOSE-FILE THROW  S" LOG.DAT" DELETE-FILE THROW ;
```

Prints `ABCD`.

<a id="bin"></a>
### `BIN` `( fam1 -- fam2 )` (G)

No effect: files hold bytes.

<a id="file-minus-size-minus-new"></a>
### `FILE-SIZE-NEW` `( -- u )` (G)

A `VALUE`: the room, in bytes, of the files that `CREATE-FILE` makes, 1024 unless changed with `TO`. At most 32766 (read from code), and in practice what the free memory allows: on rt850, with nothing else on the RAM disk and the USER area 0100h–1FFFh, 32766 gives the ior 60h.

```forth
VARIABLE F
: MAIN  PAGE  16 TO FILE-SIZE-NEW
  S" T.DAT" W/O CREATE-FILE THROW F !
  S" 0123456789ABCDEFGHIJ" F @ WRITE-FILE HEX . DECIMAL  F @ CLOSE-FILE THROW
  S" T.DAT" R/O OPEN-FILE THROW F !
  PAD 40 F @ READ-FILE THROW  PAD SWAP TYPE  F @ CLOSE-FILE THROW
  S" T.DAT" DELETE-FILE THROW ;
```

Prints `77 0123456789ABCDEF`: the file has room for 16 bytes, so the write fails with the ior 77h after 16 of the 20.

<a id="create-minus-file"></a>
### `CREATE-FILE` `( c-addr u fam -- fileid ior )` (G)

Make the file named c-addr u with room for `FILE-SIZE-NEW` bytes, replacing a file of that name, and open it with fam. ior 60h when the memory is full.

<a id="open-minus-file"></a>
### `OPEN-FILE` `( c-addr u fam -- fileid ior )` (G)

Open the file named c-addr u. ior 94h if there is no such data file, 86h if it is open already or two files are open.

<a id="close-minus-file"></a>
### `CLOSE-FILE` `( fileid -- ior )` (G)

Close the file. After writing, this sets its length.

<a id="delete-minus-file"></a>
### `DELETE-FILE` `( c-addr u -- ior )` (G)

Delete the file named c-addr u. ior 94h if there is none.

```forth
: MAIN  PAGE HEX  S" NONE.DAT" R/O OPEN-FILE . DROP  S" NONE.DAT" DELETE-FILE .
  S" TOOLONGNAME.DAT" R/O OPEN-FILE . DROP ;
```

Prints `94 94 10`: no such file, twice, then a name of more than 8 characters.

<a id="read-minus-file"></a>
### `READ-FILE` `( c-addr u1 fileid -- u2 ior )` (G)

Read at most u1 bytes into c-addr; u2 is the number read, less than u1 at the end of the file. ior 12h if the file is not open for reading.

<a id="read-minus-line"></a>
### `READ-LINE` `( c-addr u1 fileid -- u2 flag ior )` (G)

Read a line, without its end, into c-addr: at most u1 characters. A line ends with LF (0Ah); CR (0Dh) is skipped, so lines from `WRITE-LINE` and from BASIC's `PRINT #` both work. flag is false at the end of the file, when there was nothing left to read.

<a id="write-minus-file"></a>
### `WRITE-FILE` `( c-addr u fileid -- ior )` (G)

Write u bytes. ior 77h when the file is full, 12h if it is not open for writing.

<a id="write-minus-line"></a>
### `WRITE-LINE` `( c-addr u fileid -- ior )` (G)

Write the line and CR LF.

```forth
CREATE BUF 40 ALLOT
VARIABLE F
: MAIN  PAGE
  S" NOTES.DAT" W/O CREATE-FILE THROW F !
  S" first line" F @ WRITE-LINE THROW  S" second" F @ WRITE-LINE THROW
  F @ CLOSE-FILE THROW
  S" NOTES.DAT" R/O OPEN-FILE THROW F !
  BEGIN BUF 40 F @ READ-LINE THROW WHILE BUF SWAP TYPE CR REPEAT DROP
  F @ CLOSE-FILE THROW  S" NOTES.DAT" DELETE-FILE THROW ;
```
Prints:

```text
first line
second
```

## 9.2.9 Serial port and printer

The serial words use the USART of the PC-G850V and VS (the 11-pin port in its UART mode), with BASIC's settings: the speed set by `SIO-BAUD`, the format at 78EEh, the end-of-file character at 78EFh, and the timeout at 779Eh, in seconds (720 at the start). Their ior is 0 on success, 81h on a timeout, 72h when the port does not answer, 99h when the battery is too low, -28 on BREAK. The older bit-banged serial mode of the 11-pin port is not supported.

**Not tested:** rt850 emulates neither the serial port nor a printer, so the serial words and `PRT-EMIT`, `PRT-TYPE` and `PRT-CR` are described from their code (`rt/z80/targets/g850/sio.asm`, `printer.asm`) and the developer guide ([chapter 6](../../g850/06-memory-files-io.md)); their examples are only compiled. `PRT-OPEN` without a printer, and `SIO-BAUD`, were tested on rt850.

<a id="sio-minus-baud"></a>
### `SIO-BAUD` `( n -- )` (G)

The speed for `SIO-OPEN`: 300, 600, 1200, 2400, 4800 or 9600 bits/s. Another n throws -24. It sets BASIC's speed setting (78EDh), so it stays after the program ends.

```forth
: MAIN  ['] SIO-BAUD 1000 SWAP CATCH .  DROP  1200 SIO-BAUD ." 1200 bits/s" ;
```

Prints `-24 1200 bits/s`.

<a id="sio-minus-open"></a>
### `SIO-OPEN` `( -- ior )` (G)

Start the port. From then on it receives into `PAD`.

<a id="sio-minus-close"></a>
### `SIO-CLOSE` `( -- ior )` (G)

Send the end-of-file character, then stop the port.

<a id="sio-minus-emit"></a>
### `SIO-EMIT` `( char -- ior )` (G)

Send a byte.

<a id="sio-minus-type"></a>
### `SIO-TYPE` `( c-addr u -- ior )` (G)

Send a string.

<a id="sio-minus-key"></a>
### `SIO-KEY` `( -- char ior )` (G)

Wait for a byte, at most the timeout. char is 0 when ior is not 0.

<a id="sio-minus-key-q"></a>
### `SIO-KEY?` `( -- flag )` (G)

True if a byte was received; it does not wait, and does not take the byte (read it with `SIO-KEY`). False also when the port fails.

```forth
: MAIN  9600 SIO-BAUD SIO-OPEN THROW
  S" HELLO" SIO-TYPE THROW 13 SIO-EMIT THROW
  SIO-KEY THROW EMIT  SIO-CLOSE THROW ;
```

<a id="prt-minus-open"></a>
### `PRT-OPEN` `( -- ior )` (G)

Get the printer of the 11-pin port ready (the CE-126P, for example): ior 84h if no printer answers. The other printer words cannot see a missing printer, so call this first.

```forth
: MAIN  PRT-OPEN HEX . ;
```

Prints `84` on rt850, which has no printer.

<a id="prt-minus-emit"></a>
### `PRT-EMIT` `( char -- ior )` (G)

Print a character.

<a id="prt-minus-type"></a>
### `PRT-TYPE` `( c-addr u -- ior )` (G)

Print a string.

<a id="prt-minus-cr"></a>
### `PRT-CR` `( -- ior )` (G)

End the line.

```forth
: MAIN  PRT-OPEN IF ." No printer" EXIT THEN
  S" Total: " PRT-TYPE DROP  S" 42" PRT-TYPE DROP  PRT-CR DROP ;
```

## 9.2.10 BASIC's numbers

The PC-G850's BASIC computes with decimal numbers of 10 digits, from 1E-99 to 9.999999999E99, which it keeps in 8 bytes (BCD). These words compute with the same numbers and the same routines of the ROM, so the results are BASIC's to the last digit, and they read and write BASIC's variables and arrays ([BASIC's string functions](#9211-basics-strings) are in 5.1.11). They are not Forth's floating-point numbers ([5.12](../05-words.md#512-floating-point)), which are binary and Forth850's: use these to exchange values with BASIC, or to get BASIC's results and its scientific functions.

**The names are BASIC's, with a `B` in front**: `BSQR` is BASIC's `SQR`, `BSIN` its `SIN`, `B+` its `+`. The `B` keeps them apart from Forth's words of the same name (`ABS`, `MOD`, `+`) and says which stack they work on. The statements `DEGREE`, `RADIAN` and `GRAD`, which clash with nothing, keep their names.

**The B-stack.** BASIC's numbers live on a stack of their own, the B-stack, as floating-point numbers do on the float stack of other Forths; the stack comments show it as `B:`. `B# 2 BSQR` leaves √2 on the B-stack and nothing on the data stack, and the data stack is not touched (`S>B` and the comparisons move values between the two). The B-stack holds 16 numbers, 128 bytes; `--bstack N` changes that ([2](../02-command-line.md)). Only a program that uses these words has one, placed below the other stacks ([9.1](g850.md#memory-map)), and nothing checks its depth at run time.

**As BASIC computes.** The operators go through the ROM's own routine for them, the one BASIC's evaluator uses, so a series of operations gives what the same expression gives in BASIC, with the 12 digits BASIC keeps between operations: `B# 1 B# 3 B/ B# 3 B* B# 1 B-` gives 0, as `1/3*3-1` does in BASIC. A number is rounded to 10 digits when it is stored in a variable, printed, or compared. `Sharp-PC-G850VS/forth/bfuzz.py` checks this on thousands of random expressions against BASIC's `EVAL` ([Testing](g850.md#testing)). The one difference it found is in BASIC: the flag that marks a number made by `DMS` can spread to the result of a sum in BASIC, or not, depending on the order of the ROM's internal calls; pkforth gives the same digits, but its sum may not carry the flag. Another comes from BASIC's evaluator, which keeps the exponent of a zero written with one: in BASIC `COS 0E30` is an error (the cosine of a number with exponent 30), while `B# 0E30` is 0 and `B# 0E30 BCOS` is 1.

**Errors** of the ROM are thrown:

| BASIC's error | THROW |
|---|---|
| 20h overflow (`B# 9E99 BSQU`) | -43 |
| 21h division by zero | -42 |
| 22h illegal argument (`B# -1 BSQR`) | -46 |
| 33h out of range (`B>S` of 40000) | -11 |
| 90h type mismatch (`B@ A` when A holds a string) | -1144 |
| 30h `DIM` of an array that exists | -1048 |
| 31h an array that was not created with `DIM` | -1049 |
| 32h an index above the size given to `DIM` | -1050 |
| 33h also: an index or a `DIM` size outside 0–255 | -11 |
| 60h not enough memory for a variable or an array | -1096 |
| any other, e | -(1000 + e) |

**Speed.** Each word copies its numbers between the B-stack and the ROM's work registers, then calls the ROM, and the ROM's decimal arithmetic takes most of the time. T-states on rt850 (at 8 MHz, 8,000 is 1 ms), measured with several numbers of up to 10 digits, each as the difference between a program with the word and the same program without it; the time depends on the digits:

| Word | T-states | Note |
|---|---|---|
| `B#`, `B@ A` | 290–310 | a copy of 8 bytes |
| `B@ AB` | 1,200 | found in BASIC's table by its name |
| `BDROP` | 100 | |
| `B+` `B-` | 4,700–9,000 | |
| `B*` | 10,000–24,000 | |
| `B/` | 26,000–37,000 | |
| `BSQR` | 31,000–53,000 | |
| `BSIN` | 236,000–283,000 | |
| `B<` and the other comparisons | 620 | pkforth's own code, not the ROM's |
| `S>B` | 600–2,300 | pkforth's own code, not the ROM's |
| `B>S` | 1,700–3,200 | |
| `B>STR` | 13,500 | for 1.234567891 |

Forth's floating-point numbers are faster (`F+` takes about 540 T-states, `F*` about 2,400), but they are binary, with 7 digits.

**BASIC's variables.** `B@` and `B!` take a name as BASIC writes it, and so does `DIM`:

| Name | What it is | Where |
|---|---|---|
| `A` … `Z`, `A$` … `Z$` | BASIC's fixed variables; a string has room for 7 characters | at a fixed address, 78C8h − 8 × n, n = 0 for `A` (78C8h) to 25 for `Z` (7800h); `A` and `A$` share the same 8 bytes |
| `AB`, `X1`, `AB$` | two-character names (a letter, then a letter or a digit); a string has room for 16 characters | BASIC's variable table, below 7700h |
| `C()`, `M(,)`, `S$()` | an element of an array made by `DIM`, with 1 or 2 indexes on the data stack | the same table |

A fixed variable is a copy from a fixed address. The others are found in BASIC's table by their name each time, as BASIC finds them: the table moves when an entry is added or deleted. `B!` creates a two-character variable that does not exist, as BASIC does on its first assignment; `B@` reads one that does not exist as 0 or the empty string, without creating it. BASIC's table and pkforth's program are in different memory, so they do not overlap, but the table shares the free memory with BASIC's program: a variable or an array that does not fit throws -1096.

**Not supported:** BASIC's two-character names that are also keywords (`IF`, `TO`…), which BASIC itself cannot use.

| BASIC | pkforth |
|---|---|
| `A=1.5` | `B# 1.5 B! A` |
| `B=A*2+1` | `B@ A B# 2 B* B# 1 B+ B! B` |
| `C$="HI"` | `S" HI" B! C$` |
| `PRINT SQR A` | `B@ A BSQR B.` |
| `IF A<B THEN …` | `B@ A B@ B B< IF … THEN` |
| `N=VAL X$` | `B@ X$ STR>B B! N` |
| `X$=STR$ X` (7 characters at most) | `B@ X B>STR B! X$` |
| `I=INT X` | `B@ X BINT B! I` |
| a Forth integer n into A | `n S>B B! A` |
| `AB=AB+1` | `B@ AB B# 1 B+ B! AB` |
| `DIM C(9),M(2,3),S$(4)*20` | `9 DIM C()  2 3 DIM M(,)  4 DIM S$()*20` |
| `C(I)=M(1,2)` (I a Forth integer) | `1 2 B@ M(,) I B! C()` |
| `S$(2)=AB$` | `B@ AB$ 2 B! S$()` |
| `ERASE C` | `BERASE C()` |
| `CLEAR` | `BCLEAR` |

<a id="b-num"></a>
### `B#` `( "number" -- ) ( B: -- r )` (G)

Push the number that follows, read as BASIC reads a number: digits with an optional point, an optional `E` exponent, and here an optional sign (`B# -1.5E-3`). It is converted when the program is compiled, so it costs nothing at run time but the copy. As in BASIC, the digits after the tenth are dropped, not rounded (`B# 1.2345678905` is 1.234567890), and a number smaller than 1E-99 is 0. A number larger than 9.999999999E99 is a compile error. Only inside a definition.

```forth
: MAIN  B# 1.5 B# 2.25 B* B. ;
```

Prints `3.375`.

<a id="b-fetch"></a>
### `B@` `( "name" -- ) ( B: -- r )  or  ( "name$" -- c-addr u )` (G)

Read the BASIC variable named after the word ([BASIC's variables](#9210-basics-numbers)). `B@ A` and `B@ AB` push the number in A or AB on the B-stack; `B@ A$` and `B@ AB$` give the text as a string on the data stack: the address of its characters in the variable, and their number. An array element takes its indexes first, from the data stack, as integers: `3 B@ C()` reads C(3), `1 2 B@ M(,)` reads M(1,2), `3 B@ S$()` gives the string S$(3).

The name is resolved when the program is compiled: `A` to `Z` are a copy from a fixed address; the others are looked up in BASIC's table at run time. A two-character variable that does not exist is 0, or the empty string; a fixed one that was never set (all zero, after `CLEAR`) too. A fixed variable that holds the other type throws -1144 (BASIC's error 90h, type mismatch). An array that does not exist throws -1049, an index above its `DIM` -1050, an index outside 0–255 -11. Only inside a definition.

```forth
: MAIN  B# 12.5 B! A  B@ A B# 2 B* B. ;
```

Prints `25`.

<a id="b-store"></a>
### `B!` `( "name" -- ) ( B: r -- )  or  ( c-addr u "name$" -- )` (G)

Write the BASIC variable named after the word, with the same names as `B@`. A number is rounded to 10 digits, as BASIC stores it. A string is cut to the room the variable has: 7 characters for `A$` to `Z$`, 16 for `AB$`, and for an array element the length given to `DIM` (16 by default). An array element takes its indexes after the value: `B# 7 3 B! C()` sets C(3) = 7, `S" HI" 1 B! S$()` sets S$(1). A two-character variable that does not exist is created. A BASIC program that runs after the Forth program reads these values, and a value that BASIC set before is there for `B@`: this is how the two exchange values.

```forth
: MAIN  S" HELLO" B! C$  B@ C$ TYPE  B# 2 B! XY  B@ XY B@ XY B* B. ;
```

Prints `HELLO4`.

<a id="dim"></a>
### `DIM` `( n "name()" -- )  or  ( n m "name(,)" -- )` (G)

Create the BASIC array named after the word, with indexes 0 to n (and 0 to m), as BASIC's `DIM` does: `9 DIM C()` is `DIM C(9)`, `2 3 DIM M(,)` is `DIM M(2,3)`. A string array can take the length of its strings after `*` (1 to 255, 16 by default): `4 DIM S$()*20` is `DIM S$(4)*20`. The new array is all 0, or empty strings. It runs BASIC's own `DIM`, so the array is BASIC's: a BASIC program that runs after can use it. An array that exists already throws -1048 (BASIC's error 30h); a size outside 0–255 throws -11; an array that does not fit in the free memory throws -1096.

```forth
: MAIN  2 3 DIM M(,)  B# 5 1 2 B! M(,)  1 2 B@ M(,) B. ;
```

Prints `5`.

<a id="berase"></a>
### `BERASE` `( "name()" -- )` (G)

Delete the BASIC array named after the word and free its memory, as BASIC's `ERASE` (`BERASE C()` is `ERASE C`). Nothing happens if it does not exist. Forth's `ERASE` keeps its meaning.

```forth
: MAIN  3 DIM C()  BERASE C()  5 DIM C()  ." OK" ;
```

Prints `OK`.

<a id="bclear"></a>
### `BCLEAR` `( -- )` (G)

BASIC's `CLEAR`: the variables `A` to `Z` and `A$` to `Z$` become 0, and the two-character variables and the arrays are deleted.

```forth
: MAIN  B# 3 B! A  9 DIM C()  BCLEAR  B@ A B.  9 DIM C()  ." OK" ;
```

Prints `0 OK`.

<a id="bdup"></a>
### `BDUP` `( B: r -- r r )` (G)

Duplicate the top number.

<a id="bdrop"></a>
### `BDROP` `( B: r -- )` (G)

Drop the top number.

<a id="bswap"></a>
### `BSWAP` `( B: r1 r2 -- r2 r1 )` (G)

Exchange the top two numbers.

```forth
: MAIN  B# 2 B# 3 BSWAP B- B.  B# 3 BDUP B* B.  B# 1 B# 2 BDROP B. ;
```

Prints `1 9 1`.

<a id="bover"></a>
### `BOVER` `( B: r1 r2 -- r1 r2 r1 )` (G)

Copy the second number on top.

```forth
: MAIN  B# 2 B# 5 BOVER B- B* B. ;
```

Prints `6`.

<a id="b-plus"></a>
### `B+` `( B: r1 r2 -- r3 )` (G)

r1 + r2.

<a id="b-minus"></a>
### `B-` `( B: r1 r2 -- r3 )` (G)

r1 − r2.

<a id="b-star"></a>
### `B*` `( B: r1 r2 -- r3 )` (G)

r1 × r2.

```forth
: MAIN  B# 1.5 B# 2.25 B+ B.  B# 1 B# 0.75 B- B.  B# 1.5 B# 4 B* B. ;
```

Prints `3.75 0.25 6`.

<a id="b-slash"></a>
### `B/` `( B: r1 r2 -- r3 )` (G)

r1 / r2. Division by zero throws -42.

```forth
: MAIN  B# 1 B# 3 B/ B# 3 B* B# 1 B- B. ;
```

Prints `0`.

<a id="b-caret"></a>
### `B^` `( B: r1 r2 -- r3 )` (G)

r1 to the power r2 (BASIC's `^`).

```forth
: MAIN  B# 2 B# 10 B^ B.  B# 2 B# 0.5 B^ B. ;
```

Prints `1024 1.414213562`.

<a id="bmod"></a>
### `BMOD` `( B: r1 r2 -- r3 )` (G)

The remainder of r1 / r2, with the sign of r1 (BASIC's `MOD`).

```forth
: MAIN  B# -17 B# 5 BMOD B. ;
```

Prints `-2`.

<a id="bnegate"></a>
### `BNEGATE` `( B: r -- −r )` (G)

Change the sign.

<a id="babs"></a>
### `BABS` `( B: r -- |r| )` (G)

The absolute value (BASIC's `ABS`).

<a id="bint"></a>
### `BINT` `( B: r1 -- r2 )` (G)

The largest integer not above r1 (BASIC's `INT`).

```forth
: MAIN  B# -2.5 BINT B.  B# 2.7 BINT B. ;
```

Prints `-3 2`.

<a id="bsgn"></a>
### `BSGN` `( B: r -- -1|0|1 )` (G)

The sign: −1, 0 or 1 (BASIC's `SGN`).

```forth
: MAIN  B# 2.5 BNEGATE B.  B# -4 BABS B.  B# -0.1 BSGN B.  B# 0 BSGN B. ;
```

Prints `-2.5 4 -1 0`.

<a id="bpi"></a>
### `BPI` `( B: -- π )` (G)

π, with BASIC's 12 digits (BASIC's `PI`).

```forth
: MAIN  BPI B. ;
```

Prints `3.141592654`.

<a id="bsqr"></a>
### `BSQR` `( B: r1 -- r2 )` (G)

√r (`SQR`). An argument outside the function's domain (`B# -1 BSQR`) throws -46; a result too large, -43.

```forth
: MAIN  B# 2 BSQR B.  B# 27 BCUR B. ;
```

Prints `1.414213562 3`.

<a id="bcur"></a>
### `BCUR` `( B: r1 -- r2 )` (G)

∛r (`CUR`).

<a id="bsqu"></a>
### `BSQU` `( B: r1 -- r2 )` (G)

r² (`SQU`).

<a id="bcub"></a>
### `BCUB` `( B: r1 -- r2 )` (G)

r³ (`CUB`).

<a id="brcp"></a>
### `BRCP` `( B: r1 -- r2 )` (G)

1 / r (`RCP`).

```forth
: MAIN  B# 3 BSQU B.  B# 2 BCUB B.  B# 8 BRCP B. ;
```

Prints `9 8 0.125`.

<a id="bexp"></a>
### `BEXP` `( B: r1 -- r2 )` (G)

eʳ (`EXP`).

<a id="bten"></a>
### `BTEN` `( B: r1 -- r2 )` (G)

10ʳ (`TEN`).

<a id="bln"></a>
### `BLN` `( B: r1 -- r2 )` (G)

The natural logarithm (`LN`).

```forth
: MAIN  B# 2 BTEN B.  B# 1 BEXP BLN B. ;
```

Prints `100 1`.

<a id="blog"></a>
### `BLOG` `( B: r1 -- r2 )` (G)

The base-10 logarithm (`LOG`).

```forth
: MAIN  B# 1 BEXP B.  B# 1000 BLOG B. ;
```

Prints `2.718281828 3`.

<a id="bfact"></a>
### `BFACT` `( B: r1 -- r2 )` (G)

r! (`FACT`).

```forth
: MAIN  B# 10 BFACT B. ;
```

Prints `3628800`.

<a id="bsin"></a>
### `BSIN` `( B: r1 -- r2 )` (G)

The sine, in the angle unit (`SIN`).

<a id="bcos"></a>
### `BCOS` `( B: r1 -- r2 )` (G)

The cosine (`COS`).

<a id="btan"></a>
### `BTAN` `( B: r1 -- r2 )` (G)

The tangent (`TAN`).

<a id="basn"></a>
### `BASN` `( B: r1 -- r2 )` (G)

The arc sine, in the angle unit (`ASN`).

<a id="bacs"></a>
### `BACS` `( B: r1 -- r2 )` (G)

The arc cosine (`ACS`).

```forth
: MAIN  DEGREE B# 60 BCOS B.  B# 45 BTAN B.  B# 0.5 BASN B.  B# 0.5 BACS B. ;
```

Prints `0.5 1 30 60`.

<a id="batn"></a>
### `BATN` `( B: r1 -- r2 )` (G)

The arc tangent (`ATN`).

```forth
: MAIN  DEGREE B# 30 BSIN B.  B# 1 BATN B. ;
```

Prints `0.5 45`.

<a id="bhsn"></a>
### `BHSN` `( B: r1 -- r2 )` (G)

The hyperbolic sine (`HSN`).

<a id="bhcs"></a>
### `BHCS` `( B: r1 -- r2 )` (G)

The hyperbolic cosine (`HCS`).

<a id="bhtn"></a>
### `BHTN` `( B: r1 -- r2 )` (G)

The hyperbolic tangent (`HTN`).

<a id="bahs"></a>
### `BAHS` `( B: r1 -- r2 )` (G)

The inverse hyperbolic sine (`AHS`).

<a id="bahc"></a>
### `BAHC` `( B: r1 -- r2 )` (G)

The inverse hyperbolic cosine (`AHC`).

```forth
: MAIN  B# 0 BHCS B.  B# 0 BHTN B.  B# 0 BAHS B.  B# 1 BAHC B.  B# 0 BAHT B. ;
```

Prints `1 0 0 0 0`.

<a id="baht"></a>
### `BAHT` `( B: r1 -- r2 )` (G)

The inverse hyperbolic tangent (`AHT`).

```forth
: MAIN  B# 1 BHSN B. ;
```

Prints `1.175201194`.

<a id="bdeg"></a>
### `BDEG` `( B: r1 -- r2 )` (G)

Degrees, minutes and seconds written dd.mmss, as decimal degrees (`DEG`).

```forth
: MAIN  B# 30.5230 BDEG B. ;
```

Prints `30.875`.

<a id="bdms"></a>
### `BDMS` `( B: r1 -- r2 )` (G)

Decimal degrees as degrees, minutes and seconds (`DMS`). As in BASIC, the number keeps its value and is only marked: `B.`, `B>STR` and `STR$` then show it as degrees, minutes and seconds, 30.875 as `30°52'30"` (with the machine's characters DFh for ° and F8h for the seconds). A sum drops the mark ([BASIC's numbers](#9210-basics-numbers) says more).

```forth
: MAIN  B# 30.875 BDMS B>STR NIP .  B# 30.875 BDMS B# 0 B+ B. ;
```

Prints `9 30.875`: the text `30°52'30"` has 9 characters; after `B+` the number shows as decimal degrees again.

<a id="brnd"></a>
### `BRND` `( B: r1 -- r2 )` (G)

A random number (`RND`): between 0 and 1 for r < 1, an integer from 1 to r otherwise.

```forth
: MAIN  B# 6 BRND B>S . ;
```

<a id="degree"></a>
### `DEGREE` `( -- )` (G)

Angles in degrees from now on, for `BSIN` `BCOS` `BTAN` `BASN` `BACS` `BATN` (BASIC's `DEGREE` statement). The unit is the machine's own setting, shared with BASIC and the calculator, and it stays after the program ends.

<a id="radian"></a>
### `RADIAN` `( -- )` (G)

Angles in radians (BASIC's `RADIAN`).

```forth
: MAIN  RADIAN BPI B# 2 B/ BSIN B.  DEGREE B# 90 BSIN B. ;
```

Prints `1 1`.

<a id="grad"></a>
### `GRAD` `( -- )` (G)

Angles in grads (BASIC's `GRAD`).

```forth
: MAIN  GRAD B# 1 BATN B.  DEGREE ;
```

Prints `50`.

<a id="b-eq"></a>
### `B=` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 = r2. As in BASIC, both numbers are first rounded to 10 digits, so `BPI B# 3.141592654 B=` is true.

<a id="b-lt-gt"></a>
### `B<>` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 ≠ r2.

<a id="b-lt"></a>
### `B<` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 < r2.

```forth
: MAIN  B# 1 B# 3 B/ B# .3333333333 B= .  B# 1 B# 2 B< . ;
```

Prints `-1 -1`.

<a id="b-gt"></a>
### `B>` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 > r2.

<a id="b-lt-eq"></a>
### `B<=` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 ≤ r2.

<a id="b-gt-eq"></a>
### `B>=` `( -- flag ) ( B: r1 r2 -- )` (G)

True if r1 ≥ r2.

<a id="b0-eq"></a>
### `B0=` `( -- flag ) ( B: r -- )` (G)

True if r is 0.

<a id="b0-lt"></a>
### `B0<` `( -- flag ) ( B: r -- )` (G)

True if r is negative.

```forth
: MAIN  B# 1 B# 2 B<> .  B# 1 B# 2 B> .  B# 2 B# 2 B<= .  B# 1 B# 2 B>= .  B# 0 B0= .  B# -3 B0< . ;
```

Prints `-1 0 -1 0 -1 -1`.

<a id="s-gt-b"></a>
### `S>B` `( n -- ) ( B: -- r )` (G)

The integer n as a BASIC number. It is converted by pkforth's own code, about 11 times faster than the ROM's routine.

```forth
: MAIN  -1234 S>B B# 2 B* B>S . ;
```

Prints `-2468`.

<a id="b-gt-s"></a>
### `B>S` `( -- n ) ( B: r -- )` (G)

r as an integer, truncated toward zero (−2.7 gives −2; `BINT` rounds down). Outside −32768 to 32767 it throws -11.

```forth
: MAIN  B# -2.7 B>S .  B# 2.7 B>S . ;
```

Prints `-2 2`.

<a id="b-dot"></a>
### `B.` `( B: r -- )` (G)

Print r as BASIC prints it (rounded to 10 digits, the exponent form for very large or very small numbers), then a space, as `.` does.

```forth
: MAIN  B# 1E20 B.  B# -1.5E-20 B.  B# 0.0125 B. ;
```

Prints `1.E 20 -1.5E-20 0.0125`: the exponent form is BASIC's, with a space for a positive exponent.

<a id="b-gt-str"></a>
### `B>STR` `( -- c-addr u ) ( B: r -- )` (G)

The text that `B.` prints, without the space (BASIC's `STR$`). It is in BASIC's string buffer, at 7E00h, until the next `B>STR`, `B.`, `STR>B`, `HEX$`, `DMS$` or `INKEY$`: copy it to keep it, or use `STR$`.

```forth
: MAIN  B# 2 B# 3 B/ B>STR TYPE ;
```

Prints `0.666666666`: as on BASIC's screen, at most 10 digits are shown, and the 0 before the point is one of them.

<a id="str-gt-b"></a>
### `STR>B` `( c-addr u -- ) ( B: -- r )` (G)

The number at the start of the string c-addr u, as BASIC's `VAL`: `"12.5"` is 12.5, `"&H1F"` is 31, and text that is not a number is 0. A string longer than 255 characters throws -24.

```forth
: MAIN  S" &H1F" STR>B S" 12.5" STR>B B+ B. ;
```

Prints `43.5`.

## 9.2.11 BASIC's strings

BASIC's string functions, with BASIC's names, on Forth's strings: a string is an address and a length on the data stack, `( c-addr u )`, as `S"` gives one. They take the same arguments as in BASIC, in the same order, and give the same results: `Sharp-PC-G850VS/forth/bfuzz.py` checks them against BASIC's `EVAL` on random expressions ([Testing](g850.md#testing)). With `B@` and `B!` ([9.2.10](#9210-basics-numbers)) they read and write BASIC's string variables.

- **No copy.** `LEFT$`, `RIGHT$` and `MID$` give a part of the string itself: they only change the address and the length.
- **New strings.** `CHR$` gives a character of a table of the 256 characters, which does not change. `S+`, `STR$`, `HEX$`, `DMS$` and `INKEY$` write their result into a ring of 1024 bytes: it stays valid while the results made after it total less than 512 characters. To keep a string longer, store it in a variable with `B!`, or copy it with `MOVE`. When its first string is the last result of `S+`, `S+` adds the second one to it in place, as BASIC joins strings in its buffer, so a chain `S+ S+ S+` takes the room of its result only.
- **Errors**, as BASIC's: a count or a position outside 0–255 throws -11 (BASIC's error 33h), a `MID$` position of 0 too, and a result longer than 255 characters throws -1085 (55h).
- **Differences**, both from BASIC's bugs. BASIC's `DMS$` does not keep its text in BASIC's string buffer, so the next string of the same expression overwrites it: `DMS$ 12.5+"AB"` is `AB°30'` in BASIC, and `12°30'AB` with pkforth. In BASIC, a `STR$` that chose the exponent form makes the next `STR$` of the same statement use it too : `STR$ 1E-20+STR$ 25` is `1.E-202.5E 01` in BASIC. pkforth's `STR$` does not depend on the one before: `B# 1E-20 STR$ B# 25 STR$ S+` is `1.E-2025`.

| BASIC | pkforth |
|---|---|
| `L=LEN A$` | `B@ A$ LEN S>B B! L` |
| `B$=LEFT$(A$,3)` | `B@ A$ 3 LEFT$ B! B$` |
| `B$=MID$(A$,2,3)` | `B@ A$ 2 3 MID$ B! B$` |
| `C$=A$+"!"+B$` | `B@ A$ S" !" S+ B@ B$ S+ B! C$` |
| `PRINT CHR$ 65` | `65 CHR$ TYPE` |
| `IF A$="YES" THEN …` | `B@ A$ S" YES" COMPARE 0= IF … THEN` |
| `X$=STR$ X` | `B@ X STR$ B! X$` |

<a id="len"></a>
### `LEN` `( c-addr u -- u )` (G)

The length of the string.

```forth
: MAIN  S" HELLO" LEN . ;
```

Prints `5`.

<a id="left-dollar"></a>
### `LEFT$` `( c-addr u n -- c-addr u' )` (G)

The first n characters of the string, or all of it if it is shorter. n is 0 to 255, else -11 is thrown.

```forth
: MAIN  S" HELLO" 3 LEFT$ TYPE ;
```

Prints `HEL`.

<a id="right-dollar"></a>
### `RIGHT$` `( c-addr u n -- c-addr' u' )` (G)

The last n characters of the string, or all of it if it is shorter. n is 0 to 255, else -11 is thrown.

```forth
: MAIN  S" HELLO" 2 RIGHT$ TYPE ;
```

Prints `LO`.

<a id="mid-dollar"></a>
### `MID$` `( c-addr u n m -- c-addr' u' )` (G)

m characters of the string from its n-th (the first is 1), or fewer at its end; the empty string if n is past the end. n is 1 to 255 and m 0 to 255, else -11 is thrown.

```forth
: MAIN  S" HELLO" 2 3 MID$ TYPE ;
```

Prints `ELL`.

<a id="asc"></a>
### `ASC` `( c-addr u -- char )` (G)

The code of the first character of the string, 0 for the empty string.

```forth
: MAIN  S" ABC" ASC . ;
```

Prints `65`.

<a id="chr-dollar"></a>
### `CHR$` `( char -- c-addr u )` (G)

The string of the character char: u is 1, but 0 for `0 CHR$`, which is the empty string in BASIC. char is 0 to 255, else -11 is thrown. The string is in a table and does not change.

```forth
: MAIN  72 CHR$ 73 CHR$ S+ TYPE ;
```

Prints `HI`.

<a id="s-plus"></a>
### `S+` `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 )` (G)

The two strings joined, BASIC's `+` on strings. The result is in a ring of 1024 bytes, valid while the `S+` results made after it total less than 512 characters (see above). A result longer than 255 characters throws -1085.

```forth
: MAIN  S" PC-" S" G850" S+ S" VS" S+ TYPE ;
```

Prints `PC-G850VS`.

<a id="str-dollar"></a>
### `STR$` `( -- c-addr u ) ( B: r -- )` (G)

BASIC's `STR$`: the text of [`B>STR`](#b-gt-str), copied into the ring of `S+`, so that it is not overwritten by the next `STR$`, `HEX$` or `DMS$` (see above).

```forth
: MAIN  B# 1.5 B# 2 B* STR$ S" !" S+ TYPE ;
```

Prints `3!`.

<a id="hex-dollar"></a>
### `HEX$` `( -- c-addr u ) ( B: r -- )` (G)

BASIC's `HEX$`: the integer part of r (truncated) in hexadecimal, without leading zeros. A negative number has 10 digits, the two's complement on 40 bits, as in BASIC (`-1` is `FFFFFFFFFF`). r must be between -9999999999 and 9999999999, else -11 is thrown (BASIC's error 33h). The text is in the ring of `S+`.

```forth
: MAIN  B# 255 HEX$ TYPE SPACE B# -1 HEX$ TYPE ;
```

Prints `FF FFFFFFFFFF`.

<a id="dms-dollar"></a>
### `DMS$` `( -- c-addr u ) ( B: r -- )` (G)

BASIC's `DMS$`: r in decimal degrees as degrees, minutes and seconds, with the machine's signs for them (character DFh for °, `'` for minutes, F8h for seconds): 12.5 is `12°30'`. r must be between -10000 and 10000 (excluded), else -11 is thrown. The text is in the ring of `S+`.

```forth
: MAIN  B# 12.5 DMS$ NIP . ;
```

Prints `6`.

<a id="inkey-dollar"></a>
### `INKEY$` `( -- c-addr u )` (G)

BASIC's `INKEY$`: the character of the key held down, or the empty string when there is none. It does not wait. It runs BASIC's own `INKEY$`, so the characters are BASIC's; [`INKEY`](#inkey) gives the key code instead. The text is in the ring of `S+`.

```forth
: MAIN  INKEY$ NIP . ;
```

Prints `0` when no key is down.

<a id="val"></a>
### `VAL` `( c-addr u -- ) ( B: -- r )` (G)

BASIC's `VAL`: the same as [`STR>B`](#str-gt-b).

```forth
: MAIN  S" 2.5" VAL B# 2 B* B. ;
```

Prints `5`.
