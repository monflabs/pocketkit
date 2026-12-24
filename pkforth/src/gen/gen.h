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
} AsmSyntax;

/* the longest label pkforth writes when the syntax sets no limit: a Forth name may be any
 * length, and an assembler takes a name of at most 255 characters (ASM_MAX_TEXT) */
#define GEN_MAX_LABEL 64

/* b emptied and set to s; returns b->s (a copy of a string kept while others are made) */
const char *gen_keep(Buf *b, const char *s);

/* ---------------------------------------------------------------- the output */

/* The state of a back end's output. A back end's own state starts with a Gen. */
typedef struct {
    Program *p;
    Analysis *an;
    const AsmSyntax *syn;
    Buf o;                  /* code */
    Buf *out;               /* where gen_ins() writes */
    Buf vars;               /* static cells */
    Word *w;
    const char *wl;         /* label of the word */
    int klab;               /* generated local labels */
    const char *last_file;
    int last_line;
    VEC(char *) labels;     /* every label assigned, for uniqueness */
} Gen;

void gen_ins(Gen *g, const char *fmt, ...);         /* an instruction line */
void gen_lab(Gen *g, const char *fmt, ...);         /* a label line */
int gen_newlab(Gen *g);                             /* a new local label number */
void gen_klabel(Gen *g, int k);                     /* local label k of the word: WL__kK */

const char *gen_word_label(Gen *g, Word *w);
const char *gen_area_label(Gen *g, DataArea *d);
const char *gen_str_label(Gen *g, Sym *s);
const char *gen_val_expr(Gen *g, Value v);          /* a value as an assembler expression */

/* source comments (--comments) and the Forth words behind each snippet (--comments code) */
void gen_source_comment(Gen *g, Loc loc);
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
   to the last jump back to it, each costed by cost() */
long lines_loop_cost(Lines *ls, const char *wl, int top, int (*cost)(const char *));
int gen_names_label(const char *text, const char *name);   /* text uses the label name */

void gen_data(Gen *g);                  /* the data areas the program reaches */
void gen_strings(Gen *g);               /* the strings it uses */
void gen_runtime(Gen *g);               /* the runtime routines g->o names, and theirs */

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

/* Per label of a word: loop starts and what their body does with the stack (loops.c). */
typedef struct {
    char *force1;           /* +LOOP labels, and loop starts whose body calls: keep the TOS in a register */
    char *loop;             /* loop starts (reached again by a backward branch) using the item under the TOS */
    char *zero;             /* loop starts whose body leaves the stack below alone */
    char *one;              /* loop starts whose body uses only the TOS below */
} LoopLabels;
void loop_labels(Def *d, LoopLabels *ll);
void loop_labels_free(LoopLabels *ll);

/* Strength reduction of cell loops is exact only while the address does not wrap around:
   loops that reg_ok() accepts and that run on an address get a test of their count, or are
   marked to run on the index. Returns noptr[]: per loop, 1 = run on the index. ctx is passed
   to reg_ok (the back end's state). */
char *guard_ptr_loops(Def *d, int size, int (*reg_ok)(Def *d, int i, void *ctx), void *ctx);

/* ---------------------------------------------------------------- the virtual stack */

/* The top cells of the data stack that are not in memory: a register (a back end's own
 * number), a constant, or a flag that only exists in the processor's flags (cc = the
 * condition for "true"), which can only be the top item. */
enum { IT_REG, IT_CONST, IT_COND };
typedef struct { int kind, r; Value v; const char *cc; } Item;

#define VS_MAX 12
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

#endif
