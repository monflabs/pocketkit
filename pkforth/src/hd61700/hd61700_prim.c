/* hd61700_prim.c - HD61700 code generation: the primitives, on the virtual stack
 * (src/gen/vgen.c). An operation takes its operands where they are, in registers or as constants,
 * and leaves its result in a register, or as a condition in the flags for the branch that
 * follows. A runtime routine takes its operands in $0 (the top item), $2, $4 and $6, and leaves its
 * results so (rt_call). gen_prim may take the IR ops that follow (skip_ops).
 *
 * The processor adds and subtracts words, but of registers only, without the carry, and has no
 * signed comparison: a constant from 3 to 255 is added to the low byte and its carry to the
 * high one; a double cell in two steps; and a signed comparison is the unsigned one of the two
 * numbers with their signs inverted. */
#include "hd61700.h"

int newk(H *g) { return gen_newlab(&g->b); }
void klabel(H *g, int k) { gen_klabel(&g->b, k); g->ix_ok = 0; }
void jk(H *g, const char *cc, int k) { ins(g, "JR      %s%s%s__k%d", cc ? cc : "", cc ? "," : "", g->b.wl, k); }

const char *inv_cc(const char *cc)
{
    return !strcmp(cc, "Z") ? "NZ" : !strcmp(cc, "NZ") ? "Z" : !strcmp(cc, "C") ? "NC" : "C";
}

static int is_num(Item *it) { return it->kind == IT_CONST && !it->v.sym; }
static int num(Item *it) { return (int)cell_of(it->v.n); }

/* ---------------------------------------------------------------- moves and constants */

void ld_const(H *g, int r, Value v)
{
    if (!v.sym && cell_of(v.n) == 1) ins(g, "LDW     $%d,$%d", r, ONE);
    else if (!v.sym && !cell_of(v.n) && !g->b.flags_live) ins(g, "XRW     $%d,$%d", r, r);
    else ins(g, "LDW     $%d,%s", r, val_expr(g, v));
}

int item_reg(H *g, Item *it, int t)
{
    if (it->kind == IT_REG) return it->r;
    if (is_num(it) && num(it) == 1) return ONE;
    ld_const(g, t, it->v);
    return t;
}

/* the item, a byte, in a register: 0 and 1 are in $31 and $30 */
static int item_byte(H *g, Item *it, int t)
{
    if (it->kind == IT_REG) return it->r;
    if (is_num(it)) {
        int b = num(it) & 255;
        if (b < 2) return b ? ONE : ZERO;
        ins(g, "LD      $%d,%d", t, b);
        return t;
    }
    ld_const(g, t, it->v);
    return t;
}

/* "OP a,b" for an operation of two registers, whose order does not matter: $0 second is shorter */
static void op2(H *g, const char *op, int a, int b)
{
    if (a == TOS && b != ONE) { int t = a; a = b; b = t; }
    ins(g, "%-7s $%d,$%d", op, a, b);
}

/* the item at depth d in a register of its own, not a cell's: which */
static int own(H *g, int d)
{
    Item *it = top(d);
    if (it->kind == IT_REG && is_cell(it->r)) {
        int r = vg_get_free(&g->b, 0, d + 1);
        it = top(d);
        if (it->kind == IT_REG && is_cell(it->r)) {
            ins(g, "LDW     $%d,$%d", r, it->r);
            it->r = r;
        }
    }
    return vg_own_any(&g->b, d);
}

static int free_reg(H *g) { return vg_get_free(&g->b, 0, 0); }

static void need(H *g, int n)
{
    vg_materialize(&g->b);
    vg_fill(&g->b, n);
}

void canon(H *g, int n)
{
    int d;
    vg_materialize(&g->b);
    while (nvs > n) vg_spill_bottom(&g->b);
    vg_fill(&g->b, n);
    for (d = n - 1; d >= 0; d--) vg_to_reg(&g->b, d, 2 * d);
}

/* a runtime routine: ( in items -- out items ) in $0, $2, $4... */
static void rt_call(H *g, const char *rt, int in, int out)
{
    canon(g, in);
    ins(g, "CAL     %s", rt);
    nvs = 0;
    while (out--) vpush_reg(2 * out);
    g->ix_ok = 0;
}

/* rt_emit: the character in $0. It keeps the registers of the other items. */
static void emit(H *g)
{
    vg_own(&g->b, 0, TOS);
    vdrop();
    ins(g, "CAL     rt_emit");
    g->ix_ok = 0;
}

static void emit_c(H *g, int c)
{
    vg_materialize(&g->b);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    vpush_const(val_num(c));
    emit(g);
}

void set_flag(Gen *g, const char *cc, int r)
{
    int k = gen_newlab(g);
    gen_ins(g, "LDW     $%d,0", r);
    gen_ins(g, "JR      %s,%s__k%d", inv_cc(cc), g->wl, k);
    gen_ins(g, "SBW     $%d,$%d", r, ONE);
    gen_klabel(g, k);
}

/* the primitive that follows IR op i, or -1; is it an IF, or a test that keeps a condition? */
static int next_prim(Def *d, int i) { return i + 1 < d->code.n && d->code.a[i + 1].op == I_PRIM ? d->code.a[i + 1].a : -1; }
static int only_tested(Def *d, int i)
{
    int q = next_prim(d, i);
    return q == P_ZEQ || q == P_ZNE || (i + 1 < d->code.n && d->code.a[i + 1].op == I_0BRANCH);
}

/* ---------------------------------------------------------------- arithmetic */

void add_n(H *g, int r, int n)
{
    int m = n < 0 ? -n : n, i;
    const char *add = n < 0 ? "SB" : "AD";
    if (m <= 2) { for (i = 0; i < m; i++) ins(g, "%sW     $%d,$%d", add, r, ONE); return; }
    if (!(m & 255)) { ins(g, "%s      $%d,%d", add, r + 1, m >> 8 & 255); return; }
    if (m < 256) {
        int k = newk(g);
        ins(g, "%s      $%d,%d", add, r, m);
        ins(g, "JR      NC,%s__k%d", g->b.wl, k);
        ins(g, "%s      $%d,$%d", add, r + 1, ONE);
        gen_klabel(&g->b, k);
        return;
    }
    {
        int t = r == T0 ? T1 : T0;
        ins(g, "LDW     $%d,%d", t, n);
        ins(g, "ADW     $%d,$%d", r, t);
    }
}

static void negate(H *g, int r) { ins(g, "CMPW    $%d", r); }

/* the register r = r * n, n not 0: 1 if that is short enough */
static int mul_n(H *g, int r, int n)
{
    int bits = 0, high = 0, i;
    unsigned u = (unsigned)(n < 0 ? -n : n);
    for (i = 0; i < 16; i++) if (u >> i & 1) { bits++; high = i; }
    if (bits > 1 && (high + 2 * bits > 13 || g->b.p->opt_size)) return 0;
    if (bits > 1) {
        ins(g, "LDW     $%d,$%d", T0, r);
        for (i = high - 1; i >= 0; i--) {
            ins(g, "BIUW    $%d", r);
            if (u >> i & 1) ins(g, "ADW     $%d,$%d", r, T0);
        }
    } else {
        if (high >= 8) { ins(g, "BYUW    $%d", r); high -= 8; }
        if (high >= 4) { ins(g, "DIUW    $%d", r); high -= 4; }
        while (high--) ins(g, "BIUW    $%d", r);
    }
    if (n < 0) negate(g, r);
    return 1;
}

/* the C flag = the sign of the word in r */
static void sign(H *g, int r) { ins(g, "ADC     $%d,&H80", r + 1); }

/* r shifted right by n bits (0 to 15) */
static void shr_n(H *g, int r, int n)
{
    if (n >= 8) { ins(g, "BYDW    $%d", r + 1); n -= 8; }
    if (n >= 4) { ins(g, "DIDW    $%d", r + 1); n -= 4; }
    while (n--) ins(g, "BIDW    $%d", r + 1);
}

/* r / 2^k (1 to 14), rounded toward zero: a negative one gets 2^k - 1 added before the shift */
static void quot_pow2(H *g, int r, int k)
{
    int z = newk(g), n = (1 << k) - 1;
    sign(g, r);
    jk(g, "NC", z);
    if (n == 1) ins(g, "ADW     $%d,$%d", r, ONE);
    else if (n < 256) { ins(g, "AD      $%d,%d", r, n); jk(g, "NC", z); ins(g, "AD      $%d,$%d", r + 1, ONE); }
    else add_n(g, r, n);
    gen_klabel(&g->b, z);
    if (k >= 8) {                               /* the high byte, and its sign above it */
        int j = newk(g);
        ins(g, "LD      $%d,$%d", r, r + 1);
        ins(g, "LD      $%d,$%d", r + 1, ZERO);
        ins(g, "ADC     $%d,&H80", r);
        jk(g, "NC", j);
        ins(g, "LD      $%d,&HFF", r + 1);
        gen_klabel(&g->b, j);
        k -= 8;
    }
    while (k--) { sign(g, r); ins(g, "RODW    $%d", r + 1); }
}

/* / MOD /MOD by 2^k without the routine; not with --size. The remainder is n - (n / 2^k) * 2^k. */
static int v_div(H *g, Prim p)
{
    int k, r, q, s;
    if (g->b.p->opt_size) return 0;
    need(g, 2);
    if (!is_num(top(0)) || top(1)->kind != IT_REG) return 0;
    for (k = 14; k && num(top(0)) != 1 << k; k--) ;
    if (!k) return 0;
    vdrop();
    if (p == P_SLASH) { quot_pow2(g, own(g, 0), k); return 1; }
    if (p == P_MOD && k <= 8) {                 /* the low byte: ((n + m) AND m) - m, when n is negative */
        int neg = newk(g), end = newk(g), m = (1 << k) - 1;
        r = own(g, 0);
        sign(g, r);
        ins(g, "LD      $%d,$%d", r + 1, ZERO);
        jk(g, "C", neg);
        ins(g, "AN      $%d,%d", r, m);
        jk(g, NULL, end);
        gen_klabel(&g->b, neg);
        ins(g, "AD      $%d,%d", r, m);
        ins(g, "AN      $%d,%d", r, m);
        ins(g, "SB      $%d,%d", r, m);
        jk(g, "NC", end);
        ins(g, "LD      $%d,&HFF", r + 1);
        gen_klabel(&g->b, end);
        return 1;
    }
    own(g, 0);
    q = vg_get_free(&g->b, 0, 1);
    r = top(0)->r;                              /* (spilling may have moved the stack) */
    ins(g, "LDW     $%d,$%d", q, r);
    vpush_reg(q);
    quot_pow2(g, q, k);
    s = T1;
    ins(g, "LDW     $%d,$%d", s, q);
    mul_n(g, s, 1 << k);
    ins(g, "SBW     $%d,$%d", r, s);
    if (p == P_MOD) vdrop();
    return 1;
}

static void swap_top2(void) { Item t = *top(0); *top(0) = *top(1); *top(1) = t; }

/* op commutes: work in the item of the two that is alone in its register, better $0, where the
 * result is needed at a call */
static void choose_dest(void)
{
    Item *a = top(1), *b = top(0);
    int a_own = a->kind == IT_REG && refs(a->r) == 1 && !is_cell(a->r);
    int b_own = b->kind == IT_REG && refs(b->r) == 1 && !is_cell(b->r);
    if (b_own && (!a_own || b->r == TOS)) swap_top2();
}

static int offset_mem(H *g, Def *d, int i, int n);

static void v_add(H *g, Def *d, int i, int neg)
{
    Item *a, *b;
    int r;
    need(g, 2);
    if (!neg && top(1)->kind == IT_CONST) swap_top2();
    b = top(0);
    if (is_num(b)) {
        int n = neg ? cell_of(-(long)num(b)) : num(b);
        a = top(1);
        vdrop();
        if (a->kind == IT_CONST) { a->v.n = cell_of(a->v.n + n); return; }
        if (offset_mem(g, d, i, n)) return;
        r = own(g, 0);
        add_n(g, r, n);
        return;
    }
    if (!neg) choose_dest();
    r = own(g, 1);
    ins(g, "%-7s $%d,$%d", neg ? "SBW" : "ADW", r, item_reg(g, top(0), T0));
    vdrop();
}

/* a byte of an AND, OR or XOR with a constant */
static void logic_byte(H *g, Prim p, int r, int k)
{
    if (p == P_AND && k == 0) ins(g, "LD      $%d,$%d", r, ZERO);
    else if (p == P_OR && k == 255) ins(g, "LD      $%d,255", r);
    else if (k != (p == P_AND ? 255 : 0)) {
        if (p == P_XOR && k == 255) ins(g, "INV     $%d", r);
        else ins(g, "%-7s $%d,%d", p == P_AND ? "AN" : p == P_OR ? "OR" : "XR", r, k);
    }
}

static void v_logic(H *g, Def *d, int i, Prim p)
{
    const char *op = p == P_AND ? "ANW" : p == P_OR ? "ORW" : "XRW";
    int r;
    need(g, 2);
    if (top(1)->kind == IT_CONST) swap_top2();
    if (p == P_AND && only_tested(d, i)) {
        Item *a = top(1), *b = top(0);
        int k = is_num(b) ? num(b) & 0xFFFF : -1, ra = item_reg(g, a, T0);
        if (k >= 0 && k < 256) ins(g, "ANC     $%d,%d", ra, k);
        else if (k >= 0 && !(k & 255)) ins(g, "ANC     $%d,%d", ra + 1, k >> 8);
        else op2(g, "ANCW", ra, item_reg(g, b, T1));
        vdrop(); vdrop();
        vpush_cond("NZ");
        return;
    }
    if (is_num(top(0))) {
        int k = num(top(0)) & 0xFFFF;
        vdrop();
        r = own(g, 0);
        if (p == P_XOR && k == 0xFFFF) { ins(g, "INVW    $%d", r); return; }
        logic_byte(g, p, r, k & 255);
        logic_byte(g, p, r + 1, k >> 8);
        return;
    }
    choose_dest();
    r = own(g, 1);
    ins(g, "%-7s $%d,$%d", op, r, item_reg(g, top(0), T0));
    vdrop();
}

/* ---------------------------------------------------------------- comparisons */

/* the flags of r: Z when it is 0 */
static void test_reg(H *g, int r) { ins(g, "ANCW    $%d,$%d", r, r); }

/* the item with its sign inverted: in its register when nothing else uses it (last: the item is
 * then dropped), else in t */
static int biased(H *g, Item *it, int t, int last)
{
    if (is_num(it)) { ld_const(g, t, val_num(cell_of(num(it) ^ 0x8000L))); return t; }
    if (it->kind == IT_REG && last && refs(it->r) == 1 && !is_cell(it->r)) t = it->r;
    else if (it->kind == IT_REG) ins(g, "LDW     $%d,$%d", t, it->r);
    else ld_const(g, t, it->v);
    ins(g, "XR      $%d,&H80", t + 1);
    return t;
}

/* the C flag = a < b, signed or not; last: both items are dropped after */
static void less(H *g, Item *a, Item *b, int is_signed, int last)
{
    int ra, rb;
    if (is_signed) {
        ra = biased(g, a, T0, last && !(b->kind == IT_REG && a->kind == IT_REG && b->r == a->r));
        rb = biased(g, b, T1, last && !(b->kind == IT_REG && a->kind == IT_REG && b->r == a->r));
    } else { ra = item_reg(g, a, T0); rb = item_reg(g, b, T1); }
    ins(g, "SBCW    $%d,$%d", ra, rb);
}

static void v_compare(H *g, Prim p)
{
    Item *a, *b;
    const char *cc = "C";
    need(g, 2);
    if (top(1)->kind == IT_CONST && top(0)->kind != IT_CONST) {
        swap_top2();
        p = p == P_LT ? P_GT : p == P_GT ? P_LT : p == P_ULT ? P_UGT : p == P_UGT ? P_ULT : p;
    }
    a = top(1); b = top(0);
    if (p == P_EQ || p == P_NE) {
        if (is_num(b) && !num(b)) test_reg(g, item_reg(g, a, T0));
        else op2(g, "SBCW", item_reg(g, a, T0), item_reg(g, b, T1));
        cc = p == P_EQ ? "Z" : "NZ";
    } else if (is_num(b) && (p == P_LT ? num(b) == 0 : p == P_GT && num(b) == -1)) {
        sign(g, item_reg(g, a, T0));
        if (p == P_GT) cc = "NC";
    } else if (p == P_LT || p == P_ULT) less(g, a, b, p == P_LT, 1);
    else less(g, b, a, p == P_GT, 1);
    vdrop(); vdrop();
    vpush_cond(cc);
}

/* MAX MIN UMAX UMIN */
static void v_select(H *g, Prim p)
{
    int k = newk(g), r, b;
    need(g, 2);
    if (top(1)->kind == IT_CONST) swap_top2();
    r = own(g, 1);
    less(g, top(1), top(0), p == P_MAX || p == P_MIN, 0);
    jk(g, p == P_MAX || p == P_UMAX ? "NC" : "C", k);
    b = item_reg(g, top(0), T1);                            /* (no flag is read after this) */
    ins(g, "LDW     $%d,$%d", r, b);
    gen_klabel(&g->b, k);
    vdrop();
}

int v_test_zero(Gen *gb)
{
    H *g = (H *)gb;
    if (top(0)->kind != IT_REG) return 0;
    test_reg(g, top(0)->r);
    vdrop();
    return 1;
}

/* 0= 0<> */
static void v_zero(H *g, int eq)
{
    if (nvs && top(0)->kind == IT_COND) {
        if (eq) top(0)->cc = inv_cc(top(0)->cc);
        return;
    }
    need(g, 1);
    test_reg(g, item_reg(g, top(0), T0));
    vdrop();
    vpush_cond(eq ? "Z" : "NZ");
}

/* ---------------------------------------------------------------- memory */

/* IX = the address v */
static void ix_const(H *g, Value v)
{
    if (g->ix_ok && g->ix.sym == v.sym && cell_of(g->ix.n) == cell_of(v.n)) return;
    ins(g, "PRE     IX,%s", val_expr(g, v));
    g->ix_ok = 1;
    g->ix = v;
}

static void ix_reg(H *g, int r) { ins(g, "PRE     IX,$%d", r); g->ix_ok = 0; }

/* IX = the item, an address */
static void ix_item(H *g, Item *a) { if (a->kind == IT_CONST) ix_const(g, a->v); else ix_reg(g, a->r); }

/* the memory operand of an address that is dropped next: ($a), or (IX+$31) */
static const char *mem(H *g, Item *a)
{
    static char t[16];
    if (a->kind == IT_REG) { snprintf(t, sizeof t, "($%d)", a->r); return t; }
    ix_const(g, a->v);
    return "(IX+$31)";
}

/* Is the byte that the C@ at IR op i reads only tested, or compared with a constant? Then the
 * condition cc, after "ANC r,r" (*k = -1) or "SBC r,*k"; and the ops that it takes, or -1. */
static int byte_test(Def *d, int i, int *k, const char **cc)
{
    int p;
    *k = -1;
    *cc = "NZ";
    if (only_tested(d, i)) return 0;
    if (i + 2 >= d->code.n || d->code.a[i + 1].op != I_LIT || d->code.a[i + 1].v.sym || d->code.a[i + 2].op != I_PRIM) return -1;
    *k = (int)cell_of(d->code.a[i + 1].v.n);
    p = d->code.a[i + 2].a;
    if (*k < 0 || *k > 254) return -1;
    if (p == P_GT || p == P_UGT) { ++*k; *cc = "NC"; }
    else if (p == P_LT || p == P_ULT) *cc = "C";
    else if (p == P_EQ) *cc = "Z";
    else if (p != P_NE) return -1;
    return 2;
}

/* C@ at IR op i, from the operand m, its address dropped: the byte, or the condition */
static void load_byte(H *g, Def *d, int i, const char *m)
{
    const char *cc;
    int k, r, took = byte_test(d, i, &k, &cc);
    if (took >= 0) {
        ins(g, "LD      $%d,%s", T0, m);
        if (k < 0) ins(g, "ANC     $%d,$%d", T0, T0); else ins(g, "SBC     $%d,%d", T0, k);
        vpush_cond(cc);
        g->b.skip_ops += took;
        return;
    }
    r = free_reg(g);
    ins(g, "LD      $%d,%s", r, m);
    ins(g, "LD      $%d,$%d", r + 1, ZERO);
    vpush_reg(r);
}

/* the address is register r + n, and IR op i + 1 uses it: @ C@ ! C! +!. The item r is on top. */
static int offset_mem(H *g, Def *d, int i, int n)
{
    int p = next_prim(d, i), r;
    char lo[16], hi[16];
    if (!(p == P_FETCH || p == P_CFETCH || p == P_STORE || p == P_CSTORE || p == P_PSTORE)) return 0;
    if (n < -255 || n > 254 || (n >= -1 && n <= 1 && !is_cell(top(0)->r) && refs(top(0)->r) == 1)) return 0;
    if (p != P_FETCH && p != P_CFETCH) need(g, 2);
    snprintf(lo, sizeof lo, "(IX%+d)", n);
    snprintf(hi, sizeof hi, "(IX%+d)", n + 1);
    ix_reg(g, top(0)->r);
    vdrop();
    g->b.skip_ops = 1;
    if (p == P_FETCH) {
        r = free_reg(g);
        ins(g, "LD      $%d,%s", r, lo);
        ins(g, "LD      $%d,%s", r + 1, hi);
        vpush_reg(r);
    } else if (p == P_CFETCH) {
        load_byte(g, d, i + 1, lo);
    } else {
        if (p == P_STORE) {
            r = item_reg(g, top(0), T0);
            ins(g, "ST      $%d,%s", r, lo);
            ins(g, "ST      $%d,%s", r + 1, hi);
        } else if (p == P_CSTORE) ins(g, "ST      $%d,%s", item_byte(g, top(0), T0), lo);
        else {
            r = item_reg(g, top(0), T0);
            ins(g, "LD      $%d,%d", T1, n < 0 ? -n : n);
            ins(g, "ADW     (IX%c$%d),$%d", n < 0 ? '-' : '+', T1, r);
        }
        vdrop();
    }
    return 1;
}

static void v_fetch(H *g, Def *d, int i, int byte)
{
    const char *m;
    int r;
    need(g, 1);
    m = mem(g, top(0));
    vdrop();
    if (byte) { load_byte(g, d, i, m); return; }
    r = free_reg(g);
    ins(g, "LDW     $%d,%s", r, m);
    vpush_reg(r);
}

static void v_store(H *g, Prim p)
{
    int x;
    need(g, 2);
    x = p == P_CSTORE ? item_byte(g, top(1), T0) : item_reg(g, top(1), T0);
    if (p == P_PSTORE) { ix_item(g, top(0)); ins(g, "ADW     (IX+$31),$%d", x); }
    else { const char *m = mem(g, top(0)); ins(g, "%-7s $%d,%s", p == P_CSTORE ? "ST" : "STW", x, m); }
    vdrop(); vdrop();
}

/* ---------------------------------------------------------------- double cells: the high one on top */

/* hi += the carry (or -= the borrow) of the operation just made */
static void carry_into(H *g, const char *op, int hi)
{
    int k = newk(g);
    jk(g, "NC", k);
    ins(g, "%-7s $%d,$%d", op, hi, ONE);
    gen_klabel(&g->b, k);
}

static void d_negate(H *g, int lo, int hi)
{
    int k = newk(g);
    ins(g, "INVW    $%d", hi);
    ins(g, "CMPW    $%d", lo);
    jk(g, "NZ", k);
    ins(g, "ADW     $%d,$%d", hi, ONE);
    gen_klabel(&g->b, k);
}

/* D+ D- ( lo1 hi1 lo2 hi2 ) */
static void d_add(H *g, const char *op)
{
    int lo, hi;
    need(g, 4);
    lo = own(g, 3);
    hi = own(g, 2);
    ins(g, "%-7s $%d,$%d", op, lo, item_reg(g, top(1), T0));
    carry_into(g, op, hi);
    ins(g, "%-7s $%d,$%d", op, hi, item_reg(g, top(0), T0));
    vdrop(); vdrop();
}

/* D= D< DU< */
static void d_compare(H *g, Prim p)
{
    int k = newk(g), lo1, hi1, lo2, hi2;
    need(g, 4);
    lo1 = item_reg(g, top(3), T0);
    lo2 = item_reg(g, top(1), T1);
    if (p == P_DEQ) {
        op2(g, "SBCW", lo1, lo2);
        jk(g, "NZ", k);
        op2(g, "SBCW", item_reg(g, top(2), T0), item_reg(g, top(0), T1));
        gen_klabel(&g->b, k);
    } else {
        if (p == P_DLT) {
            hi1 = own(g, 2);
            hi2 = own(g, 0);
            ins(g, "XR      $%d,&H80", hi1 + 1);
            ins(g, "XR      $%d,&H80", hi2 + 1);
        } else {
            hi1 = own(g, 2);                                /* (T0 and T1 may hold the low cells) */
            hi2 = own(g, 0);
        }
        if (top(3)->kind == IT_REG) lo1 = top(3)->r;        /* they may have moved */
        if (top(1)->kind == IT_REG) lo2 = top(1)->r;
        ins(g, "SBCW    $%d,$%d", hi1, hi2);
        jk(g, "NZ", k);
        ins(g, "SBCW    $%d,$%d", lo1, lo2);
        gen_klabel(&g->b, k);
    }
    vdrop(); vdrop(); vdrop(); vdrop();
    vpush_cond(p == P_DEQ ? "Z" : "C");
}

/* ---------------------------------------------------------------- the primitives */

/* a runtime routine for the primitive: its operands and results are prim_info's */
static const struct { Prim p; const char *rt; } ROUTINE[] = {
    { P_SLASH, "rt_slash" }, { P_MOD, "rt_mod" }, { P_SLMOD, "rt_slmod" }, { P_STARSLASH, "rt_starslash" },
    { P_STARSLMOD, "rt_starslmod" }, { P_LSHIFT, "rt_lshift" }, { P_RSHIFT, "rt_rshift" }, { P_STAR, "rt_star" },
    { P_MSTAR, "rt_mstar" }, { P_UMSTAR, "rt_umstar" }, { P_UMSLMOD, "rt_umslmod" }, { P_SMREM, "rt_smrem" },
    { P_FMMOD, "rt_fmmod" }, { P_DTOS, "rt_dtos" },
    { P_CMOVE, "rt_cmove" }, { P_CMOVEUP, "rt_cmoveup" }, { P_MOVE, "rt_move" }, { P_FILL, "rt_fill" }, { P_TYPE, "rt_type" },
    /* floating point: IEEE 754 binary32 in two cells (rt/hd61700/f*.asm) */
    { P_FPLUS, "rt_fplus" }, { P_FMINUS, "rt_fminus" }, { P_FSTAR, "rt_fstar" }, { P_FSLASH, "rt_fslash" },
    { P_FTRUNC, "rt_ftrunc" }, { P_FLOOR, "rt_floor" }, { P_FROUND, "rt_fround" }, { P_DTOF, "rt_dtof" },
    { P_FTOD, "rt_ftod" }, { P_FSCALE, "rt_fscale" }, { P_FCMP, "rt_fcmpd" }, { P_FSCMP, "rt_fscmp" },
    /* f64's limbs (f64limb.asm) */
    { P_NADD, "rt_nadd" }, { P_NSUB, "rt_nsub" }, { P_NMULS, "rt_nmuls" }, { P_NMULADD, "rt_nmuladd" },
    { P_NMULSUB, "rt_nmulsub" }, { P_NSHL, "rt_nshl" }, { P_NSHR, "rt_nshr" }, { P_NCMP, "rt_ncmp" },
    { P_NDIVS, "rt_ndivs" }, { P_CLZ, "rt_clz" },
    /* f32-stack's arithmetic in place (fstack.asm) */
    { P_FSPLUS, "rt_fsplus" }, { P_FSMINUS, "rt_fsminus" }, { P_FSSTAR, "rt_fsstar" }, { P_FSSLASH, "rt_fsslash" },
    { P_FSTRUNC, "rt_fstrunc" }, { P_FSFLOOR, "rt_fsfloor" }, { P_FSROUND, "rt_fsround" },
};

static void push_sym(H *g, const char *name)
{
    Value v = { 0 };
    v.sym = sym_rt(g->b.p, name);
    vg_materialize(&g->b);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    vpush_const(v);
}

static void push_place(H *g, int addr, const char *name)
{
    if (!addr) { push_sym(g, name); return; }
    vg_materialize(&g->b);
    if (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
    vpush_const(val_num(cell_of(addr)));
}

void gen_prim(H *g, Def *d, int i)
{
    Ir *x = &d->code.a[i];
    Prim p = (Prim)x->a;
    int r, s, k;
    size_t t;
    if (p == P_ZEQ || p == P_ZNE) { v_zero(g, p == P_ZEQ); return; }
    vg_materialize(&g->b);
    if (vg_fold(p) || vg_stackop(&g->b, p)) return;
    switch (p) {
    /* stack */
    case P_QDUP:
        k = newk(g);
        vg_flush(&g->b);
        test_reg(g, TOS);
        jk(g, "Z", k);
        ins(g, "PHUW    $1");
        klabel(g, k);
        return;
    case P_TWOSWAP: {                                       /* ( a b c d -- c d a b ) */
        Item a, b;
        need(g, 4);
        a = *top(3); b = *top(2);
        *top(3) = *top(1); *top(2) = *top(0);
        *top(1) = a; *top(0) = b;
        return;
    }
    case P_TWOOVER:
        need(g, 4);
        while (nvs > VS_MAX - 3) vg_spill_bottom(&g->b);
        vs[nvs] = vs[nvs - 4]; vs[nvs + 1] = vs[nvs - 3];
        nvs += 2;
        return;
    case P_PICK:
        need(g, 1);
        if (is_num(top(0)) && num(top(0)) >= 0 && num(top(0)) <= 3) {
            k = num(top(0));
            vdrop();
            need(g, k + 1);
            vs[nvs] = vs[nvs - 1 - k];
            nvs++;
            return;
        }
        vg_flush(&g->b);
        ins(g, "BIUW    $0");
        ins(g, "GRE     US,$%d", T0);
        ins(g, "ADW     $%d,$0", T0);
        ins(g, "LDW     $0,($%d)", T0);
        return;
    case P_DEPTH:
        vg_flush(&g->b);
        ins(g, "GRE     US,$%d", T0);
        ins(g, "PHUW    $1");
        ins(g, "PRE     IX,rt_sp0");
        ins(g, "LDW     $0,(IX+$31)");
        ins(g, "SBW     $0,$%d", T0);
        ins(g, "BIDW    $1");
        g->ix_ok = 0;
        return;
    case P_CLEAR:
        vg_flush(&g->b);
        ins(g, "PRE     IX,rt_sp0");
        ins(g, "LDW     $0,(IX+$31)");
        ins(g, "PRE     US,$0");
        g->ix_ok = 0;
        return;
    case P_SPFETCH: vg_flush(&g->b); ins(g, "PHUW    $1"); ins(g, "GRE     US,$0"); return;
    case P_SPSTORE: vg_flush(&g->b); ins(g, "PRE     US,$0"); ins(g, "PPUW    $0"); return;

    /* arithmetic */
    case P_PLUS: v_add(g, d, i, 0); return;
    case P_MINUS: v_add(g, d, i, 1); return;
    case P_INC: case P_CHARPLUS: case P_DEC: case P_INC2: case P_CELLPLUS: case P_DEC2:
        need(g, 1);
        k = p == P_DEC ? -1 : p == P_DEC2 ? -2 : p == P_INC || p == P_CHARPLUS ? 1 : 2;
        if (top(0)->kind == IT_CONST) { top(0)->v.n = cell_of(top(0)->v.n + k); return; }
        if (offset_mem(g, d, i, k)) return;
        r = own(g, 0);
        add_n(g, r, k);
        return;
    case P_STAR:
        need(g, 2);
        if (is_num(top(1))) swap_top2();
        if (is_num(top(0)) && num(top(0))) {
            Item it = *top(0);
            vdrop();
            r = own(g, 0);
            if (mul_n(g, r, num(&it))) return;
            vpush_const(it.v);
        }
        break;
    case P_SLASH: case P_MOD: case P_SLMOD: if (v_div(g, p)) return; break;
    case P_NEGATE: need(g, 1); negate(g, own(g, 0)); return;
    case P_INVERT: need(g, 1); ins(g, "INVW    $%d", own(g, 0)); return;
    case P_ABS:
        need(g, 1);
        k = newk(g);
        r = own(g, 0);
        sign(g, r);
        jk(g, "NC", k);
        negate(g, r);
        gen_klabel(&g->b, k);
        return;
    case P_MAX: case P_MIN: case P_UMAX: case P_UMIN: v_select(g, p); return;
    case P_CELLS: case P_TWOSTAR: need(g, 1); ins(g, "BIUW    $%d", own(g, 0)); return;
    case P_TWOSLASH: need(g, 1); r = own(g, 0); sign(g, r); ins(g, "RODW    $%d", r + 1); return;
    case P_CHARS: case P_ALIGNED: return;
    case P_LSHIFT: case P_RSHIFT:
        need(g, 2);
        if (is_num(top(0))) {
            k = num(top(0));
            vdrop();
            r = own(g, 0);
            if (k < 0 || k > 15) ins(g, "XRW     $%d,$%d", r, r);
            else if (p == P_RSHIFT) shr_n(g, r, k);
            else mul_n(g, r, (int)cell_of((int64_t)1 << k));
            return;
        }
        break;
    case P_STOD:
        need(g, 1);
        while (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
        sign(g, item_reg(g, top(0), T0));
        vpush_cond("C");
        return;
    case P_MPLUS:                                           /* ( lo hi n -- lo hi ) */
        need(g, 3);
        r = own(g, 2);
        s = own(g, 1);
        k = item_reg(g, top(0), T0);
        ins(g, "ADW     $%d,$%d", r, k);
        carry_into(g, "ADW", s);
        sign(g, k);
        carry_into(g, "SBW", s);
        vdrop();
        return;
    case P_DPLUS: d_add(g, "ADW"); return;
    case P_DMINUS: d_add(g, "SBW"); return;
    case P_DNEGATE: need(g, 2); r = own(g, 1); s = own(g, 0); d_negate(g, r, s); return;
    case P_DABS:
        need(g, 2);
        k = newk(g);
        r = own(g, 1); s = own(g, 0);
        sign(g, s);
        jk(g, "NC", k);
        d_negate(g, r, s);
        gen_klabel(&g->b, k);
        return;
    case P_D2STAR: need(g, 2); r = own(g, 1); s = own(g, 0); ins(g, "BIUW    $%d", r); ins(g, "ROUW    $%d", s); return;
    case P_D2SLASH:
        need(g, 2);
        r = own(g, 1); s = own(g, 0);
        sign(g, s);
        ins(g, "RODW    $%d", s + 1);
        ins(g, "RODW    $%d", r + 1);
        return;

    /* logic and comparison */
    case P_AND: case P_OR: case P_XOR: v_logic(g, d, i, p); return;
    case P_EQ: case P_NE: case P_LT: case P_GT: case P_ULT: case P_UGT: v_compare(g, p); return;
    case P_ZLT: need(g, 1); sign(g, item_reg(g, top(0), T0)); vdrop(); vpush_cond("C"); return;
    case P_ZGT: need(g, 1); vpush_const(val_num(0)); v_compare(g, P_GT); return;
    case P_WITHIN:                                          /* ( n lo hi ): (n-lo) U< (hi-lo) */
        need(g, 3);
        r = own(g, 2);
        if (is_num(top(1)) && is_num(top(0))) {
            k = num(top(0)) - num(top(1));
            add_n(g, r, cell_of(-(long)num(top(1))));
            ld_const(g, T0, val_num(cell_of(k)));
            s = T0;
        } else {
            s = own(g, 0);
            k = item_reg(g, top(1), T0);
            ins(g, "SBW     $%d,$%d", s, k);
            ins(g, "SBW     $%d,$%d", r, k);
        }
        ins(g, "SBCW    $%d,$%d", r, s);
        vdrop(); vdrop(); vdrop();
        vpush_cond("C");
        return;
    case P_DZEQ:
        need(g, 2);
        op2(g, "ORCW", item_reg(g, top(1), T0), item_reg(g, top(0), T1));
        vdrop(); vdrop();
        vpush_cond("Z");
        return;
    case P_DZLT: need(g, 2); sign(g, item_reg(g, top(0), T0)); vdrop(); vdrop(); vpush_cond("C"); return;
    case P_DEQ: case P_DLT: case P_DULT: d_compare(g, p); return;

    /* memory */
    case P_FETCH: v_fetch(g, d, i, 0); return;
    case P_CFETCH: v_fetch(g, d, i, 1); return;
    case P_STORE: case P_CSTORE: case P_PSTORE: v_store(g, p); return;
    case P_ON: case P_OFF:
        need(g, 1);
        vpush_const(val_num(p == P_ON ? -1 : 0));
        swap_top2();
        v_store(g, P_STORE);
        return;
    case P_TWOFETCH:                                        /* the high cell is first */
        need(g, 1);
        ix_item(g, top(0));
        vdrop();
        while (nvs >= VS_MAX - 2) vg_spill_bottom(&g->b);
        r = free_reg(g);
        vpush_reg(r);
        s = vg_get_free(&g->b, 0, 1);
        r = top(0)->r;
        ins(g, "LDIW    $%d,(IX+$31)", s);
        ins(g, "LDW     $%d,(IX+$31)", r);
        vpush_reg(s);
        g->ix_ok = 0;
        return;
    case P_TWOSTORE:                                        /* ( lo hi a ) */
        need(g, 3);
        ix_item(g, top(0));
        ins(g, "STIW    $%d,(IX+$31)", item_reg(g, top(1), T0));
        ins(g, "STW     $%d,(IX+$31)", item_reg(g, top(2), T0));
        vdrop(); vdrop(); vdrop();
        g->ix_ok = 0;
        return;
    case P_COUNT:
        need(g, 1);
        r = own(g, 0);
        while (nvs >= VS_MAX - 1) vg_spill_bottom(&g->b);
        s = vg_get_free(&g->b, 0, 1);
        r = top(0)->r;
        ins(g, "LD      $%d,($%d)", s, r);
        ins(g, "LD      $%d,$%d", s + 1, ZERO);
        ins(g, "ADW     $%d,$%d", r, ONE);
        vpush_reg(s);
        return;

    /* screen */
    case P_EMIT: need(g, 1); emit(g); return;
    case P_CR: emit_c(g, 10); return;
    case P_SPACE: emit_c(g, 32); return;
    case P_PAGE: emit_c(g, 12); return;
    /* machine words: rt_xy puts the cursor at column $2, row $0; rt_getxy says where it is, and
       keeps $4 */
    case P_ATXY: rt_call(g, "rt_xy", 2, 0); return;
    case P_XSTORE: case P_YSTORE:
        canon(g, 1);
        ins(g, "LDW     $4,$0");
        ins(g, "CAL     rt_getxy");
        ins(g, "LDW     $%d,$4", p == P_XSTORE ? 2 : 0);
        ins(g, "CAL     rt_xy");
        nvs = 0;
        g->ix_ok = 0;
        return;
    case P_XFETCH: case P_YFETCH:
        rt_call(g, "rt_getxy", 0, 2);
        if (p == P_XFETCH) vdrop(); else { Item it = *top(0); vdrop(); vdrop(); vs[nvs++] = it; }
        return;

    /* system */
    case P_EXECUTE: case P_CATCH:
        vg_flush(&g->b);
        ins(g, "LDW     $%d,$0", T0);
        ins(g, "PPUW    $0");
        ins(g, "CAL     %s", p == P_CATCH ? "rt_catch" : "rt_execute");
        g->ix_ok = 0;
        return;
    case P_THROW:
        canon(g, 1);
        test_reg(g, TOS);
        ins(g, "JP      NZ,rt_throw");
        vdrop();
        return;
    case P_BYE: ins(g, "JP      rt_exit"); return;
    case P_UNDEF: ins(g, "JP      rt_undef"); return;
    case P_BASE: push_sym(g, "rt_base"); return;
    case P_PAD: push_place(g, g->b.p->plat->pad, "rt_pad"); return;
    case P_TIB: push_place(g, g->b.p->plat->tib, "rt_tib"); return;
    case P_CATCHING: push_sym(g, "rt_handler"); v_fetch(g, d, i, 0); return;

    /* floats: the sign */
    case P_FNEGATE: need(g, 2); ins(g, "XR      $%d,&H80", own(g, 0) + 1); return;
    case P_FABS: need(g, 2); ins(g, "AN      $%d,&H7F", own(g, 0) + 1); return;
    case P_OUT: case P_INP:
        diag_error(x->loc, "%s: the HD61700 has no I/O ports", prim_info[p].name);
        return;
    default: break;
    }
    for (t = 0; t < sizeof ROUTINE / sizeof ROUTINE[0]; t++)
        if (ROUTINE[t].p == p) { rt_call(g, ROUTINE[t].rt, prim_info[p].in, prim_info[p].out); return; }
    if (prim_mcall(p)) { rt_call(g, prim_needs(p), prim_info[p].in, prim_info[p].out); return; }
    vg_flush(&g->b);                                /* a stack word, with too many items for vgen: with them in memory */
    if (vg_stackop(&g->b, p)) return;
    diag_error(x->loc, "%s is not implemented in the HD61700 back end yet", prim_info[p].name);
}
