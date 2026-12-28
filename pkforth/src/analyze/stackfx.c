/* stackfx.c - data-stack effects of compiled words.
 *
 * For every word with a body: the lowest stack depth it reaches, relative to its entry
 * (min, <= 0: -1 = it consumes one item of the caller), the depth at its exits (net), and
 * whether it, or a word it calls, looks at the stack by position (DEPTH, SP@, PICK ...),
 * and whether it can throw (THROW, ABORT, a BREAK check, D>S, or a word that can).
 *
 * A global fixed point over all words: a word starts as "not known yet" (its calls cut the
 * path, as if they did not return), becomes known, and becomes unknown if anything does
 * not add up (a primitive with a variable effect, EXECUTE, CATCH, two paths that meet with
 * different depths, a known effect that changes). Recursive words get their effect from
 * the paths that end without recursing, then it is checked against the recursive paths.
 */
#include <stdlib.h>
#include "analyze.h"

enum { FX_NONE, FX_KNOWN, FX_UNKNOWN };

static int throws(Prim p)
{
    return (prim_info[p].flags & PF_THROWS) != 0;      /* THROW, D>S, the float words that fail, ... */
}

static int peeks(Prim p)
{
    return p == P_DEPTH || p == P_SPFETCH || p == P_SPSTORE || p == P_CLEAR || p == P_PICK;
}

/* The effect of d: its code is walked until every label that a jump reaches has been, since a loop's
 * body can come before the only jump to it (loops.c, shape_code). Returns FX_KNOWN / FX_NONE / FX_UNKNOWN with *min, *net, *peek, *thr. */
static int walk(Def *d, int *pmin, int *pnet, int *ppeek, int *pthr)
{
    int n = d->code.n, i, dep = 0, low = 0, live = 1, net = 0, exits = 0, unknown = 0, peek = 0, thr = 0, more;
    int *at = calloc((size_t)d->nlabels + 1, sizeof(int));
    char *seen = calloc((size_t)d->nlabels + 1, 1), *skipped = calloc((size_t)d->nlabels + 1, 1);
#define REACH(L) do { int L_ = (L); \
        if (!seen[L_]) { seen[L_] = 1; at[L_] = dep; if (skipped[L_]) more = 1; } else if (at[L_] != dep) unknown = 1; } while (0)
#define USE(k) do { dep -= (k); if (dep < low) low = dep; } while (0)
    do {
        more = 0;
        dep = 0;
        live = 1;
        for (i = 0; i < n && !unknown; i++) {
            Ir *x = &d->code.a[i];
            if (x->op == I_LABEL) {
                if (live) REACH(x->a);
                else if (seen[x->a]) dep = at[x->a];
                else { skipped[x->a] = 1; continue; }      /* not reached (yet): after a cut path */
                live = 1;
                continue;
            }
            if (!live) continue;
            switch (x->op) {
            case I_LIT: case I_LOOPI: case I_RPOP: case I_RFETCH: dep++; break;
            case I_SLIT: dep += 2; break;
            case I_RPUSH: USE(1); break;
            case I_PRIM: {
                const PrimInfo *pi = &prim_info[x->a];
                if (peeks((Prim)x->a)) peek = 1;
                if (throws((Prim)x->a)) thr = 1;
                if (x->a == P_QDUP && i + 1 < n && d->code.a[i + 1].op == I_0BRANCH) {
                    USE(1);                         /* ?DUP IF: 0 -> branch with nothing, else x x */
                    REACH(d->code.a[i + 1].a);
                    dep += 1;
                    i++;
                    break;
                }
                if (x->a == P_THROW) { USE(1); break; }
                if (pi->in < 0 || pi->out < 0) { unknown = 1; break; }
                USE(pi->in);
                dep += pi->out;
                break;
            }
            case I_CALL: {
                Word *w = x->w;
                if (w->kind == W_CODE) { USE(w->code_in); dep += w->code_out; break; }   /* its stack effect */
                if (!w->def || w->fx_state == FX_UNKNOWN) { unknown = 1; break; }
                if (w->fx_peek) peek = 1;
                if (w->fx_throw) thr = 1;
                if (w->fx_state == FX_NONE) { live = 0; break; }    /* not known yet: path cut */
                USE(-w->fx_min);
                dep += w->fx_net - w->fx_min;     /* after taking -min items, the depth ends at net */
                break;
            }
            case I_BRANCH: REACH(x->a); live = 0; break;
            case I_0BRANCH: USE(1); REACH(x->a); break;
            case I_DO: USE(2); if (x->b) REACH(x->c); break;
            case I_LOOP: REACH(x->b); break;
            case I_PLOOP: USE(1); REACH(x->b); break;
            case I_LEAVE: REACH(x->c); live = 0; break;
            case I_EXIT:
                if (exits && net != dep) unknown = 1;
                net = dep;
                exits = 1;
                live = 0;
                break;
            case I_BREAK: thr = 1; break;
            case I_UNLOOP: case I_NOP: break;
            default: unknown = 1; break;
            }
        }
        if (live && !unknown) {                     /* falling off the end */
            if (exits && net != dep) unknown = 1;
            net = dep;
            exits = 1;
        }
    } while (more && !unknown);
#undef REACH
#undef USE
    free(at);
    free(seen);
    free(skipped);
    *pmin = low;
    *pnet = net;
    *ppeek = peek;
    *pthr = thr;
    if (unknown) return FX_UNKNOWN;
    return exits ? FX_KNOWN : FX_NONE;
}

void stack_effects(Program *p, Analysis *a)
{
    int i, round, changed = 1;
    (void)p;
    for (i = 0; i < a->code.n; i++) {
        Word *w = a->code.a[i];
        w->fx_state = FX_NONE;
        w->fx_min = w->fx_net = w->fx_peek = w->fx_throw = 0;
    }
    for (round = 0; changed && round < 50; round++) {
        changed = 0;
        for (i = 0; i < a->code.n; i++) {
            Word *w = a->code.a[i];
            int mn, nt, pk, th, st;
            if (!w->def || w->fx_state == FX_UNKNOWN) continue;
            st = walk(w->def, &mn, &nt, &pk, &th);
            if (st == FX_NONE && w->fx_state == FX_NONE) continue;
            if (st == FX_KNOWN && w->fx_state == FX_KNOWN && mn == w->fx_min && nt == w->fx_net && pk == w->fx_peek
                && th == w->fx_throw)
                continue;
            /* first result, or a change: a known effect may only be confirmed, never revised */
            if (st == FX_KNOWN && w->fx_state == FX_NONE) {
                w->fx_state = FX_KNOWN; w->fx_min = mn; w->fx_net = nt; w->fx_peek = pk; w->fx_throw = th;
            } else if (st == FX_KNOWN && w->fx_state == FX_KNOWN && nt == w->fx_net && mn >= w->fx_min
                       && pk <= w->fx_peek && th <= w->fx_throw) {
                continue;
            } else if (st == FX_KNOWN && w->fx_state == FX_KNOWN && nt == w->fx_net) {
                if (mn < w->fx_min) w->fx_min = mn;     /* a recursive path reaches deeper */
                if (pk) w->fx_peek = 1;
                if (th) w->fx_throw = 1;
            } else w->fx_state = FX_UNKNOWN;
            changed = 1;
        }
    }
    if (changed)                                /* did not settle: trust nothing */
        for (i = 0; i < a->code.n; i++) a->code.a[i]->fx_state = FX_UNKNOWN;
}

int stack_effect_known(Word *w)
{
    return w->fx_state == FX_KNOWN;
}
