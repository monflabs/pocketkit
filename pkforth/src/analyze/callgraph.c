/* callgraph.c - reachability from the entry word, synthesised xt bodies, recursion. */
#include "analyze.h"
#include "../platform.h"
#include <string.h>
#include <stdlib.h>

/* ---------------------------------------------------------------- data areas */

static int cmp_area(const void *x, const void *y)
{
    const DataArea *a = x, *b = y;
    return a->start - b->start;
}

static void build_areas(Program *p, Analysis *a)
{
    int i, n;
    DataArea anon = { 0, 0, NULL, 1, 0 };
    for (i = 0; i < p->words.n; i++) {
        Word *w = p->words.a[i];
        if ((w->kind == W_CREATE || w->kind == W_VALUE || w->kind == W_2VALUE || w->kind == W_DEFER)
            && w->val.sym == p->dsym) {
            DataArea d;
            d.start = w->val.n;
            d.end = 0;
            d.owner = w;
            d.reachable = 0;
            d.scanned = 0;
            VEC_PUSH(a->areas, d);
        }
    }
    if (a->areas.n) qsort(a->areas.a, (size_t)a->areas.n, sizeof(DataArea), cmp_area);
    if (!a->areas.n || a->areas.a[0].start > 0) {          /* anonymous data first */
        VEC_PUSH(a->areas, anon);
        memmove(a->areas.a + 1, a->areas.a, sizeof(DataArea) * (size_t)(a->areas.n - 1));
        a->areas.a[0] = anon;
    }
    n = a->areas.n;
    for (i = 0; i < n; i++)
        a->areas.a[i].end = i + 1 < n ? a->areas.a[i + 1].start : p->dsize;
}

DataArea *data_area_of(Analysis *a, int off)
{
    int lo = 0, hi = a->areas.n - 1;
    while (lo < hi) {                       /* last area with start <= off */
        int mid = (lo + hi + 1) / 2;
        if (a->areas.a[mid].start <= off) lo = mid; else hi = mid - 1;
    }
    return &a->areas.a[lo];
}

/* ---------------------------------------------------------------- reachability */

typedef struct { Program *p; Analysis *a; VEC(Word *) work; } Walk;

static void synth(Program *p, Word *w)
{
    Def *d;
    Ir *x;
    Loc l = w->loc;
    if (w->def || w->kind == W_COLON || w->kind == W_DEFER) return;
    d = w->def = def_new();
    switch (w->kind) {
    case W_PRIM:
        if (prim_info[w->prim].flags & (PF_RSTACK | PF_HOSTONLY))
            diag_error(l, "%s cannot be executed through an execution token", w->name);
        x = def_emit(d, I_PRIM, l); x->a = w->prim;
        break;
    case W_CONST: def_emit(d, I_LIT, l)->v = w->val; break;
    case W_2CONST: def_emit(d, I_LIT, l)->v = w->val; def_emit(d, I_LIT, l)->v = w->val2; break;
    case W_CREATE:
        def_emit(d, I_LIT, l)->v = w->val;
        if (w->does) def_emit(d, I_CALL, l)->w = w->does;
        break;
    case W_VALUE: def_emit(d, I_LIT, l)->v = w->val; x = def_emit(d, I_PRIM, l); x->a = P_FETCH; break;
    case W_2VALUE: def_emit(d, I_LIT, l)->v = w->val; x = def_emit(d, I_PRIM, l); x->a = P_TWOFETCH; break;
    default:
        diag_error(l, "%s has no execution token", w->name);
        break;
    }
    def_emit(d, I_EXIT, l);
    (void)p;
}

static void mark_word(Walk *k, Word *w)
{
    if (w->reachable) return;
    w->reachable = 1;
    VEC_PUSH(k->work, w);
}

static void mark_area(Walk *k, DataArea *d);

static void mark_sym_at(Walk *k, Value v, int exact)
{
    Sym *s = v.sym;
    if (!s) return;
    s->used = 1;
    switch (s->kind) {
    case SYM_WORD:
        s->word->xt_taken = 1;
        synth(k->p, s->word);
        mark_word(k, s->word);
        break;
    case SYM_DATA: {
        /* A computed address on a boundary may be "one past the end" of the previous area
         * (e.g. HOLD-AREA 40 +): keep the areas that end there too. Not for the own address of a
         * CREATE, VALUE or DEFER word (exact): that is the start of its own area, and applying the rule
         * there would keep every area before it, through their owners, one after the other. */
        DataArea *d = data_area_of(k->a, v.n);
        mark_area(k, d);
        while (!exact && d > k->a->areas.a && d[-1].end == v.n) {
            d--;
            mark_area(k, d);
            if (d->start < v.n) break;
        }
        break;
    }
    default: break;
    }
}

static void mark_sym(Walk *k, Value v) { mark_sym_at(k, v, 0); }

static void mark_area(Walk *k, DataArea *d)
{
    int i;
    if (d->scanned) return;
    d->scanned = 1;
    d->reachable = 1;
    if (d->owner) mark_word(k, d->owner);
    for (i = d->start; i < d->end; i++)
        if (k->p->dreloc[i]) {
            Value v;
            v.sym = k->p->dreloc[i];
            v.n = cell_get(&k->p->dmem[i]);
            mark_sym(k, v);
        }
}

static void walk_word(Walk *k, Word *w)
{
    int i;
    if (w->kind == W_CREATE || w->kind == W_VALUE || w->kind == W_2VALUE || w->kind == W_DEFER)
        mark_sym_at(k, w->val, 1);        /* the word's own area: exact */
    if (w->kind == W_CREATE && w->does) mark_word(k, w->does);
    if (w->kind == W_DEFER) k->a->uses_indirect = 1;
    if (!w->def) return;
    for (i = 0; i < w->def->code.n; i++) {
        Ir *x = &w->def->code.a[i];
        switch (x->op) {
        case I_CALL:
            mark_word(k, x->w);
            x->w->ncalls++;
            break;
        case I_LIT: case I_SLIT:
            /* exact when the literal is still a word's own data address (not folded since) */
            mark_sym_at(k, x->v, x->op == I_LIT && x->w && x->w->val.sym == x->v.sym && x->w->val.n == x->v.n
                                 && (x->w->kind == W_CREATE || x->w->kind == W_VALUE || x->w->kind == W_2VALUE));
            break;
        case I_PRIM:
            if (x->a == P_EXECUTE || x->a == P_CATCH) k->a->uses_indirect = 1;
            if (x->a == P_CATCH) k->a->uses_rstack = 1;
            if (x->a == P_BASE) sym_rt(k->p, "rt_base")->used = 1;
            if (prim_info[x->a].flags & PF_HOSTONLY)
                diag_error(x->loc, "%s is only available at compile time (outside definitions)", prim_info[x->a].name);
            if ((prim_info[x->a].flags & PF_SEGMENTS) && !cpu->segments)
                diag_error(x->loc, "%s is only available with a processor of the 8086 family", prim_info[x->a].name);
            if ((prim_info[x->a].flags & PF_MACHINE) && !platform_provides(k->p->plat, prim_needs((Prim)x->a))) {
                char buf[200];
                /* the primitives that a parsing word (B@ B! DIM BERASE) compiles carry its
                 * name in b (compile.c), and its error is given once */
                static const char *parsing[] = { NULL, "B@", "B!", "DIM", "BERASE" };
                static Loc last;
                const char *nm = x->b > 0 && x->b < 5 ? parsing[x->b] : prim_info[x->a].name;
                if (!(x->b > 0 && x->loc.file == last.file && x->loc.line == last.line && x->loc.col == last.col))
                    diag_error(x->loc, "%s is only available with %s", nm,
                               platforms_providing(prim_needs((Prim)x->a), buf, sizeof buf));
                if (x->b > 0) last = x->loc;
            }
            break;
        case I_DOES: case I_COMPILE: case I_COMPLIT: case I_SPECIAL:
            diag_error(x->loc, "%s uses compile-time words (DOES>, POSTPONE, defining words) and cannot run on the machine",
                       w->name);
            return;
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- recursion (Tarjan) */

static int tj_index;
static VEC(Word *) tj_stack;

static void tj_edges(Program *p, Word *w, Word ***out, int *n);

static void strongconnect(Program *p, Word *v)
{
    Word **e;
    int ne, i;
    v->scc = v->lowlink = ++tj_index;
    VEC_PUSH(tj_stack, v);
    v->onstack = 1;
    tj_edges(p, v, &e, &ne);
    for (i = 0; i < ne; i++) {
        Word *w = e[i];
        if (w == v) v->recursive = 1;
        if (!w->scc) {
            strongconnect(p, w);
            if (w->lowlink < v->lowlink) v->lowlink = w->lowlink;
        } else if (w->onstack && w->scc < v->lowlink) v->lowlink = w->scc;
    }
    free(e);
    if (v->lowlink == v->scc) {
        int size = 0, start = tj_stack.n;
        Word *w;
        do { w = tj_stack.a[--start]; size++; } while (w != v);
        for (i = start; i < tj_stack.n; i++) {
            tj_stack.a[i]->onstack = 0;
            if (size > 1) tj_stack.a[i]->recursive = 1;
        }
        tj_stack.n = start;
    }
}

static Analysis *tj_an;

static void tj_edges(Program *p, Word *w, Word ***out, int *n)
{
    VEC(Word *) e = { 0 };
    int i, indirect = 0;
    if (w->def)
        for (i = 0; i < w->def->code.n; i++) {
            Ir *x = &w->def->code.a[i];
            if (x->op == I_CALL) {
                if (x->w->kind == W_DEFER) indirect = 1;
                else VEC_PUSH(e, x->w);
            } else if (x->op == I_PRIM && (x->a == P_EXECUTE || x->a == P_CATCH)) indirect = 1;
        }
    if (indirect)                       /* may call any word whose xt is taken */
        for (i = 0; i < tj_an->code.n; i++)
            if (tj_an->code.a[i]->xt_taken) VEC_PUSH(e, tj_an->code.a[i]);
    *out = e.a;
    *n = e.n;
    (void)p;
}

/* ---------------------------------------------------------------- driver */

void analyze(Program *p, Analysis *a)
{
    Walk k;
    int i;
    memset(&k, 0, sizeof k);
    k.p = p;
    k.a = a;
    build_areas(p, a);
    if (!a->areas.a[0].owner) mark_area(&k, &a->areas.a[0]);   /* anonymous data is always kept */
    mark_word(&k, p->entry);
    while (k.work.n) walk_word(&k, k.work.a[--k.work.n]);
    for (i = 0; i < p->words.n; i++) {
        Word *w = p->words.a[i];
        if (w->reachable && w->def && w->kind != W_DEFER) VEC_PUSH(a->code, w);
    }
    tj_an = a;
    tj_index = 0;
    for (i = 0; i < a->code.n; i++)
        if (!a->code.a[i]->scc) strongconnect(p, a->code.a[i]);
    for (i = 0; i < a->code.n; i++)
        if (a->code.a[i]->recursive) a->uses_rstack = 1;
    free(k.work.a);
}

void analyze_reset(Program *p, Analysis *a)
{
    int i;
    for (i = 0; i < p->words.n; i++) {
        Word *w = p->words.a[i];
        w->reachable = w->recursive = w->ncalls = 0;
        w->scc = w->lowlink = w->onstack = 0;
    }
    for (i = 0; i < p->syms.n; i++) p->syms.a[i]->used = 0;
    free(a->code.a);
    free(a->areas.a);
    memset(a, 0, sizeof *a);
}
