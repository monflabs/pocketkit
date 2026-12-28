/* lh5801.h - what the LH5801 back end's files share: lh5801_gen.c (the runtime model, the
 * engine's operations, the IR ops, words and the program), lh5801_prim.c (the generic code of
 * each primitive) and lh5801_opt.c (the specialised code, on the virtual stack). */
#ifndef LH5801_H
#define LH5801_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
    int count;                  /* a constant count, 1 to 65536, in two bytes that go down; else 0 */
    int in_x;                   /* that address is in X, not in its cell */
    int no_x;                   /* it cannot be: the body changes X */
    size_t start;               /* in_x: where the code of DO starts in the word's, */
    int x_lines;                /* and the lines from there that may change X: they put it back */
} LLoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame on S (0 with static cells) */
    int stat;                   /* its cells are static (w_NAME__f): the word is not recursive */
    LLoop *loops;
    Buf *body;                  /* the word's code so far (b.out: that of the IR op being made) */
    int again;                  /* a loop cannot have its address in X: the word is made again */
    int zcc;                    /* the condition in the flags is on Z (else on C): LDA changes Z */
} L;

#define ins(m, ...) gen_ins(&(m)->b, __VA_ARGS__)
#define lab(m, ...) gen_lab(&(m)->b, __VA_ARGS__)
#define val_expr(m, v) gen_val_expr(&(m)->b, v)

/* The virtual stack's registers: Y (the TOS) and X, which is also the only register that the
 * code of an operation can use as a pointer (lh_need_x moves the stack's items out of it). */
enum { R_Y, R_X };

/* every back end is linked into pkforth: the LH5801's own names, prefixed */
#define rn lh_rn
#define push_tos lh_push_tos
#define pop_tos lh_pop_tos
#define call lh_call
#define newk lh_newk
#define klabel lh_klabel
#define frame_x lh_frame_x
#define cell_at lh_cell_at
#define slot_off lh_slot_off
#define idx_off lh_idx_off
#define addr_halves lh_addr_halves
#define y_from_x lh_y_from_x
#define gen_prim lh_gen_prim
#define inv_cc lh_inv_cc
#define need_x lh_need_x
#define v_prim lh_v_prim
#define v_test_zero lh_v_test_zero
#define cond lh_cond
#define v_cfetch_test lh_v_cfetch_test

extern const char *rn[];                    /* "Y", "X" */

/* the engine's functions, on the LH5801's state */
#define get_free(m, avoid, keep) vg_get_free(&(m)->b, avoid, keep)
#define fill(m, k) vg_fill(&(m)->b, k)
#define materialize(m) vg_materialize(&(m)->b)
#define to_reg(m, d, r) vg_to_reg(&(m)->b, d, r)
#define own(m, d, r) vg_own(&(m)->b, d, r)
#define own_any(m, d) vg_own_any(&(m)->b, d)
#define flush(m) vg_flush(&(m)->b)
#define to_label(m, Lb) vg_to_label(&(m)->b, Lb)

static inline int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int32_t num(Item *it) { return (int32_t)cell_of(it->v.n); }

/* lh5801_prim.c: the generic code, on the canonical stack */
void push_tos(L *m);                        /* %push and %pop: expanded after the peephole pass */
void pop_tos(L *m);
void call(L *m, const char *rt);
int newk(L *m);
void klabel(L *m, int k);
void frame_x(L *m, int off);                /* X = the address of the frame byte at offset off */
const char *cell_at(L *m, int off);         /* with static cells: the address of the byte at off */
int slot_off(int k);
int idx_off(L *m, int k);
void addr_halves(L *m, const char *r, const char *e);
void y_from_x(L *m);
void gen_prim(L *m, Prim p, Loc loc);

/* lh5801_gen.c */
const char *inv_cc(const char *cc);
void need_x(L *m);                          /* no item of the stack in X */

/* lh5801_opt.c: the specialised code */
int v_prim(L *m, Prim p);
int v_test_zero(Gen *gb);
void cond(L *m, const char *cc);            /* the condition cc onto the stack */
int v_cfetch_test(L *m, Def *d, int i);     /* C@ and a byte test: the ops it consumed, or -1 */

/* lh5801_peep.c */
#define peephole lh5801_peephole
void peephole(Lines *ls);

#endif
