/* i86.h - what the 8086 back end's files share: i86_gen.c (the runtime model, the engine's
 * operations, the IR ops, words and the program), i86_prim.c (the generic code of each
 * primitive), i86_opt.c (the specialised code, on the virtual stack) and i86_peep.c (the
 * peephole passes). */
#ifndef I86_H
#define I86_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int reg;                    /* the index is in DI, not in its frame cell */
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
    int down;                   /* the body does not read the index: a count goes down to 0 */
} ILoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame on SP */
    int bp_ok;                  /* BP = SP: the frame's cells are at [bp+n] */
    ILoop *loops;
} I;

#define ins(g, ...) gen_ins(&(g)->b, __VA_ARGS__)
#define val_expr(g, v) gen_val_expr(&(g)->b, v)

/* The registers, numbered as the processor numbers them. The virtual stack's are BX (the TOS),
 * CX, DX and DI; AX is scratch for the code of one operation, and BP too, except that it keeps
 * the frame's address while it can. */
enum { AX, CX, DX, BX, SP, BP, SI, DI };
#define TOS BX
#define BIT(r) (1 << (r))
extern const char *const i86_r16[8];

#define get_free(g, avoid, keep) vg_get_free(&(g)->b, avoid, keep)
#define fill(g, k) vg_fill(&(g)->b, k)
#define materialize(g) vg_materialize(&(g)->b)
#define to_reg(g, d, r) vg_to_reg(&(g)->b, d, r)
#define own_any(g, d) vg_own_any(&(g)->b, d)
#define flush(g) vg_flush(&(g)->b)
#define to_label(g, L) vg_to_label(&(g)->b, L)

/* the processor has the 80186's instructions */
static inline int is186(void) { return cpu->level >= 1; }
/* an item that is a number (not an address) and its value */
static inline int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int num(Item *it) { return (int)cell_of(it->v.n); }

/* every back end is linked into pkforth: the 8086's own names, prefixed */
#define push_tos i86_push_tos
#define pop_tos i86_pop_tos
#define call i86_call
#define newk i86_newk
#define klabel i86_klabel
#define jk i86_jk
#define flag i86_flag
#define slot_off i86_slot_off
#define idx_off i86_idx_off
#define lim_off i86_lim_off
#define frame_cell i86_frame_cell
#define gen_prim i86_gen_prim
#define inv_cc i86_inv_cc
#define opnd i86_opnd
#define v_prim i86_v_prim
#define v_test_zero i86_v_test_zero
#define v_loop_index i86_v_loop_index
#define v_minus i86_v_minus
#define shift_k i86_shift_k
#define set_flag i86_set_flag
#define peephole i86_peephole

/* i86_prim.c: the generic code, on the canonical stack. Moves between a register and the top of
 * the data stack in memory are the lines "%push R", "%pop R" and "%drop", which the peephole
 * pass turns into instructions ("%pushf", "%popf", "%dropf" when the flags must survive). */
void push_tos(I *g);
void pop_tos(I *g);
void call(I *g, const char *rt);
int newk(I *g);
void klabel(I *g, int k);
void jk(I *g, const char *cc, int k);       /* a jump to the local label k */
void set_flag(Gen *g, const char *cc, int r);   /* register r = cc ? -1 : 0 */
void flag(I *g, const char *cc);            /* BX = cc ? -1 : 0 */
int slot_off(int k);
int idx_off(I *g, int k);
int lim_off(I *g, int k);
const char *frame_cell(I *g, int off);      /* a cell of the frame as an operand, [bp+off] */
void gen_prim(I *g, Prim p, Loc loc);

/* i86_opt.c: the specialised code */
const char *inv_cc(const char *cc);
const char *opnd(I *g, Item *it);           /* an item as a source operand: a register or a constant */
int v_prim(I *g, Def *d, int i);
int v_test_zero(Gen *gb);
int v_minus(I *g);                          /* limit index - , for a loop's count */
int v_loop_index(I *g, Def *d, int i);      /* I of the loop whose index is DI */
void shift_k(I *g, const char *op, int r, int k);   /* r shifted by k (1..15): shl, shr or sar */

/* i86_peep.c */
void peephole(Lines *ls);

#endif
