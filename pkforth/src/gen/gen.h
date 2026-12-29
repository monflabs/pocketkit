/* gen.h - what every back end shares: the assembly text being written, labels, source
 * comments, data and strings, the runtime library linked routine by routine, the analyses
 * of the IR that do not depend on the processor (loops, the stack at labels) and the list
 * of items of the virtual stack. A back end (src/<cpu>/) chooses the instructions. */
#ifndef GEN_H
#define GEN_H

#include "../target.h"
#include "../platform.h"

/* ---------------------------------------------------------------- assembly syntax */

typedef struct {
    const char *byte_dir;       /* a list of bytes: "defb" */
    const char *cell_dir;       /* one cell: "defw" */
    const char *text_dir;       /* a string: "defm" */
    /* the runtime routines the program header defines itself (NULL-terminated) */
    const char *const *rt_builtin;
    /* whether the code of [s, e) can run off its end (its last instruction is not a
       return or an unconditional jump): the runtime linker then keeps the next routine */
    int (*falls_through)(const char *s, const char *e);
    /* the directive that aligns the next byte for code and cells ("even"), written before
       each data area, after the strings and before each runtime module; NULL when the
       processor needs no alignment */
    const char *align_dir;
    /* the longest label the processor's usual assembler takes (TASM: 32), 0: GEN_MAX_LABEL. A
       longer name is cut, so that the word's local labels (name__k12) fit too. */
    int max_label;
    /* the lines that begin the program's data and its code again, when the assembler keeps them
       apart (NULL: the data is written where it comes, after the code) */
    const char *data_section, *code_section;
} AsmSyntax;

/* the longest label pkforth writes when the syntax sets no limit: a Forth name may be any
 * length, and an assembler takes a name of at most 255 characters (ASM_MAX_TEXT) */
#define GEN_MAX_LABEL 64

/* b emptied and set to s; returns b->s (a copy of a string kept while others are made) */
const char *gen_keep(Buf *b, const char *s);

/* ---------------------------------------------------------------- the output */

/* Per label of a word: loop starts and what their body does with the stack (loops.c). */
typedef struct {
    char *force1;           /* +LOOP labels, and loop starts whose body calls: keep the TOS in a register */
    char *loop;             /* loop starts (reached again by a backward branch) using the item under the TOS */
    char *zero;             /* loop starts whose body leaves the stack below alone */
    char *one;              /* loop starts whose body uses only the TOS below */
    signed char *deep;      /* loop starts: how many items below its own the body uses (0..99) */
    char *single;           /* labels that one forward jump reaches, and no code before them falls into */
    char *late;             /* loop starts that no code reaches but the loop's test, at its end */
} LoopLabels;

/* The top cells of the data stack that are not in memory: a register (a back end's own
 * number), a constant, or a flag that only exists in the processor's flags (cc = the
 * condition for "true"), which can only be the top item. */
enum { IT_REG, IT_CONST, IT_COND };
typedef struct { int kind, r; Value v; const char *cc; } Item;

#define VS_MAX 12

/* the layout of the virtual stack at a label (vgen.c): k items in registers, r[0] the TOS's. At a
 * label with one jump to it and nothing else (ll.single), the n items as they are at the jump. */
#define LAY_MAX 8
typedef struct { int set, k, r[LAY_MAX], exact, n; Item items[VS_MAX]; } Layout;

/* Gen.lay_want: as usual; all in memory; the TOS alone in its register, or in the second item's;
 * two items, each in the other's register */
enum { LAY_USUAL, LAY_NONE, LAY_TOS, LAY_TOS2, LAY_SWAPPED, LAY_WAYS };

typedef struct VOps VOps;

/* The state of a back end's output. A back end's own state starts with a Gen. */
typedef struct Gen {
    Program *p;
    Analysis *an;
    const AsmSyntax *syn;
    Buf o;                  /* code */
    Buf *out;               /* where gen_ins() writes */
    Buf vars;               /* static cells */
    Word *w;
    const char *wl;         /* label of the word */
    int klab;               /* generated local labels */
    VEC(char *) labels;     /* every label assigned, for uniqueness */
    /* the optimising code generator (vgen.c), for a back end that uses it: */
    const VOps *vops;       /* the processor's operations */
    int reserved;           /* registers not available to the stack (a loop index...) */
    int skip_ops;           /* IR ops after the current one that its code consumed */
    Layout *lay;            /* per label: its stack layout */
    /* A back end whose loads change the flags (or that has few registers) sets this array (an entry per label, zeroed) and
       makes the word again while vg_body sets late_again: a loop start that only the loop's test
       jumps to (ll.late) then takes no more items than the test has at hand, so that nothing is
       loaded between the test and its jump. An entry is that number + 1. */
    signed char *late_k;
    int late_again;
    /* A back end that makes a word in several ways to compare them sets this array (an entry per
       label, or NULL): the layout it wants at a loop start, LAY_... below, instead of the usual */
    const signed char *lay_want;
    LoopLabels ll;          /* force1, loop, zero, one */
    int dead;               /* the code here cannot be reached by falling through */
    int flags_live;         /* > 0: the flags hold a condition that a branch will test, so the
                               moves the engine asks for must leave them alone */
} Gen;

void gen_ins(Gen *g, const char *fmt, ...);         /* an instruction line */
void gen_lab(Gen *g, const char *fmt, ...);         /* a label line */
int gen_newlab(Gen *g);                             /* a new local label number */
void gen_klabel(Gen *g, int k);                     /* local label k of the word: WL__kK */

const char *gen_word_label(Gen *g, Word *w);
const char *gen_area_label(Gen *g, DataArea *d);
const char *gen_defer_label(Gen *g, Word *w);           /* the cell of a DEFER (defer_oplen 0 in cpu.h) */
const char *gen_str_label(Gen *g, Sym *s);
const char *gen_val_expr(Gen *g, Value v);          /* a value as an assembler expression */

/* source comments (--comments) and the Forth words behind each snippet (--comments code) */
void gen_source_start(Gen *g);                      /* a word's body begins */
void gen_source_comment(Gen *g, Ir *x);             /* x's source line, printed with the next code */
void gen_source_flush(Gen *g, Buf *out, Inlined *in);   /* code from `in` follows */
void gen_source_end(Buf *out);                      /* the body ends */
const char *gen_legend(Program *p);                 /* what the comments mean, for the file's header */
void gen_word_header(Buf *out, Word *w, const char *note);  /* "; ---- NAME   (file)   [note]" */
void gen_code_note(Gen *g, Ir *x);
void gen_code_note_flush(Buf *out);
void gen_notes_reset(void);
int gen_notes_pending(void);
const char *gen_base_name(const char *path);

/* lines of assembly, for the peephole passes */
typedef VEC(char *) Lines;
void lines_split(const char *s, Lines *ls);
void lines_set(Lines *ls, int i, const char *t);
void lines_free(Lines *ls);
int lines_next_code(Lines *ls, int i);
static inline int line_is_code(const char *l) { return l[0] == ' '; }
static inline const char *line_op(const char *l) { while (*l == ' ') l++; return l; }
static inline void line_kill(Lines *ls, int i) { ls->a[i][0] = 0; }
/* the cost of one turn of the loop whose top label is WL__top: the lines from that label
   to the last jump back to it, each costed by cost(), and half as much in an IF or an ELSE */
long lines_loop_cost(Lines *ls, const char *wl, int top, int (*cost)(const char *));
int gen_names_label(const char *text, const char *name);   /* text uses the label name */

void gen_data(Gen *g);                  /* the data areas the program reaches */
void gen_strings(Gen *g);               /* the strings it uses */
void gen_runtime(Gen *g);               /* the CODE blocks, then the runtime routines g->o names, and theirs */

/* ---------------------------------------------------------------- analyses of the IR */

/* Is the second item at IR op i (an OR or AND) certainly a flag, -1 or 0? */
int below_is_flag(Def *d, int i);
/* Strength reduction: at j (an I_LOOPI), is I used as base + I*scale with a constant base?
   0 if not; 1 (base after I) or 2 (base before I), with the number of ops after j used. */
int ptr_use(Def *d, int j, Value *base, int *scale, int *used);
/* the DO loop at i can run on base + I*scale: every I of it has that form, with the same
   base and scale (*base and *scale are written) */
int ptr_loop(Def *d, int i, Value *base, int *scale);
int loop_uses_i(Def *d, int i);         /* the DO loop at i reads its index */
int loop_end(Def *d, int i);            /* the LOOP of the DO at i, or -1 */
int body_reach(Def *d, int a, int b);

/* does the program's text name this (a variable of the start code that few programs need)? */
int gen_names(Gen *g, const char *name);
/* The order of the code of a word: the test of a WHILE loop at its end, a jump to the end after a call */
void shape_code(Def *d);
void loop_labels(Def *d, LoopLabels *ll);
void loop_labels_free(LoopLabels *ll);

/* Strength reduction of cell loops is exact only while the address does not wrap around:
   loops that reg_ok() accepts and that run on an address get a test of their count, or are
   marked to run on the index. Returns noptr[]: per loop, 1 = run on the index. ctx is passed
   to reg_ok (the back end's state). */
char *guard_ptr_loops(Def *d, int size, int (*reg_ok)(Def *d, int i, void *ctx), void *ctx);
/* the same, then the loops themselves turned, in the IR, into loops on the address: the step that
   LOOP adds, per loop, or 0 for a loop on its index */
int *ptr_loops(Def *d, int size, int (*reg_ok)(Def *d, int i, void *ctx), void *ctx);
/* the >R at i has its value's last use at end: the last op it must be held to, which a jump back to
 * between them, from behind end, puts later */
int held_to(Def *d, int i, int end);
/* the uses (R@ R>) of the slot of the >R at i, from i to end, are those of its value and of no other */
int held_alone(Def *d, int i, int end);

/* ---------------------------------------------------------------- the virtual stack */

extern Item vs[VS_MAX];
extern int nvs;

static inline Item *top(int d) { return &vs[nvs - 1 - d]; }
int refs(int r);                        /* the items held in register r */
/* the first of order[0..n) not in avoid and holding no item, or -1 */
int vs_free_reg(const int *order, int n, int avoid);
void vpush_reg(int r);
void vpush_const(Value v);
void vpush_cond(const char *cc);
static inline void vdrop(void) { nvs--; }

/* ---------------------------------------------------------------- the optimising generator */

/* vgen.c: code generation on the virtual stack, for any processor. The top items of the data
 * stack stay in registers, as constants or as a condition in the flags; an operation works on
 * them where they are, and the stack goes to memory only when something needs it there. At a
 * label the stack has one layout (0, 1 or 2 items in registers) that every path matches. The
 * processor's instructions come from its VOps; its specialised operations are its own, built
 * on the functions below. */
struct VOps {
    int tos;                    /* the TOS register of the canonical stack, and of a label's layout */
    int second;                 /* the second item's register in a layout of 2 */
    const int *order;           /* the registers that hold items, in order of preference */
    int norder;
    /* The moves (push, pop, push_const, drop_mem, mov, xchg, ld_const) must leave the flags
       alone while g->flags_live > 0: between a comparison and its branch, and while a condition
       is turned into a value. */
    void (*push)(Gen *g, int r);                    /* the item in r onto the memory stack */
    void (*pop)(Gen *g, int r);                     /* the top memory cell into r */
    void (*push_const)(Gen *g, Value v, int f);     /* v onto the memory stack; f: a free register, or -1 */
    void (*drop_mem)(Gen *g);                       /* the top memory cell, dropped */
    void (*mov)(Gen *g, int dst, int src);          /* dst = src */
    /* exchange registers a and b in one instruction: 1 if it did, 0 if it cannot (may be NULL) */
    int (*xchg)(Gen *g, int a, int b);
    void (*ld_const)(Gen *g, int r, Value v);       /* r = v */
    void (*cond_to_reg)(Gen *g, const char *cc, int r);     /* r = cc ? -1 : 0 */
    const char *(*inv_cc)(const char *cc);          /* the opposite condition */
    /* the flags tell whether the top item is zero (zero_cc true), the item consumed; 0 when the
       item is not in a form it takes (the engine then makes the stack canonical and asks again) */
    int (*test_zero)(Gen *g);
    const char *zero_cc;
    void (*jump)(Gen *g, const char *cc, int L);    /* to the word's label L; cc NULL: always */
    void (*call)(Gen *g, Word *w);
    int (*tail_ok)(Gen *g, Def *d, int i);          /* CALL ; EXIT at i can be a jump (MARK_TAIL) */
    void (*ir)(Gen *g, Def *d, int i);              /* the IR ops the engine leaves to the back end */
    void (*op_start)(Gen *g, Def *d, int i);        /* before each IR op, any; may be NULL */
    /* registers for the third, fourth... items of a loop start's layout, when the loop's body
       uses them (NULL, 0: at most 2 items in registers at a label) */
    const int *more;
    int nmore;
    /* 1: the item under one that needs a register is not sent to memory for it (the generic
       code of the operation is then the better choice) */
    int keep_below;
    /* 1: a label that is no loop start takes the layout's items in the registers where the first
       path has them, not in their usual ones, and one with a single jump to it takes the items as
       they are at the jump. 2: only the latter, and with --size only when the TOS is in its register,
       which 0 always asks */
    int free_layouts;
    /* 1: 2@ works on the items where they are; 0: it takes the canonical stack, as a call does */
    int own_2fetch;
    /* 1: an operation can take an operand from the data stack's memory as it is; 0: its operands
       are in registers */
    int mem_operands;
};

/* markers in a word's generated body, which the back end expands once it knows its prologue */
#define MARK_EXIT "\001EXIT"
#define MARK_TAIL "\001TAIL "
/* An inline CODE block, a code line of its own ("        %code N", N its code_id): the
 * peephole passes take it for an instruction they do not know, which may read and change any
 * register, the flags and memory; gen_code_blocks() puts the block's lines in its place. */
#define MARK_CODE "%code "
void gen_code_blocks(Gen *g);           /* the CODE blocks: inline ones in place, then the global ones */

int vg_free_reg(Gen *g, int avoid);         /* a free register (not in the bit mask avoid), or -1 */
int vg_get_free(Gen *g, int avoid, int keep);   /* the same, spilling bottom items while more than keep */
void vg_spill_bottom(Gen *g);               /* the bottom item to memory */
int vg_fill(Gen *g, int k);                 /* memory cells into registers until k items are virtual */
void vg_materialize(Gen *g);                /* a condition on top into a -1/0 value */
int vg_to_reg(Gen *g, int d, int r);        /* the item at depth d into register r */
int vg_own(Gen *g, int d, int r);           /* the same, and no other item uses r */
int vg_own_any(Gen *g, int d);              /* the item at depth d alone in some register: which */
void vg_flush(Gen *g);                      /* the canonical stack: TOS in vops->tos, the rest in memory */
void vg_to_label(Gen *g, int L);            /* the stack in label L's layout (fixing it, on the first path) */
int vg_fold(Prim p);                        /* p on constant operands, folded: 1 if done */
int vg_stackop(Gen *g, Prim p);
/* D0= and D0< (*p) on the virtual stack: 2, D0= of two registers is left to do; 1, the test *p
 * (0= or 0<) of the item on top is; 3, done; 0, nothing done */
int vg_dtest(Gen *g, Prim *p);             /* DUP DROP SWAP OVER NIP TUCK ROT -ROT 2DUP 2DROP */
/* the code of word d's IR into body, op by op (vops->ir for the processor's own) */
void vg_body(Gen *g, Def *d, Buf *body);

#endif
