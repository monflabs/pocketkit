/* m68kasm.c - the 68000 in pkforth's assembler, in Motorola's syntax, as vasm (mot), Devpac
 * and A68k take it.
 *
 * Instructions: the 68000's, with the sizes .B .W .L (word when none is given) and every
 * addressing mode: Dn, An (SP is A7), (An), (An)+, -(An), d(An), d(An,Xn.W|.L),
 * (ADDR).W, (ADDR).L or ADDR (long), d(PC), d(PC,Xn), #EXPR. A branch without a size (BRA,
 * BNE...) is short when its target is close enough, else word; .S (or .B) and .W choose.
 * Not supported: the 68010+ instructions, MOVEP, ABCD/SBCD/NBCD, CHK, TAS, RESET, MOVE USP.
 * Every 32-bit field that holds the address of a label (an absolute long, an immediate long,
 * DC.L) is listed in AsmResult.relocs, for a loader that moves the program (TI's AMS). */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { K_DN, K_AN, K_IND, K_POSTINC, K_PREDEC, K_DISP, K_INDEX, K_ABSW, K_ABSL, K_PCDISP, K_PCINDEX,
       K_IMM, K_SR, K_CCR, K_REGLIST, K_BAD };

typedef struct {
    int kind, r;
    char expr[256];
    int xa, xr, xlong;          /* the index register: an address register?, its number, .L */
    int mask;                   /* a register list: bit 0 D0 ... bit 15 A7 */
} Op;

static const struct { const char *n; int cc; } CC[] = {
    { "t", 0 }, { "ra", 0 }, { "f", 1 }, { "hi", 2 }, { "ls", 3 }, { "cc", 4 }, { "hs", 4 }, { "cs", 5 },
    { "lo", 5 }, { "ne", 6 }, { "eq", 7 }, { "vc", 8 }, { "vs", 9 }, { "pl", 10 }, { "mi", 11 }, { "ge", 12 },
    { "lt", 13 }, { "gt", 14 }, { "le", 15 }
};

static int cc_of(const char *s)
{
    size_t i;
    for (i = 0; i < sizeof CC / sizeof CC[0]; i++) if (!strcmp(CC[i].n, s)) return CC[i].cc;
    return -1;
}

/* ---------------------------------------------------------------- operands */

static void trim(char *s)
{
    size_t n = strlen(s), i = 0;
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    while (isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, n - i + 1);
}

/* 'd' or 'a' and the number in *n, or 0 */
static int reg(const char *s0, int *n)
{
    char s[8];
    size_t l;
    while (isspace((unsigned char)*s0)) s0++;
    l = strlen(s0);
    while (l && isspace((unsigned char)s0[l - 1])) l--;
    if (l != 2) return 0;
    s[0] = (char)tolower((unsigned char)s0[0]);
    s[1] = (char)tolower((unsigned char)s0[1]);
    if (s[0] == 's' && s[1] == 'p') { *n = 7; return 'a'; }
    if ((s[0] == 'd' || s[0] == 'a') && s[1] >= '0' && s[1] <= '7') { *n = s[1] - '0'; return s[0]; }
    return 0;
}

/* the mask of "d0-d3/a0/a6", or -1 */
static int reglist(const char *s)
{
    int mask = 0;
    char part[ASM_MAX_TEXT + 1];
    while (*s) {
        const char *e = strchr(s, '/'), *dash;
        size_t n = e ? (size_t)(e - s) : strlen(s);
        int ra, rb, na, nb, i, j, k;
        if (n >= sizeof part) return -1;
        memcpy(part, s, n);
        part[n] = 0;
        dash = strchr(part, '-');
        if (dash && strchr(dash + 1, '-')) return -1;
        if (dash) {
            part[dash - part] = 0;
            ra = reg(part, &na);
            rb = reg(dash + 1, &nb);
        } else {
            ra = rb = reg(part, &na);
            nb = na;
        }
        if (!ra || !rb) return -1;
        i = na + (ra == 'a' ? 8 : 0);
        j = nb + (rb == 'a' ? 8 : 0);
        if (j < i) return -1;
        for (k = i; k <= j; k++) mask |= 1 << k;
        s += n;
        if (*s == '/') s++;
    }
    return mask;
}

static int parse_op(Asm *a, const char *s0, Op *o)
{
    char s[256];
    size_t n;
    int r, k;
    memset(o, 0, sizeof *o);
    n = strlen(s0);
    if (n >= sizeof s) { asm_error(a, "operand too long (at most %d characters)", (int)sizeof s - 1); return 0; }
    memcpy(s, s0, n + 1);
    trim(s);
    n = strlen(s);
    if (asm_ieq(s, "sr")) { o->kind = K_SR; return 1; }
    if (asm_ieq(s, "ccr")) { o->kind = K_CCR; return 1; }
    if ((r = reg(s, &k))) { o->kind = r == 'd' ? K_DN : K_AN; o->r = k; return 1; }
    if (s[0] == '#') { o->kind = K_IMM; snprintf(o->expr, sizeof o->expr, "%s", s + 1); return 1; }
    if (strchr(s, '/') || (n == 5 && s[2] == '-' && reg((char[]){ s[0], s[1], 0 }, &k) && reg(s + 3, &k))) {
        int m = reglist(s);
        if (m >= 0) { o->kind = K_REGLIST; o->mask = m; return 1; }
    }
    if (n >= 2 && s[n - 1] == ')') {
        char *lp = strrchr(s, '('), inner[ASM_MAX_TEXT + 1], *comma;
        if (lp && (size_t)(s + n - 1 - lp - 1) < sizeof inner) {
            size_t il = (size_t)(s + n - 1 - lp - 1);
            int is_pc, bk = 0, bn = 0;
            memcpy(inner, lp + 1, il);
            inner[il] = 0;
            comma = strchr(inner, ',');
            if (comma) *comma = 0;
            trim(inner);
            is_pc = asm_ieq(inner, "pc");
            if (!is_pc) bk = reg(inner, &bn);
            if (is_pc || bk) {
                char disp[256];
                /* -(An) and (An), (An)+ come first */
                if (lp == s + 1 && s[0] == '-' && !comma && bk == 'a') { o->kind = K_PREDEC; o->r = bn; return 1; }
                if (lp == s && !comma && bk == 'a') { o->kind = K_IND; o->r = bn; return 1; }
                snprintf(disp, sizeof disp, "%.*s", (int)(lp - s), s);
                trim(disp);
                snprintf(o->expr, sizeof o->expr, "%s", *disp ? disp : "0");
                if (comma) {
                    char x[ASM_MAX_TEXT + 1];
                    char *dot;
                    snprintf(x, sizeof x, "%s", comma + 1);
                    trim(x);
                    dot = strchr(x, '.');
                    o->xlong = 0;
                    if (dot) {
                        if (asm_ieq(dot, ".l")) o->xlong = 1;
                        else if (!asm_ieq(dot, ".w")) { asm_error(a, "bad index register: %s", s); return 0; }
                        *dot = 0;
                    }
                    if (!(r = reg(x, &o->xr))) { asm_error(a, "bad index register: %s", s); return 0; }
                    o->xa = r == 'a';
                    if (is_pc) { o->kind = K_PCINDEX; return 1; }
                    if (bk != 'a') { asm_error(a, "bad base register: %s", s); return 0; }
                    o->kind = K_INDEX;
                    o->r = bn;
                    return 1;
                }
                if (is_pc) { o->kind = K_PCDISP; return 1; }
                if (bk != 'a') { asm_error(a, "bad base register: %s", s); return 0; }
                o->kind = K_DISP;
                o->r = bn;
                return 1;
            }
        }
    }
    if (s[0] == '(' && n >= 2 && s[n - 1] == '+') {
        char t[256];
        snprintf(t, sizeof t, "%.*s", (int)(n - 1), s);
        trim(t);
        if (t[0] == '(' && t[strlen(t) - 1] == ')') {
            t[strlen(t) - 1] = 0;
            if (reg(t + 1, &k) == 'a') { o->kind = K_POSTINC; o->r = k; return 1; }
        }
    }
    if (n > 2 && s[n - 2] == '.' && strchr("wWlL", s[n - 1])) {
        o->kind = tolower((unsigned char)s[n - 1]) == 'w' ? K_ABSW : K_ABSL;
        snprintf(o->expr, sizeof o->expr, "%.*s", (int)(n - 2), s);
        trim(o->expr);
        return 1;
    }
    o->kind = K_ABSL;
    snprintf(o->expr, sizeof o->expr, "%s", s);
    return 1;
}

/* ---------------------------------------------------------------- output */

static void word(Asm *a, long long w) { asm_word(a, w & 0xFFFF, 1, 2); }

static void long_(Asm *a, AVal v)
{
    if (v.known && v.rel != 0 && v.rel != 1) asm_error(a, "not an address or a number");
    asm_reloc(a, v);
    asm_word(a, v.v & 0xFFFFFFFFLL, 1, 4);
}

static long long num(Asm *a, const char *text, long long lo, long long hi, const char *what)
{
    AVal v = asm_expr(a, text);
    if (!v.known) return 0;
    if (v.rel) { asm_error(a, "%s cannot be an address here", what); return 0; }
    if (v.v < lo || v.v > hi) { asm_error(a, "%s out of range: %lld", what, v.v); return 0; }
    return v.v;
}

/* a PC-relative displacement from the extension word now being written */
static long long pcrel(Asm *a, const char *text, int bits)
{
    AVal v = asm_expr(a, text);
    long long d, lim = 1LL << (bits - 1);
    if (!v.known) return 0;
    if (v.rel != 1) { asm_error(a, "a PC-relative operand needs an address"); return 0; }
    d = v.v - (long long)asm_here(a);
    if (d < -lim || d >= lim) {
        asm_error(a, "PC-relative displacement out of range: %lld", d);
        return 0;
    }
    return d;
}

static long long branch_disp(Asm *a, const char *text, int bits)
{
    AVal v = asm_expr(a, text);
    long long d, lim = 1LL << (bits - 1);
    if (!v.known) return 0;
    d = v.v - (long long)(asm_pc(a) + 2);
    if (d < -lim || d >= lim) {
        asm_error(a, "branch out of range: %lld", d);     /* before the last pass: ignored */
        return 0;
    }
    return d;
}

static void brief(Asm *a, const Op *o, long long disp)
{
    word(a, (o->xa ? 1 : 0) << 15 | o->xr << 12 | (o->xlong ? 1 : 0) << 11 | (disp & 0xFF));
}

/* the mode<<3|reg of an operand, or -1 */
static int ea_mode(Asm *a, const Op *o)
{
    switch (o->kind) {
    case K_DN: return o->r;
    case K_AN: return 1 << 3 | o->r;
    case K_IND: return 2 << 3 | o->r;
    case K_POSTINC: return 3 << 3 | o->r;
    case K_PREDEC: return 4 << 3 | o->r;
    case K_DISP: return 5 << 3 | o->r;
    case K_INDEX: return 6 << 3 | o->r;
    case K_ABSW: return 7 << 3 | 0;
    case K_ABSL: return 7 << 3 | 1;
    case K_PCDISP: return 7 << 3 | 2;
    case K_PCINDEX: return 7 << 3 | 3;
    case K_IMM: return 7 << 3 | 4;
    }
    asm_error(a, "bad operand");
    return -1;
}

/* the extension words of an operand, size 0 .B, 1 .W, 2 .L */
static void ea_ext(Asm *a, const Op *o, int size)
{
    switch (o->kind) {
    case K_DISP: word(a, num(a, o->expr, -32768, 32767, "displacement")); break;
    case K_INDEX: brief(a, o, num(a, o->expr, -128, 127, "displacement")); break;
    case K_ABSW: word(a, num(a, o->expr, -32768, 65535, "address")); break;
    case K_ABSL: long_(a, asm_expr(a, o->expr)); break;
    case K_PCDISP: word(a, pcrel(a, o->expr, 16)); break;
    case K_PCINDEX: brief(a, o, pcrel(a, o->expr, 8)); break;
    case K_IMM:
        if (size == 2) long_(a, asm_expr(a, o->expr));
        else if (size == 1) word(a, num(a, o->expr, -32768, 65535, "immediate"));
        else word(a, num(a, o->expr, -128, 255, "immediate") & 0xFF);
        break;
    }
}

/* the opcode word, then the operands' extensions */
static void emit(Asm *a, long long opword, const Op *e1, int s1, const Op *e2, int s2)
{
    word(a, opword);
    if (e1) ea_ext(a, e1, s1);
    if (e2) ea_ext(a, e2, s2);
}

static int need(Asm *a, const char *mn, int n, int k)
{
    if (n == k) return 1;
    asm_error(a, "%s takes %d operand%s", mn, k, k != 1 ? "s" : "");
    return 0;
}

static int is_bcc(const char *base)
{
    if (!strcmp(base, "bra") || !strcmp(base, "bsr")) return 1;
    if (!strcmp(base, "bset") || !strcmp(base, "bclr") || !strcmp(base, "bchg") || !strcmp(base, "btst")) return 0;
    return base[0] == 'b' && cc_of(base + 1) >= 0;
}

/* ---------------------------------------------------------------- instructions */

static int insn(Asm *a, const char *mn, const char *base, int sz, const char *ops)
{
    static char args[9][ASM_MAX_TEXT + 1];
    Op o[8];
    int n = asm_split(a, ops, args, 8), i, S = sz < 0 ? 1 : sz, m, md;
    if (n < 0) return 1;
    int sb = S << 6;            /* the size bits: 00 .B, 01 .W, 10 .L */
    if (n > 8) { asm_error(a, "too many operands"); return 1; }
    for (i = 0; i < n; i++) if (!parse_op(a, args[i], &o[i])) return 1;

    if (!strcmp(base, "nop") || !strcmp(base, "rts") || !strcmp(base, "rte") || !strcmp(base, "rtr") ||
        !strcmp(base, "illegal") || !strcmp(base, "trapv")) {
        if (need(a, mn, n, 0))
            word(a, !strcmp(base, "nop") ? 0x4E71 : !strcmp(base, "rts") ? 0x4E75 : !strcmp(base, "rte") ? 0x4E73 :
                    !strcmp(base, "rtr") ? 0x4E77 : !strcmp(base, "illegal") ? 0x4AFC : 0x4E76);
        return 1;
    }
    if (!strcmp(base, "stop")) {
        if (need(a, mn, n, 1)) { word(a, 0x4E72); word(a, num(a, o[0].expr, 0, 65535, "value")); }
        return 1;
    }
    if (!strcmp(base, "trap")) {
        if (need(a, mn, n, 1)) word(a, 0x4E40 | num(a, o[0].expr, 0, 15, "vector"));
        return 1;
    }
    if (!strcmp(base, "moveq")) {
        if (!need(a, mn, n, 2)) return 1;
        if (o[0].kind != K_IMM || o[1].kind != K_DN) { asm_error(a, "moveq #n,Dn"); return 1; }
        word(a, 0x7000 | o[1].r << 9 | (num(a, o[0].expr, -128, 255, "value") & 0xFF));
        return 1;
    }
    if (!strcmp(base, "move") || !strcmp(base, "movea")) {
        int code;
        if (!need(a, mn, n, 2)) return 1;
        if (o[1].kind == K_CCR || o[1].kind == K_SR) {
            if ((m = ea_mode(a, &o[0])) >= 0) emit(a, (o[1].kind == K_CCR ? 0x44C0 : 0x46C0) | m, &o[0], 1, NULL, 0);
            return 1;
        }
        if (o[0].kind == K_SR) {
            if ((m = ea_mode(a, &o[1])) >= 0) emit(a, 0x40C0 | m, &o[1], 1, NULL, 0);
            return 1;
        }
        if (o[1].kind == K_AN && S == 0) { asm_error(a, "move.b to an address register"); return 1; }
        if ((m = ea_mode(a, &o[0])) < 0 || (md = ea_mode(a, &o[1])) < 0) return 1;
        if ((md >> 3) == 7 && (md & 7) >= 2) { asm_error(a, "bad destination"); return 1; }
        code = S == 0 ? 1 : S == 1 ? 3 : 2;
        emit(a, code << 12 | (md & 7) << 9 | (md >> 3) << 6 | m, &o[0], S, &o[1], S);
        return 1;
    }
    if (!strcmp(base, "lea")) {
        if (!need(a, mn, n, 2)) return 1;
        if (o[1].kind != K_AN) { asm_error(a, "lea <ea>,An"); return 1; }
        if ((m = ea_mode(a, &o[0])) >= 0) emit(a, 0x41C0 | o[1].r << 9 | m, &o[0], 2, NULL, 0);
        return 1;
    }
    if (!strcmp(base, "pea")) {
        if (need(a, mn, n, 1) && (m = ea_mode(a, &o[0])) >= 0) emit(a, 0x4840 | m, &o[0], 2, NULL, 0);
        return 1;
    }
    if (!strcmp(base, "clr") || !strcmp(base, "neg") || !strcmp(base, "negx") || !strcmp(base, "not") || !strcmp(base, "tst")) {
        int b = !strcmp(base, "clr") ? 0x4200 : !strcmp(base, "neg") ? 0x4400 : !strcmp(base, "negx") ? 0x4000 :
                !strcmp(base, "not") ? 0x4600 : 0x4A00;
        if (need(a, mn, n, 1) && (m = ea_mode(a, &o[0])) >= 0) emit(a, b | sb | m, &o[0], S, NULL, 0);
        return 1;
    }
    if (!strcmp(base, "ext")) {
        if (!need(a, mn, n, 1)) return 1;
        if (o[0].kind != K_DN || S == 0) { asm_error(a, "ext.w or ext.l Dn"); return 1; }
        word(a, 0x4800 | (S == 1 ? 0x80 : 0xC0) | o[0].r);
        return 1;
    }
    if (!strcmp(base, "swap")) {
        if (need(a, mn, n, 1)) word(a, 0x4840 | o[0].r);
        return 1;
    }
    if (!strcmp(base, "exg")) {
        Op x, y;
        if (!need(a, mn, n, 2)) return 1;
        x = o[0];
        y = o[1];
        if (x.kind == K_DN && y.kind == K_DN) word(a, 0xC140 | x.r << 9 | y.r);
        else if (x.kind == K_AN && y.kind == K_AN) word(a, 0xC148 | x.r << 9 | y.r);
        else {
            if (x.kind == K_AN) { Op t = x; x = y; y = t; }
            word(a, 0xC188 | x.r << 9 | y.r);
        }
        return 1;
    }
    if (!strcmp(base, "unlk")) {
        if (need(a, mn, n, 1)) word(a, 0x4E58 | o[0].r);
        return 1;
    }
    if (!strcmp(base, "link")) {
        if (need(a, mn, n, 2)) { word(a, 0x4E50 | o[0].r); word(a, num(a, o[1].expr, -32768, 32767, "displacement")); }
        return 1;
    }
    if (!strcmp(base, "jmp") || !strcmp(base, "jsr")) {
        if (need(a, mn, n, 1) && (m = ea_mode(a, &o[0])) >= 0)
            emit(a, (!strcmp(base, "jmp") ? 0x4EC0 : 0x4E80) | m, &o[0], 2, NULL, 0);
        return 1;
    }
    if (!strcmp(base, "addq") || !strcmp(base, "subq")) {
        long long d;
        if (!need(a, mn, n, 2)) return 1;
        d = num(a, o[0].expr, 1, 8, "quick value");
        if ((m = ea_mode(a, &o[1])) >= 0)
            emit(a, 0x5000 | (d & 7) << 9 | (!strcmp(base, "subq") ? 0x100 : 0) | sb | m, &o[1], S, NULL, 0);
        return 1;
    }
    if (!strcmp(base, "addx") || !strcmp(base, "subx")) {
        if (need(a, mn, n, 2))
            word(a, (!strcmp(base, "addx") ? 0xD100 : 0x9100) | o[1].r << 9 | sb | (o[0].kind == K_PREDEC ? 8 : 0) | o[0].r);
        return 1;
    }
    if (!strcmp(base, "cmpm")) {
        if (need(a, mn, n, 2)) word(a, 0xB108 | o[1].r << 9 | sb | o[0].r);
        return 1;
    }
    {
        int arith = !strcmp(base, "add") || !strcmp(base, "sub") || !strcmp(base, "cmp");
        if (!strcmp(base, "adda") || !strcmp(base, "suba") || !strcmp(base, "cmpa") || (arith && n == 2 && o[1].kind == K_AN)) {
            int b = base[0] == 'a' ? 0xD000 : base[0] == 's' ? 0x9000 : 0xB000;
            if (!need(a, mn, n, 2)) return 1;
            if (S == 0) { asm_error(a, "%s.b to an address register", base); return 1; }
            if ((m = ea_mode(a, &o[0])) >= 0) emit(a, b | o[1].r << 9 | (S == 2 ? 0x1C0 : 0xC0) | m, &o[0], S, NULL, 0);
            return 1;
        }
    }
    {
        int imm_form = !strcmp(base, "addi") || !strcmp(base, "subi") || !strcmp(base, "andi") || !strcmp(base, "ori") ||
                       !strcmp(base, "eori") || !strcmp(base, "cmpi");
        int two = !strcmp(base, "add") || !strcmp(base, "sub") || !strcmp(base, "and") || !strcmp(base, "or") ||
                  !strcmp(base, "eor") || !strcmp(base, "cmp");
        if (imm_form || (two && n == 2 && o[0].kind == K_IMM && o[1].kind != K_DN) || (!strcmp(base, "eor") && n == 2 && o[0].kind == K_IMM)) {
            char r[8];
            int b;
            size_t l = strlen(base);
            snprintf(r, sizeof r, "%s", base);
            if (imm_form) r[l - 1] = 0;
            b = !strcmp(r, "or") ? 0x0000 : !strcmp(r, "and") ? 0x0200 : !strcmp(r, "sub") ? 0x0400 :
                !strcmp(r, "add") ? 0x0600 : !strcmp(r, "eor") ? 0x0A00 : 0x0C00;
            if (!need(a, mn, n, 2)) return 1;
            if ((o[1].kind == K_CCR || o[1].kind == K_SR) && (!strcmp(r, "and") || !strcmp(r, "or") || !strcmp(r, "eor"))) {
                word(a, b | (o[1].kind == K_CCR ? 0x3C : 0x7C));
                word(a, num(a, o[0].expr, 0, 65535, "value") & (o[1].kind == K_CCR ? 0xFF : 0xFFFF));
                return 1;
            }
            if ((m = ea_mode(a, &o[1])) < 0) return 1;
            emit(a, b | sb | m, &o[0], S, &o[1], S);
            return 1;
        }
        if (two) {
            int b = !strcmp(base, "add") ? 0xD000 : !strcmp(base, "sub") ? 0x9000 : !strcmp(base, "and") ? 0xC000 :
                    !strcmp(base, "or") ? 0x8000 : !strcmp(base, "cmp") ? 0xB000 : 0xB100;
            if (!need(a, mn, n, 2)) return 1;
            if (!strcmp(base, "eor")) {
                if (o[0].kind != K_DN) { asm_error(a, "eor Dn,<ea>"); return 1; }
                if ((m = ea_mode(a, &o[1])) >= 0) emit(a, b | o[0].r << 9 | sb | m, &o[1], S, NULL, 0);
                return 1;
            }
            if (o[1].kind == K_DN) {
                if ((!strcmp(base, "and") || !strcmp(base, "or")) && o[0].kind == K_AN) { asm_error(a, "%s with an address register", base); return 1; }
                if ((m = ea_mode(a, &o[0])) >= 0) emit(a, b | o[1].r << 9 | sb | m, &o[0], S, NULL, 0);
                return 1;
            }
            if (o[0].kind != K_DN || !strcmp(base, "cmp")) { asm_error(a, "%s <ea>,Dn or Dn,<ea>", base); return 1; }
            if ((m = ea_mode(a, &o[1])) >= 0) emit(a, b | o[0].r << 9 | 0x100 | sb | m, &o[1], S, NULL, 0);
            return 1;
        }
    }
    if (!strcmp(base, "mulu") || !strcmp(base, "muls") || !strcmp(base, "divu") || !strcmp(base, "divs")) {
        int b = !strcmp(base, "mulu") ? 0xC0C0 : !strcmp(base, "muls") ? 0xC1C0 : !strcmp(base, "divu") ? 0x80C0 : 0x81C0;
        if (need(a, mn, n, 2) && (m = ea_mode(a, &o[0])) >= 0) emit(a, b | o[1].r << 9 | m, &o[0], 1, NULL, 0);
        return 1;
    }
    {
        static const char *const sh[] = { "asl", "asr", "lsl", "lsr", "roxl", "roxr", "rol", "ror" };
        static const int sht[] = { 0, 0, 1, 1, 2, 2, 3, 3 };
        for (i = 0; i < 8; i++) if (!strcmp(base, sh[i])) break;
        if (i < 8) {
            int t = sht[i], d = (i & 1) == 0;       /* left */
            if (n == 1) {                           /* memory, by one, word */
                if ((m = ea_mode(a, &o[0])) >= 0) emit(a, 0xE0C0 | t << 9 | d << 8 | m, &o[0], 1, NULL, 0);
                return 1;
            }
            if (!need(a, mn, n, 2)) return 1;
            if (o[1].kind != K_DN) { asm_error(a, "%s: the destination is a data register", base); return 1; }
            if (o[0].kind == K_IMM) {
                long long c = num(a, o[0].expr, 1, 8, "shift count");
                word(a, 0xE000 | (c & 7) << 9 | d << 8 | sb | t << 3 | o[1].r);
            } else word(a, 0xE000 | o[0].r << 9 | d << 8 | sb | 0x20 | t << 3 | o[1].r);
            return 1;
        }
    }
    if (!strcmp(base, "btst") || !strcmp(base, "bchg") || !strcmp(base, "bclr") || !strcmp(base, "bset")) {
        int t = !strcmp(base, "btst") ? 0 : !strcmp(base, "bchg") ? 1 : !strcmp(base, "bclr") ? 2 : 3;
        if (!need(a, mn, n, 2) || (m = ea_mode(a, &o[1])) < 0) return 1;
        if (o[0].kind == K_DN) emit(a, 0x0100 | o[0].r << 9 | t << 6 | m, &o[1], 0, NULL, 0);
        else {
            word(a, 0x0800 | t << 6 | m);
            word(a, num(a, o[0].expr, 0, 31, "bit number"));
            ea_ext(a, &o[1], 0);
        }
        return 1;
    }
    if (!strcmp(base, "movem")) {
        int to_mem, mask;
        const Op *rl, *eo;
        if (!need(a, mn, n, 2)) return 1;
        to_mem = o[0].kind == K_REGLIST || o[0].kind == K_DN || o[0].kind == K_AN;
        rl = to_mem ? &o[0] : &o[1];
        eo = to_mem ? &o[1] : &o[0];
        mask = rl->kind == K_REGLIST ? rl->mask : 1 << (rl->r + (rl->kind == K_AN ? 8 : 0));
        if (to_mem && eo->kind == K_PREDEC) {
            int rev = 0;
            for (i = 0; i < 16; i++) if (mask & (1 << i)) rev |= 1 << (15 - i);
            mask = rev;
        }
        if ((m = ea_mode(a, eo)) < 0) return 1;
        word(a, 0x4880 | (to_mem ? 0 : 0x400) | (S == 2 ? 0x40 : 0) | m);
        word(a, mask);
        ea_ext(a, eo, S);
        return 1;
    }
    if (base[0] == 'd' && base[1] == 'b' && cc_of(base + 2) >= 0) {
        if (need(a, mn, n, 2)) { word(a, 0x50C8 | cc_of(base + 2) << 8 | o[0].r); word(a, branch_disp(a, o[1].expr, 16)); }
        return 1;
    }
    if (base[0] == 's' && cc_of(base + 1) >= 0 && strcmp(base, "sub")) {
        if (need(a, mn, n, 1) && (m = ea_mode(a, &o[0])) >= 0) emit(a, 0x50C0 | cc_of(base + 1) << 8 | m, &o[0], 0, NULL, 0);
        return 1;
    }
    return 0;
}

typedef struct { int stmt; unsigned long pc; char *target; } Pending;
static VEC(Pending) pending;

/* a branch: the short form when .S or .B, or when unsized and its target is close (the
 * statement's flag, set once in a pass before the last, as the target came within a byte) */
static void branch(Asm *a, const char *base, const char *size, const char *ops)
{
    int cc = !strcmp(base, "bra") ? 0 : !strcmp(base, "bsr") ? 1 : cc_of(base + 1);
    int shortf = !strcmp(size, "s") || !strcmp(size, "b") || (!*size && asm_flag(a));
    if (shortf) {
        long long d = branch_disp(a, ops, 8);
        if (asm_final(a) && (d == 0 || d == -1)) asm_error(a, "a short branch cannot jump to the next instruction");
        word(a, 0x6000 | cc << 8 | (d & 0xFF));
        return;
    }
    word(a, 0x6000 | cc << 8);
    word(a, branch_disp(a, ops, 16));
    if (!*size && !asm_final(a)) {          /* sized at the end of the pass */
        Pending *p;
        VEC_PUSH(pending, (Pending){ 0 });
        p = &pending.a[pending.n - 1];
        p->stmt = asm_stmt(a);
        p->pc = asm_pc(a);
        p->target = xstrdup(ops);
    }
}

/* the end of a pass: the unsized word branches whose target is now within a byte become
 * short (for good), with a margin of 2, since the target moves too when one shrinks */
static void end_pass(Asm *a)
{
    int i;
    for (i = 0; i < pending.n; i++) {
        Pending *p = &pending.a[i];
        AVal v = asm_expr(a, p->target);
        long long d = v.v - (long long)(p->pc + 2);
        if (v.known && d >= -126 && d <= 125 && d != 0 && d != -1 && v.v != (long long)(p->pc + 4))
            asm_set_flag_at(a, p->stmt, 1);
        free(p->target);
    }
    pending.n = 0;
}

static int m68k_insn(Asm *a, const char *MN, const char *ops)
{
    char mn[32], base[32], *dot;
    const char *size = "";
    int sz = -1, i;
    if (strlen(MN) >= sizeof mn) return 0;
    for (i = 0; MN[i]; i++) mn[i] = (char)tolower((unsigned char)MN[i]);
    mn[i] = 0;
    snprintf(base, sizeof base, "%s", mn);
    if ((dot = strchr(base, '.'))) {
        *dot = 0;
        size = mn + (dot - base) + 1;
        if (strcmp(size, "b") && strcmp(size, "w") && strcmp(size, "l") && strcmp(size, "s")) {
            asm_error(a, "bad size .%s", size);
            return 1;
        }
    }
    if (asm_pc(a) & 1) { asm_error(a, "an instruction at an odd address (add EVEN before it)"); return 1; }
    if (is_bcc(base)) { branch(a, base, size, ops); return 1; }
    if (!strcmp(base, "dbra")) snprintf(base, sizeof base, "dbf");
    if (!strcmp(size, "b")) sz = 0;
    else if (!strcmp(size, "w")) sz = 1;
    else if (!strcmp(size, "l")) sz = 2;
    return insn(a, mn, base, sz, ops);
}

const AsmCpu asm_cpu_m68k = { "m68k", DIALECT_MOTOROLA, 1, 0xFFFFFFFF, m68k_insn, end_pass };
