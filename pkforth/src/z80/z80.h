/* z80.h - what the Z80 back end's files share: z80_gen.c (the runtime model, word
 * assembly, the program), z80_prim.c, z80_vstack.c, z80_arith.c, z80_mem.c, z80_ir.c and
 * z80_peep.c. */
#ifndef Z80_H
#define Z80_H

#include "../gen/gen.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* C_KEEP: the return address stays where CALL put it, on the data stack, under everything
 * the word pushes; the word ends with RET. Only for words whose stack effect is known, that
 * leave the depth unchanged, never take more than the TOS (HL) from the caller, and do not
 * look at the stack by position (DEPTH, PICK ...) and cannot throw, themselves or in the
 * words they call: THROW restores SP and finds the cells the xt changed at their places in
 * memory (rt/z80/catch.asm), which a return address in between would shift. */
enum { C_LEAF, C_IX, C_STATIC, C_RSTACK, C_KEEP };

typedef struct {
    int lim_const; Value lim;
    int in_bc;          /* index in BC */
    int countdown;      /* I is not used: BC counts the iterations left */
    int b_only;         /* countdown with a constant count of 1..256: B alone */
    int ptr, scale;     /* strength reduction: I is only used as base + I*scale, so the loop runs
                           on that address instead (BC or the index cell = base + I*scale) */
    Value base;
} LoopInfo;

typedef struct {
    Gen b;                  /* the output, labels, the word (src/gen/gen.h) */
    int cls;
    int frame;              /* RSTACK frame size in bytes */
    int catching;           /* the program uses CATCH: (CATCHING) reads rt_handler */
    /* the word being generated: */
    LoopInfo *loops;        /* per loop: where its index and limit are */
    char *rbc;              /* per IR op: 1 = >R R@ R> of a slot kept in BC, 2 = also its last use */
    char *noptr;            /* per loop: run on the index, not an address (guard_ptr_loops) */
    char *force_mem;        /* per loop: keep the index in memory (chosen by gen_word) */
} G;
/* the engine's state is in g->b (gen.h): reserved (BC: a loop index or a >R value), skip_ops,
   lay, ll, dead */

#define ins(g, ...) gen_ins(&(g)->b, __VA_ARGS__)
#define lab(g, ...) gen_lab(&(g)->b, __VA_ARGS__)
#define newlab(g) gen_newlab(&(g)->b)
#define klabel(g, k) gen_klabel(&(g)->b, k)
#define word_label(g, w) gen_word_label(&(g)->b, w)
#define val_expr(g, v) gen_val_expr(&(g)->b, v)

/* cell kinds: slot k (>R), loop index k, loop limit k */
enum { CELL_SLOT, CELL_IDX, CELL_LIM };

/* the registers of the virtual stack, and their names: pair, high byte, low byte */
enum { R_HL, R_DE, R_BC, R__N };
extern const char *rn[];
extern const char *rh[];
extern const char *rl[];

/* an item that is a number (not an address) and its value */
static inline int is_numc(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static inline int cnum(Item *it) { return cell_of(it->v.n); }

/* z80_gen.c: the word cells, prologue and epilogue, word assembly, the program */
int cell_off(G *g, int kind, int k);
const char *cell_name(G *g, int kind, int k);
void cell_ld(G *g, const char *rr, int kind, int k);
void cell_st(G *g, const char *rr, int kind, int k);

/* z80_prim.c: the generic code of each primitive, on the canonical stack */
void cp_byte(G *g, int n);
void gen_prim(G *g, Prim p, Loc loc);

/* the engine's functions (src/gen/vgen.c), on the Z80's state */
#define free_reg(g, avoid) vg_free_reg(&(g)->b, avoid)
#define get_free(g, avoid, keep) vg_get_free(&(g)->b, avoid, keep)
#define spill_bottom(g) vg_spill_bottom(&(g)->b)
#define fill(g, k) vg_fill(&(g)->b, k)
#define materialize(g) vg_materialize(&(g)->b)
#define to_reg(g, d, r) vg_to_reg(&(g)->b, d, r)
#define own(g, d, r) vg_own(&(g)->b, d, r)
#define own_any(g, d) vg_own_any(&(g)->b, d)
#define flush(g) vg_flush(&(g)->b)
#define to_label(g, L) vg_to_label(&(g)->b, L)

/* z80_vstack.c: the Z80's operations for the engine (z80_vops), and its own moves */
extern const VOps z80_vops;
int bc_reserved(G *g);
const char *inv_cc(const char *cc);
int jr_cc(const char *cc);
int pair_hl(G *g, int dh, int ds);

/* z80_arith.c: arithmetic, logic and comparisons, specialised for constants and registers */
void inc_dec(G *g, int r, int n);
int v_add(G *g, int negate);
int v_logic(G *g, const char *op, Prim p);
int v_flag_branch(G *g, Def *d, int i, Prim p);
int v_logic_test(G *g, Prim p);
int v_test_zero(G *g);
int v_test_zero_gen(Gen *gb);           /* the same, for the engine (vops->test_zero) */
int v_compare(G *g, Prim p);
int v_unary(G *g, Prim p);
int star_bytes(int c, int size);
int div_fast(int c, int size);
int v_star(G *g);
int v_div(G *g, Prim p);
void bc_generic_check(G *g, Prim p);

/* z80_mem.c: memory, the stack and output, specialised for constants and registers */
int v_fetch(G *g, int byte);
int v_store(G *g, int byte);
int v_plus_store(G *g);
int v_emit(G *g);
int v_type(G *g);
int v_cell_store(G *g, int kind, int k);
int v_cell_load(G *g, int kind, int k);

/* z80_ir.c: the IR ops the engine leaves to the back end, DO loops, tail calls */
int tail_ok(Gen *gb, Def *d, int i);
int v_prim(G *g, Prim p);
void z80_ir(Gen *gb, Def *d, int i);

/* the assembly peephole passes (z80_peep.c), on the lines of one word */
void peephole_asm(Lines *ls);
void push_in_body(Lines *ls);
void redundant_loads(Gen *g, Lines *ls);
void use_djnz(Lines *ls);
void use_jr(Lines *ls);
/* T-states of one instruction line, roughly: to compare two versions of a loop */
int tstates(const char *l);

#endif
