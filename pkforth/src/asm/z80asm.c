/* z80asm.c - the Z80 and the eZ80 in pkforth's assembler, in Zilog's syntax (the mnemonics
 * of the Z80 and eZ80 user manuals, which z88dk's z80asm and Zilog's ZDS II take).
 *
 * The Z80: every documented instruction, and IXH, IXL, IYH, IYL. ADD, ADC and SBC take
 * A,r or r; SUB, AND, XOR, OR, CP take r or A,r.
 * The eZ80, in ADL mode only (.ASSUME ADL=1: addresses and register pairs of 24 bits, so
 * JP, CALL, LD rr,nn and LD (nn) take 3 bytes), and its new instructions:
 * LD rr,(HL), LD (HL),rr, LD rr,(IX/IY+d), LD (IX/IY+d),rr (rr: BC DE HL IX IY),
 * LEA rr,IX/IY+d, PEA IX/IY+d, MLT rr, TST A,r|n, IN0 r,(n), OUT0 (n),r, LD MB,A, LD A,MB,
 * SLP, STMIX, RSMIX, and the .SIL suffix on ADD, ADC and SBC HL,rr (rr: BC DE HL): 16-bit
 * arithmetic, the carry out of bit 15, for code written for the Z80 (the float runtime).
 * Not taken: the other suffixes (mixed modes). */
#include "asm.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { Z_R8, Z_RP, Z_AF, Z_AFX, Z_I, Z_R, Z_MB, Z_BCI, Z_DEI, Z_SPI, Z_CI, Z_MEM, Z_IMM, Z_IDX };

typedef struct {
    int k;
    int r;          /* Z_R8: B C D E H L (HL) A = 0..7; Z_RP: BC DE HL SP = 0..3 */
    int pfx;        /* 0, DDh (IX) or FDh (IY) */
    int hasd;       /* (IX+d), or Z_IDX (IX+d without parentheses): e is d */
    int half;       /* IXH, IXL... */
    char e[256];
} Z;

static void trim(char *s)
{
    size_t n = strlen(s), i = 0;
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    while (isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, n - i + 1);
}

static int cond_of(const char *s)
{
    static const char *const cc[] = { "NZ", "Z", "NC", "C", "PO", "PE", "P", "M" };
    int i;
    for (i = 0; i < 8; i++) if (asm_ieq(s, cc[i])) return i;
    return -1;
}

/* "IX", "IX+d", "IX-d", "IX + d": the prefix, and d (or "0") in e; 0 if not */
static int index_reg(const char *s, char *e, size_t en)
{
    int pfx;
    while (isspace((unsigned char)*s)) s++;
    if (toupper((unsigned char)s[0]) != 'I') return 0;
    if (toupper((unsigned char)s[1]) == 'X') pfx = 0xDD;
    else if (toupper((unsigned char)s[1]) == 'Y') pfx = 0xFD;
    else return 0;
    s += 2;
    if (*s && !isspace((unsigned char)*s) && *s != '+' && *s != '-') return 0;
    while (isspace((unsigned char)*s)) s++;
    snprintf(e, en, "%s", *s ? s : "0");
    return pfx;
}

static void parse(Asm *a, const char *s0, Z *z)
{
    static const char *const r8[] = { "B", "C", "D", "E", "H", "L", "", "A" };
    static const char *const rp[] = { "BC", "DE", "HL", "SP" };
    char s[256];
    int i;
    (void)a;
    memset(z, 0, sizeof *z);
    snprintf(s, sizeof s, "%s", s0);
    trim(s);
    for (i = 0; i < 8; i++) if (i != 6 && asm_ieq(s, r8[i])) { z->k = Z_R8; z->r = i; return; }
    for (i = 0; i < 4; i++) if (asm_ieq(s, rp[i])) { z->k = Z_RP; z->r = i; return; }
    if (asm_ieq(s, "IX") || asm_ieq(s, "IY")) { z->k = Z_RP; z->r = 2; z->pfx = toupper((unsigned char)s[1]) == 'X' ? 0xDD : 0xFD; return; }
    if (asm_ieq(s, "IXH") || asm_ieq(s, "IXL") || asm_ieq(s, "IYH") || asm_ieq(s, "IYL")) {
        z->k = Z_R8;
        z->r = toupper((unsigned char)s[2]) == 'H' ? 4 : 5;
        z->pfx = toupper((unsigned char)s[1]) == 'X' ? 0xDD : 0xFD;
        z->half = 1;
        return;
    }
    if (asm_ieq(s, "AF")) { z->k = Z_AF; return; }
    if (asm_ieq(s, "AF'")) { z->k = Z_AFX; return; }
    if (asm_ieq(s, "I")) { z->k = Z_I; return; }
    if (asm_ieq(s, "R")) { z->k = Z_R; return; }
    if (asm_ieq(s, "MB")) { z->k = Z_MB; return; }
    if (s[0] == '(' && asm_wrapped(s)) {
        char in[256];
        snprintf(in, sizeof in, "%.*s", (int)strlen(s) - 2, s + 1);
        trim(in);
        if (asm_ieq(in, "HL")) { z->k = Z_R8; z->r = 6; return; }
        if (asm_ieq(in, "BC")) { z->k = Z_BCI; return; }
        if (asm_ieq(in, "DE")) { z->k = Z_DEI; return; }
        if (asm_ieq(in, "SP")) { z->k = Z_SPI; return; }
        if (asm_ieq(in, "C")) { z->k = Z_CI; return; }
        if ((z->pfx = index_reg(in, z->e, sizeof z->e))) { z->k = Z_R8; z->r = 6; z->hasd = 1; return; }
        z->k = Z_MEM;
        snprintf(z->e, sizeof z->e, "%s", in);
        return;
    }
    if ((z->pfx = index_reg(s, z->e, sizeof z->e)) && strlen(s) > 2) { z->k = Z_IDX; z->hasd = 1; return; }
    z->pfx = 0;
    z->k = Z_IMM;
    snprintf(z->e, sizeof z->e, "%s", s);
}

/* ---------------------------------------------------------------- output */

static void b(Asm *a, int x) { asm_byte(a, x); }

static void n8(Asm *a, const char *e)
{
    AVal v = asm_expr(a, e);
    asm_range(a, v, -128, 255, "byte");
    b(a, (int)v.v);
}

static void disp(Asm *a, const char *e)
{
    AVal v = asm_expr(a, e);
    asm_range(a, v, -128, 127, "displacement");
    b(a, (int)v.v);
}

/* an address or a 16-bit value (24-bit in ADL mode) */
static void nn(Asm *a, const char *e)
{
    AVal v = asm_expr(a, e);
    int w = !strcmp(asm_cpu_name(a), "ez80") ? 3 : 2;
    if (w == 3) asm_range(a, v, -8388608, 16777215, "24-bit value");
    else asm_range(a, v, -32768, 65535, "word");
    asm_word(a, v.v, 0, w);
}

static void rel(Asm *a, const char *e)
{
    AVal v = asm_expr(a, e);
    long long d = v.v - (long long)(asm_pc(a) + 2);
    if (v.known && (d < -128 || d > 127)) { asm_error(a, "relative jump out of range: %lld", d); d = 0; }
    if (!v.known) d = 0;
    b(a, (int)d);
}

/* [prefix] op [d] for an 8-bit operand z */
static void r8op(Asm *a, int op, const Z *z)
{
    if (z->pfx) b(a, z->pfx);
    b(a, op);
    if (z->hasd) disp(a, z->e);
}

static int is_r8(const Z *z) { return z->k == Z_R8; }
static int is_plain(const Z *z) { return z->k == Z_R8 && !z->pfx && z->r != 6; }    /* B C D E H L A */

static int bad(Asm *a, const char *mn) { asm_error(a, "bad operands for %s", mn); return 1; }

/* ---------------------------------------------------------------- instructions */

static int ld(Asm *a, const char *mn, Z *d, Z *s)
{
    int ez = !strcmp(asm_cpu_name(a), "ez80");
    if (is_r8(d) && is_r8(s)) {
        int pfx = d->pfx ? d->pfx : s->pfx;
        if (d->r == 6 && s->r == 6) return bad(a, mn);
        if (ez && !d->pfx && !s->pfx && d->r == s->r && d->r < 4) {
            asm_error(a, "on the eZ80, the opcode of this LD is a mode prefix (.SIS .LIS .SIL .LIL)");
            return 1;
        }
        if (d->pfx && s->pfx && d->pfx != s->pfx) return bad(a, mn);
        if ((d->hasd && (s->pfx || s->r == 6)) || (s->hasd && (d->pfx || d->r == 6))) return bad(a, mn);
        if ((d->half && !s->pfx && (s->r == 4 || s->r == 5 || s->r == 6)) ||
            (s->half && !d->pfx && (d->r == 4 || d->r == 5 || d->r == 6))) return bad(a, mn);
        if (pfx) b(a, pfx);
        b(a, 0x40 | d->r << 3 | s->r);
        if (d->hasd) disp(a, d->e);
        if (s->hasd) disp(a, s->e);
        return 1;
    }
    if (is_r8(d) && s->k == Z_IMM) { r8op(a, 0x06 | d->r << 3, d); n8(a, s->e); return 1; }
    if (d->k == Z_R8 && d->r == 7 && !d->pfx) {
        switch (s->k) {
        case Z_BCI: b(a, 0x0A); return 1;
        case Z_DEI: b(a, 0x1A); return 1;
        case Z_MEM: b(a, 0x3A); nn(a, s->e); return 1;
        case Z_I: b(a, 0xED); b(a, 0x57); return 1;
        case Z_R: b(a, 0xED); b(a, 0x5F); return 1;
        case Z_MB: if (ez) { b(a, 0xED); b(a, 0x6E); return 1; } break;
        }
    }
    if (s->k == Z_R8 && s->r == 7 && !s->pfx) {
        switch (d->k) {
        case Z_BCI: b(a, 0x02); return 1;
        case Z_DEI: b(a, 0x12); return 1;
        case Z_MEM: b(a, 0x32); nn(a, d->e); return 1;
        case Z_I: b(a, 0xED); b(a, 0x47); return 1;
        case Z_R: b(a, 0xED); b(a, 0x4F); return 1;
        case Z_MB: if (ez) { b(a, 0xED); b(a, 0x6D); return 1; } break;
        }
    }
    if (d->k == Z_RP) {
        if (s->k == Z_IMM) { if (d->pfx) b(a, d->pfx); b(a, 0x01 | d->r << 4); nn(a, s->e); return 1; }
        if (s->k == Z_MEM) {
            if (d->r == 2) { if (d->pfx) b(a, d->pfx); b(a, 0x2A); }
            else { b(a, 0xED); b(a, 0x4B | d->r << 4); }
            nn(a, s->e);
            return 1;
        }
        if (d->r == 3 && s->k == Z_RP && s->r == 2) { if (s->pfx) b(a, s->pfx); b(a, 0xF9); return 1; }
        if (ez && d->r != 3 && s->k == Z_R8 && s->r == 6) {    /* LD rr,(HL) / (IX+d) / (IY+d) */
            int op;
            if (!s->pfx) op = d->pfx == 0xDD ? 0x37 : d->pfx == 0xFD ? 0x31 : 0x07 | d->r << 4;
            else if (!d->pfx) op = 0x07 | d->r << 4;
            else op = d->pfx == s->pfx ? 0x37 : 0x31;
            b(a, s->pfx ? s->pfx : 0xED);
            b(a, op);
            if (s->hasd) disp(a, s->e);
            return 1;
        }
    }
    if (d->k == Z_MEM && s->k == Z_RP) {
        if (s->r == 2) { if (s->pfx) b(a, s->pfx); b(a, 0x22); }
        else { b(a, 0xED); b(a, 0x43 | s->r << 4); }
        nn(a, d->e);
        return 1;
    }
    if (ez && d->k == Z_R8 && d->r == 6 && s->k == Z_RP && s->r != 3) {     /* LD (HL)/(IX+d)/(IY+d),rr */
        int op;
        if (!d->pfx) op = s->pfx == 0xDD ? 0x3F : s->pfx == 0xFD ? 0x3E : 0x0F | s->r << 4;
        else if (!s->pfx) op = 0x0F | s->r << 4;
        else op = s->pfx == d->pfx ? 0x3F : 0x3E;
        b(a, d->pfx ? d->pfx : 0xED);
        b(a, op);
        if (d->hasd) disp(a, d->e);
        return 1;
    }
    return bad(a, mn);
}

static int alu(Asm *a, const char *mn, int op, int n, Z *o)
{
    Z *s = &o[n - 1];
    if (n == 2) {
        if (op <= 1 && o[0].k == Z_RP && o[0].r == 2 && o[1].k == Z_RP) {      /* ADD/ADC HL,rr; ADD IX,rr */
            int r = o[1].r;
            if (o[1].pfx && o[1].pfx != o[0].pfx) return bad(a, mn);
            if (r == 2 && o[1].pfx != o[0].pfx) return bad(a, mn);
            if (op == 0) { if (o[0].pfx) b(a, o[0].pfx); b(a, 0x09 | r << 4); }
            else { if (o[0].pfx) return bad(a, mn); b(a, 0xED); b(a, 0x4A | r << 4); }
            return 1;
        }
        if (op == 3 && o[0].k == Z_RP && o[0].r == 2 && !o[0].pfx && o[1].k == Z_RP && !o[1].pfx) {
            b(a, 0xED);
            b(a, 0x42 | o[1].r << 4);
            return 1;
        }
        if (!(o[0].k == Z_R8 && o[0].r == 7 && !o[0].pfx)) return bad(a, mn);
    }
    if (s->k == Z_R8) { r8op(a, 0x80 | op << 3 | s->r, s); return 1; }
    if (s->k == Z_IMM) { b(a, 0xC6 | op << 3); n8(a, s->e); return 1; }
    return bad(a, mn);
}

static int z80_insn(Asm *a, const char *mn, const char *ops)
{
    static const struct { const char *mn; int ed; int op; } single[] = {
        { "NOP", 0, 0x00 }, { "RLCA", 0, 0x07 }, { "RRCA", 0, 0x0F }, { "RLA", 0, 0x17 }, { "RRA", 0, 0x1F },
        { "DAA", 0, 0x27 }, { "CPL", 0, 0x2F }, { "SCF", 0, 0x37 }, { "CCF", 0, 0x3F }, { "HALT", 0, 0x76 },
        { "EXX", 0, 0xD9 }, { "DI", 0, 0xF3 }, { "EI", 0, 0xFB },
        { "NEG", 1, 0x44 }, { "RETN", 1, 0x45 }, { "RETI", 1, 0x4D }, { "RRD", 1, 0x67 }, { "RLD", 1, 0x6F },
        { "LDI", 1, 0xA0 }, { "CPI", 1, 0xA1 }, { "INI", 1, 0xA2 }, { "OUTI", 1, 0xA3 }, { "LDD", 1, 0xA8 },
        { "CPD", 1, 0xA9 }, { "IND", 1, 0xAA }, { "OUTD", 1, 0xAB }, { "LDIR", 1, 0xB0 }, { "CPIR", 1, 0xB1 },
        { "INIR", 1, 0xB2 }, { "OTIR", 1, 0xB3 }, { "LDDR", 1, 0xB8 }, { "CPDR", 1, 0xB9 }, { "INDR", 1, 0xBA },
        { "OTDR", 1, 0xBB },
        { "SLP", 2, 0x76 }, { "STMIX", 2, 0x7D }, { "RSMIX", 2, 0x7E },
    };
    static const char *const alus[] = { "ADD", "ADC", "SUB", "SBC", "AND", "XOR", "OR", "CP" };
    static const char *const rots[] = { "RLC", "RRC", "RL", "RR", "SLA", "SRA", "SLL", "SRL" };
    static char args[5][ASM_MAX_TEXT + 1];
    Z o[4];
    int n = asm_split(a, ops, args, 4), i, ez = !strcmp(asm_cpu_name(a), "ez80");
    size_t k;
    if (n < 0) return 1;
    if (n > 3) { asm_error(a, "too many operands"); return 1; }
    if (ez && strlen(mn) > 4 && !strcmp(mn + strlen(mn) - 4, ".SIL")) {
        char base[8];
        size_t l = strlen(mn) - 4;
        if (l < sizeof base) { memcpy(base, mn, l); base[l] = 0; } else base[0] = 0;
        if ((strcmp(base, "ADD") && strcmp(base, "ADC") && strcmp(base, "SBC")) || n != 2) return bad(a, mn);
        parse(a, args[0], &o[0]);
        parse(a, args[1], &o[1]);
        if (o[0].k != Z_RP || o[0].pfx || o[0].r != 2 || o[1].k != Z_RP || o[1].pfx || o[1].r == 3)
            return bad(a, mn);
        b(a, 0x52);
        return z80_insn(a, base, ops);
    }
    for (k = 0; k < sizeof single / sizeof single[0]; k++)
        if (!strcmp(mn, single[k].mn) && (single[k].ed < 2 || ez)) {
            if (n) return bad(a, mn);
            if (single[k].ed) b(a, 0xED);
            b(a, single[k].op);
            return 1;
        }
    for (i = 0; i < n; i++) parse(a, args[i], &o[i]);

    if (!strcmp(mn, "LD")) return n == 2 ? ld(a, mn, &o[0], &o[1]) : bad(a, mn);
    for (i = 0; i < 8; i++)
        if (!strcmp(mn, alus[i])) return n == 1 || n == 2 ? alu(a, mn, i, n, o) : bad(a, mn);
    if (!strcmp(mn, "INC") || !strcmp(mn, "DEC")) {
        int dec = mn[0] == 'D';
        if (n != 1) return bad(a, mn);
        if (o[0].k == Z_R8) { r8op(a, (dec ? 0x05 : 0x04) | o[0].r << 3, &o[0]); return 1; }
        if (o[0].k == Z_RP) { if (o[0].pfx) b(a, o[0].pfx); b(a, (dec ? 0x0B : 0x03) | o[0].r << 4); return 1; }
        return bad(a, mn);
    }
    if (!strcmp(mn, "PUSH") || !strcmp(mn, "POP")) {
        int base = mn[1] == 'U' ? 0xC5 : 0xC1;
        if (n != 1) return bad(a, mn);
        if (o[0].k == Z_AF) { b(a, base | 3 << 4); return 1; }
        if (o[0].k == Z_RP && o[0].r != 3) { if (o[0].pfx) b(a, o[0].pfx); b(a, base | o[0].r << 4); return 1; }
        return bad(a, mn);
    }
    if (!strcmp(mn, "EX")) {
        if (n != 2) return bad(a, mn);
        if (o[0].k == Z_RP && o[0].r == 1 && o[1].k == Z_RP && o[1].r == 2 && !o[1].pfx) { b(a, 0xEB); return 1; }
        if (o[0].k == Z_AF && o[1].k == Z_AFX) { b(a, 0x08); return 1; }
        if (o[0].k == Z_SPI && o[1].k == Z_RP && o[1].r == 2) { if (o[1].pfx) b(a, o[1].pfx); b(a, 0xE3); return 1; }
        return bad(a, mn);
    }
    for (i = 0; i < 8; i++)
        if (!strcmp(mn, rots[i])) {
            if (n != 1 || o[0].k != Z_R8 || o[0].half) return bad(a, mn);
            if (o[0].pfx) { b(a, o[0].pfx); b(a, 0xCB); disp(a, o[0].e); b(a, i << 3 | 6); }
            else { b(a, 0xCB); b(a, i << 3 | o[0].r); }
            return 1;
        }
    if (!strcmp(mn, "BIT") || !strcmp(mn, "RES") || !strcmp(mn, "SET")) {
        int base = mn[0] == 'B' ? 0x40 : mn[0] == 'R' ? 0x80 : 0xC0;
        AVal v;
        if (n != 2 || o[1].k != Z_R8 || o[1].half || o[0].k != Z_IMM) return bad(a, mn);
        v = asm_expr(a, o[0].e);
        asm_range(a, v, 0, 7, "bit number");
        base |= (int)(v.v & 7) << 3;
        if (o[1].pfx) { b(a, o[1].pfx); b(a, 0xCB); disp(a, o[1].e); b(a, base | 6); }
        else { b(a, 0xCB); b(a, base | o[1].r); }
        return 1;
    }
    if (!strcmp(mn, "JP") || !strcmp(mn, "CALL")) {
        int jp = mn[0] == 'J', c;
        if (n == 1 && jp && o[0].k == Z_R8 && o[0].r == 6 && !o[0].hasd) { if (o[0].pfx) b(a, o[0].pfx); b(a, 0xE9); return 1; }
        if (n == 1 && jp && o[0].k == Z_R8 && o[0].r == 6 && o[0].hasd) {          /* JP (IX) parsed as (IX+0) */
            AVal v = asm_expr(a, o[0].e);
            if (!(v.known && v.v == 0 && !strcmp(o[0].e, "0"))) return bad(a, mn);
            b(a, o[0].pfx);
            b(a, 0xE9);
            return 1;
        }
        if (n == 1 && (o[0].k == Z_IMM || o[0].k == Z_MEM)) {
            if (o[0].k == Z_MEM) return bad(a, mn);
            b(a, jp ? 0xC3 : 0xCD);
            nn(a, o[0].e);
            return 1;
        }
        if (n == 2 && (c = cond_of(args[0])) >= 0 && o[1].k == Z_IMM) {
            b(a, (jp ? 0xC2 : 0xC4) | c << 3);
            nn(a, o[1].e);
            return 1;
        }
        return bad(a, mn);
    }
    if (!strcmp(mn, "JR")) {
        int c;
        if (n == 1 && o[0].k == Z_IMM) { b(a, 0x18); rel(a, o[0].e); return 1; }
        if (n == 2 && (c = cond_of(args[0])) >= 0 && c < 4 && o[1].k == Z_IMM) { b(a, 0x20 | c << 3); rel(a, o[1].e); return 1; }
        return bad(a, mn);
    }
    if (!strcmp(mn, "DJNZ")) {
        if (n != 1 || o[0].k != Z_IMM) return bad(a, mn);
        b(a, 0x10);
        rel(a, o[0].e);
        return 1;
    }
    if (!strcmp(mn, "RET")) {
        int c;
        if (n == 0) { b(a, 0xC9); return 1; }
        if (n == 1 && (c = cond_of(args[0])) >= 0) { b(a, 0xC0 | c << 3); return 1; }
        return bad(a, mn);
    }
    if (!strcmp(mn, "RST")) {
        AVal v;
        if (n != 1 || o[0].k != Z_IMM) return bad(a, mn);
        v = asm_expr(a, o[0].e);
        if (asm_final(a) && (v.v & ~0x38LL)) asm_error(a, "RST 0, 8, 10h ... 38h");
        b(a, 0xC7 | (int)(v.v & 0x38));
        return 1;
    }
    if (!strcmp(mn, "IM")) {
        AVal v;
        if (n != 1 || o[0].k != Z_IMM) return bad(a, mn);
        v = asm_expr(a, o[0].e);
        asm_range(a, v, 0, 2, "interrupt mode");
        b(a, 0xED);
        b(a, v.v == 0 ? 0x46 : v.v == 1 ? 0x56 : 0x5E);
        return 1;
    }
    if (!strcmp(mn, "IN") || (ez && !strcmp(mn, "IN0"))) {
        int zero = mn[2] == '0';
        if (n == 2 && o[0].k == Z_R8 && o[0].r == 7 && !o[0].pfx && o[1].k == Z_MEM && !zero) { b(a, 0xDB); n8(a, o[1].e); return 1; }
        if (n == 2 && is_plain(&o[0]) && o[1].k == Z_MEM && zero) { b(a, 0xED); b(a, 0x00 | o[0].r << 3); n8(a, o[1].e); return 1; }
        if (n == 2 && is_plain(&o[0]) && o[1].k == Z_CI && !zero) { b(a, 0xED); b(a, 0x40 | o[0].r << 3); return 1; }
        if (n == 1 && o[0].k == Z_CI && !zero) { b(a, 0xED); b(a, 0x70); return 1; }
        return bad(a, mn);
    }
    if (!strcmp(mn, "OUT") || (ez && !strcmp(mn, "OUT0"))) {
        int zero = mn[3] == '0';
        if (n != 2) return bad(a, mn);
        if (o[0].k == Z_MEM && o[1].k == Z_R8 && o[1].r == 7 && !o[1].pfx && !zero) { b(a, 0xD3); n8(a, o[0].e); return 1; }
        if (o[0].k == Z_MEM && is_plain(&o[1]) && zero) { b(a, 0xED); b(a, 0x01 | o[1].r << 3); n8(a, o[0].e); return 1; }
        if (o[0].k == Z_CI && is_plain(&o[1]) && !zero) { b(a, 0xED); b(a, 0x41 | o[1].r << 3); return 1; }
        if (o[0].k == Z_CI && o[1].k == Z_IMM && !zero && !strcmp(o[1].e, "0")) { b(a, 0xED); b(a, 0x71); return 1; }
        return bad(a, mn);
    }
    if (ez && !strcmp(mn, "LEA")) {
        int op;
        if (n != 2 || o[0].k != Z_RP || o[0].r == 3 || o[1].k != Z_IDX) return bad(a, mn);
        if (!o[0].pfx) op = (o[1].pfx == 0xDD ? 0x02 : 0x03) | o[0].r << 4;
        else if (o[0].pfx == 0xDD) op = o[1].pfx == 0xDD ? 0x32 : 0x54;
        else op = o[1].pfx == 0xDD ? 0x55 : 0x33;
        b(a, 0xED);
        b(a, op);
        disp(a, o[1].e);
        return 1;
    }
    if (ez && !strcmp(mn, "PEA")) {
        if (n != 1 || o[0].k != Z_IDX) return bad(a, mn);
        b(a, 0xED);
        b(a, o[0].pfx == 0xDD ? 0x65 : 0x66);
        disp(a, o[0].e);
        return 1;
    }
    if (ez && !strcmp(mn, "MLT")) {
        if (n != 1 || o[0].k != Z_RP || o[0].pfx) return bad(a, mn);
        b(a, 0xED);
        b(a, 0x4C | o[0].r << 4);
        return 1;
    }
    if (ez && !strcmp(mn, "TST")) {
        Z *s = &o[n - 1];
        if (n == 2 && !(o[0].k == Z_R8 && o[0].r == 7 && !o[0].pfx)) return bad(a, mn);
        if (n < 1 || n > 2) return bad(a, mn);
        if (s->k == Z_R8 && !s->pfx) { b(a, 0xED); b(a, 0x04 | s->r << 3); return 1; }
        if (s->k == Z_IMM) { b(a, 0xED); b(a, 0x64); n8(a, s->e); return 1; }
        return bad(a, mn);
    }
    return 0;
}

const AsmCpu asm_cpu_z80 = { "z80", DIALECT_ZILOG, 0, 0xFFFF, z80_insn, NULL };
const AsmCpu asm_cpu_ez80 = { "ez80", DIALECT_ZILOG, 0, 0xFFFFFF, z80_insn, NULL };
