/* ir.h - the target-independent program representation.
 *
 * A program is a dictionary of Words. Colon definitions (and DOES> bodies) carry a Def:
 * a linear list of IR instructions with numbered labels. Structured control flow has
 * already been resolved by the front end into labels and branches; DO loops keep their
 * own instructions so that back ends can choose the loop representation.
 */
#ifndef IR_H
#define IR_H

#include "../util.h"
#include "../cell.h"
#include "prims.h"

struct Word;

/* ---- symbols and link-time values ---- */
typedef enum {
    SYM_DATA,   /* the data space built at compile time (VARIABLE, CREATE, VALUE, DEFER...) */
    SYM_WORD,   /* the code address (xt) of a word */
    SYM_STR,    /* a string literal */
    SYM_RT      /* a named runtime variable or routine (e.g. rt_base) */
} SymKind;

typedef struct Sym {
    SymKind kind;
    struct Word *word;          /* SYM_WORD */
    unsigned char *bytes;       /* SYM_STR */
    int len;                    /* SYM_STR */
    const char *name;           /* SYM_RT; also the label of SYM_STR once assigned */
    int id;
    int used;
} Sym;

/* A cell value. With sym == NULL it is a plain number; otherwise it is the address sym + n
 * (resolved by the assembler). */
typedef struct { int n; Sym *sym; } Value;

static inline Value val_num(int n) { Value v; v.n = cell_of(n); v.sym = NULL; return v; }
static inline Value val_addr(Sym *s, int off) { Value v; v.n = off; v.sym = s; return v; }

/* ---- IR ---- */
typedef enum {
    I_LIT,      /* push v */
    I_PRIM,     /* primitive a (Prim) */
    I_CALL,     /* call word w */
    I_LABEL,    /* label a */
    I_BRANCH,   /* jump to label a */
    I_0BRANCH,  /* pop flag; jump to label a if it is 0 */
    I_DO,       /* loop a: ( limit index -- ) start; b = 1 for ?DO, c = exit label */
    I_LOOP,     /* loop a: LOOP back to label b, exit label c */
    I_PLOOP,    /* loop a: +LOOP back to label b, exit label c */
    I_LEAVE,    /* leave loop a (jump to its exit label c) */
    I_UNLOOP,   /* discard loop a */
    I_LOOPI,    /* push the index of loop a (I, J, K) */
    I_RPUSH,    /* >R into return slot a */
    I_RPOP,     /* R> from return slot a */
    I_RFETCH,   /* R@ of return slot a */
    I_SLIT,     /* push string v (address) and length b */
    I_EXIT,     /* return from the word */
    I_BREAK,    /* BREAK-key check point (backward branches) */
    I_DOES,     /* compile time only: the rest of the definition is the DOES> part of word w */
    I_COMPILE,  /* compile time only: append "call w" (or its inline form) to the word being compiled */
    I_COMPLIT,  /* compile time only: pop x and compile it as a literal (LITERAL) */
    I_SPECIAL,  /* compile time only: run compiler word a (CREATE, CONSTANT, ...) when executed */
    I_NOP
} IrOp;

/* A word whose code is copied in place of a call (opt.c), and the one it was copied into: NULL
 * for the word being compiled. One for each copy, so that two in a row stay apart. */
typedef struct Inlined { struct Word *w; struct Inlined *up; } Inlined;

typedef struct {
    IrOp op;
    int a, b, c;
    Value v;
    struct Word *w;         /* I_CALL, I_COMPILE: the word; I_LIT: the CREATE word or VALUE whose address it is, or NULL */
    Loc loc;
    int ecol;               /* last source column folded into this op (same line), 0 = loc.col */
    Inlined *in;            /* the inlined word it comes from, for the comments, or NULL */
} Ir;

typedef struct Def {
    VEC(Ir) code;
    int nlabels;            /* labels are 0 .. nlabels-1 */
    int nslots;             /* return-stack cells used (>R, DO loops) */
    int rsplit;             /* the branches of an IF do their own R> (or >R) */
    int nloops;
    int *labpos;            /* label -> instruction index (built on demand) */
} Def;

/* ---- words ---- */
typedef enum {
    W_PRIM,     /* built-in primitive (prim) */
    W_COLON,    /* : definition (def) */
    W_CONST,    /* CONSTANT (val) */
    W_2CONST,   /* 2CONSTANT (val, val2) */
    W_CREATE,   /* VARIABLE / CREATE / BUFFER: (val = data address; does = DOES> word or NULL) */
    W_VALUE,    /* VALUE (val = address of the cell) */
    W_2VALUE,   /* 2VALUE */
    W_DEFER,    /* DEFER (val = address of its jump, then its action's address: cpu.h) */
    W_SPECIAL,  /* compiler word handled by the front end (IF, :, CREATE, ...) */
    W_CODE      /* a CODE ... END-CODE block (code, code_in, code_out): called (I_CALL) from the
                   word that holds it, its text is put in place of the call; or global code */
} WordKind;

typedef struct Word {
    char *name;
    WordKind kind;
    int immediate;
    int compile_only;
    Prim prim;              /* W_PRIM */
    int special;            /* W_SPECIAL code */
    Def *def;               /* W_COLON and DOES> bodies */
    Value val, val2;
    struct Word *does;      /* W_CREATE with DOES> */
    struct Word *next_same; /* older word with the same name */
    int id;
    int from_prelude;
    Loc loc;
    /* filled by the analyser and the back end */
    char *label;            /* asm label */
    char *cell_label;       /* W_DEFER: the label of its cell, when the word's is code apart from it */
    int reachable;
    int xt_taken;           /* used through ' ['] IS DEFER, so it must exist as a callable word */
    int recursive;          /* part of a call-graph cycle (may be re-entered) */
    int ncalls;             /* static call sites */
    int scc, lowlink, onstack; /* Tarjan */
    int fx_state, fx_min, fx_net, fx_peek;  /* stackfx.c: lowest depth, depth at exit, uses DEPTH/PICK/SP@ */
    int fx_throw;           /* stackfx.c: can throw (itself or a word it calls) */
    /* W_CODE: the assembly lines as written, the items the block takes and leaves, whether a
       line defines a label (the block must then appear once: its word is not inlined), its
       index in Program.codes, and whether it is global (outside definitions) */
    char *code;
    int code_in, code_out, code_labels, code_id, code_global;
} Word;

/* --float: the format of the floats and where they live */
enum {
    FM_F32,     /* IEEE 754 binary32, two cells on the data stack (the default) */
    FM_F32S,    /* IEEE 754 binary32 on a float stack (lib/float/float-stack.fs) */
    FM_BCD,     /* BASIC's 10-digit decimal numbers on a float stack, through the ROM (g850) */
    FM_F64,     /* IEEE 754 binary64, four cells on the data stack (lib/float/f64*.fs) */
    FM_F64S     /* IEEE 754 binary64 on a float stack (f64.fs, then float-stack.fs) */
};
/* the cells of an IEEE float (2 or 4, of 16 bits each), and whether it is on a float stack */
#define FMODE_CELLS(m) ((m) == FM_F64 || (m) == FM_F64S ? 4 : 2)
#define FMODE_STACK(m) ((m) == FM_F32S || (m) == FM_F64S)

/* --model, on the 8086 family: where the code and the data are */
enum {
    MODEL_TINY,     /* in one segment of 64 KB */
    MODEL_SMALL     /* in a segment each */
};

/* ---- the whole program ---- */
typedef struct {
    VEC(Word *) words;      /* every word ever defined, in definition order */
    Word *entry;
    VEC(Word *) codes;      /* the CODE blocks (W_CODE), by code_id: inline and global */
    /* compile-time data space (emitted as the data section) */
    unsigned char *dmem;    /* dcap bytes: twice the CPU's largest data space */
    int dcap;
    Sym **dreloc;           /* dreloc[off] = symbol of the cell stored at off, or NULL */
    int dsize;
    Sym *dsym;              /* SYM_DATA */
    VEC(Sym *) syms;
    /* options */
    int opt;                /* optimisation on */
    int brk_mode;           /* 0 none, 1 backward branches, 2 also calls */
    int opt_size;           /* --size: prefer smaller code (jp -> jr) */
    int comments;           /* source comments in the asm: 0 none, 1 lines, 2 lines + Forth code per snippet */
    int org;
    int dstack, rstack;
    int fmode;              /* --float: FM_F32, FM_F32S or FM_BCD */
    int fstack;             /* --fstack: numbers on the float stack (--float f32-stack or bcd) */
    const struct Platform *plat;    /* --target (platform.h) */
    int model;              /* --model: MODEL_TINY or MODEL_SMALL (8086) */
    int listing;
} Program;

Sym *sym_new(Program *p, SymKind k);
Sym *sym_rt(Program *p, const char *name);      /* named runtime symbol (unique per name) */
Sym *sym_word(Program *p, Word *w);             /* the xt symbol of a word (unique per word) */
Sym *sym_str(Program *p, const unsigned char *s, int len);

Def *def_new(void);
Ir *def_emit(Def *d, IrOp op, Loc loc);
int def_label(Def *d);
void ir_dump(FILE *f, Program *p, Word *w);
const char *ir_opname(IrOp op);

#endif
