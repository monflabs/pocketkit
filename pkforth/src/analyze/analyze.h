/* analyze.h - target-independent analysis of a compiled program. */
#ifndef ANALYZE_H
#define ANALYZE_H

#include "../ir/ir.h"

/* One area of the data space, owned by the word that CREATEd it (or by nobody for data
 * laid down before the first data word). */
typedef struct {
    int start, end;
    Word *owner;            /* NULL for anonymous data */
    int reachable;
    int scanned;
} DataArea;

typedef struct {
    VEC(Word *) code;       /* reachable words that need code, in definition order */
    VEC(DataArea) areas;    /* the data space split by owner */
    int uses_indirect;      /* EXECUTE, CATCH or a DEFER call is reachable */
    int uses_rstack;        /* recursion or CATCH: the memory return stack is needed */
} Analysis;

/* Find what the entry word needs: reachable words, data areas and strings; synthesise
 * callable bodies for words whose execution token is taken; mark recursive words. */
void analyze(Program *p, Analysis *a);
DataArea *data_area_of(Analysis *a, int off);
/* Forget the results of analyze() so that it can run again (after optimize()). */
void analyze_reset(Program *p, Analysis *a);

/* opt.c: inline small and called-once words, fold constants, clean up control flow. */
void optimize(Program *p, Analysis *a, int inline_limit);
int def_cost(Def *d);
/* constant folding of one primitive on literal operands; 0 if it cannot be folded */
int fold1(Prim p, Value a, Value *r);
int fold2(Prim p, Value a, Value b, Value *r);

/* stackfx.c: data-stack effect of every word in a->code (Word fx_* fields). */
void stack_effects(Program *p, Analysis *a);
int stack_effect_known(Word *w);

#endif
