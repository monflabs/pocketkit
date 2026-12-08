/* fmath.c - run Forth850's floating-point library on the Z80 emulator (see fmath.h). */
#include "fmath.h"
#include "util.h"
#include <string.h>
#include <stdlib.h>
#include "z80/z80cpu.h"

static uint8_t port_in(Z80 *z, uint16_t port) { (void)z; (void)port; return 0xFF; }
static void port_out(Z80 *z, uint16_t port, uint8_t v) { (void)z; (void)port; (void)v; }

#define BUF 0x9000          /* strings for atof and ftoa */
#define STACK 0xFF00
#define MAX_STEPS 10000000L /* far more than any routine takes */

static Z80 *cpu;

static Z80 *machine(void)
{
    if (!cpu) {
        cpu = xcalloc(1, sizeof *cpu);
        tables();
        memcpy(cpu->m + fmath_org, fmath_code, fmath_size);
        cpu->m[0] = 0x76;               /* HALT: where a routine returns to */
    }
    return cpu;
}

static unsigned entry(const char *name)
{
    int i;
    for (i = 0; fmath_entries[i].name; i++)
        if (strcmp(fmath_entries[i].name, name) == 0) return fmath_entries[i].addr;
    fprintf(stderr, "pkforth: internal error: no floating-point routine %s\n", name);
    exit(1);
}

/* call the routine with BCDE = x, BCDE' = x2; returns the carry flag */
static int run(const char *name, uint32_t x, uint32_t x2)
{
    Z80 *z = machine();
    long n = 0;
    z->bc = (uint16_t)(x >> 16); z->de = (uint16_t)x;
    z->bc2 = (uint16_t)(x2 >> 16); z->de2 = (uint16_t)x2;
    z->halted = 0;
    z->sp = STACK;
    z->sp -= 2; z->m[z->sp] = 0; z->m[z->sp + 1] = 0;      /* return to the HALT at 0000h */
    z->pc = (uint16_t)entry(name);
    while (!z->halted && n++ < MAX_STEPS) step(z);
    if (!z->halted || z->halt_at != 0) {
        fprintf(stderr, "pkforth: internal error: floating-point routine %s did not return\n", name);
        exit(1);
    }
    return z->f & FC;
}

static uint32_t result(void) { return (uint32_t)cpu->bc << 16 | cpu->de; }

int fmath_op2(const char *routine, uint32_t r1, uint32_t r2, uint32_t *r)
{
    int err = run(routine, r2, r1);
    *r = result();
    return err;
}

int fmath_op1(const char *routine, uint32_t x, uint32_t *r)
{
    int err = run(routine, x, 0);
    *r = result();
    return err;
}

int fmath_atof(const char *s, int len, uint32_t *r)
{
    Z80 *z = machine();
    int err;
    len &= 0xFF;                        /* as Forth850: the low byte of the length */
    memcpy(z->m + BUF, s, (size_t)len);
    z->hl = BUF;
    z->a = (uint8_t)len;
    err = run("atof", 0, 0);
    *r = result();
    return err;
}

void fmath_ftoa(uint32_t x, char *buf, int len, int *exp, int *neg)
{
    Z80 *z = machine();
    z->hl = BUF;
    z->a = (uint8_t)len;                /* as Forth850: the low byte of the length */
    run("ftoa", x, 0);
    memcpy(buf, z->m + BUF, (size_t)(len & 0xFF));
    *exp = (int8_t)(uint8_t)((z->de & 0xFF) + 1);  /* REPRESENT: INC E, then sign-extend E */
    *neg = (z->de >> 8) & 0x80 ? 1 : 0;
}
