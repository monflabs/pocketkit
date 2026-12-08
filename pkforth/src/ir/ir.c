/* ir.c - IR helpers */
#include "ir.h"
#include <string.h>

const PrimInfo prim_info[P__COUNT] = {
#define PRIM(id, name, in, out, fl) { name, in, out, fl },
    PRIM_LIST
#undef PRIM
};

const char *prim_needs(Prim p)
{
    switch (p) {
#define NEED(id, routine) case P_##id: return routine;
#define MCALL(id, routine) case P_##id: return routine;
    MACHINE_LIST
#undef NEED
#undef MCALL
    default: return NULL;
    }
}

int prim_mcall(Prim p)
{
    switch (p) {
#define NEED(id, routine)
#define MCALL(id, routine) case P_##id: return 1;
    MACHINE_LIST
#undef NEED
#undef MCALL
    default: return 0;
    }
}

Sym *sym_new(Program *p, SymKind k)
{
    Sym *s = xcalloc(1, sizeof *s);
    s->kind = k;
    s->id = p->syms.n;
    VEC_PUSH(p->syms, s);
    return s;
}

Sym *sym_rt(Program *p, const char *name)
{
    int i;
    Sym *s;
    for (i = 0; i < p->syms.n; i++)
        if (p->syms.a[i]->kind == SYM_RT && strcmp(p->syms.a[i]->name, name) == 0) return p->syms.a[i];
    s = sym_new(p, SYM_RT);
    s->name = xstrdup(name);
    return s;
}

Sym *sym_word(Program *p, Word *w)
{
    int i;
    Sym *s;
    for (i = 0; i < p->syms.n; i++)
        if (p->syms.a[i]->kind == SYM_WORD && p->syms.a[i]->word == w) return p->syms.a[i];
    s = sym_new(p, SYM_WORD);
    s->word = w;
    return s;
}

Sym *sym_str(Program *p, const unsigned char *str, int len)
{
    Sym *s = sym_new(p, SYM_STR);
    s->bytes = xmalloc((size_t)len + 1);
    memcpy(s->bytes, str, (size_t)len);
    s->bytes[len] = 0;
    s->len = len;
    return s;
}

Def *def_new(void) { return xcalloc(1, sizeof(Def)); }

Ir *def_emit(Def *d, IrOp op, Loc loc)
{
    Ir x;
    memset(&x, 0, sizeof x);
    x.op = op;
    x.loc = loc;
    VEC_PUSH(d->code, x);
    return &d->code.a[d->code.n - 1];
}

int def_label(Def *d) { return d->nlabels++; }

static const char *opnames[] = {
    "LIT", "PRIM", "CALL", "LABEL", "BRANCH", "0BRANCH", "DO", "LOOP", "+LOOP", "LEAVE",
    "UNLOOP", "LOOPI", "RPUSH", "RPOP", "RFETCH", "SLIT", "EXIT", "BREAK", "DOES", "COMPILE",
    "COMPLIT", "SPECIAL", "NOP"
};

const char *ir_opname(IrOp op) { return opnames[op]; }

static void dump_val(FILE *f, Value v)
{
    if (!v.sym) { fprintf(f, "%d", v.n); return; }
    switch (v.sym->kind) {
    case SYM_DATA: fprintf(f, "data+%d", v.n); break;
    case SYM_WORD: fprintf(f, "xt(%s)+%d", v.sym->word->name, v.n); break;
    case SYM_STR:  fprintf(f, "str%d+%d", v.sym->id, v.n); break;
    case SYM_RT:   fprintf(f, "%s+%d", v.sym->name, v.n); break;
    }
}

void ir_dump(FILE *f, Program *p, Word *w)
{
    int i;
    Def *d = w->def;
    (void)p;
    fprintf(f, "; %s (%d labels, %d slots)\n", w->name, d->nlabels, d->nslots);
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        if (x->op == I_LABEL) { fprintf(f, "  L%d:\n", x->a); continue; }
        fprintf(f, "    %-8s", ir_opname(x->op));
        switch (x->op) {
        case I_LIT: dump_val(f, x->v); break;
        case I_PRIM: fprintf(f, "%s", prim_info[x->a].name); break;
        case I_CALL: case I_COMPILE: fprintf(f, "%s", x->w->name); break;
        case I_SLIT: dump_val(f, x->v); fprintf(f, " len %d", x->b); break;
        default: fprintf(f, "%d %d %d", x->a, x->b, x->c); break;
        }
        fputc('\n', f);
    }
}
