/* m68k.h - what the 68000 back end's files share: m68k_gen.c (the runtime model, the engine's
 * operations, the IR ops, words and the program), m68k_prim.c (the generic code of each
 * primitive) and m68k_opt.c (the specialised code, on the virtual stack). */
#ifndef M68K_H
#define M68K_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int reg;                    /* the data register of the index (D5, D4, D3), 0: its frame cell */
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
    int down;                   /* the body does not read the index: a count goes down to 0 */
    int dbf;                    /* the count, less 1, is a constant of 16 bits in reg: DBF */
    int areg;                   /* the address register for the address, or else for the limit */
    int calls;                  /* a routine is called in the loop: the limit has no register */
} MLoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame on SP */
    MLoop *loops;
    int areserved;              /* the address registers that loops hold (a bit mask) */
    signed char *rreg;          /* per IR op: the address register of the value of a >R, R@ or R>; 0: a cell;
                                   -1, at a >R: a routine is called while it is held, a cell */
    int rheld[5];               /* per address register: the >R whose value it holds, + 1 */
    int *rend;                  /* per >R: the last op that its value is held to */
    int again;                  /* a loop was found to call a routine: the word is made again */
} M;

#define ins(m, ...) gen_ins(&(m)->b, __VA_ARGS__)
#define lab(m, ...) gen_lab(&(m)->b, __VA_ARGS__)
#define val_expr(m, v) gen_val_expr(&(m)->b, v)

/* The virtual stack's registers are data registers, numbered as the processor numbers them:
 * D7 (the TOS), D6, D5, D4, D3 and D2. D0, D1, A0 and A1 are scratch for the code of one
 * operation. The engine's functions, on the 68000's state: */
#define TOS 7
#define get_free(m, avoid, keep) vg_get_free(&(m)->b, avoid, keep)
#define fill(m, k) vg_fill(&(m)->b, k)
#define materialize(m) vg_materialize(&(m)->b)
#define to_reg(m, d, r) vg_to_reg(&(m)->b, d, r)
#define own(m, d, r) vg_own(&(m)->b, d, r)
#define own_any(m, d) vg_own_any(&(m)->b, d)
#define flush(m) vg_flush(&(m)->b)
#define to_label(m, L) vg_to_label(&(m)->b, L)

/* an item that is a number (not an address) and its value */
static inline int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int32_t num(Item *it) { return (int32_t)cell_of(it->v.n); }

/* every back end is linked into pkforth: the 68000's own names, prefixed */
#define push_tos m68k_push_tos
#define pop_tos m68k_pop_tos
#define call m68k_call
#define newk m68k_newk
#define klabel m68k_klabel
#define bk m68k_bk
#define flag m68k_flag
#define slot_off m68k_slot_off
#define idx_off m68k_idx_off
#define lim_off m68k_lim_off
#define gen_prim m68k_gen_prim
#define inv_cc m68k_inv_cc
#define opnd m68k_opnd
#define v_prim m68k_v_prim
#define v_indexed m68k_v_indexed
#define v_cfetch_test m68k_v_cfetch_test
#define v_test_zero m68k_v_test_zero

/* m68k_prim.c: the generic code, on the canonical stack */
void push_tos(M *m);
void pop_tos(M *m);
void call(M *m, const char *rt);
int newk(M *m);
void klabel(M *m, int k);
void bk(M *m, const char *cc, int k);       /* a branch to the local label k */
void flag(M *m, const char *cc);            /* D7 = cc ? -1 : 0 */
int slot_off(int k);
int idx_off(M *m, int k);
int lim_off(M *m, int k);
void gen_prim(M *m, Prim p, Loc loc);

/* m68k_opt.c: the specialised code */
const char *inv_cc(const char *cc);
const char *opnd(M *m, Item *it);           /* an item as a source operand: dN or #value */
int v_prim(M *m, Prim p);
int v_test_zero(Gen *gb);
int v_indexed(M *m, Def *d, int i);         /* + or CELL+ and the @ or ! after it: 1 if done */
/* C@ and a byte test, the byte at ea: the ops after i that it consumed, or -1 */
int v_cfetch_test(M *m, Def *d, int i, const char *ea);

#endif
