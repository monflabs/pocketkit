/* m6809core.h - Motorola's 6809 (and 6809E), for tools/m6809sim.c and tests/m6809check/: the
 * documented instructions and postbytes, their flags and their cycle counts, as the MC6809
 * data sheet and programming manual give them. C99, standard library only.
 *
 * The file that includes it defines, before:
 *   static uint8_t m9_rd(uint16_t a);
 *   static void m9_wr(uint16_t a, uint8_t v);
 * and calls m9_step(), which runs one instruction and returns its cycles, or 0 when it is not
 * a documented one (PC is then at its first byte again). Interrupts, SYNC, CWAI and SWI are
 * not modelled: they count as undocumented. */
#ifndef M6809CORE_H
#define M6809CORE_H

#include <stdint.h>
#include <string.h>

enum { M9_C = 0x01, M9_V = 0x02, M9_Z = 0x04, M9_N = 0x08, M9_I = 0x10, M9_H = 0x20, M9_F = 0x40, M9_E = 0x80 };

typedef struct { uint8_t a, b, dp, cc; uint16_t x, y, u, s, pc; } M9;
static M9 m9;
static int m9_extra;            /* the cycles of the addressing mode, beyond the opcode's */
static int m9_bad;              /* an undocumented postbyte */

static uint16_t m9_d(void) { return (uint16_t)(m9.a << 8 | m9.b); }
static void m9_setd(uint16_t v) { m9.a = (uint8_t)(v >> 8); m9.b = (uint8_t)v; }
static uint8_t m9_next(void) { return m9_rd(m9.pc++); }
static uint16_t m9_rd16(uint16_t a) { uint8_t h = m9_rd(a); return (uint16_t)(h << 8 | m9_rd((uint16_t)(a + 1))); }
static uint16_t m9_next16(void) { uint8_t h = m9_next(); return (uint16_t)(h << 8 | m9_next()); }
static void m9_wr16(uint16_t a, uint16_t v) { m9_wr(a, (uint8_t)(v >> 8)); m9_wr((uint16_t)(a + 1), (uint8_t)v); }

static void m9_flags(int mask, int on) { m9.cc = (uint8_t)((m9.cc & ~mask) | (on & mask)); }
static int m9_nz8(unsigned v) { return (v & 0x80 ? M9_N : 0) | (v & 0xFF ? 0 : M9_Z); }
static int m9_nz16(unsigned v) { return (v & 0x8000 ? M9_N : 0) | (v & 0xFFFF ? 0 : M9_Z); }

/* ---- addresses */

/* the index register of a postbyte */
static uint16_t *m9_index(int post)
{
    switch (post >> 5 & 3) {
    case 0: return &m9.x;
    case 1: return &m9.y;
    case 2: return &m9.u;
    default: return &m9.s;
    }
}

static uint16_t m9_ea_indexed(void)
{
    int post = m9_next(), ind = post & 0x10;
    uint16_t *r = m9_index(post), ea = 0;
    if (!(post & 0x80)) {                       /* a 5-bit offset */
        m9_extra += 1;
        return (uint16_t)(*r + ((post & 0x1F) ^ 0x10) - 0x10);
    }
    switch (post & 0x0F) {
    case 0x0: if (ind) m9_bad = 1; ea = *r; *r = (uint16_t)(*r + 1); m9_extra += 2; break;
    case 0x1: ea = *r; *r = (uint16_t)(*r + 2); m9_extra += 3; break;
    case 0x2: if (ind) m9_bad = 1; ea = *r = (uint16_t)(*r - 1); m9_extra += 2; break;
    case 0x3: ea = *r = (uint16_t)(*r - 2); m9_extra += 3; break;
    case 0x4: ea = *r; break;
    case 0x5: ea = (uint16_t)(*r + (int8_t)m9.b); m9_extra += 1; break;
    case 0x6: ea = (uint16_t)(*r + (int8_t)m9.a); m9_extra += 1; break;
    case 0x8: ea = (uint16_t)(*r + (int8_t)m9_next()); m9_extra += 1; break;
    case 0x9: ea = (uint16_t)(*r + m9_next16()); m9_extra += 4; break;
    case 0xB: ea = (uint16_t)(*r + m9_d()); m9_extra += 4; break;
    case 0xC: { int o = (int8_t)m9_next(); ea = (uint16_t)(m9.pc + o); m9_extra += 1; break; }
    case 0xD: { uint16_t o = m9_next16(); ea = (uint16_t)(m9.pc + o); m9_extra += 5; break; }
    case 0xF: if (post != 0x9F) m9_bad = 1; ea = m9_next16(); m9_extra += 2; break;
    default: m9_bad = 1; break;
    }
    if (ind && !m9_bad) { ea = m9_rd16(ea); m9_extra += 3; }
    return ea;
}

static uint16_t m9_ea_direct(void) { return (uint16_t)(m9.dp << 8 | m9_next()); }

/* the address of the operand of an opcode of 80h-FFh, whose bits 4-5 tell the mode; n: the size
 * of an immediate */
static uint16_t m9_ea(int op, int n)
{
    uint16_t a;
    switch (op >> 4 & 3) {
    case 0: a = m9.pc; m9.pc = (uint16_t)(m9.pc + n); return a;
    case 1: return m9_ea_direct();
    case 2: return m9_ea_indexed();
    default: return m9_next16();
    }
}

/* ---- arithmetic */

static uint8_t m9_add8(uint8_t a, uint8_t b, int c)
{
    unsigned r = (unsigned)a + b + (unsigned)c;
    m9_flags(M9_H | M9_N | M9_Z | M9_V | M9_C, ((a ^ b ^ r) & 0x10 ? M9_H : 0) | m9_nz8(r)
             | ((a ^ r) & (b ^ r) & 0x80 ? M9_V : 0) | (r & 0x100 ? M9_C : 0));
    return (uint8_t)r;
}

/* (H is undefined after a subtraction: left alone) */
static uint8_t m9_sub8(uint8_t a, uint8_t b, int c)
{
    unsigned r = (unsigned)a - b - (unsigned)c;
    m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz8(r) | ((a ^ b) & (a ^ r) & 0x80 ? M9_V : 0) | (r & 0x100 ? M9_C : 0));
    return (uint8_t)r;
}

static uint16_t m9_add16(uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a + b;
    m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz16(r) | ((a ^ r) & (b ^ r) & 0x8000 ? M9_V : 0) | (r & 0x10000 ? M9_C : 0));
    return (uint16_t)r;
}

static uint16_t m9_sub16(uint16_t a, uint16_t b)
{
    uint32_t r = (uint32_t)a - b;
    m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz16(r) | ((a ^ b) & (a ^ r) & 0x8000 ? M9_V : 0) | (r & 0x10000 ? M9_C : 0));
    return (uint16_t)r;
}

/* the operations on one byte, by the low digit of their opcode; -1: none */
static int m9_rmw(int op, uint8_t v)
{
    uint8_t r;
    int c = m9.cc & M9_C;
    switch (op & 15) {
    case 0x0:                                                               /* NEG */
        r = (uint8_t)-v;
        m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz8(r) | (v == 0x80 ? M9_V : 0) | (v ? M9_C : 0));
        return r;
    case 0x3: r = (uint8_t)~v; m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz8(r) | M9_C); return r;     /* COM */
    case 0x4: r = (uint8_t)(v >> 1); m9_flags(M9_N | M9_Z | M9_C, m9_nz8(r) | (v & 1)); return r;   /* LSR */
    case 0x6: r = (uint8_t)(v >> 1 | c << 7); m9_flags(M9_N | M9_Z | M9_C, m9_nz8(r) | (v & 1)); return r;       /* ROR */
    case 0x7: r = (uint8_t)(v >> 1 | (v & 0x80)); m9_flags(M9_N | M9_Z | M9_C, m9_nz8(r) | (v & 1)); return r;   /* ASR */
    case 0x8: case 0x9:                                                     /* ASL ROL */
        r = (uint8_t)(v << 1 | ((op & 15) == 9 ? c : 0));
        m9_flags(M9_N | M9_Z | M9_V | M9_C, m9_nz8(r) | ((v ^ r) & 0x80 ? M9_V : 0) | v >> 7);
        return r;
    case 0xA: r = (uint8_t)(v - 1); m9_flags(M9_N | M9_Z | M9_V, m9_nz8(r) | (v == 0x80 ? M9_V : 0)); return r;  /* DEC */
    case 0xC: r = (uint8_t)(v + 1); m9_flags(M9_N | M9_Z | M9_V, m9_nz8(r) | (v == 0x7F ? M9_V : 0)); return r;  /* INC */
    case 0xD: m9_flags(M9_N | M9_Z | M9_V, m9_nz8(v)); return v;            /* TST */
    case 0xF: m9_flags(M9_N | M9_Z | M9_V | M9_C, M9_Z); return 0;          /* CLR */
    default: return -1;
    }
}

/* the condition of a branch 2xh */
static int m9_cond(int op)
{
    int cc = m9.cc, c = cc & M9_C, z = cc & M9_Z, lt = !(cc & M9_N) != !(cc & M9_V), r;
    switch (op >> 1 & 7) {
    case 0: r = 1; break;                       /* BRA BRN */
    case 1: r = !c && !z; break;                /* BHI BLS */
    case 2: r = !c; break;                      /* BCC BCS */
    case 3: r = !z; break;                      /* BNE BEQ */
    case 4: r = !(cc & M9_V); break;            /* BVC BVS */
    case 5: r = !(cc & M9_N); break;            /* BPL BMI */
    case 6: r = !lt; break;                     /* BGE BLT */
    default: r = !lt && !z; break;              /* BGT BLE */
    }
    return op & 1 ? !r : r;
}

/* ---- the stacks, and register pairs */

static void m9_push(uint16_t *s, uint8_t v) { *s = (uint16_t)(*s - 1); m9_wr(*s, v); }
static void m9_push16(uint16_t *s, uint16_t v) { m9_push(s, (uint8_t)v); m9_push(s, (uint8_t)(v >> 8)); }
static uint8_t m9_pull(uint16_t *s) { uint8_t v = m9_rd(*s); *s = (uint16_t)(*s + 1); return v; }
static uint16_t m9_pull16(uint16_t *s) { uint8_t h = m9_pull(s); return (uint16_t)(h << 8 | m9_pull(s)); }

/* PSHS PSHU: s is the stack, other the other stack's pointer; the bytes moved */
static int m9_psh(uint16_t *s, uint16_t *other, int list)
{
    int n = 0;
    if (list & 0x80) { m9_push16(s, m9.pc); n += 2; }
    if (list & 0x40) { m9_push16(s, *other); n += 2; }
    if (list & 0x20) { m9_push16(s, m9.y); n += 2; }
    if (list & 0x10) { m9_push16(s, m9.x); n += 2; }
    if (list & 0x08) { m9_push(s, m9.dp); n++; }
    if (list & 0x04) { m9_push(s, m9.b); n++; }
    if (list & 0x02) { m9_push(s, m9.a); n++; }
    if (list & 0x01) { m9_push(s, m9.cc); n++; }
    return n;
}

static int m9_pul(uint16_t *s, uint16_t *other, int list)
{
    int n = 0;
    if (list & 0x01) { m9.cc = m9_pull(s); n++; }
    if (list & 0x02) { m9.a = m9_pull(s); n++; }
    if (list & 0x04) { m9.b = m9_pull(s); n++; }
    if (list & 0x08) { m9.dp = m9_pull(s); n++; }
    if (list & 0x10) { m9.x = m9_pull16(s); n += 2; }
    if (list & 0x20) { m9.y = m9_pull16(s); n += 2; }
    if (list & 0x40) { *other = m9_pull16(s); n += 2; }
    if (list & 0x80) { m9.pc = m9_pull16(s); n += 2; }
    return n;
}

/* the registers of EXG and TFR: 0-5 D X Y U S PC, 8-11 A B CC DP */
static uint16_t m9_reg(int r)
{
    switch (r) {
    case 0: return m9_d();
    case 1: return m9.x;
    case 2: return m9.y;
    case 3: return m9.u;
    case 4: return m9.s;
    case 5: return m9.pc;
    case 8: return m9.a;
    case 9: return m9.b;
    case 10: return m9.cc;
    case 11: return m9.dp;
    default: m9_bad = 1; return 0;
    }
}

static void m9_setreg(int r, uint16_t v)
{
    switch (r) {
    case 0: m9_setd(v); break;
    case 1: m9.x = v; break;
    case 2: m9.y = v; break;
    case 3: m9.u = v; break;
    case 4: m9.s = v; break;
    case 5: m9.pc = v; break;
    case 8: m9.a = (uint8_t)v; break;
    case 9: m9.b = (uint8_t)v; break;
    case 10: m9.cc = (uint8_t)v; break;
    case 11: m9.dp = (uint8_t)v; break;
    default: m9_bad = 1; break;
    }
}

/* ---- one instruction */

/* the opcodes 80h-FFh: an accumulator (A below C0h, B from C0h) or a 16-bit register, and
 * memory. page: 0, 10h or 11h. The cycles, without the addressing mode's extra ones; 0: none. */
static int m9_group2(int page, int op)
{
    static const uint8_t c8[4] = { 2, 4, 4, 5 };                /* immediate, direct, indexed, extended */
    static const uint8_t c16[4] = { 4, 6, 6, 7 };               /* SUBD ADDD CMPX */
    static const uint8_t cld[4] = { 3, 5, 5, 6 };               /* LDD LDX LDU, and their stores */
    static const uint8_t cjsr[4] = { 7, 7, 7, 8 };              /* BSR JSR */
    int mode = op >> 4 & 3, low = op & 15, b = op >= 0xC0;
    uint8_t *r = b ? &m9.b : &m9.a, v;
    uint16_t a, w, *p;
    if (page) {                                                 /* CMPD CMPY LDY STY LDS STS CMPU CMPS */
        int cmp = low == 0x3 || low == 0xC;
        if (b ? !(page == 0x10 && (low == 0xE || (low == 0xF && mode))) : !(cmp || (page == 0x10 && (low == 0xE || (low == 0xF && mode))))) return 0;
        a = m9_ea(op, 2);
        if (cmp) {
            w = page == 0x10 ? (low == 3 ? m9_d() : m9.y) : low == 3 ? m9.u : m9.s;
            m9_sub16(w, m9_rd16(a));
            return c16[mode] + 1;
        }
        p = b ? &m9.s : &m9.y;
        if (low == 0xE) *p = m9_rd16(a); else m9_wr16(a, *p);
        m9_flags(M9_N | M9_Z | M9_V, m9_nz16(*p));
        return cld[mode] + 1;
    }
    if (low == 0xD && !b) {                                     /* BSR JSR */
        if (!mode) { int o = (int8_t)m9_next(); a = (uint16_t)(m9.pc + o); }
        else a = m9_ea(op, 0);
        m9_push16(&m9.s, m9.pc);
        m9.pc = a;
        return cjsr[mode];
    }
    if (!mode && (low == 0x7 || low == 0xF || (low == 0xD && b))) return 0;     /* a store to an immediate */
    if (low == 0x3 || (low == 0xC && !b)) {                     /* SUBD CMPX ADDD */
        w = m9_rd16(m9_ea(op, 2));
        if (low == 0xC) m9_sub16(m9.x, w);
        else m9_setd(b ? m9_add16(m9_d(), w) : m9_sub16(m9_d(), w));
        return c16[mode];
    }
    if (low >= 0xC) {                                           /* LDD STD LDX STX LDU STU */
        a = m9_ea(op, 2);
        if (low == 0xC) { m9_setd(w = m9_rd16(a)); }
        else if (low == 0xD) m9_wr16(a, w = m9_d());
        else {
            p = b ? &m9.u : &m9.x;
            if (low == 0xE) *p = m9_rd16(a); else m9_wr16(a, *p);
            w = *p;
        }
        m9_flags(M9_N | M9_Z | M9_V, m9_nz16(w));
        return cld[mode];
    }
    a = m9_ea(op, 1);
    if (low == 0x7) {                                           /* STA STB */
        m9_wr(a, *r);
        m9_flags(M9_N | M9_Z | M9_V, m9_nz8(*r));
        return c8[mode];
    }
    v = m9_rd(a);
    switch (low) {
    case 0x0: *r = m9_sub8(*r, v, 0); break;
    case 0x1: m9_sub8(*r, v, 0); break;
    case 0x2: *r = m9_sub8(*r, v, m9.cc & M9_C); break;
    case 0x4: *r &= v; m9_flags(M9_N | M9_Z | M9_V, m9_nz8(*r)); break;
    case 0x5: m9_flags(M9_N | M9_Z | M9_V, m9_nz8(*r & v)); break;
    case 0x6: *r = v; m9_flags(M9_N | M9_Z | M9_V, m9_nz8(v)); break;
    case 0x8: *r ^= v; m9_flags(M9_N | M9_Z | M9_V, m9_nz8(*r)); break;
    case 0x9: *r = m9_add8(*r, v, m9.cc & M9_C); break;
    case 0xA: *r |= v; m9_flags(M9_N | M9_Z | M9_V, m9_nz8(*r)); break;
    default: *r = m9_add8(*r, v, 0); break;                     /* Bh */
    }
    return c8[mode];
}

/* the opcodes below 80h; the cycles, or 0 */
static int m9_group1(int page, int op)
{
    int hi = op >> 4, r, post;
    uint16_t a, v;
    if (page) {                                                 /* LBcc; not SWI2 and SWI3 */
        if (page != 0x10 || op < 0x21 || op > 0x2F) return 0;
        a = m9_next16();
        if (!m9_cond(op)) return 5;
        m9.pc = (uint16_t)(m9.pc + a);
        return 6;
    }
    if (hi == 0 || hi == 6 || hi == 7) {                        /* memory: direct, indexed, extended */
        static const uint8_t cost[3] = { 6, 6, 7 };
        int mode = hi == 0 ? 0 : hi - 5;
        uint8_t m;
        if (strchr("\1\2\5\13", op & 15) && (op & 15)) return 0;
        a = mode == 0 ? m9_ea_direct() : mode == 1 ? m9_ea_indexed() : m9_next16();
        if (m9_bad) return 0;
        if ((op & 15) == 0xE) { m9.pc = a; return cost[mode] - 3; }                     /* JMP */
        m = m9_rd(a);
        r = m9_rmw(op, m);
        if ((op & 15) != 0xD) m9_wr(a, (uint8_t)r);             /* (TST does not write) */
        return cost[mode];
    }
    if (hi == 4 || hi == 5) {                                   /* A or B */
        uint8_t *acc = hi == 4 ? &m9.a : &m9.b;
        if ((op & 15) == 0xE || (r = m9_rmw(op, *acc)) < 0) return 0;
        *acc = (uint8_t)r;
        return 2;
    }
    if (hi == 2) {                                              /* Bcc */
        int o = (int8_t)m9_next();
        if (m9_cond(op)) m9.pc = (uint16_t)(m9.pc + o);
        return 3;
    }
    switch (op) {
    case 0x12: return 2;                                        /* NOP */
    case 0x16: a = m9_next16(); m9.pc = (uint16_t)(m9.pc + a); return 5;               /* LBRA */
    case 0x17: a = m9_next16(); m9_push16(&m9.s, m9.pc); m9.pc = (uint16_t)(m9.pc + a); return 9;      /* LBSR */
    case 0x19: {                                                /* DAA */
        int c = m9.cc & M9_C, add = 0, lo = m9.a & 15;
        if (lo > 9 || m9.cc & M9_H) add = 6;
        if (m9.a > 0x99 || c || (m9.a > 0x8F && lo > 9)) add |= 0x60;
        r = m9.a + add;
        m9.a = (uint8_t)r;
        m9_flags(M9_N | M9_Z | M9_C, m9_nz8(m9.a) | c | (r & 0x100 ? M9_C : 0));       /* (V: undefined) */
        return 2;
    }
    case 0x1A: m9.cc |= m9_next(); return 3;                    /* ORCC */
    case 0x1C: m9.cc &= m9_next(); return 3;                    /* ANDCC */
    case 0x1D:                                                  /* SEX (V stays) */
        m9.a = m9.b & 0x80 ? 0xFF : 0;
        m9_flags(M9_N | M9_Z, m9_nz16(m9_d()));
        return 2;
    case 0x1E: case 0x1F:                                       /* EXG TFR */
        post = m9_next();
        if (!(post & 0x80) != !(post & 0x08)) m9_bad = 1;       /* of different sizes */
        a = m9_reg(post >> 4);
        v = m9_reg(post & 15);
        if (m9_bad) return 0;
        if (op == 0x1E) m9_setreg(post >> 4, v);
        m9_setreg(post & 15, a);
        return op == 0x1E ? 8 : 6;
    case 0x30: case 0x31:                                       /* LEAX LEAY */
        a = m9_ea_indexed();
        if (op == 0x30) m9.x = a; else m9.y = a;
        m9_flags(M9_Z, a ? 0 : M9_Z);
        return 4;
    case 0x32: m9.s = m9_ea_indexed(); return 4;                /* LEAS LEAU */
    case 0x33: m9.u = m9_ea_indexed(); return 4;
    case 0x34: post = m9_next(); return 5 + m9_psh(&m9.s, &m9.u, post);
    case 0x35: post = m9_next(); return 5 + m9_pul(&m9.s, &m9.u, post);
    case 0x36: post = m9_next(); return 5 + m9_psh(&m9.u, &m9.s, post);
    case 0x37: post = m9_next(); return 5 + m9_pul(&m9.u, &m9.s, post);
    case 0x39: m9.pc = m9_pull16(&m9.s); return 5;              /* RTS */
    case 0x3A: m9.x = (uint16_t)(m9.x + m9.b); return 3;        /* ABX */
    case 0x3B:                                                  /* RTI */
        m9.cc = m9_pull(&m9.s);
        if (m9.cc & M9_E) { m9_pul(&m9.s, &m9.u, 0xFE); return 15; }
        m9.pc = m9_pull16(&m9.s);
        return 6;
    case 0x3D:                                                  /* MUL */
        v = (uint16_t)(m9.a * m9.b);
        m9_setd(v);
        m9_flags(M9_Z | M9_C, (v ? 0 : M9_Z) | (v & 0x80 ? M9_C : 0));
        return 11;
    default: return 0;
    }
}

static int m9_step(void)
{
    M9 was = m9;
    int page = 0, op = m9_next(), n;
    m9_extra = 0;
    m9_bad = 0;
    if (op == 0x10 || op == 0x11) { page = op; op = m9_next(); }
    n = op >= 0x80 ? m9_group2(page, op) : m9_group1(page, op);
    if (!n || m9_bad) { m9 = was; return 0; }
    return n + m9_extra;
}

#endif
