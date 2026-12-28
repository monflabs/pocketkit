/* hd61700.h - what the HD61700 back end's files share: hd61700_gen.c (the runtime model, the
 * engine's operations, the IR ops, words and the program), hd61700_prim.c (the code of each
 * primitive, on the virtual stack) and hd61700_peep.c (the peephole passes). */
#ifndef HD61700_H
#define HD61700_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* A cell of the word that stays in place: a >R cell, a loop's index or its limit. It is in a
 * main register, or in the word's frame on SS. */
typedef struct {
    long weight;                /* how often the code uses it: 0, it needs no place */
    int reg;                    /* the register (its low byte), or -1 */
    int off;                    /* reg -1: its offset from SS, or -1: it is the constant k */
    int known;                  /* it always holds k, a loop's constant limit: it needs no frame */
    Value k;
    int from, to;               /* the IR ops between which it is in use: another may have its
                                   register before and after */
} HCell;

typedef struct {
    int down;                   /* the body does not read the index: a count goes down to 0 */
    int step;                   /* the loop runs on an address: what LOOP adds; else 0 */
} HLoop;

typedef struct {
    Gen b;                      /* the output and the engine's state (src/gen/gen.h) */
    Def *d;
    HCell *cells;               /* the >R cells, then the index and the limit of each loop */
    HLoop *loops;
    int saved;                  /* the cells in $20 and up, which the word saves */
    int frame;                  /* bytes of the word's frame on SS */
    int ix_ok;                  /* IX holds the address ix */
    Value ix;
    /* per label: what IX holds there when only the test at a loop's end jumps to it (b.ll.late).
       It is known once the test is made: the word is then made again */
    struct LateIx { int state; Value ix; } *late;      /* state: 1 known, -1 not to be relied on */
    int again;
} H;

/* The registers: cells in pairs, named by the low byte's. The virtual stack's are $0 (the TOS) to
 * $10; T0 and T1 are for the code of one operation. */
enum { TOS = 0, T0 = 12, T1 = 14, LEAF0 = 16, SAVED0 = 20, ONE = 30 /* $30, $31: the cell 1 */ };
#define ZERO 31                 /* the byte 0 */
#define BIT(r) (1 << (r))
#define NSAVED 5                /* $20 to $29 */

/* every back end is linked into pkforth: this one's own names, prefixed */
#define ins(g, ...) gen_ins(&(g)->b, __VA_ARGS__)
#define val_expr(g, v) gen_val_expr(&(g)->b, v)
#define newk hd61700_newk
#define klabel hd61700_klabel
#define jk hd61700_jk
#define ld_const hd61700_ld_const
#define add_n hd61700_add_n
#define item_reg hd61700_item_reg
#define set_flag hd61700_set_flag
#define inv_cc hd61700_inv_cc
#define canon hd61700_canon
#define gen_prim hd61700_gen_prim
#define v_test_zero hd61700_test_zero
#define peephole hd61700_peephole
#define keep_constants hd61700_keep_constants
#define is_cell(r) ((r) >= LEAF0 && (r) < ONE)

/* hd61700_prim.c */
int newk(H *g);
void klabel(H *g, int k);
void jk(H *g, const char *cc, int k);           /* a jump to the local label k */
void ld_const(H *g, int r, Value v);            /* register r = v; the flags stay */
void add_n(H *g, int r, int n);                 /* register r += n */
int item_reg(H *g, Item *it, int t);            /* the register that holds the item; a constant goes into t */
void set_flag(Gen *g, const char *cc, int r);   /* register r = cc ? -1 : 0 */
const char *inv_cc(const char *cc);
void canon(H *g, int n);                        /* the top n items in $0, $2, $4..., the others in memory */
int v_test_zero(Gen *gb);
void gen_prim(H *g, Def *d, int i);             /* the primitive at IR op i */

/* hd61700_peep.c */
void peephole(Lines *ls);
int keep_constants(H *g, Lines *ls, int next, Buf *load);   /* constants of loops in the registers from next */

#endif
