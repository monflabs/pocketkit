/* m6809.h - what the 6809 back end's files share: m6809_gen.c (the runtime model, the engine's
 * operations, the IR ops, words and the program), m6809_prim.c (the generic code of each
 * primitive), m6809_opt.c (the specialised code, on the virtual stack) and m6809_peep.c (the
 * peephole passes). */
#ifndef M6809_H
#define M6809_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int reg;                    /* the index is in Y, not in its frame cell */
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
    int down;                   /* the body does not read the index: a count goes down to 0 */
    int byte;                   /* ... in one byte of the frame: a constant count up to 256 */
} NLoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame on S */
    int *cell;                  /* the place in the frame of each >R slot, loop index and limit: only
                                   those that the code uses have one */
    char *used;                 /* per place: the code uses it */
    int pushed;                 /* bytes on S under which the frame is now */
    NLoop *loops;
    int *rend;                  /* per IR op, a >R whose value is held in Y: the op of its last use + 1 */
    signed char *want;          /* per label: the layout tried at a loop start (Gen.lay_want) */
    int no_hold;                /* tried: no >R value in Y */
    int keep_copies;            /* tried: a value in D that addresses memory stays there too */
    int copy_over;              /* tried: OVER copies an item in memory and leaves it there */
    int rheld;                  /* the >R whose value is in Y now: its op + 1 */
} N;

#define ins(g, ...) gen_ins(&(g)->b, __VA_ARGS__)
#define val_expr(g, v) gen_val_expr(&(g)->b, v)

/* The virtual stack's registers: D (the TOS, and the only one with arithmetic), X and Y (which
 * address memory, and add constants or D). U and S are the stacks' pointers. */
enum { D, X, Y, U, S };
#define TOS D
#define BIT(r) (1 << (r))
extern const char *const m6809_reg[5];
#define rn(r) m6809_reg[r]

/* an operand of an instruction, beside its register */
enum {
    M_IMM,                      /* the constant v */
    M_ABS,                      /* the cell or byte at the address v */
    M_IDX,                      /* at v + r */
    M_DX,                       /* at D + r */
    M_POP,                      /* the top cell of the data stack in memory, popped */
    M_ZW                        /* the scratch cell zw */
};
typedef struct { int kind, r; Value v; } Mem;

#define get_free(g, avoid, keep) vg_get_free(&(g)->b, avoid, keep)
#define fill(g, k) vg_fill(&(g)->b, k)
#define materialize(g) vg_materialize(&(g)->b)
#define to_reg(g, d, r) vg_to_reg(&(g)->b, d, r)
#define own(g, d, r) vg_own(&(g)->b, d, r)
#define own_any(g, d) vg_own_any(&(g)->b, d)
#define flush(g) vg_flush(&(g)->b)
#define to_label(g, L) vg_to_label(&(g)->b, L)

/* an item that is a number (not an address) and its value */
static inline int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int num(Item *it) { return (int)cell_of(it->v.n); }

/* every back end is linked into pkforth: the 6809's own names, prefixed */
#define push_tos m6809_push_tos
#define pop_tos m6809_pop_tos
#define call m6809_call
#define newk m6809_newk
#define klabel m6809_klabel
#define jk m6809_jk
#define flag m6809_flag
#define slot_off m6809_slot_off
#define idx_off m6809_idx_off
#define lim_off m6809_lim_off
#define frame_cell m6809_frame_cell
#define gen_prim m6809_gen_prim
#define inv_cc m6809_inv_cc
#define v_prim m6809_v_prim
#define v_test_zero m6809_v_test_zero
#define v_loop_index m6809_v_loop_index
#define v_minus m6809_v_minus
#define v_fetch_cell m6809_v_fetch_cell
#define v_store_cell m6809_v_store_cell
#define negate_d m6809_negate_d
#define set_flag m6809_set_flag
#define peephole m6809_peephole

/* m6809_prim.c: the generic code, on the canonical stack. Moves between a register and the top of
 * the data stack in memory are the lines "%push R", "%pop R" and "%drop", which the peephole
 * pass turns into instructions ("%pushf", "%popf", "%dropf" when the flags must survive). */
void push_tos(N *g);
void pop_tos(N *g);
void call(N *g, const char *rt);
int newk(N *g);
void klabel(N *g, int k);
void jk(N *g, const char *cc, int k);       /* a jump to the local label k; cc NULL: always */
void set_flag(Gen *g, const char *cc, int r);   /* register r = cc ? -1 : 0 */
void flag(N *g, const char *cc);            /* D = cc ? -1 : 0 */
void negate_d(N *g);                        /* D = -D */
int slot_off(N *g, int k);          /* a cell of the frame: its offset from S */
int idx_off(N *g, int k);
int lim_off(N *g, int k);
const char *frame_cell(N *g, int off);      /* a cell of the frame as an operand, "off,s" */
void gen_prim(N *g, Prim p, Loc loc);

/* m6809_opt.c: the specialised code */
const char *inv_cc(const char *cc);
int v_prim(N *g, Def *d, int i);
int v_test_zero(Gen *gb);
int v_minus(N *g);                          /* limit index - , for a loop's count */
int v_loop_index(N *g, Def *d, int i);      /* I of the loop whose index is Y */
int v_fetch_cell(N *g, Def *d, int i, int off);     /* the frame's cell at off, as @ at the IR op i would; the ops it took */
void v_store_cell(N *g, const char *cell);  /* the item on top into a cell, and drop it */

/* m6809_peep.c */
void peephole(Lines *ls);
long long m6809_cost(Lines *ls, const char *wl, int size);    /* what the code costs, to compare two ways */

#endif
