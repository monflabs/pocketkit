/* loops.c - analyses of a word's IR that every back end can use: flags on the stack, DO
 * loops that can run on an address instead of their index (strength reduction), and how
 * the body of a loop uses the stack below it. Also the order of a word's code: shape_code(). */
#include "gen.h"
#include <string.h>
#include <stdlib.h>

/* Is the second item at IR op i (an OR or AND) certainly a flag, -1 or 0? Follows the stack
 * from the start of the straight code that ends at i: comparisons, 0 and -1, and AND OR XOR
 * INVERT of flags give flags; stack shuffles move them; anything else gives an unknown value. */
int below_is_flag(Def *d, int i)
{
    signed char st[64];
    int n = 0, j, b;
    for (b = i - 1; b >= 0; b--) {
        IrOp op = d->code.a[b].op;
        if (op != I_LIT && op != I_PRIM && op != I_LOOPI && op != I_RFETCH) break;
    }
    for (j = b + 1; j < i; j++) {
        Ir *x = &d->code.a[j];
#define POP() (n > 0 ? st[--n] : 0)
#define PUSH(f) do { if (n >= 64) return 0; st[n++] = (signed char)(f); } while (0)
        if (x->op == I_LIT) { PUSH(!x->v.sym && (cell_of(x->v.n) == 0 || cell_of(x->v.n) == -1)); continue; }
        if (x->op != I_PRIM) { PUSH(0); continue; }                /* I, R@ */
        switch (x->a) {
        case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT:
        case P_DZEQ: case P_DZLT: case P_WITHIN: {
            int k, m = prim_info[x->a].in;
            for (k = 0; k < m; k++) (void)POP();
            PUSH(1); break;
        }
        case P_ZEQ: case P_ZNE: case P_ZLT: case P_ZGT: (void)POP(); PUSH(1); break;
        case P_AND: case P_OR: case P_XOR: { int u = POP(), v = POP(); PUSH(u && v); break; }
        case P_INVERT: { int u = POP(); PUSH(u); break; }
        case P_DUP: { int u = POP(); PUSH(u); PUSH(u); break; }
        case P_DROP: (void)POP(); break;
        case P_SWAP: { int u = POP(), v = POP(); PUSH(u); PUSH(v); break; }
        case P_OVER: { int u = POP(), v = POP(); PUSH(v); PUSH(u); PUSH(v); break; }
        case P_NIP: { int u = POP(); (void)POP(); PUSH(u); break; }
        case P_TUCK: { int u = POP(), v = POP(); PUSH(u); PUSH(v); PUSH(u); break; }
        case P_ROT: { int u = POP(), v = POP(), w = POP(); PUSH(v); PUSH(u); PUSH(w); break; }
        case P_MROT: { int u = POP(), v = POP(), w = POP(); PUSH(u); PUSH(w); PUSH(v); break; }
        case P_TWODUP: { int u = POP(), v = POP(); PUSH(v); PUSH(u); PUSH(v); PUSH(u); break; }
        case P_TWODROP: (void)POP(); (void)POP(); break;
        default: {
            int k, m = prim_info[x->a].in, o = prim_info[x->a].out;
            if (m < 0 || o < 0) return 0;
            for (k = 0; k < m; k++) (void)POP();
            for (k = 0; k < o; k++) PUSH(0);
        }
        }
#undef POP
#undef PUSH
    }
    return n >= 2 && st[n - 2];
}

/* Strength reduction of DO loops. At position j (an I_LOOPI), is I used as an address
 * base + I*scale, with a constant base: "base I [CELLS|2*] +" or "I [CELLS|2*] base +"
 * (scale: the cell size, 2 or 1)? Returns 0 if not; else 1 (base after I) or 2 (base before I), with the base, the scale and
 * the number of ops after j that the pattern uses. */
int ptr_use(Def *d, int j, Value *base, int *scale, int *used)
{
    Ir *c = d->code.a;
    int n = d->code.n, k = j + 1, s = 1;
    if (k < n && c[k].op == I_PRIM && (c[k].a == P_CELLS || c[k].a == P_TWOSTAR)) { s = c[k].a == P_CELLS ? cell_bytes() : 2; k++; }
    if (k + 1 < n && c[k].op == I_LIT && c[k + 1].op == I_PRIM && c[k + 1].a == P_PLUS) {
        if (base) *base = c[k].v;
        if (scale) *scale = s;
        if (used) *used = k + 1 - j;
        return 1;
    }
    if (j > 0 && c[j - 1].op == I_LIT && k < n && c[k].op == I_PRIM && c[k].a == P_PLUS) {
        if (base) *base = c[j - 1].v;
        if (scale) *scale = s;
        if (used) *used = k - j;
        return 2;
    }
    return 0;
}

/* The loop at i (I read) can run on base + I*scale when every I has that form, with the same
 * base and scale. */
int ptr_loop(Def *d, int i, Value *base, int *scale)
{
    int id = d->code.a[i].a, j, uses = 0;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        Value b; int s, u;
        if (x->op == I_LOOP && x->a == id) break;
        if (x->op != I_LOOPI || x->a != id) continue;
        if (!ptr_use(d, j, &b, &s, &u)) return 0;
        if (uses && (s != *scale || b.n != base->n || b.sym != base->sym)) return 0;
        *base = b; *scale = s;
        uses++;
    }
    return uses > 0;
}

/* Does the loop at i read its index? (If not, a back end can count down instead.) */
int loop_uses_i(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++) {
        Ir *x = &d->code.a[j];
        if (x->op == I_LOOP && x->a == id) return 0;
        if (x->op == I_LOOPI && x->a == id) return 1;
    }
    return 1;
}

/* How deep below its starting point does the code from label position a to branch
 * position b reach on the data stack? Returns the lowest relative depth (0 = only the
 * TOS is used... -2 = the item under the TOS is consumed), or -99 if unknown. Forward
 * branches carry their depth to their label, so IF/ELSE paths are not counted twice. */
int body_reach(Def *d, int a, int b)
{
    int *at = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    char *seen = xcalloc((size_t)d->nlabels + 1, 1), *skipped = xcalloc((size_t)d->nlabels + 1, 1);
    int i, dep, low = 0, live, more;
    do {                                        /* again when a label is reached only from behind it */
        for (more = 0, dep = 0, live = 1, i = a + 1; i < b; i++) {
            Ir *x = &d->code.a[i];
            int in = 0, out = 0, L = -1;
            if (x->op == I_LABEL) {
                if (seen[x->a]) { if (!live || at[x->a] < dep) dep = at[x->a]; live = 1; }
                else if (!live) skipped[x->a] = 1;
                continue;
            }
            if (!live) continue;
            switch (x->op) {
            case I_LIT: case I_LOOPI: case I_RPOP: case I_RFETCH: out = 1; break;
            case I_SLIT: out = 2; break;
            case I_PRIM:
                in = prim_info[x->a].in; out = prim_info[x->a].out;
                /* n PICK reads the stack in memory: that the item under the TOS is there is enough */
                if (x->a == P_PICK && i && d->code.a[i - 1].op == I_LIT && !d->code.a[i - 1].v.sym && d->code.a[i - 1].v.n >= 0)
                    in = out = d->code.a[i - 1].v.n ? 3 : 2;
                break;
            case I_RPUSH: case I_0BRANCH: case I_PLOOP: in = 1; break;
            case I_DO: in = 2; break;
            case I_CALL: in = -1; break;
            default: break;
            }
            if (in < 0 || out < 0) { low = -99; more = 0; break; }
            dep -= in;
            if (dep < low) low = dep;
            dep += out;
            if (x->op == I_0BRANCH || x->op == I_BRANCH) L = x->a;
            else if (x->op == I_LEAVE || (x->op == I_DO && x->b)) L = x->c;
            if (L < 0) { if (x->op == I_EXIT) live = 0; continue; }
            if (!seen[L] || at[L] > dep) at[L] = dep;
            if (!seen[L] && skipped[L]) more = 1;
            seen[L] = 1;
            if (x->op == I_BRANCH || x->op == I_LEAVE) live = 0;
        }
    } while (more);
    free(at);
    free(seen);
    free(skipped);
    return low;
}

/* What the loops of d do with the stack, per label (see LoopLabels). */
void loop_labels(Def *d, LoopLabels *ll)
{
    int i, j, reach, *pos = xcalloc((size_t)d->nlabels + 1, sizeof(int));
    char *lay_force1 = ll->force1 = xcalloc((size_t)d->nlabels + 1, 1);
    char *lay_loop = ll->loop = xcalloc((size_t)d->nlabels + 1, 1);
    char *lay_zero = ll->zero = xcalloc((size_t)d->nlabels + 1, 1);
    char *lay_one = ll->one = xcalloc((size_t)d->nlabels + 1, 1);
    signed char *deep = ll->deep = xcalloc((size_t)d->nlabels + 1, 1);
    char *single = ll->single = xcalloc((size_t)d->nlabels + 1, 1);
    char *late = ll->late = xcalloc((size_t)d->nlabels + 1, 1);
    int k;
    for (i = 0; i < d->code.n; i++) if (d->code.a[i].op == I_LABEL) pos[d->code.a[i].a] = i;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        int L = -1;
        if (x->op == I_PLOOP) { lay_force1[x->b] = lay_force1[x->c] = 1; continue; }
        if (x->op == I_BRANCH || x->op == I_0BRANCH) L = x->a;
        else if (x->op == I_LOOP) L = x->b;
        if (L < 0 || pos[L] > i) continue;          /* forward branch */
        reach = body_reach(d, pos[L], i);
        /* not known (?DUP): the items under the TOS may not exist, and are not the loop's to move */
        if (reach == -99) { lay_force1[L] = 1; continue; }
        if (reach <= -2) lay_loop[L] = 1;           /* the body uses the item under the TOS */
        if (reach >= 0) lay_zero[L] = 1;            /* ... or no item at all (calls give -99) */
        if (reach == -1) lay_one[L] = 1;            /* ... or only the TOS */
        if (reach < 0 && -reach > deep[L]) deep[L] = (signed char)-reach;
        for (j = pos[L]; j <= i; j++)               /* loop body: a call inside? */
            if (d->code.a[j].op == I_CALL || d->code.a[j].op == I_EXIT) { lay_force1[L] = 1; break; }
    }
    for (i = 1; i < d->code.n; i++) {               /* BRANCH T, L: ... T: ... 0BRANCH L */
        int L = d->code.a[i].a, T = d->code.a[i - 1].a, net = 0;
        if (d->code.a[i].op != I_LABEL || d->code.a[i - 1].op != I_BRANCH || pos[T] < i
            || !(lay_loop[L] || lay_zero[L] || lay_one[L] || lay_force1[L])) continue;
        /* the same loop, seen from the test, which leaves net items for the body */
        for (k = pos[T] + 1; k < d->code.n && d->code.a[k].op != I_0BRANCH; k++) {
            Ir *x = &d->code.a[k];
            if (x->op == I_PRIM) net += prim_info[x->a].out - prim_info[x->a].in;       /* (known: not force1) */
            else if (x->op == I_SLIT) net += 2;
            else if (x->op != I_NOP) net++;
        }
        net--;                                      /* the flag */
        late[L] = 1;
        lay_force1[T] = lay_force1[L];
        reach = lay_zero[L] ? net : net - deep[L];
        if (reach >= 0) lay_zero[T] = 1;
        else if (reach == -1) lay_one[T] = 1;
        else { lay_loop[T] = 1; deep[T] = (signed char)-reach; }
    }
    for (i = 0; i < d->code.n; i++) {               /* one jump, forward, over whole loops only */
        int L = d->code.a[i].a, p, uses = 0, from = 0, depth = 0;
        if (d->code.a[i].op != I_LABEL) continue;
        for (p = i - 1; p >= 0 && d->code.a[p].op == I_NOP; p--) ;
        if (p < 0 || (d->code.a[p].op != I_BRANCH && d->code.a[p].op != I_EXIT)) continue;
        for (j = 0; j < d->code.n; j++) {
            Ir *x = &d->code.a[j];
            if ((x->op == I_BRANCH || x->op == I_0BRANCH) && x->a == L) { uses++; from = j; }
            else if ((x->op == I_LOOP || x->op == I_PLOOP) && (x->b == L || x->c == L)) uses = 99;
            else if ((x->op == I_DO || x->op == I_LEAVE) && x->c == L) uses = 99;
        }
        if (uses != 1 || from > i) continue;
        for (j = from; j < i && depth >= 0; j++)
            depth += d->code.a[j].op == I_DO ? 1 : d->code.a[j].op == I_LOOP || d->code.a[j].op == I_PLOOP ? -1 : 0;
        single[L] = depth == 0;
    }
    free(pos);
}

/* ---------------------------------------------------------------- the order of the code */

static int label_uses(Def *d, int L)
{
    int i, n = 0;
    for (i = 0; i < d->code.n; i++) {
        Ir *x = &d->code.a[i];
        if ((x->op == I_BRANCH || x->op == I_0BRANCH) && x->a == L) n++;
        if ((x->op == I_DO || x->op == I_LEAVE) && x->c == L) n++;
        if ((x->op == I_LOOP || x->op == I_PLOOP) && (x->b == L || x->c == L)) n++;
    }
    return n;
}

/* The test of a BEGIN ... WHILE ... REPEAT loop at its end, so that a turn has one jump:
 *     L: A 0BRANCH X  B BRANCH L  X:    ->    BRANCH T  L: B  T: A 0= 0BRANCH L  X:
 * for a test A without a jump of its own. ?DUP as the end of A becomes DUP, with a DROP after the
 * loop. */
static void test_at_end(Def *d)
{
    int i, j, h, k, n;
    for (i = 0; i < d->code.n; i++) {
        Ir *c = d->code.a, *out, br;
        int L = c[i].a, inv, qdup;
        n = d->code.n;
        if (c[i].op != I_LABEL) continue;
        for (j = i + 1; j < n && !(c[j].op == I_BRANCH && c[j].a == L); j++) ;
        if (j >= n - 1 || label_uses(d, L) != 1) continue;
        for (h = i + 1; h < j && (c[h].op == I_PRIM || c[h].op == I_LIT || c[h].op == I_LOOPI || c[h].op == I_RFETCH
                                  || c[h].op == I_CALL || c[h].op == I_SLIT || c[h].op == I_NOP); h++) ;
        if (h >= j || h == i + 1 || c[h].op != I_0BRANCH) continue;
        for (k = j + 1; k < n && c[k].op == I_LABEL && c[k].a != c[h].a; k++) ;
        if (k >= n || c[k].op != I_LABEL) continue;
        qdup = c[h - 1].op == I_PRIM && c[h - 1].a == P_QDUP;
        if (qdup && (k != j + 1 || label_uses(d, c[k].a) != 1)) continue;
        /* flags combined for a branch: back ends branch on each (below_is_flag), if it follows */
        if (c[h - 1].op == I_PRIM && (c[h - 1].a == P_AND || c[h - 1].a == P_OR) && below_is_flag(d, h - 1)) continue;
        inv = !(c[h - 1].op == I_PRIM && c[h - 1].a == P_ZEQ);
        out = xcalloc((size_t)n + 5, sizeof(Ir));
        k = 0;
        memcpy(out, c, (size_t)i * sizeof(Ir)); k = i;
        br = c[j];
        br.a = d->nlabels++;
        out[k++] = br;                                              /* BRANCH T */
        out[k++] = c[i];                                            /* L: */
        memcpy(out + k, c + h + 1, (size_t)(j - h - 1) * sizeof(Ir)); k += j - h - 1;
        out[k] = c[i]; out[k++].a = br.a;                           /* T: */
        memcpy(out + k, c + i + 1, (size_t)(h - 1 - i) * sizeof(Ir)); k += h - 1 - i;
        if (qdup) out[k - 1].a = P_DUP;
        if (inv) { out[k] = c[h]; out[k].op = I_PRIM; out[k++].a = P_ZEQ; }
        else k--;
        out[k] = c[h]; out[k++].a = L;                              /* 0BRANCH L */
        if (qdup) { out[k] = c[h]; out[k].op = I_PRIM; out[k++].a = P_DROP; }
        memcpy(out + k, c + j + 1, (size_t)(n - j - 1) * sizeof(Ir)); k += n - j - 1;
        free(d->code.a);
        d->code.a = out; d->code.n = k; d->code.cap = n + 5;
    }
}

/* CALL ; BRANCH L, where L: is the end of a word without return-stack cells: CALL ; EXIT, which
 * is one jump. The end itself goes when nothing reaches it any more. */
static void jump_to_end(Def *d)
{
    int i, k, e;
    Ir *c = d->code.a;
    if (d->nslots || d->nloops) return;
    for (i = 1; i < d->code.n; i++) {
        int L = c[i].a;
        if (c[i].op != I_BRANCH || c[i - 1].op != I_CALL || c[i - 1].w->kind == W_CODE) continue;
        for (k = 0; k < d->code.n && !(c[k].op == I_LABEL && c[k].a == L); k++) ;
        for (e = k; e < d->code.n && c[e].op == I_LABEL; e++) ;
        if (e >= d->code.n || c[e].op != I_EXIT) continue;
        c[i].op = I_EXIT;
        if (!label_uses(d, L)) {
            c[k].op = I_NOP;
            for (k = e - 1; k > 0 && c[k].op == I_NOP; k--) ;
            if (c[k].op == I_EXIT || c[k].op == I_BRANCH) c[e].op = I_NOP;
        }
    }
}

/* ?DUP IF A ELSE B THEN: DUP IF A ELSE DROP B THEN */
static void dup_for_qdup(Def *d)
{
    int i, k;
    for (i = 0; i + 1 < d->code.n; i++) {
        Ir *c = d->code.a, x;
        if (c[i].op != I_PRIM || c[i].a != P_QDUP || c[i + 1].op != I_0BRANCH || label_uses(d, c[i + 1].a) != 1) continue;
        for (k = i + 2; k < d->code.n && !(c[k].op == I_LABEL && c[k].a == c[i + 1].a); k++) ;
        if (k >= d->code.n || (c[k - 1].op != I_BRANCH && c[k - 1].op != I_EXIT && c[k - 1].op != I_LEAVE)) continue;
        c[i].a = P_DUP;
        x = c[i];
        x.a = P_DROP;
        VEC_PUSH(d->code, x);                                       /* (room for one more) */
        memmove(d->code.a + k + 2, d->code.a + k + 1, (size_t)(d->code.n - k - 2) * sizeof(Ir));
        d->code.a[k + 1] = x;
    }
}

void shape_code(Def *d)
{
    dup_for_qdup(d);
    test_at_end(d);
    jump_to_end(d);
    free(d->labpos);
    d->labpos = NULL;
}

void loop_labels_free(LoopLabels *ll)
{
    free(ll->force1);
    free(ll->loop);
    free(ll->zero);
    free(ll->one);
    free(ll->deep);
    free(ll->late);
    free(ll->single);
    memset(ll, 0, sizeof *ll);
}

int loop_end(Def *d, int i)
{
    int id = d->code.a[i].a, j;
    for (j = i + 1; j < d->code.n; j++)
        if (d->code.a[j].op == I_LOOP && d->code.a[j].a == id) return j;
    return -1;
}

/* Strength reduction of cell loops is exact only while the address does not come back to a
 * value it had: with 16-bit cells and a step of 2, for 1..32768 turns (or 0 with ?DO), since an
 * address has 65536 values and comes back after 32768 steps of 2, where Forth's index allows
 * 65536 turns. In general a step of 2^k times an odd number allows 2^(bits-k) turns (an odd
 * step, all of them). ?DO allows one turn less: it skips the loop when the two addresses are
 * equal, which they are for 0 turns and for that many. A constant count is checked here;
 * otherwise the loop is doubled, with a test of the count before it (16 bits, 32767 for ?DO):
 *     2DUP - 1- 32768 U< 0BRANCH S   DO ... LOOP BRANCH X   S: DO' ... LOOP'   X:
 * The first copy runs on the address, the second (loop numbers in noptr[]) on the index.
 * With --size the loop is not doubled: it runs on the index. With 32-bit cells it is not doubled
 * either: the count is taken to be below 2^30. Only the loops that reg_ok()
 * accepts are looked at: those the back end may run on an address. */
char *guard_ptr_loops(Def *d, int size, int (*reg_ok)(Def *d, int i, void *ctx), void *ctx)
{
    VEC(Ir) out = { 0 };
    VEC(int) safe = { 0 };
    int i, k, n = d->code.n;
    Ir *c = d->code.a;
    char *noptr;
    for (i = 0; i < n; i++) {
        Value base = { 0 };
        int j, nlit, scale = 0, tz = 0;
        int64_t turns;                              /* the turns an address loop can make */
        if (c[i].op != I_DO || !reg_ok(d, i, ctx) || !loop_uses_i(d, i)) {
            VEC_PUSH(out, c[i]);
            continue;
        }
        if (!ptr_loop(d, i, &base, &scale) || (scale & 1) || (j = loop_end(d, i)) < 0) { VEC_PUSH(out, c[i]); continue; }
        while (!((scale >> tz) & 1)) tz++;
        turns = ((int64_t)1 << (cell_bits - tz)) - (c[i].b ? 1 : 0);
        nlit = i >= 2 && c[i - 1].op == I_LIT && !c[i - 1].v.sym && c[i - 2].op == I_LIT && !c[i - 2].v.sym;
        if (nlit) {                                 /* constant count: decided now */
            int64_t cnt = ucell_of((int64_t)c[i - 2].v.n - c[i - 1].v.n);
            if (!((cnt >= 1 && cnt <= turns) || (cnt == 0 && c[i].b))) VEC_PUSH(safe, c[i].a);
            VEC_PUSH(out, c[i]);
            continue;
        }
        if (cell_bits == 32) {                      /* 2^30 turns: more than the memory has cells, */
            VEC_PUSH(out, c[i]);                    /* and more than an hour on a 68000 */
            continue;
        }
        if (size) {                                 /* --size: one loop, on the index */
            VEC_PUSH(safe, c[i].a);
            VEC_PUSH(out, c[i]);
            continue;
        }
        {
            int S = d->nlabels++, X = c[i].c, id = c[i].a, id2 = d->nloops++;
            int *map = xcalloc((size_t)d->nlabels + 1, sizeof(int));
            Ir g = c[i];
            memset(&g.v, 0, sizeof g.v); g.w = NULL; g.a = g.b = g.c = 0;
            g.op = I_PRIM; g.a = P_TWODUP; VEC_PUSH(out, g);
            g.a = P_MINUS; VEC_PUSH(out, g);
            g.a = P_DEC; VEC_PUSH(out, g);
            g.op = I_LIT; g.a = 0; g.v = val_num(cell_of(turns)); VEC_PUSH(out, g);
            g.op = I_PRIM; g.v = val_num(0); g.a = P_ULT; VEC_PUSH(out, g);
            g.op = I_0BRANCH; g.a = S; VEC_PUSH(out, g);
            for (k = i; k <= j; k++) VEC_PUSH(out, c[k]);          /* the address loop */
            g.op = I_BRANCH; g.a = X; VEC_PUSH(out, g);
            g.op = I_LABEL; g.a = S; VEC_PUSH(out, g);
            for (k = i; k <= j; k++)                                /* new labels inside the loop */
                if (c[k].op == I_LABEL) map[c[k].a] = d->nlabels++ + 1;
            for (k = i; k <= j; k++) {                             /* the index loop */
                Ir x = c[k];
#define ML(L) ((L) >= 0 && (L) < S && map[L] ? map[L] - 1 : (L))
                switch (x.op) {
                case I_LABEL: case I_BRANCH: case I_0BRANCH: x.a = ML(x.a); break;
                case I_LOOP: x.b = ML(x.b); x.c = ML(x.c); break;
                case I_DO: case I_LEAVE: x.c = ML(x.c); break;
                default: break;
                }
#undef ML
                if ((x.op == I_DO || x.op == I_LOOP || x.op == I_LEAVE || x.op == I_UNLOOP || x.op == I_LOOPI)
                    && x.a == id) x.a = id2;
                VEC_PUSH(out, x);
            }
            VEC_PUSH(safe, id2);
            free(map);
            i = j;
        }
    }
    free(d->code.a);
    d->code.a = out.a; d->code.n = out.n; d->code.cap = out.cap;
    free(d->labpos); d->labpos = NULL;
    noptr = xcalloc((size_t)d->nloops + 1, 1);
    for (k = 0; k < safe.n; k++) noptr[safe.a[k]] = 1;
    free(safe.a);
    return noptr;
}

/* an op in place of `from`: its source line and inlined word */
static void put_op(IrOp op, int a, Value v, const Ir *from, Ir **o)
{
    memset(*o, 0, sizeof **o);
    (*o)->op = op; (*o)->a = a; (*o)->v = v; (*o)->loc = from->loc; (*o)->in = from->in;
    (*o)++;
}

/* n is base + n*scale: the ops that make the item on top so */
static void to_address(Value base, int scale, const Ir *from, Ir **o)
{
    if (scale > 1) put_op(I_PRIM, scale == cell_bytes() ? P_CELLS : P_TWOSTAR, val_num(0), from, o);
    put_op(I_LIT, 0, base, from, o);
    put_op(I_PRIM, P_PLUS, val_num(0), from, o);
}

/* Strength reduction, in the IR: a DO loop that reg_ok() accepts and that reads its index only as
 * an address base + I*scale becomes a loop on that address: the limit and the index are turned
 * into addresses before DO, each I and the arithmetic after it into a bare I, and LOOP adds the
 * scale. Returns the step of each loop (0: LOOP adds 1, the loop runs on its index as written).
 * guard_ptr_loops() has made sure that the addresses do not wrap around. */
int *ptr_loops(Def *d, int size, int (*reg_ok)(Def *d, int i, void *ctx), void *ctx)
{
    char *noptr = guard_ptr_loops(d, size, reg_ok, ctx);
    int *step = xcalloc((size_t)d->nloops + 1, sizeof(int));
    int i;
    for (i = 0; i < d->code.n; i++) {
        Ir *c = d->code.a, *out, *o;
        Value base = { 0 };
        int id = c[i].a, scale = 0, j, k, n = d->code.n, lit1, lit2;
        if (c[i].op != I_DO || noptr[id] || step[id] || loop_end(d, i) < 0 || !loop_uses_i(d, i) || !reg_ok(d, i, ctx)
            || !ptr_loop(d, i, &base, &scale)) continue;
        out = xcalloc((size_t)n + 9, sizeof(Ir));
        lit1 = i >= 1 && c[i - 1].op == I_LIT && !c[i - 1].v.sym;
        lit2 = lit1 && i >= 2 && c[i - 2].op == I_LIT && !c[i - 2].v.sym;
        o = out;
        for (k = 0; k < i - lit1 - lit2; k++) *o++ = c[k];
#define ADDR(x) (base.sym ? val_addr(base.sym, (int)cell_of((int64_t)base.n + (int64_t)(x) * scale)) : val_num((int)cell_of((int64_t)base.n + (int64_t)(x) * scale)))
        if (!lit1) put_op(I_PRIM, P_SWAP, val_num(0), &c[i], &o);
        if (lit2) { *o = c[i - 2]; o->v = ADDR(c[i - 2].v.n); o->w = NULL; o++; }
        else to_address(base, scale, &c[i], &o);
        if (lit1) { *o = c[i - 1]; o->v = ADDR(c[i - 1].v.n); o->w = NULL; o++; }
        else {
            put_op(I_PRIM, P_SWAP, val_num(0), &c[i], &o);
            to_address(base, scale, &c[i], &o);
        }
#undef ADDR
        step[id] = scale;
        for (k = i; k < n; k++) {
            int s, used, how;
            if (c[k].op != I_LOOPI || c[k].a != id) { *o++ = c[k]; continue; }
            how = ptr_use(d, k, NULL, &s, &used);
            if (how == 2) o--;                  /* the base, before I */
            *o++ = c[k];
            k += used;
        }
        j = (int)(o - out);
        i = i - lit1 - lit2;                    /* on to the ops after the DO */
        while (out[i].op != I_DO || out[i].a != id) i++;
        free(d->code.a);
        d->code.a = out; d->code.n = j; d->code.cap = n + 9;
        free(d->labpos); d->labpos = NULL;
    }
    free(noptr);
    return step;
}

int held_to(Def *d, int i, int end)
{
    int j, p, again;
    do {
        for (again = 0, j = end + 1; j < d->code.n; j++) {
            Ir *x = &d->code.a[j];
            int L = x->op == I_BRANCH || x->op == I_0BRANCH ? x->a : x->op == I_LOOP || x->op == I_PLOOP ? x->b : -1;
            if (L < 0) continue;
            for (p = i + 1; p <= end && !(d->code.a[p].op == I_LABEL && d->code.a[p].a == L); p++) ;
            if (p <= end) { end = j; again = 1; }
        }
    } while (again);
    return end;
}

/* Follow the code from the op after the >R at i, along every jump, until its slot gets another
 * value: marks in seen[] the ops where the slot holds the value of that >R. */
static void reach(Def *d, int i, const int *lab, char *seen)
{
    VEC(int) work = { 0 };
    int slot = d->code.a[i].a;
    VEC_PUSH(work, i + 1);
    while (work.n) {
        int p = work.a[--work.n];
        while (p < d->code.n && !seen[p]) {
            Ir *x = &d->code.a[p];
            seen[p] = 1;
            if (x->op == I_EXIT || (x->op == I_RPUSH && x->a == slot)) break;
            if (x->op == I_BRANCH) { p = lab[x->a]; continue; }
            if (x->op == I_LEAVE) { p = lab[x->c]; continue; }
            if (x->op == I_0BRANCH) VEC_PUSH(work, lab[x->a]);
            if (x->op == I_DO && x->b) VEC_PUSH(work, lab[x->c]);
            if (x->op == I_LOOP || x->op == I_PLOOP) VEC_PUSH(work, lab[x->b]);
            p++;
        }
    }
    free(work.a);
}

int held_alone(Def *d, int i, int end)
{
    int n = d->code.n, *lab = xcalloc((size_t)d->nlabels + 1, sizeof(int)), j, k, ok = 1;
    char *seen = xcalloc((size_t)n + 1, 1);
#define SLOT_USE(j) ((d->code.a[j].op == I_RPOP || d->code.a[j].op == I_RFETCH) && d->code.a[j].a == d->code.a[i].a)
    for (j = 0; j < n; j++) if (d->code.a[j].op == I_LABEL) lab[d->code.a[j].a] = j;
    reach(d, i, lab, seen);
    for (j = 0; j < n && ok; j++) if (seen[j] && SLOT_USE(j) && (j <= i || j > end)) ok = 0;
    for (k = 0; k < n && ok; k++) {                 /* the other values of the slot */
        if (k == i || d->code.a[k].op != I_RPUSH || d->code.a[k].a != d->code.a[i].a) continue;
        memset(seen, 0, (size_t)n);
        reach(d, k, lab, seen);
        for (j = i + 1; j <= end; j++) if (seen[j] && SLOT_USE(j)) ok = 0;
    }
#undef SLOT_USE
    free(seen);
    free(lab);
    return ok;
}
