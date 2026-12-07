/* prims.h - the built-in primitives (X-macro).
 *
 * PRIM(id, "NAME", in, out, flags)
 *   in/out : data-stack cells consumed / produced (-1 = variable)
 *   flags  : PF_COMPILE_OK  = can run in the compile-time evaluator
 *            PF_RSTACK      = touches the return stack (handled by the front end)
 *
 * The same table drives the front end (names), the compile-time evaluator (host semantics)
 * and every back end (lowering). Words that are easier to write in Forth live in
 * lib/prelude.fs instead and are compiled like user words.
 */
#define PF_COMPILE_OK 1
#define PF_RSTACK     2
#define PF_HOSTONLY   4    /* compile-time data space: not available in compiled code */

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
 PRIM(DNEGATE, "DNEGATE", 2, 2, 1) PRIM(DABS, "DABS", 2, 2, 1) PRIM(DTOS, "D>S", 2, 1, 1) \
 PRIM(UMDSTAR, "UMD*", 3, 2, 1) PRIM(MDSTAR, "MD*", 3, 2, 1) \
 PRIM(D2STAR, "D2*", 2, 2, 1) PRIM(D2SLASH, "D2/", 2, 2, 1) \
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
 PRIM(SPACE, "SPACE", 0, 0, 1) PRIM(PAGE, "PAGE", 0, 0, 1) PRIM(ATXY, "AT-XY", 2, 0, 0) \
 PRIM(XSTORE, "X!", 1, 0, 0) PRIM(YSTORE, "Y!", 1, 0, 0) PRIM(XFETCH, "X@", 0, 1, 0) \
 PRIM(YFETCH, "Y@", 0, 1, 0) \
 /* keyboard, ports, sound */ \
 PRIM(KEY, "KEY", 0, 1, 0) PRIM(KEYQ, "KEY?", 0, 1, 0) PRIM(GETKEY, "GETKEY", 0, 1, 0) \
 PRIM(INKEY, "INKEY", 0, 1, 0) PRIM(KEYCLEAR, "KEY-CLEAR", 0, 0, 0) \
 PRIM(OUT, "OUT", 2, 0, 0) PRIM(INP, "INP", 1, 1, 0) PRIM(BEEP, "BEEP", 0, 0, 0) \
 /* system */ \
 PRIM(EXECUTE, "EXECUTE", -1, -1, 1) PRIM(CATCH, "CATCH", -1, -1, 0) PRIM(THROW, "THROW", -1, -1, 1) \
 PRIM(BYE, "BYE", 0, 0, 0) PRIM(BASE, "BASE", 0, 1, 1) \
 PRIM(PAD, "PAD", 0, 1, 0) PRIM(TIB, "TIB", 0, 1, 0) PRIM(TMP, "TMP", 0, 1, 0) \
 PRIM(UNDEF, "UNDEF", 0, 0, 0) PRIM(CATCHING, "(CATCHING)", 0, 1, 1) \
 PRIM(CELLPLUS, "CELL+", 1, 1, 1) PRIM(CELLS, "CELLS", 1, 1, 1) PRIM(CHARPLUS, "CHAR+", 1, 1, 1) \
 PRIM(CHARS, "CHARS", 1, 1, 1) \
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
