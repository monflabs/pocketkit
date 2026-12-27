/* compile.h - the front end: outer interpreter, dictionary, control flow, defining words,
 * and the compile-time evaluator (eval.c) that runs code outside definitions. */
#ifndef COMPILE_H
#define COMPILE_H

#include "../ir/ir.h"
#include "lexer.h"
#include "../cpu.h"

/* compiler words (W_SPECIAL); IMM = acts in compile state */
#define SPECIAL_LIST \
 SP(COLON, ":", 0) SP(SEMI, ";", 1) SP(CONSTANT, "CONSTANT", 0) SP(TWOCONSTANT, "2CONSTANT", 0) \
 SP(VARIABLE, "VARIABLE", 0) SP(TWOVARIABLE, "2VARIABLE", 0) SP(CREATE, "CREATE", 0) \
 SP(DOES, "DOES>", 1) SP(VALUE, "VALUE", 0) SP(TWOVALUE, "2VALUE", 0) SP(TO, "TO", 1) \
 SP(PLUSTO, "+TO", 1) SP(DEFER, "DEFER", 0) SP(IS, "IS", 1) SP(ACTIONOF, "ACTION-OF", 1) \
 SP(BUFFER, "BUFFER:", 0) SP(IF, "IF", 1) SP(ELSE, "ELSE", 1) SP(THEN, "THEN", 1) \
 SP(BEGIN, "BEGIN", 1) SP(UNTIL, "UNTIL", 1) SP(AGAIN, "AGAIN", 1) SP(WHILE, "WHILE", 1) \
 SP(REPEAT, "REPEAT", 1) SP(AHEAD, "AHEAD", 1) SP(DO, "DO", 1) SP(QDO, "?DO", 1) \
 SP(LOOP, "LOOP", 1) SP(PLOOP, "+LOOP", 1) SP(LEAVE, "LEAVE", 1) SP(UNLOOP, "UNLOOP", 1) \
 SP(I, "I", 1) SP(J, "J", 1) SP(K, "K", 1) SP(CASE, "CASE", 1) SP(OF, "OF", 1) \
 SP(ENDOF, "ENDOF", 1) SP(ENDCASE, "ENDCASE", 1) SP(EXIT, "EXIT", 1) SP(RECURSE, "RECURSE", 1) \
 SP(PAREN, "(", 1) SP(BACKSLASH, "\\", 1) SP(DOTPAREN, ".(", 1) SP(DOTQ, ".\"", 1) \
 SP(SQ, "S\"", 1) SP(CQ, "C\"", 1) SP(ABORTQ, "ABORT\"", 1) SP(CHAR, "CHAR", 0) \
 SP(BCHAR, "[CHAR]", 1) SP(TICK, "'", 0) SP(BTICK, "[']", 1) SP(LITERAL, "LITERAL", 1) \
 SP(TWOLITERAL, "2LITERAL", 1) SP(LBRACKET, "[", 1) SP(RBRACKET, "]", 0) \
 SP(IMMEDIATE, "IMMEDIATE", 0) SP(POSTPONE, "POSTPONE", 1) SP(INCLUDE, "INCLUDE", 0) \
 SP(COMPILECOMMA, "COMPILE,", 0) SP(SLITERAL, "SLITERAL", 1) SP(ABORT, "ABORT", 0) \
 SP(DEFERSTORE, "DEFER!", 0) SP(DEFERFETCH, "DEFER@", 0) SP(BCOMPILE, "[COMPILE]", 1) \
 SP(TOBODY, ">BODY", 0) SP(UNSUPPORTED, "EVALUATE", 0) \
 SP(BFETCH, "B@", 1) SP(BSTORE, "B!", 1) SP(DIM, "DIM", 1) SP(BERASE, "BERASE", 1) \
 SP(FCONSTANT, "FCONSTANT", 0) SP(FVARIABLE, "FVARIABLE", 0) SP(FLITERAL, "FLITERAL", 1) \
 SP(FCOMMA, "F,", 0) SP(BIF, "[IF]", 1) SP(BELSE, "[ELSE]", 1) SP(BTHEN, "[THEN]", 1) \
 SP(BDEFINED, "[DEFINED]", 1) SP(BUNDEFINED, "[UNDEFINED]", 1) \
 SP(CODE, "CODE", 1) SP(ENDCODE, "END-CODE", 1)

typedef enum {
#define SP(id, name, imm) S_##id,
    SPECIAL_LIST
#undef SP
    S__COUNT
} Special;

enum { CF_ORIG, CF_DEST, CF_DO, CF_CASE, CF_OF, CF_COLON };

typedef struct {
    int kind;
    int label;          /* CF_ORIG/CF_DEST/CF_OF: label; CF_DO: start label; CF_CASE: end label */
    int label2;         /* CF_DO: exit label */
    int loop;           /* CF_DO: loop id */
    int rdepth;
    int rdepth0;        /* CF_ORIG: depth where the structure started (ELSE: at the IF) */
    int dead;           /* CF_ORIG: the path that jumps to this label ended (EXIT ...) */
    Loc loc;
} CfEntry;

#define DSTACK_MAX 1024

#define HRAM_BANKS 16                      /* the compile-time RAM of plain addresses: 1 MB at most */

typedef struct Compiler {
    Program *p;
    Lexer lx;
    VEC(char *) incdirs;
    /* dictionary: hash of the newest word for each name */
    Word *buckets[4096];
    Word *latest;           /* most recent named definition */
    Word *last_created;     /* most recent CREATE (for DOES>) */
    int in_prelude;
    /* compilation state */
    int state;              /* 0 interpret, 1 compile */
    Word *cur;              /* word being compiled */
    Def *def;
    Word *colon_word;       /* the : word (cur may be its DOES> part) */
    CfEntry cf[128];
    int ncf;
    int nifs;               /* [IF]s whose [THEN] is still to come */
    Loc if_loc;             /* where the last of them is */
    int unlooped;           /* UNLOOPs since the last label: I and J skip those loops */
    int dead;               /* the code being compiled cannot be reached (after EXIT ...) */
    int rdepth;
    Loc loc;                /* location of the current word */
    /* compile-time evaluator */
    Value ds[DSTACK_MAX];
    int dsp;
    int base;
    struct { unsigned long base; unsigned char *mem; } hram[HRAM_BANKS];   /* simulated machine
                               RAM for plain addresses at compile time: banks of 64 KB, made
                               when first used (hram_at) */
    int nhram;
    int eval_depth;
    Sym *fbcd[64];          /* --float bcd: the float stack at compile time (8-byte strings) */
    int nfbcd;
    int fstk;               /* the IEEE floats are on the float stack (lib/float/float-stack.fs
                             * is loaded): literals, FCONSTANT, FLITERAL go through (>F) */
} Compiler;

/* n bytes of the compile-time RAM at machine address a, or NULL when they cross a 64 KB
 * boundary or more than HRAM_BANKS banks would be used */
unsigned char *hram_at(Compiler *c, unsigned long a, int n);

void compiler_init(Compiler *c, Program *p);
void compiler_start(Compiler *c);          /* after cpu_select: the CPU's memory */
void compile_source(Compiler *c);           /* run the outer interpreter until the end of input */
Word *dict_find(Compiler *c, const char *name);
void compile_ref(Compiler *c, Word *w);     /* append a reference to w to the current definition */
void compile_lit(Compiler *c, Value v);
void special_run(Compiler *c, Special s, int compiling);
void float_mode_start(Compiler *c);         /* after lib/: the F words of --float */
Word *float_word(Compiler *c, const char *name);  /* an internal word of lib/float/, such as (>F) */
void fbcd_push(Compiler *c, Sym *s);        /* --float bcd at compile time */
Sym *fbcd_pop(Compiler *c);

/* eval.c */
extern FILE *eval_out;                      /* EMIT at compile time (default stderr) */
void eval_word(Compiler *c, Word *w);       /* execute w on the host */
void eval_prim(Compiler *c, Prim p);
void ds_push(Compiler *c, Value v);
Value ds_pop(Compiler *c);
void eval_store(Compiler *c, Value addr, Value x);   /* ! */
Value eval_fetch(Compiler *c, Value addr);           /* @ */
void eval_cstore(Compiler *c, Value addr, int x);
int eval_cfetch(Compiler *c, Value addr);
int data_here(Compiler *c);
void data_allot(Compiler *c, int n);
void data_comma(Compiler *c, Value v);
void data_align(Compiler *c);

#endif
