/* prims.h - the built-in primitives (X-macro).
 *
 * PRIM(id, "NAME", in, out, flags)
 *   in/out : data-stack cells consumed / produced (-1 = variable)
 *   flags  : PF_COMPILE_OK  = can run in the compile-time evaluator
 *            PF_RSTACK      = touches the return stack (handled by the front end)
 *            PF_HOSTONLY    = compile-time data space only
 *            PF_MACHINE     = a machine word: only some targets have it (MACHINE_LIST below)
 *            PF_SEGMENTS    = long addresses: only a processor with segments has it (cpu.h)
 *            PF_THROWS      = can THROW (the analyser's stack effects, src/analyze/stackfx.c)
 *
 * The same table drives the front end (names), the compile-time evaluator (host semantics)
 * and every back end (lowering). Words that are easier to write in Forth live in
 * lib/prelude.fs instead and are compiled like user words.
 */
#define PF_COMPILE_OK 1
#define PF_RSTACK     2
#define PF_HOSTONLY   4    /* compile-time data space: not available in compiled code */
#define PF_MACHINE    8    /* needs a routine of the target's own modules (MACHINE_LIST) */
#define PF_THROWS     16   /* can THROW */
#define PF_SEGMENTS   32   /* a segment and an offset: the 8086 family */

#define PRIM_LIST \
 /* stack */ \
 PRIM(DUP, "DUP", 1, 2, 1) PRIM(DROP, "DROP", 1, 0, 1) PRIM(SWAP, "SWAP", 2, 2, 1) \
 PRIM(OVER, "OVER", 2, 3, 1) PRIM(ROT, "ROT", 3, 3, 1) PRIM(MROT, "-ROT", 3, 3, 1) \
 PRIM(NIP, "NIP", 2, 1, 1) PRIM(TUCK, "TUCK", 2, 3, 1) PRIM(QDUP, "?DUP", 1, -1, 1) \
 PRIM(TWODUP, "2DUP", 2, 4, 1) PRIM(TWODROP, "2DROP", 2, 0, 1) PRIM(TWOSWAP, "2SWAP", 4, 4, 1) \
 PRIM(TWOOVER, "2OVER", 4, 6, 1) PRIM(PICK, "PICK", -1, -1, 1) PRIM(DEPTH, "DEPTH", 0, 1, 1) \
 PRIM(CLEAR, "CLEAR", -1, 0, 1) PRIM(SPFETCH, "SP@", 0, 1, 0) PRIM(SPSTORE, "SP!", 1, -1, 0) \
 /* return stack (front end maps them to frame slots) */ \
 PRIM(TOR, ">R", 1, 0, 3) PRIM(RFROM, "R>", 0, 1, 3) PRIM(RFETCH, "R@", 0, 1, 3) \
 PRIM(RDROP, "RDROP", 0, 0, 3) PRIM(DUPTOR, "DUP>R", 1, 1, 3) \
 PRIM(TWOTOR, "2>R", 2, 0, 3) PRIM(TWORFROM, "2R>", 0, 2, 3) PRIM(TWORFETCH, "2R@", 0, 2, 3) \
 /* arithmetic */ \
 PRIM(PLUS, "+", 2, 1, 1) PRIM(MINUS, "-", 2, 1, 1) PRIM(STAR, "*", 2, 1, 1) \
 PRIM(SLASH, "/", 2, 1, 1) PRIM(MOD, "MOD", 2, 1, 1) PRIM(SLMOD, "/MOD", 2, 2, 1) \
 PRIM(STARSLASH, "*/", 3, 1, 1) PRIM(STARSLMOD, "*/MOD", 3, 2, 1) \
 PRIM(NEGATE, "NEGATE", 1, 1, 1) PRIM(ABS, "ABS", 1, 1, 1) PRIM(MAX, "MAX", 2, 1, 1) \
 PRIM(MIN, "MIN", 2, 1, 1) PRIM(UMAX, "UMAX", 2, 1, 1) PRIM(UMIN, "UMIN", 2, 1, 1) \
 PRIM(INC, "1+", 1, 1, 1) PRIM(DEC, "1-", 1, 1, 1) PRIM(INC2, "2+", 1, 1, 1) PRIM(DEC2, "2-", 1, 1, 1) \
 PRIM(TWOSTAR, "2*", 1, 1, 1) PRIM(TWOSLASH, "2/", 1, 1, 1) \
 PRIM(LSHIFT, "LSHIFT", 2, 1, 1) PRIM(RSHIFT, "RSHIFT", 2, 1, 1) \
 PRIM(MSTAR, "M*", 2, 2, 1) PRIM(UMSTAR, "UM*", 2, 2, 1) PRIM(UMSLMOD, "UM/MOD", 3, 2, 1) \
 PRIM(SMREM, "SM/REM", 3, 2, 1) PRIM(FMMOD, "FM/MOD", 3, 2, 1) PRIM(MPLUS, "M+", 3, 2, 1) \
 PRIM(STOD, "S>D", 1, 2, 1) PRIM(DPLUS, "D+", 4, 2, 1) PRIM(DMINUS, "D-", 4, 2, 1) \
 PRIM(DNEGATE, "DNEGATE", 2, 2, 1) PRIM(DABS, "DABS", 2, 2, 1) PRIM(DTOS, "D>S", 2, 1, 17) \
 PRIM(UMDSTAR, "UMD*", 3, 2, 1) PRIM(MDSTAR, "MD*", 3, 2, 1) \
 PRIM(D2STAR, "D2*", 2, 2, 1) PRIM(D2SLASH, "D2/", 2, 2, 1) \
 /* floating point: IEEE 754 binary32 (src/fmath.c, rt/CPU/fmath*.asm); a float is two cells, \
  * high on top; >FLOAT, REPRESENT and the comparisons are the prelude's */ \
 PRIM(FPLUS, "F+", 4, 2, 1) PRIM(FMINUS, "F-", 4, 2, 1) PRIM(FSTAR, "F*", 4, 2, 1) \
 PRIM(FSLASH, "F/", 4, 2, 1) PRIM(FTRUNC, "FTRUNC", 2, 2, 1) PRIM(FLOOR, "FLOOR", 2, 2, 1) \
 PRIM(FROUND, "FROUND", 2, 2, 1) PRIM(FNEGATE, "FNEGATE", 2, 2, 1) PRIM(FABS, "FABS", 2, 2, 1) \
 PRIM(DTOF, "D>F", 2, 2, 1) PRIM(FTOD, "F>D", 2, 2, 17) PRIM(FSCALE, "F.SCALE", 3, 3, 1) \
 /* --float f64's inner arithmetic (lib/float/f64.fs, rt/CPU/f64limb.asm): n limbs of 16 bits \
  * in cells, the lowest first, at a and b; u a limb; c, out and r what comes out */ \
 PRIM(NADD, "(N+)", 3, 1, 1) PRIM(NSUB, "(N-)", 3, 1, 1) PRIM(NMULS, "(N*S)", 4, 1, 1) \
 PRIM(NMULADD, "(N*+)", 4, 1, 1) PRIM(NMULSUB, "(N*-)", 4, 1, 1) PRIM(NSHL, "(NSHL)", 3, 1, 1) \
 PRIM(NSHR, "(NSHR)", 3, 1, 1) PRIM(NCMP, "(NCMP)", 3, 1, 1) PRIM(NDIVS, "(N/S)", 3, 1, 1) \
 PRIM(CLZ, "(CLZ)", 1, 1, 1) \
 /* --float f64's arithmetic and comparison as routines, on the processors that have them \
  * (cpu.h's f64_native, rt/m68k/f64.asm): F+ F- F* F/ and f64.fs's (CMP) there */ \
 PRIM(F64ADD, "(F64+)", 8, 4, 1) PRIM(F64SUB, "(F64-)", 8, 4, 1) PRIM(F64MUL, "(F64*)", 8, 4, 1) \
 PRIM(F64DIV, "(F64/)", 8, 4, 1) PRIM(F64CMP, "(F64CMP)", 8, 1, 1) \
 /* --float f32-stack's arithmetic in place on the float stack (lib/float/float-stack.fs, \
  * rt/CPU/fstack.asm): a is the address of the cell that points at its top float */ \
 PRIM(FSPLUS, "(FS+)", 1, 0, 1) PRIM(FSMINUS, "(FS-)", 1, 0, 1) PRIM(FSSTAR, "(FS*)", 1, 0, 1) \
 PRIM(FSSLASH, "(FS/)", 1, 0, 1) PRIM(FSTRUNC, "(FSTRUNC)", 1, 0, 1) PRIM(FSFLOOR, "(FSFLOOR)", 1, 0, 1) \
 PRIM(FSROUND, "(FSROUND)", 1, 0, 1) \
 /* f32's comparison (rt/CPU/fcmp.asm): -1, 0 or 1 as r1 is below, equal to or above r2, 2 if \
  * one is a NaN; (FSCMP) on the two top floats of the float stack, which stay there */ \
 PRIM(FCMP, "(FCMP)", 4, 1, 1) PRIM(FSCMP, "(FSCMP)", 1, 1, 1) \
 /* logic and comparison */ \
 PRIM(AND, "AND", 2, 1, 1) PRIM(OR, "OR", 2, 1, 1) PRIM(XOR, "XOR", 2, 1, 1) \
 PRIM(INVERT, "INVERT", 1, 1, 1) PRIM(EQ, "=", 2, 1, 1) PRIM(NE, "<>", 2, 1, 1) \
 PRIM(LT, "<", 2, 1, 1) PRIM(GT, ">", 2, 1, 1) PRIM(ULT, "U<", 2, 1, 1) PRIM(UGT, "U>", 2, 1, 1) \
 PRIM(ZEQ, "0=", 1, 1, 1) PRIM(ZLT, "0<", 1, 1, 1) PRIM(ZNE, "0<>", 1, 1, 1) PRIM(ZGT, "0>", 1, 1, 1) \
 PRIM(WITHIN, "WITHIN", 3, 1, 1) PRIM(DZEQ, "D0=", 2, 1, 1) PRIM(DZLT, "D0<", 2, 1, 1) \
 PRIM(DEQ, "D=", 4, 1, 1) PRIM(DLT, "D<", 4, 1, 1) PRIM(DULT, "DU<", 4, 1, 1) \
 /* memory */ \
 PRIM(FETCH, "@", 1, 1, 1) PRIM(STORE, "!", 2, 0, 1) PRIM(CFETCH, "C@", 1, 1, 1) \
 PRIM(CSTORE, "C!", 2, 0, 1) PRIM(TWOFETCH, "2@", 1, 2, 1) PRIM(TWOSTORE, "2!", 3, 0, 1) \
 PRIM(PSTORE, "+!", 2, 0, 1) PRIM(ON, "ON", 1, 0, 1) PRIM(OFF, "OFF", 1, 0, 1) \
 PRIM(COUNT, "COUNT", 1, 2, 1) PRIM(CMOVE, "CMOVE", 3, 0, 1) PRIM(CMOVEUP, "CMOVE>", 3, 0, 1) \
 PRIM(MOVE, "MOVE", 3, 0, 1) PRIM(FILL, "FILL", 3, 0, 1) \
 /* screen output */ \
 PRIM(EMIT, "EMIT", 1, 0, 1) PRIM(TYPE, "TYPE", 2, 0, 1) PRIM(CR, "CR", 0, 0, 1) \
 PRIM(SPACE, "SPACE", 0, 0, 1) PRIM(PAGE, "PAGE", 0, 0, 1) PRIM(ATXY, "AT-XY", 2, 0, 8) \
 PRIM(XSTORE, "X!", 1, 0, 8) PRIM(YSTORE, "Y!", 1, 0, 8) PRIM(XFETCH, "X@", 0, 1, 8) \
 PRIM(YFETCH, "Y@", 0, 1, 8) \
 /* ports */ \
 PRIM(OUT, "OUT", 2, 0, 0) PRIM(INP, "INP", 1, 1, 0) \
 /* PC-G850VS machine words (MACHINE_LIST); words with more arguments are in lib/targets/g850/prelude.fs */ \
 PRIM(KEYQ, "KEY?", 0, 1, 8) PRIM(GETKEY, "GETKEY", 0, 1, 8) PRIM(INKEY, "INKEY", 0, 1, 8) \
 PRIM(KEYCLEAR, "KEY-CLEAR", 0, 0, 8) PRIM(BEEP, "BEEP", 0, 0, 8) \
 PRIM(DRAW, "DRAW", 2, 0, 8) PRIM(VIEW, "VIEW", 2, 0, 8) PRIM(REVERSE, "REVERSE", 1, 0, 8) \
 PRIM(GPSET, "(PSET)", 2, 0, 8) PRIM(GLINE, "(LINE)", 2, 0, 8) PRIM(GBOX, "(BOX)", 2, 0, 8) \
 PRIM(GBOXF, "(BOXF)", 2, 0, 8) PRIM(POINT, "POINT", 2, 1, 8) PRIM(GCIRCLE, "(CIRCLE)", 3, 0, 24) \
 PRIM(GPAINT, "(PAINT)", 3, 0, 24) PRIM(GPRINTX, "(GPRINT)", 2, 0, 8) \
 PRIM(SOUND, "SOUND", 3, 0, 24) PRIM(WAITSEC, "WAITSEC", 1, 1, 8) PRIM(BATTERY, "BATTERY?", 0, 1, 8) \
 PRIM(POWEROFF, "POWER-OFF", 0, 0, 8) PRIM(PINSTORE, "PIN!", 1, 0, 8) PRIM(PINFETCH, "PIN@", 0, 1, 8) \
 PRIM(FINIT, "(FINIT)", 2, 1, 8) PRIM(FOPEN, "(FOPEN)", 3, 1, 8) PRIM(FGETC, "(FGETC)", 1, 2, 8) \
 PRIM(FPUTC, "(FPUTC)", 2, 1, 8) PRIM(FCLOSE, "CLOSE-FILE", 1, 1, 8) PRIM(FKILL, "(FKILL)", 1, 1, 8) \
 PRIM(SIOOPEN, "SIO-OPEN", 0, 1, 8) PRIM(SIOCLOSE, "SIO-CLOSE", 0, 1, 8) PRIM(SIOEMIT, "SIO-EMIT", 1, 1, 8) \
 PRIM(SIOKEY, "SIO-KEY", 0, 2, 8) PRIM(SIOKEYQ, "SIO-KEY?", 0, 1, 8) \
 PRIM(PRTOPEN, "PRT-OPEN", 0, 1, 8) PRIM(PRTEMIT, "PRT-EMIT", 1, 1, 8) PRIM(PRTCR, "PRT-CR", 0, 1, 8) \
 /* BASIC's numbers (rt/z80/targets/g850/bcd*.asm, rt/lh5801/targets/pc1500/bcd*.asm): the float \
  * stack of --float bcd, whose F words name them (bcd_alias in src/front/compile.c); B@ B! are \
  * parsing words of the front end */ \
 PRIM(BDUP, "(BDUP)", 0, 0, 8) PRIM(BDROP, "(BDROP)", 0, 0, 8) PRIM(BSWAP, "(BSWAP)", 0, 0, 8) \
 PRIM(BOVER, "(BOVER)", 0, 0, 8) PRIM(BPLUS, "(B+)", 0, 0, 24) PRIM(BMINUS, "(B-)", 0, 0, 24) \
 PRIM(BSTAR, "(B*)", 0, 0, 24) PRIM(BSLASH, "(B/)", 0, 0, 24) PRIM(BPOW, "(B^)", 0, 0, 24) \
 PRIM(BMOD, "(BMOD)", 0, 0, 24) PRIM(BNEGATE, "(BNEGATE)", 0, 0, 8) PRIM(BABS, "(BABS)", 0, 0, 8) \
 PRIM(BINT, "(BINT)", 0, 0, 24) PRIM(BSGN, "(BSGN)", 0, 0, 24) PRIM(BPI, "(BPI)", 0, 0, 8) \
 PRIM(BSQR, "(BSQR)", 0, 0, 24) PRIM(BSIN, "(BSIN)", 0, 0, 24) PRIM(BCOS, "(BCOS)", 0, 0, 24) \
 PRIM(BTAN, "(BTAN)", 0, 0, 24) PRIM(BASN, "(BASN)", 0, 0, 24) PRIM(BACS, "(BACS)", 0, 0, 24) \
 PRIM(BATN, "(BATN)", 0, 0, 24) PRIM(BLN, "(BLN)", 0, 0, 24) PRIM(BLOG, "(BLOG)", 0, 0, 24) \
 PRIM(BEXP, "(BEXP)", 0, 0, 24) PRIM(BTEN, "(BTEN)", 0, 0, 24) PRIM(BCUR, "(BCUR)", 0, 0, 24) \
 PRIM(BSQU, "(BSQU)", 0, 0, 24) PRIM(BCUB, "(BCUB)", 0, 0, 24) PRIM(BRCP, "(BRCP)", 0, 0, 24) \
 PRIM(BFACT, "(BFACT)", 0, 0, 24) PRIM(BRND, "(BRND)", 0, 0, 24) PRIM(BDEG, "(BDEG)", 0, 0, 24) \
 PRIM(BDMS, "(BDMS)", 0, 0, 24) PRIM(BHSN, "(BHSN)", 0, 0, 24) PRIM(BHCS, "(BHCS)", 0, 0, 24) \
 PRIM(BHTN, "(BHTN)", 0, 0, 24) PRIM(BAHS, "(BAHS)", 0, 0, 24) PRIM(BAHC, "(BAHC)", 0, 0, 24) \
 PRIM(BAHT, "(BAHT)", 0, 0, 24) PRIM(DEGREE, "(DEGREE)", 0, 0, 8) PRIM(RADIAN, "(RADIAN)", 0, 0, 8) \
 PRIM(GRAD, "(GRAD)", 0, 0, 8) PRIM(BEQ, "(B=)", 0, 1, 8) PRIM(BNE, "(B<>)", 0, 1, 8) \
 PRIM(BLT, "(B<)", 0, 1, 8) PRIM(BGT, "(B>)", 0, 1, 8) PRIM(BLE, "(B<=)", 0, 1, 8) \
 PRIM(BGE, "(B>=)", 0, 1, 8) PRIM(BZEQ, "(B0=)", 0, 1, 8) PRIM(BZLT, "(B0<)", 0, 1, 8) \
 PRIM(STOB, "(S>B)", 1, 0, 8) PRIM(BTOS, "(B>S)", 0, 1, 24) PRIM(BDOT, "(B.)", 0, 0, 24) \
 PRIM(BTOSTR, "(B>STR)", 0, 2, 24) PRIM(STRTOB, "(STR>B)", 2, 0, 24) PRIM(BHEXS, "(HEX$)", 0, 2, 24) \
 PRIM(BDMSS, "(DMS$)", 0, 2, 24) PRIM(INKEYS, "(INKEY$)", 0, 2, 8) PRIM(BLIT, "(B#)", 1, 0, 8) \
 PRIM(BFETCH, "(B@)", 1, 0, 24) PRIM(BSTORE, "(B!)", 1, 0, 8) PRIM(BSFETCH, "(B$@)", 1, 2, 24) \
 PRIM(BSSTORE, "(B$!)", 3, 0, 8) PRIM(BFSTORE, "(BF!)", 1, 0, 8) PRIM(BDEPTH, "(BDEPTH)", 0, 1, 8) \
 PRIM(BVREAD, "(BVR)", 1, 1, 8) PRIM(BVWRITE, "(BVW)", 1, 1, 24) PRIM(BARR1, "(BA1)", 2, 1, 24) PRIM(BARR2, "(BA2)", 3, 1, 24) PRIM(BSFETCHN, "(B$@N)", 1, 2, 8) \
 PRIM(BSSTOREN, "(B$!N)", 3, 0, 8) PRIM(BDIM, "(DIM)", 3, 0, 24) PRIM(BERASE, "(BERASE)", 1, 0, 24) PRIM(BCLEAR, "BCLEAR", 0, 0, 24) \
 /* system */ \
 PRIM(EXECUTE, "EXECUTE", -1, -1, 1) PRIM(CATCH, "CATCH", -1, -1, 0) PRIM(THROW, "THROW", -1, -1, 17) \
 PRIM(BYE, "BYE", 0, 0, 0) PRIM(BASE, "BASE", 0, 1, 1) \
 PRIM(PAD, "PAD", 0, 1, 0) PRIM(TIB, "TIB", 0, 1, 0) PRIM(TMP, "TMP", 0, 1, 0) \
 PRIM(UNDEF, "UNDEF", 0, 0, 16) PRIM(CATCHING, "(CATCHING)", 0, 1, 1) \
 PRIM(CELLPLUS, "CELL+", 1, 1, 1) PRIM(CELLS, "CELLS", 1, 1, 1) PRIM(CHARPLUS, "CHAR+", 1, 1, 1) \
 PRIM(CHARS, "CHARS", 1, 1, 1) \
 /* the cell of a DEFER from its execution token, where the token is code apart from the cell \
  * (defer_oplen 0 in cpu.h): DEFER! and DEFER@ compile it */ \
 PRIM(DEFERCELL, "(DEFER>)", 1, 1, 1) \
 /* long addresses ( segment offset ), the offset on top: the 8086 family */ \
 PRIM(LFETCH, "@L", 2, 1, 32) PRIM(LSTORE, "!L", 3, 0, 32) PRIM(LCFETCH, "C@L", 2, 1, 32) \
 PRIM(LCSTORE, "C!L", 3, 0, 32) PRIM(LMOVE, "MOVEL", 5, 0, 32) PRIM(LNORM, "NORML", 2, 2, 33) \
 PRIM(DSFETCH, "DS", 0, 1, 32) PRIM(CSFETCH, "CS", 0, 1, 32) \
 /* data space at compile time only */ \
 PRIM(HERE, "HERE", 0, 1, 5) PRIM(ALLOT, "ALLOT", 1, 0, 5) PRIM(COMMA, ",", 1, 0, 5) \
 PRIM(CCOMMA, "C,", 1, 0, 5) PRIM(ALIGN, "ALIGN", 0, 0, 5) PRIM(ALIGNED, "ALIGNED", 1, 1, 1)

typedef enum {
#define PRIM(id, name, in, out, fl) P_##id,
    PRIM_LIST
#undef PRIM
    P__COUNT
} Prim;

typedef struct { const char *name; int in, out, flags; } PrimInfo;
extern const PrimInfo prim_info[P__COUNT];

/* Machine words (flag PF_MACHINE): each needs a routine that only some targets have, in
 * their own modules (rt/z80/targets/<name>/). A program that uses the word on a target
 * without the routine does not compile, and the error names the targets that have it. A
 * machine word cannot run at compile time.
 *
 *   NEED(id, "routine")   the back end has the word's own code (gen_prim in z80_gen.c),
 *                         which uses the routine
 *   MCALL(id, "routine")  the back end calls the routine with the machine-word convention:
 *                         arguments in HL (1); DE, HL (2); BC, DE, HL (3), the top of the
 *                         stack last; results in HL (1) or DE, HL (2). The routine keeps IX
 *                         and may change every other register. The eZ80 as the Z80; the 8086
 *                         and the HD61700 as their modules say (rt/8086/targets/dos/keys.asm,
 *                         rt/hd61700/targets/fx870p/keys.asm). The 68000, the 6502 and the
 *                         6809 have words without arguments only, whose result is the new TOS
 *                         (D7, zr0, D): see their rt/<cpu>/playground/keys.asm. The LH5801 as
 *                         them, and with arguments the routine finds the stack in its standard
 *                         form (TOS in Y, the rest at U) and does the word's whole stack effect
 *                         (rt/lh5801/targets/pc1500/bcd.asm).
 *
 * To add one: its PRIM above with flag 8 (PF_MACHINE, + 16 if it can throw), a line here,
 * and the routine in the modules of the targets that have it. */
#define MACHINE_LIST \
 NEED(ATXY, "rt_xy") NEED(XSTORE, "rt_xy") NEED(YSTORE, "rt_xy") NEED(XFETCH, "rt_xy") \
 NEED(YFETCH, "rt_xy") \
 MCALL(KEYQ, "rt_keyq") MCALL(GETKEY, "rt_getkey") MCALL(INKEY, "rt_inkey") \
 MCALL(KEYCLEAR, "rt_keyclear") MCALL(BEEP, "rt_beep") \
 MCALL(DRAW, "rt_draw") MCALL(VIEW, "rt_view") MCALL(REVERSE, "rt_reverse") \
 MCALL(GPSET, "rt_g_pset") MCALL(GLINE, "rt_g_line") MCALL(GBOX, "rt_g_box") MCALL(GBOXF, "rt_g_boxf") \
 MCALL(POINT, "rt_g_point") MCALL(GCIRCLE, "rt_g_circle") MCALL(GPAINT, "rt_g_paint") \
 MCALL(GPRINTX, "rt_g_gprint") \
 MCALL(SOUND, "rt_sound") MCALL(WAITSEC, "rt_waitsec") MCALL(BATTERY, "rt_battery") \
 MCALL(POWEROFF, "rt_poweroff") MCALL(PINSTORE, "rt_pinset") MCALL(PINFETCH, "rt_pinget") \
 MCALL(FINIT, "rt_finit") MCALL(FOPEN, "rt_fopen") MCALL(FGETC, "rt_fgetc") MCALL(FPUTC, "rt_fputc") \
 MCALL(FCLOSE, "rt_fclose") MCALL(FKILL, "rt_fkill") \
 MCALL(SIOOPEN, "rt_sioopen") MCALL(SIOCLOSE, "rt_sioclose") MCALL(SIOEMIT, "rt_sioemit") \
 MCALL(SIOKEY, "rt_siokey") MCALL(SIOKEYQ, "rt_siokeyq") \
 MCALL(PRTOPEN, "rt_prtopen") MCALL(PRTEMIT, "rt_prtemit") MCALL(PRTCR, "rt_prtcr") \
 MCALL(BDUP, "rt_b_dup") MCALL(BDROP, "rt_b_drop") MCALL(BSWAP, "rt_b_swap") \
 MCALL(BOVER, "rt_b_over") MCALL(BPLUS, "rt_b_add") MCALL(BMINUS, "rt_b_sub") \
 MCALL(BSTAR, "rt_b_mul") MCALL(BSLASH, "rt_b_div") MCALL(BPOW, "rt_b_pow") MCALL(BMOD, "rt_b_mod") \
 MCALL(BNEGATE, "rt_b_negate") MCALL(BABS, "rt_b_abs") MCALL(BINT, "rt_b_int") \
 MCALL(BSGN, "rt_b_sgn") MCALL(BPI, "rt_b_pi") MCALL(BSQR, "rt_b_sqr") MCALL(BSIN, "rt_b_sin") \
 MCALL(BCOS, "rt_b_cos") MCALL(BTAN, "rt_b_tan") MCALL(BASN, "rt_b_asn") MCALL(BACS, "rt_b_acs") \
 MCALL(BATN, "rt_b_atn") MCALL(BLN, "rt_b_ln") MCALL(BLOG, "rt_b_log") MCALL(BEXP, "rt_b_exp") \
 MCALL(BTEN, "rt_b_ten") MCALL(BCUR, "rt_b_cur") MCALL(BSQU, "rt_b_squ") MCALL(BCUB, "rt_b_cub") \
 MCALL(BRCP, "rt_b_rcp") MCALL(BFACT, "rt_b_fact") MCALL(BRND, "rt_b_rnd") MCALL(BDEG, "rt_b_deg") \
 MCALL(BDMS, "rt_b_dms") MCALL(BHSN, "rt_b_hsn") MCALL(BHCS, "rt_b_hcs") MCALL(BHTN, "rt_b_htn") \
 MCALL(BAHS, "rt_b_ahs") MCALL(BAHC, "rt_b_ahc") MCALL(BAHT, "rt_b_aht") \
 MCALL(DEGREE, "rt_b_degree") MCALL(RADIAN, "rt_b_radian") MCALL(GRAD, "rt_b_grad") \
 MCALL(BEQ, "rt_b_eq") MCALL(BNE, "rt_b_ne") MCALL(BLT, "rt_b_lt") MCALL(BGT, "rt_b_gt") \
 MCALL(BLE, "rt_b_le") MCALL(BGE, "rt_b_ge") MCALL(BZEQ, "rt_b_zeq") MCALL(BZLT, "rt_b_zlt") \
 MCALL(STOB, "rt_b_froms") MCALL(BTOS, "rt_b_tos") MCALL(BDOT, "rt_b_dot") \
 MCALL(BTOSTR, "rt_b_tostr") MCALL(STRTOB, "rt_b_val") MCALL(BHEXS, "rt_b_hexs") \
 MCALL(BDMSS, "rt_b_dmss") MCALL(INKEYS, "rt_inkeys") MCALL(BLIT, "rt_b_lit") \
 MCALL(BFETCH, "rt_b_fetch") MCALL(BSTORE, "rt_b_store") MCALL(BSFETCH, "rt_b_sfetch") \
 MCALL(BSSTORE, "rt_b_sstore") MCALL(BFSTORE, "rt_b_fstore") MCALL(BDEPTH, "rt_b_depth") \
 MCALL(BVREAD, "rt_bv_read") MCALL(BVWRITE, "rt_bv_write") MCALL(BARR1, "rt_ba1") MCALL(BARR2, "rt_ba2") MCALL(BSFETCHN, "rt_b_sfetchn") \
 MCALL(BSSTOREN, "rt_b_sstoren") MCALL(BDIM, "rt_b_dim") MCALL(BERASE, "rt_b_erase") MCALL(BCLEAR, "rt_b_clear")

const char *prim_needs(Prim p);     /* the routine a machine word needs, or NULL */
int prim_mcall(Prim p);             /* 1 if the back end calls it with the machine-word convention */
