/* ez80.h - what the eZ80 back end's files share: ez80_gen.c (the runtime model, the engine's
 * operations, the IR ops, words and the program), ez80_prim.c (the generic code of each
 * primitive), ez80_opt.c (the specialised code, on the virtual stack) and ez80_peep.c (passes
 * over the finished lines). */
#ifndef EZ80_H
#define EZ80_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int in_bc;                  /* the index is in BC (an innermost loop whose body calls no word) */
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
    int in_iy;                  /* that address is in IY, and BC holds the count or the limit */
    int idx_iy;                 /* the index (or that address) is in IY, BC is free, the limit is a constant */
    int no_iy;                  /* neither can be: the body uses IY */
    int down;                   /* the body does not read the index: a count goes down to 0 */
    int count;                  /* the count is this constant, 1 to 65536: B, or C and B, hold it; else 0 */
} ELoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame on SP */
    ELoop *loops;
    int iy_ok;                  /* IY holds SP, the frame's base, here */
    char *iy_bad;               /* per label: reached by a path where IY does not hold it */
    int iy_changed;             /* a label was found to be one of them in this pass */
    int lab_pending;            /* the label being reached by falling through, or -1 */
    ELoop *iy_loop;             /* the open loop with its address in IY, or NULL */
    int again;                  /* that loop cannot have it: the word is made again */
    int frame_used;             /* the code reads or writes the frame */
} E;

#define ins(e, ...) gen_ins(&(e)->b, __VA_ARGS__)
#define lab(e, ...) gen_lab(&(e)->b, __VA_ARGS__)
#define val_expr(e, v) gen_val_expr(&(e)->b, v)

/* The virtual stack's registers: HL (the TOS), DE and BC, 24 bits each. A, IY and the memory
 * below IX are scratch for the code of one operation. */
enum { R_HL, R_DE, R_BC };

/* every back end is linked into pkforth: the eZ80's own names, prefixed */
#define rn ez80_rn
#define rl ez80_rl
#define rh ez80_rh
#define push_tos ez80_push_tos
#define pop_tos ez80_pop_tos
#define pop_de ez80_pop_de
#define drop_n ez80_drop_n
#define call ez80_call
#define test_hl ez80_test_hl
#define flag_from_z ez80_flag_from_z
#define negate_hl ez80_negate_hl
#define slot_off ez80_slot_off
#define idx_off ez80_idx_off
#define lim_off ez80_lim_off
#define gen_prim ez80_gen_prim
#define inv_cc ez80_inv_cc
#define jr_cc ez80_jr_cc
#define frame_base ez80_frame_base
#define iy_lost ez80_iy_lost
#define v_prim ez80_v_prim
#define v_test_zero ez80_v_test_zero
#define pair ez80_pair
#define v_cfetch_test ez80_v_cfetch_test
#define clear_reg ez80_clear_reg
#define stack_moves ez80_stack_moves
#define done_already ez80_done_already
#define short_jumps ez80_short_jumps

extern const char *rn[];                    /* "hl", "de", "bc" */
extern const char *rl[];                    /* their low bytes */
extern const char *rh[];                    /* and the bytes above these */

/* the engine's functions, on the eZ80's state */
#define get_free(e, avoid, keep) vg_get_free(&(e)->b, avoid, keep)
#define fill(e, k) vg_fill(&(e)->b, k)
#define materialize(e) vg_materialize(&(e)->b)
#define to_reg(e, d, r) vg_to_reg(&(e)->b, d, r)
#define own(e, d, r) vg_own(&(e)->b, d, r)
#define own_any(e, d) vg_own_any(&(e)->b, d)
#define flush(e) vg_flush(&(e)->b)
#define to_label(e, L) vg_to_label(&(e)->b, L)

static inline int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int32_t num(Item *it) { return (int32_t)cell_of(it->v.n); }

/* ez80_prim.c: the generic code, on the canonical stack */
void push_tos(E *e);
void pop_tos(E *e);
void pop_de(E *e);
void drop_n(E *e, int n);
void call(E *e, const char *rt);
void test_hl(E *e);                         /* Z = (HL == 0); HL and DE unchanged */
void flag_from_z(E *e, int true_if_z);
void negate_hl(E *e);
int slot_off(int k);
int idx_off(E *e, int k);
int lim_off(E *e, int k);
void gen_prim(E *e, Prim p, Loc loc);

/* ez80_gen.c */
const char *inv_cc(const char *cc);
int jr_cc(const char *cc);
void iy_lost(E *e);                         /* IY changed: no longer the frame's base */
void frame_base(E *e);                      /* IY = SP, unless it already is */

/* ez80_opt.c: the specialised code */
int v_prim(E *e, Prim p);
int v_test_zero(Gen *gb);
/* the item at depth dh in HL (owned: alone there), the one at depth ds in another register,
   which is returned; -1 if there is no room */
int pair(E *e, int dh, int ds, int owned);
/* C@ (at IR op i) and a byte test: the ops it consumed, or -1. at: the byte's address, as an
   operand, or NULL: the item on top is the address */
int v_cfetch_test(E *e, Def *d, int i, const char *at);
void clear_reg(E *e, int r);

/* ez80_peep.c: over a word's lines */
void stack_moves(Lines *ls);
void done_already(Lines *ls);
void short_jumps(Lines *ls);

#endif
