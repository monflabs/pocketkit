# 8.a-1 PC-G850VS words

The words that only the PC-G850V and PC-G850VS have: the cursor, keyboard, screen, sound, graphics, time and system, file, serial-port and printer words, and BASIC's numbers. The words of [chapter 5](05-words.md) work on every target; the machine itself (memory map, screen, BREAK, the ROM, errors) is described on its platform page, [8.a](08a-g850.md).

These words exist only on this machine. They are **(G)**: with `--target z80` a program that uses one does not compile, and the error points at the use (`LINE is only available with --target g850`). A machine word runs only in compiled code: outside definitions, at compile time, it is an error (`BEEP is a machine word: it runs only in compiled code, not at compile time`). A definition that is never called is not compiled, so the words of this page that are primitives (`X!`, `BEEP`, `B+`…) are not checked in it; those written in Forth in `lib/targets/g850/prelude.fs` (`LINE`, `PSET`, `OPEN-FILE`, `LEFT$`…) are reported at once, even there ([4.8](04-runtime-model.md#machine-words)).

Those that also exist in Forth850 (the cursor and keyboard words, `BEEP`, `DRAW`, `VIEW`, `REVERSE`, `EDIT`, `ACCEPT`) behave as in Forth850: `Sharp-PC-G850VS/forth/machinecheck.py` runs the same programs, with the same keys, in both and compares the screens. The others are new. **They keep the names of the machine's BASIC**, so that whoever knows the PC-G850's BASIC, or its manual, finds them at once: `PSET`, `PRESET`, `POINT`, `LINE`, `CIRCLE`, `PAINT`, `GCURSOR` and `GPRINT` are BASIC's commands, and they draw the same thing, since they call the same routines in ROM. The arguments are BASIC's, in Forth's order: `PSET (10,20)` becomes `10 20 PSET`. Where Forth needs one word per form, the name says which form of BASIC's command it is: `BOX` and `BOXF` are `LINE` with its `B` and `BF` options, and `GMODE` and `GPATTERN` set what BASIC passes as the mode and pattern arguments (they are the ROM's names for these two settings). `SOUND` is BASIC's `BEEP n,tone,length`, renamed because `BEEP` already exists in Forth850 with no arguments. The file words keep the Forth 2012 names (`OPEN-FILE`, `READ-LINE`…), which Forth programmers already know. The table in [8.a-1.6](#8a-16-graphics) gives the BASIC form of each graphics word. Names in parentheses, such as `(PSET)` or `(FINIT)`, are internal parts of these words.

The examples compile with `--target g850`; those that say what they print are run on rt850, which compares the screen ([Testing](08a-g850.md#8a11-testing)).

## 8.a-1.1 Summary

**[8.a-1.2 Cursor](#8a-12-cursor)**

| Word | Stack | Description |
|---|---|---|
| [`AT-XY`](#at-minus-xy) (G) | `( x y -- )` | Move the cursor to column x, row y. |
| [`X!`](#x-store) (G) | `( x -- )` | Set the cursor column. |
| [`X@`](#x-fetch) (G) | `( -- x )` | The cursor column. |
| [`Y!`](#y-store) (G) | `( y -- )` | Set the cursor row. |
| [`Y@`](#y-fetch) (G) | `( -- y )` | The cursor row. |

**[8.a-1.3 Keyboard](#8a-13-keyboard)**

| Word | Stack | Description |
|---|---|---|
| [`ACCEPT`](#accept) (G) | `( c-addr +n1 -- +n2 )` | Let the user type a line of at most +n1 characters into c-addr, with Forth850's line editor (see `EDIT`), and give its length. |
| [`EDIT`](#edit) (G) | `( c-addr +n1 n2 n3 n4 -- c-addr +n5 )` | Forth850's line editor. |
| [`GETKEY`](#getkey) (G) | `( -- char )` | Wait for a key and give its character, through the ROM's GETCHR, without showing the cursor. |
| [`INKEY`](#inkey) (G) | `( -- x )` | The code of the key that is down now, without waiting. |
| [`KEY`](#key) (G) | `( -- char )` | Show the cursor at the cursor position, wait for a key and give its character, or a special key code as `GETKEY`. |
| [`KEY-CLEAR`](#key-minus-clear) (G) | `( -- )` | Wait until no key is down. |
| [`KEY?`](#key-q) (G) | `( -- flag )` | True if a key is down now. |

**[8.a-1.4 Screen](#8a-14-screen)**

| Word | Stack | Description |
|---|---|---|
| [`DRAW`](#draw) (G) | `( c-addr u -- )` | Draw u columns of 8 dots at the cursor position. |
| [`REVERSE`](#reverse) (G) | `( +n -- )` | Invert the +n characters at the cursor position (as `KEY` does to show the cursor). |
| [`VIEW`](#view) (G) | `( c-addr u -- )` | Copy u columns of the screen at the cursor position into c-addr, one byte per column, as `DRAW` takes them. |

**[8.a-1.5 Sound](#8a-15-sound)**

| Word | Stack | Description |
|---|---|---|
| [`BEEP`](#beep) (G) | `( -- )` | A short beep, as Forth850's. |
| [`SOUND`](#sound) (G) | `( n tone length -- )` | n beeps, as BASIC's `BEEP n,tone,length`. |

**[8.a-1.6 Graphics](#8a-16-graphics)**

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

**[8.a-1.7 Time and system](#8a-17-time-and-system)**

| Word | Stack | Description |
|---|---|---|
| [`BATTERY?`](#battery-q) (G) | `( -- flag )` | True if the battery is low. |
| [`PIN!`](#pin-store) (G) | `( u -- )` | Set the 3 output lines of the 11-pin port to bits 0–2 of u. |
| [`PIN@`](#pin-fetch) (G) | `( -- u )` | The 3 input lines of the 11-pin port, in bits 0–2. |
| [`POWER-OFF`](#power-minus-off) (G) | `( -- )` | Switch the machine off, as the OFF key. |
| [`WAITSEC`](#waitsec) (G) | `( u -- flag )` | Wait u seconds (0–255), or until a key is pressed. |

**[8.a-1.8 Files](#8a-18-files)**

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

**[8.a-1.9 Serial port and printer](#8a-19-serial-port-and-printer)**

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

**[8.a-1.10 BASIC's numbers](#8a-110-basics-numbers)**

The `F` words, `DEGREE`, `RADIAN` and `GRAD`, and `B@` `B!` of a number need `--float bcd`, which also makes BASIC's numbers the floats of [5.12](05-words.md#512-floating-point).

| Word | Stack | Description |
|---|---|---|
| [`B!`](#b-store) (G) | `( "name" -- ) ( F: r -- )  or  ( c-addr u "name$" -- )`, with indexes for an array element | Write the BASIC variable or array element that follows. |
| [`B@`](#b-fetch) (G) | `( "name" -- ) ( F: -- r )  or  ( "name$" -- c-addr u )`, with indexes for an array element | Read the BASIC variable or array element that follows. |
| [`BCLEAR`](#bclear) (G) | `( -- )` | Clear BASIC's variables and delete its arrays (BASIC's `CLEAR`). |
| [`BERASE`](#berase) (G) | `( "name()" -- )` | Delete a BASIC array (BASIC's `ERASE`). |
| [`DEGREE`](#degree) (G) | `( -- )` | Angles in degrees, for the trigonometric functions (BASIC's `DEGREE`). |
| [`DIM`](#dim) (G) | `( n "name()" -- )  or  ( n m "name(,)" -- )` | Create a BASIC array (BASIC's `DIM`). |
| [`F**`](#f-star-star) (G) | `( F: r1 r2 -- r3 )` | r1 to the power r2 (BASIC's `^`). |
| [`FACOS`](#facos) (G) | `( F: r1 -- r2 )` | The arc cosine (`ACS`). |
| [`FACOSH`](#facosh) (G) | `( F: r1 -- r2 )` | The inverse hyperbolic cosine (`AHC`). |
| [`FALOG`](#falog) (G) | `( F: r1 -- r2 )` | 10ʳ (`TEN`). |
| [`FASIN`](#fasin) (G) | `( F: r1 -- r2 )` | The arc sine, in the angle unit (`ASN`). |
| [`FASINH`](#fasinh) (G) | `( F: r1 -- r2 )` | The inverse hyperbolic sine (`AHS`). |
| [`FATAN`](#fatan) (G) | `( F: r1 -- r2 )` | The arc tangent (`ATN`). |
| [`FATANH`](#fatanh) (G) | `( F: r1 -- r2 )` | The inverse hyperbolic tangent (`AHT`). |
| [`FCOS`](#fcos) (G) | `( F: r1 -- r2 )` | The cosine (`COS`). |
| [`FCOSH`](#fcosh) (G) | `( F: r1 -- r2 )` | The hyperbolic cosine (`HCS`). |
| [`FCUB`](#fcub) (G) | `( F: r1 -- r2 )` | r³ (`CUB`). |
| [`FCUR`](#fcur) (G) | `( F: r1 -- r2 )` | ∛r (`CUR`). |
| [`FDEG`](#fdeg) (G) | `( F: r1 -- r2 )` | Degrees, minutes and seconds written dd.mmss, as decimal degrees (`DEG`). |
| [`FDMS`](#fdms) (G) | `( F: r1 -- r2 )` | Decimal degrees as degrees, minutes and seconds (`DMS`). |
| [`FEXP`](#fexp) (G) | `( F: r1 -- r2 )` | eʳ (`EXP`). |
| [`FFACT`](#ffact) (G) | `( F: r1 -- r2 )` | r! (`FACT`). |
| [`FLN`](#fln) (G) | `( F: r1 -- r2 )` | The natural logarithm (`LN`). |
| [`FLOG`](#flog) (G) | `( F: r1 -- r2 )` | The base-10 logarithm (`LOG`). |
| [`FMOD`](#fmod) (G) | `( F: r1 r2 -- r3 )` | The remainder of r1 / r2, with the sign of r1 (BASIC's `MOD`). |
| [`FPI`](#fpi) (G) | `( F: -- π )` | π, with BASIC's 12 digits (BASIC's `PI`). |
| [`FRCP`](#frcp) (G) | `( F: r1 -- r2 )` | 1 / r (`RCP`). |
| [`FRND`](#frnd) (G) | `( F: r1 -- r2 )` | A random number (`RND`): between 0 and 1 for r < 1, an integer from 1 to r otherwise. |
| [`FSGN`](#fsgn) (G) | `( F: r1 -- r2 )` | The sign: −1, 0 or 1 (BASIC's `SGN`). |
| [`FSIN`](#fsin) (G) | `( F: r1 -- r2 )` | The sine, in the angle unit (`SIN`). |
| [`FSINH`](#fsinh) (G) | `( F: r1 -- r2 )` | The hyperbolic sine (`HSN`). |
| [`FSQRT`](#fsqrt) (G) | `( F: r1 -- r2 )` | √r (`SQR`). |
| [`FSQU`](#fsqu) (G) | `( F: r1 -- r2 )` | r² (`SQU`). |
| [`FTAN`](#ftan) (G) | `( F: r1 -- r2 )` | The tangent (`TAN`). |
| [`FTANH`](#ftanh) (G) | `( F: r1 -- r2 )` | The hyperbolic tangent (`HTN`). |
| [`GRAD`](#grad) (G) | `( -- )` | Angles in grads (BASIC's `GRAD`). |
| [`RADIAN`](#radian) (G) | `( -- )` | Angles in radians (BASIC's `RADIAN`). |

**[8.a-1.11 BASIC's strings](#8a-111-basics-strings)**

| Word | Stack | Description |
|---|---|---|
| [`ASC`](#asc) (G) | `( c-addr u -- char )` | Its first character, 0 for the empty string. |
| [`CHR$`](#chr-dollar) (G) | `( char -- c-addr u )` | A string of one character. |
| [`DMS$`](#dms-dollar) (G) | `( -- c-addr u ) ( F: r -- )` | Decimal degrees as degrees, minutes and seconds. |
| [`HEX$`](#hex-dollar) (G) | `( -- c-addr u ) ( F: r -- )` | The integer part of r in hexadecimal. |
| [`INKEY$`](#inkey-dollar) (G) | `( -- c-addr u )` | The character of the key held down, or the empty string. |
| [`LEFT$`](#left-dollar) (G) | `( c-addr u n -- c-addr u' )` | Its first n characters. |
| [`LEN`](#len) (G) | `( c-addr u -- u )` | The length of a string. |
| [`MID$`](#mid-dollar) (G) | `( c-addr u n m -- c-addr' u' )` | m characters from the n-th. |
| [`RIGHT$`](#right-dollar) (G) | `( c-addr u n -- c-addr' u' )` | Its last n characters. |
| [`S+`](#s-plus) (G) | `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 )` | The two strings joined (BASIC's `+`). |
| [`STR$`](#str-dollar) (G) | `( -- c-addr u ) ( F: r -- )` | r as text, as BASIC prints it. |
| [`VAL`](#val) (G) | `( c-addr u -- ) ( F: -- r )` | The number at the start of the string (BASIC's `VAL`). |

## 8.a-1.2 Cursor

The PC-G850VS screen has 24 columns (x 0–23) and 6 rows (y 0–5). They are the cursor of `EMIT` ([Screen output](08a-g850.md#8a4-screen-output)).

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

## 8.a-1.3 Keyboard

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

## 8.a-1.4 Screen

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

## 8.a-1.5 Sound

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

## 8.a-1.6 Graphics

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

## 8.a-1.7 Time and system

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

Prints `0` on rt850, where nothing is connected to the port. Which pins these lines are is in the developer guide ([chapter 4](../g850/04-keyboard-system.md)); the effect on the pins was not tested.

## 8.a-1.8 Files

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

## 8.a-1.9 Serial port and printer

The serial words use the USART of the PC-G850V and VS (the 11-pin port in its UART mode), with BASIC's settings: the speed set by `SIO-BAUD`, the format at 78EEh, the end-of-file character at 78EFh, and the timeout at 779Eh, in seconds (720 at the start). Their ior is 0 on success, 81h on a timeout, 72h when the port does not answer, 99h when the battery is too low, -28 on BREAK. The older bit-banged serial mode of the 11-pin port is not supported.

**Not tested:** rt850 emulates neither the serial port nor a printer, so the serial words and `PRT-EMIT`, `PRT-TYPE` and `PRT-CR` are described from their code (`rt/z80/targets/g850/sio.asm`, `printer.asm`) and the developer guide ([chapter 6](../g850/06-memory-files-io.md)); their examples are only compiled. `PRT-OPEN` without a printer, and `SIO-BAUD`, were tested on rt850.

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

## 8.a-1.10 BASIC's numbers

The PC-G850's BASIC computes with decimal numbers of 10 digits, from 1E-99 to 9.999999999E99, which it keeps in 8 bytes (BCD). With **`--float bcd`** ([2](02-command-line.md)), these are pkforth's floats: the float words of [5.12](05-words.md#512-floating-point) (`F+` `F*` `F<` `F.` `FDUP` `FCONSTANT` `>FLOAT`…) compute with BASIC's numbers, by the same routines of the ROM, so the results are BASIC's to the last digit. The words of this section add BASIC's functions under Forth's names (`FSQRT` is BASIC's `SQR`, `FSIN` its `SIN`), and read and write BASIC's variables and arrays (BASIC's string functions are in [8.a-1.11](#8a-111-basics-strings)).

Without `--float bcd`, the floats are IEEE binary floats ([5.12](05-words.md#512-floating-point)), and the words of this section that compute with numbers are not available: the compiler says so ("FSIN is only available with --float bcd"). `B@` and `B!` of BASIC's strings, `DIM`, `BERASE` and `BCLEAR` work with every format. Put `\ pkforth --float bcd` in the source so that the kit's tools use the option too.

<!-- pkforth: --float bcd -->

- **The float stack.** BASIC's numbers live on a stack of their own, 8 bytes each, as floats do with `--float f32-stack`; the stack comments show it as `F:`. `2E FSQRT` leaves √2 on the float stack and nothing on the data stack (`S>F`, `F>S` and the comparisons move values between the two). It holds 16 numbers, 128 bytes; `--fstack N` changes that. Only a program that uses floats has one, placed below the other stacks ([8.a](08a-g850.md#8a3-memory-map)), and nothing checks its depth at run time.
- **Literals.** `1.5E`, `-2E-3`, `1.5E3`, and `1.5D3` as BASIC also writes it. A literal is converted when the program is compiled, so it costs only a copy at run time. As in BASIC, the digits after the tenth are dropped, not rounded (`1.2345678905E` is 1.234567890), and a number smaller than 1E-99 is 0. A number larger than 9.999999999E99 is a compile error. `FCONSTANT`, `FVARIABLE`, `FLITERAL` and `F,` take 8 bytes; `FLOATS` is `8 *`.
- **At compile time.** The float words compute only in compiled code: outside a definition, the evaluator handles literals, `FCONSTANT`, `FDUP` `FDROP` `FSWAP` `FOVER` `F@` and `F!`, and any other float word is a compile error.
- **Printing.** `F.` prints as it does with every format ([5.12](05-words.md#512-floating-point)), with 10 digits ([`PRECISION`](05-words.md#precision) is 10): `1024E F.` prints `1024.`. [`STR$`](#str-dollar) gives the text that BASIC's `PRINT` and `STR$` show (`1024`), and is about 5 times faster than `F.`.

**BASIC's functions** and their names in pkforth:

| BASIC | pkforth | BASIC | pkforth | BASIC | pkforth |
|---|---|---|---|---|---|
| `+` `-` `*` `/` | `F+` `F-` `F*` `F/` | `SQR` | [`FSQRT`](#fsqrt) | `SIN` `COS` `TAN` | [`FSIN`](#fsin) [`FCOS`](#fcos) [`FTAN`](#ftan) |
| `^` | [`F**`](#f-star-star) | `CUR` | [`FCUR`](#fcur) | `ASN` `ACS` `ATN` | [`FASIN`](#fasin) [`FACOS`](#facos) [`FATAN`](#fatan) |
| `MOD` | [`FMOD`](#fmod) | `SQU` `CUB` | [`FSQU`](#fsqu) [`FCUB`](#fcub) | `HSN` `HCS` `HTN` | [`FSINH`](#fsinh) [`FCOSH`](#fcosh) [`FTANH`](#ftanh) |
| `-` (sign) | `FNEGATE` | `RCP` | [`FRCP`](#frcp) | `AHS` `AHC` `AHT` | [`FASINH`](#fasinh) [`FACOSH`](#facosh) [`FATANH`](#fatanh) |
| `ABS` | `FABS` | `EXP` `TEN` | [`FEXP`](#fexp) [`FALOG`](#falog) | `DEG` `DMS` | [`FDEG`](#fdeg) [`FDMS`](#fdms) |
| `INT` | `FLOOR` | `LN` `LOG` | [`FLN`](#fln) [`FLOG`](#flog) | `DEGREE` `RADIAN` `GRAD` | [`DEGREE`](#degree) [`RADIAN`](#radian) [`GRAD`](#grad) |
| `SGN` | [`FSGN`](#fsgn) | `FACT` | [`FFACT`](#ffact) | `RND` | [`FRND`](#frnd) |
| `PI` | [`FPI`](#fpi) | `=` `<>` `<` `>` `<=` `>=` | `F=` `F<>` `F<` `F>` `F<=` `F>=` | `VAL` `STR$` `HEX$` `DMS$` | [`VAL`](#val) [`STR$`](#str-dollar) [`HEX$`](#hex-dollar) [`DMS$`](#dms-dollar) |

`FSQRT`, the trigonometric, hyperbolic and logarithmic functions, `F**` and `FALOG` have the names of the Forth standard; `FSGN`, `FPI`, `FMOD`, `FCUR`, `FSQU`, `FCUB`, `FRCP`, `FFACT`, `FDEG`, `FDMS` and `FRND` are pkforth's, for BASIC's functions that the standard does not have.

**As BASIC computes.** The operators go through the ROM's own routine for them, the one BASIC's evaluator uses, so a series of operations gives what the same expression gives in BASIC, with the 12 digits BASIC keeps between operations: `1E 3E F/ 3E F* 1E F-` gives 0, as `1/3*3-1` does in BASIC. A number is rounded to 10 digits when it is stored in a variable, printed, or compared. `Sharp-PC-G850VS/forth/bfuzz.py` checks this on thousands of random expressions against BASIC's `EVAL` ([Testing](08a-g850.md#8a11-testing)). The one difference it found is in BASIC: the flag that marks a number made by `DMS` can spread to the result of a sum in BASIC, or not, depending on the order of the ROM's internal calls; pkforth gives the same digits, but its sum may not carry the flag. Another comes from BASIC's evaluator, which keeps the exponent of a zero written with one: in BASIC `COS 0E30` is an error (the cosine of a number with exponent 30), while `0E30` is 0 and `0E30 FCOS` is 1.

The words of 5.12 that are not BASIC's work as the standard says: `FTRUNC` and `FROUND` (halves to even), `FMAX`, `FMIN`, `D>F`, `F>D`, `REPRESENT` (which rounds halves up, as BASIC prints) and `>FLOAT` (which reads up to 10 digits, as BASIC). `F>S` and `F>D` truncate toward zero; `FLOOR` is BASIC's `INT`.

**Errors** of the ROM are thrown:

| BASIC's error | THROW |
|---|---|
| 20h overflow (`9E99 FSQU`) | -43 |
| 21h division by zero | -42 |
| 22h illegal argument (`-1E FSQRT`) | -46 |
| 33h out of range (`F>S` of 40000) | -11 |
| 90h type mismatch (`B@ A` when A holds a string) | -1144 |
| 30h `DIM` of an array that exists | -1048 |
| 31h an array that was not created with `DIM` | -1049 |
| 32h an index above the size given to `DIM` | -1050 |
| 33h also: an index or a `DIM` size outside 0–255 | -11 |
| 60h not enough memory for a variable or an array | -1096 |
| any other, e | -(1000 + e) |

**Speed.** Each word copies its numbers between the float stack and the ROM's work registers, then calls the ROM, and the ROM's decimal arithmetic takes most of the time. T-states on rt850 (at 8 MHz, 8,000 is 1 ms), measured with several numbers of up to 10 digits, each as the difference between a program with the word and the same program without it; the time depends on the digits:

| Word | T-states | Note |
|---|---|---|
| a literal, `B@ A` | 290–310 | a copy of 8 bytes |
| `B@ AB` | 1,200 | found in BASIC's table by its name |
| `FDROP` | 100 | |
| `F+` `F-` | 4,700–9,000 | |
| `F*` | 10,000–24,000 | |
| `F/` | 26,000–37,000 | |
| `FSQRT` | 31,000–53,000 | |
| `FSIN` | 236,000–283,000 | |
| `F<` and the other comparisons | 620 | pkforth's own code, not the ROM's |
| `S>F` | 600–2,300 | pkforth's own code, not the ROM's |
| `F>S` | 5,400 | for 1234.5 |
| `STR$` | 14,100 | for 1.234567891 |
| `F.` | 73,000 | for 1.234567891, with the printing |

IEEE floats (`--float f32`) are faster (`F+` takes about 750 T-states, `F*` about 2,000), but they are binary, with 7 digits.

**BASIC's variables.** `B@` and `B!` take a name as BASIC writes it, and so does `DIM`:

| Name | What it is | Where |
|---|---|---|
| `A` … `Z`, `A$` … `Z$` | BASIC's fixed variables; a string has room for 7 characters | at a fixed address, 78C8h − 8 × n, n = 0 for `A` (78C8h) to 25 for `Z` (7800h); `A` and `A$` share the same 8 bytes |
| `AB`, `X1`, `AB$` | two-character names (a letter, then a letter or a digit); a string has room for 16 characters | BASIC's variable table, below 7700h |
| `C()`, `M(,)`, `S$()` | an element of an array made by `DIM`, with 1 or 2 indexes on the data stack | the same table |

A fixed variable is a copy from a fixed address. The others are found in BASIC's table by their name each time, as BASIC finds them: the table moves when an entry is added or deleted. `B!` creates a two-character variable that does not exist, as BASIC does on its first assignment; `B@` reads one that does not exist as 0 or the empty string, without creating it. BASIC's table and pkforth's program are in different memory, so they do not overlap, but the table shares the free memory with BASIC's program: a variable or an array that does not fit throws -1096. A number variable needs `--float bcd`; a string variable does not.

**Not supported:** BASIC's two-character names that are also keywords (`IF`, `TO`…), which BASIC itself cannot use.

| BASIC | pkforth (`--float bcd`) |
|---|---|
| `A=1.5` | `1.5E B! A` |
| `B=A*2+1` | `B@ A 2E F* 1E F+ B! B` |
| `C$="HI"` | `S" HI" B! C$` |
| `PRINT SQR A` | `B@ A FSQRT STR$ TYPE` |
| `IF A<B THEN …` | `B@ A B@ B F< IF … THEN` |
| `N=VAL X$` | `B@ X$ VAL B! N` |
| `X$=STR$ X` (7 characters at most) | `B@ X STR$ B! X$` |
| `I=INT X` | `B@ X FLOOR B! I` |
| a Forth integer n into A | `n S>F B! A` |
| `AB=AB+1` | `B@ AB 1E F+ B! AB` |
| `DIM C(9),M(2,3),S$(4)*20` | `9 DIM C()  2 3 DIM M(,)  4 DIM S$()*20` |
| `C(I)=M(1,2)` (I a Forth integer) | `1 2 B@ M(,) I B! C()` |
| `S$(2)=AB$` | `B@ AB$ 2 B! S$()` |
| `ERASE C` | `BERASE C()` |
| `CLEAR` | `BCLEAR` |

<a id="b-fetch"></a>
### `B@` `( "name" -- ) ( F: -- r )  or  ( "name$" -- c-addr u )` (G)

Read the BASIC variable named after the word ([BASIC's variables](#8a-110-basics-numbers)). `B@ A` and `B@ AB` push the number in A or AB on the float stack (with `--float bcd` only); `B@ A$` and `B@ AB$` give the text as a string on the data stack: the address of its characters in the variable, and their number. An array element takes its indexes first, from the data stack, as integers: `3 B@ C()` reads C(3), `1 2 B@ M(,)` reads M(1,2), `3 B@ S$()` gives the string S$(3).

The name is resolved when the program is compiled: `A` to `Z` are a copy from a fixed address; the others are looked up in BASIC's table at run time. A two-character variable that does not exist is 0, or the empty string; a fixed one that was never set (all zero, after `CLEAR`) too. A fixed variable that holds the other type throws -1144 (BASIC's error 90h, type mismatch). An array that does not exist throws -1049, an index above its `DIM` -1050, an index outside 0–255 -11. Only inside a definition.

```forth
: MAIN  12.5E B! A  B@ A 2E F* F. ;
```
Prints `25.`.

<a id="b-store"></a>
### `B!` `( "name" -- ) ( F: r -- )  or  ( c-addr u "name$" -- )` (G)

Write the BASIC variable named after the word, with the same names as `B@`. A number is rounded to 10 digits, as BASIC stores it. A string is cut to the room the variable has: 7 characters for `A$` to `Z$`, 16 for `AB$`, and for an array element the length given to `DIM` (16 by default). An array element takes its indexes after the value: `7E 3 B! C()` sets C(3) = 7, `S" HI" 1 B! S$()` sets S$(1). A two-character variable that does not exist is created. A BASIC program that runs after the Forth program reads these values, and a value that BASIC set before is there for `B@`: this is how the two exchange values.

```forth
: MAIN  S" HELLO" B! C$  B@ C$ TYPE  2E B! XY  B@ XY B@ XY F* F. ;
```
Prints `HELLO4.`.

<a id="dim"></a>
### `DIM` `( n "name()" -- )  or  ( n m "name(,)" -- )` (G)

Create the BASIC array named after the word, with indexes 0 to n (and 0 to m), as BASIC's `DIM` does: `9 DIM C()` is `DIM C(9)`, `2 3 DIM M(,)` is `DIM M(2,3)`. A string array can take the length of its strings after `*` (1 to 255, 16 by default): `4 DIM S$()*20` is `DIM S$(4)*20`. The new array is all 0, or empty strings. It runs BASIC's own `DIM`, so the array is BASIC's: a BASIC program that runs after can use it. An array that exists already throws -1048 (BASIC's error 30h); a size outside 0–255 throws -11; an array that does not fit in the free memory throws -1096.

```forth
: MAIN  2 3 DIM M(,)  5E 1 2 B! M(,)  1 2 B@ M(,) F. ;
```
Prints `5.`.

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
: MAIN  3E B! A  9 DIM C()  BCLEAR  B@ A F.  9 DIM C()  ." OK" ;
```
Prints `0. OK`.

<a id="f-star-star"></a>
### `F**` `( F: r1 r2 -- r3 )` (G)

r1 to the power r2 (BASIC's `^`). With `--float bcd` only.

```forth
: MAIN  2E 10E F** F.  2E 0.5E F** F. ;
```
Prints `1024. 1.414213562`.

<a id="fmod"></a>
### `FMOD` `( F: r1 r2 -- r3 )` (G)

The remainder of r1 / r2, with the sign of r1 (BASIC's `MOD`). With `--float bcd` only.

```forth
: MAIN  -17E 5E FMOD F. ;
```
Prints `-2.`.

<a id="fsgn"></a>
### `FSGN` `( F: r1 -- r2 )` (G)

The sign: −1, 0 or 1 (BASIC's `SGN`). With `--float bcd` only.

```forth
: MAIN  -0.1E FSGN F.  0E FSGN F.  7E FSGN F. ;
```
Prints `-1. 0. 1.`.

<a id="fpi"></a>
### `FPI` `( F: -- π )` (G)

π, with BASIC's 12 digits (BASIC's `PI`). With `--float bcd` only.

```forth
: MAIN  FPI F. ;
```
Prints `3.141592654`.

<a id="fsqrt"></a>
### `FSQRT` `( F: r1 -- r2 )` (G)

√r (`SQR`). An argument outside the function's domain (`-1E FSQRT`) throws -46; a result too large, -43. Each function of this section is available with `--float bcd` only.

```forth
: MAIN  2E FSQRT F.  27E FCUR F. ;
```
Prints `1.414213562 3.`.

<a id="fcur"></a>
### `FCUR` `( F: r1 -- r2 )` (G)

∛r (`CUR`).

<a id="fsqu"></a>
### `FSQU` `( F: r1 -- r2 )` (G)

r² (`SQU`).

<a id="fcub"></a>
### `FCUB` `( F: r1 -- r2 )` (G)

r³ (`CUB`).

<a id="frcp"></a>
### `FRCP` `( F: r1 -- r2 )` (G)

1 / r (`RCP`).

```forth
: MAIN  3E FSQU F.  2E FCUB F.  8E FRCP F. ;
```
Prints `9. 8. .125`.

<a id="fexp"></a>
### `FEXP` `( F: r1 -- r2 )` (G)

eʳ (`EXP`).

<a id="falog"></a>
### `FALOG` `( F: r1 -- r2 )` (G)

10ʳ (`TEN`).

<a id="fln"></a>
### `FLN` `( F: r1 -- r2 )` (G)

The natural logarithm (`LN`).

```forth
: MAIN  2E FALOG F.  1E FEXP FLN F. ;
```
Prints `100. 1.`.

<a id="flog"></a>
### `FLOG` `( F: r1 -- r2 )` (G)

The base-10 logarithm (`LOG`).

```forth
: MAIN  1E FEXP F.  1000E FLOG F. ;
```
Prints `2.718281828 3.`.

<a id="ffact"></a>
### `FFACT` `( F: r1 -- r2 )` (G)

r! (`FACT`).

```forth
: MAIN  10E FFACT F. ;
```
Prints `3628800.`.

<a id="fsin"></a>
### `FSIN` `( F: r1 -- r2 )` (G)

The sine, in the angle unit (`SIN`).

<a id="fcos"></a>
### `FCOS` `( F: r1 -- r2 )` (G)

The cosine (`COS`).

<a id="ftan"></a>
### `FTAN` `( F: r1 -- r2 )` (G)

The tangent (`TAN`).

<a id="fasin"></a>
### `FASIN` `( F: r1 -- r2 )` (G)

The arc sine, in the angle unit (`ASN`).

<a id="facos"></a>
### `FACOS` `( F: r1 -- r2 )` (G)

The arc cosine (`ACS`).

```forth
: MAIN  DEGREE 60E FCOS F.  45E FTAN F.  0.5E FASIN F.  0.5E FACOS F. ;
```
Prints `.5 1. 30. 60.`.

<a id="fatan"></a>
### `FATAN` `( F: r1 -- r2 )` (G)

The arc tangent (`ATN`).

```forth
: MAIN  DEGREE 30E FSIN F.  1E FATAN F. ;
```
Prints `.5 45.`.

<a id="fsinh"></a>
### `FSINH` `( F: r1 -- r2 )` (G)

The hyperbolic sine (`HSN`).

<a id="fcosh"></a>
### `FCOSH` `( F: r1 -- r2 )` (G)

The hyperbolic cosine (`HCS`).

<a id="ftanh"></a>
### `FTANH` `( F: r1 -- r2 )` (G)

The hyperbolic tangent (`HTN`).

<a id="fasinh"></a>
### `FASINH` `( F: r1 -- r2 )` (G)

The inverse hyperbolic sine (`AHS`).

<a id="facosh"></a>
### `FACOSH` `( F: r1 -- r2 )` (G)

The inverse hyperbolic cosine (`AHC`).

```forth
: MAIN  0E FCOSH F.  0E FTANH F.  0E FASINH F.  1E FACOSH F.  0E FATANH F. ;
```
Prints `1. 0. 0. 0. 0.`.

<a id="fatanh"></a>
### `FATANH` `( F: r1 -- r2 )` (G)

The inverse hyperbolic tangent (`AHT`).

```forth
: MAIN  1E FSINH F. ;
```
Prints `1.175201194`.

<a id="fdeg"></a>
### `FDEG` `( F: r1 -- r2 )` (G)

Degrees, minutes and seconds written dd.mmss, as decimal degrees (`DEG`).

```forth
: MAIN  30.5230E FDEG F. ;
```
Prints `30.875`.

<a id="fdms"></a>
### `FDMS` `( F: r1 -- r2 )` (G)

Decimal degrees as degrees, minutes and seconds (`DMS`). As in BASIC, the number keeps its value and is only marked: `STR$` then shows it as degrees, minutes and seconds, 30.875 as `30°52'30"` (with the machine's characters DFh for ° and F8h for the seconds). A sum drops the mark ([BASIC's numbers](#8a-110-basics-numbers) says more). `F.` prints its value.

```forth
: MAIN  30.875E FDMS STR$ NIP .  30.875E FDMS 0E F+ STR$ TYPE ;
```
Prints `9 30.875`: the text `30°52'30"` has 9 characters; after `F+` the number shows as decimal degrees again.

<a id="frnd"></a>
### `FRND` `( F: r1 -- r2 )` (G)

A random number (`RND`): between 0 and 1 for r < 1, an integer from 1 to r otherwise.

```forth
: MAIN  6E FRND F>S . ;
```

<a id="degree"></a>
### `DEGREE` `( -- )` (G)

Angles in degrees from now on, for `FSIN` `FCOS` `FTAN` `FASIN` `FACOS` `FATAN` (BASIC's `DEGREE` statement). The unit is the machine's own setting, shared with BASIC and the calculator, and it stays after the program ends. With `--float bcd` only.

<a id="radian"></a>
### `RADIAN` `( -- )` (G)

Angles in radians (BASIC's `RADIAN`).

```forth
: MAIN  RADIAN FPI 2E F/ FSIN F.  DEGREE 90E FSIN F. ;
```
Prints `1. 1.`.

<a id="grad"></a>
### `GRAD` `( -- )` (G)

Angles in grads (BASIC's `GRAD`).

```forth
: MAIN  GRAD 1E FATAN F.  DEGREE ;
```
Prints `50.`.

## 8.a-1.11 BASIC's strings

BASIC's string functions, with BASIC's names, on Forth's strings: a string is an address and a length on the data stack, `( c-addr u )`, as `S"` gives one. They take the same arguments as in BASIC, in the same order, and give the same results: `Sharp-PC-G850VS/forth/bfuzz.py` checks them against BASIC's `EVAL` on random expressions ([Testing](08a-g850.md#8a11-testing)). With `B@` and `B!` ([8.a-1.10](#8a-110-basics-numbers)) they read and write BASIC's string variables. `STR$`, `HEX$`, `DMS$` and `VAL`, which take or give a number, need `--float bcd`; the others work with every float format.

- **No copy.** `LEFT$`, `RIGHT$` and `MID$` give a part of the string itself: they only change the address and the length.
- **New strings.** `CHR$` gives a character of a table of the 256 characters, which does not change. `S+`, `STR$`, `HEX$`, `DMS$` and `INKEY$` write their result into a ring of 1024 bytes: it stays valid while the results made after it total less than 512 characters. To keep a string longer, store it in a variable with `B!`, or copy it with `MOVE`. When its first string is the last result of `S+`, `S+` adds the second one to it in place, as BASIC joins strings in its buffer, so a chain `S+ S+ S+` takes the room of its result only.
- **Errors**, as BASIC's: a count or a position outside 0–255 throws -11 (BASIC's error 33h), a `MID$` position of 0 too, and a result longer than 255 characters throws -1085 (55h).
- **Differences**, both from BASIC's bugs. BASIC's `DMS$` does not keep its text in BASIC's string buffer, so the next string of the same expression overwrites it: `DMS$ 12.5+"AB"` is `AB°30'` in BASIC, and `12°30'AB` with pkforth. In BASIC, a `STR$` that chose the exponent form makes the next `STR$` of the same statement use it too : `STR$ 1E-20+STR$ 25` is `1.E-202.5E 01` in BASIC. pkforth's `STR$` does not depend on the one before: `1E-20 STR$ 25E STR$ S+` is `1.E-2025`.

| BASIC | pkforth |
|---|---|
| `L=LEN A$` | `B@ A$ LEN S>F B! L` |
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
### `STR$` `( -- c-addr u ) ( F: r -- )` (G)

BASIC's `STR$`: r as BASIC's `PRINT` shows it (rounded to 10 digits, the exponent form for very large or very small numbers, with a space for a positive exponent: `1.E 20`), in the ring of `S+` (see above). A number marked by [`FDMS`](#fdms) shows as degrees, minutes and seconds. With `--float bcd` only.

```forth
: MAIN  1.5E 2E F* STR$ S" !" S+ TYPE ;
```

Prints `3!`.

<a id="hex-dollar"></a>
### `HEX$` `( -- c-addr u ) ( F: r -- )` (G)

BASIC's `HEX$`: the integer part of r (truncated) in hexadecimal, without leading zeros. A negative number has 10 digits, the two's complement on 40 bits, as in BASIC (`-1` is `FFFFFFFFFF`). r must be between -9999999999 and 9999999999, else -11 is thrown (BASIC's error 33h). The text is in the ring of `S+`. With `--float bcd` only.

```forth
: MAIN  255E HEX$ TYPE SPACE -1E HEX$ TYPE ;
```

Prints `FF FFFFFFFFFF`.

<a id="dms-dollar"></a>
### `DMS$` `( -- c-addr u ) ( F: r -- )` (G)

BASIC's `DMS$`: r in decimal degrees as degrees, minutes and seconds, with the machine's signs for them (character DFh for °, `'` for minutes, F8h for seconds): 12.5 is `12°30'`. r must be between -10000 and 10000 (excluded), else -11 is thrown. The text is in the ring of `S+`. With `--float bcd` only.

```forth
: MAIN  12.5E DMS$ NIP . ;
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
### `VAL` `( c-addr u -- ) ( F: -- r )` (G)

BASIC's `VAL`: the number at the start of the string, as BASIC reads it: `"12.5"` is 12.5, `"&H1F"` is 31, and text that is not a number is 0. A string longer than 255 characters throws -24. Unlike [`>FLOAT`](05-words.md#gt-float), it always gives a number. With `--float bcd` only.

```forth
: MAIN  S" 2.5" VAL 2E F*  S" &H1F" VAL F+ F. ;
```

Prints `36.`.


<!-- pkforth: -->