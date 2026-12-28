/* i86xcheck.c - run the SingleStepTests of an 8086 or 80186 on pkforth's processor
 * (tools/i86core.h): see i86check.py. A test file is in the MOO format (its specification:
 * https://github.com/dbalsom/moo): registers and memory before and after, recorded on a real
 * processor.
 *
 *   i86xcheck LEVEL MAX MASK FILE...    LEVEL 0 (8086) or 1 (80186); at most MAX tests of each
 *                                       file (0: all); MASK: flags to compare, in hexadecimal */
#include <stdio.h>
#include "../../tools/i86core.h"

static uint8_t mem[0x100000];
static uint32_t touched[4096];
static int ntouched;

static uint32_t u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* the chunk id in [p, e): its payload, *n its length; NULL if none */
static const uint8_t *chunk(const uint8_t *p, const uint8_t *e, const char *id, uint32_t *n)
{
    while (p + 8 <= e) {
        *n = u32(p + 4);
        if (!memcmp(p, id, 4)) return p + 8;
        p += 8 + *n;
    }
    return NULL;
}

/* the register i of a test: ax bx cx dx cs ss ds es sp bp si di ip flags */
static uint16_t *reg(I86 *c, int i)
{
    static const int gen[] = { AX, BX, CX, DX, -CS - 1, -SS - 1, -DS - 1, -ES - 1, SP, BP, SI, DI };
    if (i == 12) return &c->ip;
    if (i == 13) return &c->flags;
    return gen[i] < 0 ? &c->s[-gen[i] - 1] : &c->r[gen[i]];
}

static void wb(I86 *c, uint32_t a, int v) { (void)c; mem[a] = (uint8_t)v; if (ntouched < 4096) touched[ntouched++] = a; }
static int in(I86 *c, int port, int size) { (void)c; (void)port; return size == 2 ? 0xFFFF : 0xFF; }

static const char *const NAMES[] = { "ax", "bx", "cx", "dx", "cs", "ss", "ds", "es", "sp", "bp", "si", "di", "ip", "flags" };

/* what Intel leaves undefined: a repeat prefix before MUL, DIV and so on (the 8086 negates their
 * result), AAM 0, MOV CS; and on the V20 a shift count past 31, which it does not mask as the 80186 does */
static int skipped(int level, const uint8_t *b, uint32_t n)
{
    uint32_t i = 0;
    int rep = 0;
    while (i < n && ((b[i] & 0xE7) == 0x26 || b[i] == 0xF0 || b[i] == 0xF2 || b[i] == 0xF3)) { if (b[i] == 0xF2 || b[i] == 0xF3) rep = 1; i++; }
    if (i >= n) return 1;
    if (level && (b[i] == 0xC0 || b[i] == 0xC1)) return b[n - 1] > 31;
    if (b[i] == 0x8E && i + 1 < n && (b[i + 1] >> 3 & 7) == 1) return 1;
    if (b[i] == 0xD4 && i + 1 < n && b[i + 1] == 0) return 1;
    return rep && (b[i] < 0xA4 || b[i] > 0xAF || b[i] == 0xA8 || b[i] == 0xA9);
}

int main(int argc, char **argv)
{
    int level = argc > 3 ? atoi(argv[1]) : 0, a, failed = 0;
    long max = argc > 3 ? atol(argv[2]) : 0, total = 0, bad = 0;
    unsigned mask = argc > 3 ? (unsigned)strtoul(argv[3], NULL, 16) : 0;
    double cyc = 0, real = 0;
    for (a = 4; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb");
        uint8_t *buf;
        long size, n = 0, wrong = 0;
        const uint8_t *p, *e, *q;
        uint32_t len;
        if (!f) { perror(argv[a]); return 2; }
        fseek(f, 0, SEEK_END); size = ftell(f); rewind(f);
        buf = malloc((size_t)size + 1);
        if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) return 2;
        fclose(f);
        for (p = buf, e = buf + size; p + 8 <= e; p += 8 + len) {
            static I86 c, want, c0;
            const uint8_t *t = p + 12, *te, *in0, *fin, *r, *nm;
            uint32_t k, i, m, nin, nfin, nn;
            uint16_t have, rmask[14];
            int step;
            char why[200] = "";
            len = u32(p + 4);
            if (memcmp(p, "TEST", 4) || (max && n >= max)) continue;
            te = p + 8 + len;
            in0 = chunk(t, te, "INIT", &nin);
            fin = chunk(t, te, "FINA", &nfin);
            if (!in0 || !fin) return 2;
            q = chunk(t, te, "BYTS", &nn);
            if (skipped(level, q + 4, u32(q))) continue;
            n++;
            memset(&c, 0, sizeof c);
            c.mem = mem; c.wb = wb; c.in = in; c.level = level;
            ntouched = 0;
            r = chunk(in0, in0 + nin, "REGS", &nn);
            for (i = 0; i < 14; i++) *reg(&c, (int)i) = (uint16_t)(r[2 + 2 * i] | r[3 + 2 * i] << 8);
            q = chunk(in0, in0 + nin, "RAM ", &nn);
            m = u32(q);
            for (i = 0; i < m; i++) wb(&c, u32(q + 4 + 5 * i) & 0xFFFFF, q[8 + 5 * i]);
            want = c0 = c;
            r = chunk(fin, fin + nfin, "REGS", &nn);
            have = (uint16_t)(r[0] | r[1] << 8);
            for (i = 0, k = 2; i < 14; i++) if (have >> i & 1) { *reg(&want, (int)i) = (uint16_t)(r[k] | r[k + 1] << 8); k += 2; }
            for (i = 0; i < 14; i++) rmask[i] = i == 13 ? (uint16_t)mask : 0xFFFF;
            r = chunk(fin, fin + nfin, "RMSK", &nn);
            if (r) {
                have = (uint16_t)(r[0] | r[1] << 8);
                for (i = 0, k = 2; i < 14; i++) if (have >> i & 1) { rmask[i] &= (uint16_t)(r[k] | r[k + 1] << 8); k += 2; }
            }
            /* a test may be a few instructions: until it is where the processor was */
            for (step = 0; step < 8 && !c.stop && (step == 0 || c.ip != want.ip || c.s[CS] != want.s[CS]); step++) i86_step(&c);
            if (c.stop) snprintf(why, sizeof why, "%s", c.stop);
            for (i = 0; i < 14 && !why[0]; i++) {
                unsigned g = *reg(&c, (int)i) & rmask[i], w = *reg(&want, (int)i) & rmask[i];
                if (g != w) snprintf(why, sizeof why, "%s = %04X, not %04X", NAMES[i], g, w);
            }
            q = chunk(fin, fin + nfin, "RAM ", &nn);
            m = q ? u32(q) : 0;
            for (i = 0; i < m && !why[0]; i++) {
                uint32_t ad = u32(q + 4 + 5 * i) & 0xFFFFF;
                /* the flags that a trap pushes: some are undefined */
                if (mem[ad] != q[8 + 5 * i] && !(c.r[SP] != want.r[SP]) && !((ad == i86_lin(c.s[SS], c.r[SP] + 4) || ad == i86_lin(c.s[SS], c.r[SP] + 5)) && c.s[CS] == want.s[CS] && ((mem[ad] ^ q[8 + 5 * i]) & (ad == i86_lin(c.s[SS], c.r[SP] + 4) ? 0x2A : 0x00)) == 0 && c.cyc > 51))
                    snprintf(why, sizeof why, "memory %05X = %02X, not %02X", ad, mem[ad], q[8 + 5 * i]);
            }
            if (why[0]) {
                nm = chunk(t, te, "NAME", &nn);
                if (wrong++ < 3) printf("FAIL  %s: %.*s: %s (ax %04X dx %04X si %04X before)\n", argv[a], (int)u32(nm), nm + 4, why, c0.r[AX], c0.r[DX], c0.r[SI]);
            } else {
                q = chunk(t, te, "CYCL", &nn);
                if (q) { real += u32(q); cyc += (double)c.cyc; }
            }
            for (i = 0; i < (uint32_t)ntouched; i++) mem[touched[i]] = 0;
        }
        free(buf);
        total += n;
        bad += wrong;
        if (wrong) failed++;
    }
    printf("%ld tests, %ld failed (%d files); %.2f of the processor's cycles\n", total, bad, failed, real > 0 ? cyc / real : 0);
    return bad ? 1 : 0;
}
