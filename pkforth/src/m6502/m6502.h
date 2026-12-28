/* m6502.h - what the 6502 back end's files share: m6502_gen.c (the runtime model, the engine's
 * operations, the IR ops, words and the program), m6502_prim.c (the generic code of each
 * primitive) and m6502_opt.c (the specialised code, on the virtual stack). */
#ifndef M6502_H
#define M6502_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* per DO loop of the word being generated */
typedef struct {
    int lim_const;              /* the limit is a constant (lim): LOOP compares with it */
    Value lim;
    int reg;                    /* 1..3: the index in zero-page register zi<reg-1> (the limit in
                                   zk<reg-1>), 0: in its cells */
    int cdn;                    /* the loop never reads its index: its register or cell counts the
                                   turns, from minus their number up to 0 (1: two bytes, 2: a
                                   constant count of 1 to 256, the low byte alone) */
    int ptr;                    /* it reads its index only as base + I*scale: the register holds
                                   that address, and the limit base + limit*scale */
    Value base;
    int scale;
} SLoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    int frame;                  /* bytes of the word's frame, at zfp (0 with static cells) */
    int stat;                   /* its cells are static (w_NAME__f): the word is not recursive */
    SLoop *loops;
    char *noptr;                /* per loop: 1 = it runs on its index (guard_ptr_loops) */
    signed char *rzs;           /* per IR op: a >R, R@ or R> whose value is in zs0 (1) or zs1 (2) */
    int nzcc;                   /* the condition in the flags is on N or Z (else on C or V): a
                                   load changes N and Z, so a move between it and its branch
                                   keeps the flags on the processor's stack (php ... plp) */
} S;

#define ins(m, ...) gen_ins(&(m)->b, __VA_ARGS__)
#define lab(m, ...) gen_lab(&(m)->b, __VA_ARGS__)
#define val_expr(m, v) gen_val_expr(&(m)->b, v)

/* The virtual stack's registers are pairs of zero-page bytes, numbered 0..5: zr0 (the TOS) to
 * zr5, low byte first; an instruction reaches a register's byte as zrN or zrN+1, and its cell
 * through (zrN),Y. The zero page also holds the loop indexes zi0-zi2 and their limits
 * zk0-zk2, the >R values zs0-zs1, zfp (the frames of recursive words), zw (8 bytes) and zt (16 bytes), the scratch
 * of the code and of the runtime routines: m6502_gen.c's header defines them, from the
 * platform's zero_page. */
#define TOS 0
#define NREGS 6
/* An item may also be the index of a loop or a >R value where it is, zi0-zi2 or zs0-zs1, numbered
 * after the stack's: always reserved, so that the engine copies it before anything changes it. */
#define ZI 6
#define ZS 9
#define KEPT (31 << ZI)

#define rn m6502_rn
extern const char *rn[];                    /* "zr0" .. "zr5", "zi0" .. "zi2", "zs0", "zs1" */

/* every back end is linked into pkforth: the 6502's own names, prefixed */
#define push_tos m6502_push_tos
#define pop_tos m6502_pop_tos
#define call m6502_call
#define newk m6502_newk
#define klabel m6502_klabel
#define bk m6502_bk
#define slot_off m6502_slot_off
#define idx_off m6502_idx_off
#define cell_at m6502_cell_at
#define gen_prim m6502_gen_prim
#define inv_cc m6502_inv_cc
#define v_prim m6502_v_prim
#define v_test_zero m6502_v_test_zero
#define v_fetch_op m6502_v_fetch_op
#define cond m6502_cond
#define v_cfetch_test m6502_v_cfetch_test
#define byte_of m6502_byte_of
#define lda_item m6502_lda_item
#define aop m6502_aop

/* the engine's functions, on the 6502's state */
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

/* m6502_prim.c: the generic code, on the canonical stack */
void push_tos(S *m);                        /* %push 0 and %pop 0: expanded after the peephole pass */
void pop_tos(S *m);
void call(S *m, const char *rt);
int newk(S *m);
void klabel(S *m, int k);
void bk(S *m, const char *cc, int k);       /* a branch to the local label k (cc NULL: always) */
int slot_off(int k);                        /* the offset of >R cell k in the word's cells */
int idx_off(S *m, int k);                   /* of loop k's index (its limit 2 bytes after) */
const char *cell_at(S *m, int off);         /* with static cells: the address of the byte at off */
void gen_prim(S *m, Prim p, Loc loc);

/* m6502_gen.c */
const char *inv_cc(const char *cc);

/* m6502_opt.c: the specialised code */
const char *byte_of(S *m, Item *it, int hi);    /* a byte of an item, as an operand: "zr1+1", "#12" */
void lda_item(S *m, Item *it, int hi);          /* A = a byte of the item */
void aop(S *m, const char *op, Item *it, int hi);   /* A = A op a byte of the item (adc, sbc, cmp...) */
int v_prim(S *m, Prim p);
int v_fetch_op(S *m, Def *d, int i);        /* @ and + - AND OR XOR after it: 1 if done */
int v_test_zero(Gen *gb);
void cond(S *m, const char *cc);            /* the condition cc onto the stack */
int v_cfetch_test(S *m, Def *d, int i);     /* C@ and a byte test: the ops it consumed, or -1 */

#endif
