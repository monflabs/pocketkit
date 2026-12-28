/* pack.c - a program as the file a calculator takes:
 *
 * .8xp (TI-84 Plus CE, --target ti84ce): the TI-83 Plus family's variable file, as
 *   CE-Programming's convbin writes it (src/ti8x.c): a signature, a 42-byte comment, then one
 *   variable (a protected program, type 6) and a 16-bit checksum of the variable's bytes. The
 *   program starts with EFh 7Bh, which mark an eZ80 assembly program.
 *
 * .9xz (TI-92 Plus, --target ti92p): GCC4TI's layout (TIGCC's linker, ld-tigcc:
 *   export/exp_tios.c, export/export.c, formats/tios.h):
 *     the variable  a 2-byte size (high byte first: the bytes after it), the program, 0000h,
 *                   the relocation table, the tag F3h (an ASM program)
 *     the table     for each 32-bit field that holds an address in the program: the address's
 *                   offset, then the field's offset (2 bytes each, high byte first), the last
 *                   field first, so that AMS, reading it backwards from the tag up to the
 *                   0000h, finds them in order; it adds the program's address to each field
 *     the file      a header of 86 bytes ("**TI92P*", the folder, the name, the type 21h, the
 *                   file's size, low byte first), the variable, then a checksum: the sum of
 *                   the variable's bytes, its size included, low byte first
 *   Offsets are 2-byte numbers there: a program with relocations stays under 32 KB. */
#include "pack.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char err_buf[200];

static void put(unsigned char **p, size_t *n, size_t *cap, const void *src, size_t len)
{
    if (*n + len > *cap) { *cap = (*n + len) * 2 + 64; *p = xrealloc(*p, *cap); }
    memcpy(*p + *n, src, len);
    *n += len;
}

static void put_le(unsigned char **p, size_t *n, size_t *cap, unsigned long v, int bytes)
{
    unsigned char b[4];
    int i;
    for (i = 0; i < bytes; i++) b[i] = (unsigned char)(v >> (8 * i));
    put(p, n, cap, b, (size_t)bytes);
}

static void put_be(unsigned char **p, size_t *n, size_t *cap, unsigned long v, int bytes)
{
    unsigned char b[4];
    int i;
    for (i = 0; i < bytes; i++) b[i] = (unsigned char)(v >> (8 * (bytes - 1 - i)));
    put(p, n, cap, b, (size_t)bytes);
}

const char *pack_8xp(const unsigned char *code, size_t size, const char *name, unsigned char **out, size_t *outn)
{
    static const unsigned char sig[11] = { '*', '*', 'T', 'I', '8', '3', 'F', '*', 0x1A, 0x0A, 0x00 };
    unsigned char *var = NULL, *f = NULL;
    size_t vn = 0, vcap = 0, fn = 0, fcap = 0, i, len = strlen(name);
    unsigned sum = 0;
    char nm[8] = { 0 }, comment[42] = "pkforth";
    if (len < 1 || len > 8 || !isupper((unsigned char)name[0])) goto bad_name;
    for (i = 0; i < len; i++) if (!isupper((unsigned char)name[i]) && !isdigit((unsigned char)name[i])) goto bad_name;
    memcpy(nm, name, len);
    if (size < 2 || code[0] != 0xEF || code[1] != 0x7B) return "the program does not start with EFh 7Bh: compile it with --target ti84ce";
    if (size + 2 > 0x10000 - 0x130) {
        snprintf(err_buf, sizeof err_buf, "%lu bytes: more than a program can hold (%d)", (unsigned long)size, 0x10000 - 0x130 - 2);
        return err_buf;
    }
    /* the variable: header, name, version 0, not archived, the data's size, the data */
    put_le(&var, &vn, &vcap, 0x0D, 2);
    put_le(&var, &vn, &vcap, (unsigned long)size + 2, 2);
    put_le(&var, &vn, &vcap, 6, 1);                     /* a protected program */
    put(&var, &vn, &vcap, nm, 8);
    put_le(&var, &vn, &vcap, 0, 2);
    put_le(&var, &vn, &vcap, (unsigned long)size + 2, 2);
    put_le(&var, &vn, &vcap, (unsigned long)size, 2);   /* the program: its size, its bytes */
    put(&var, &vn, &vcap, code, size);
    for (i = 0; i < vn; i++) sum += var[i];
    put(&f, &fn, &fcap, sig, sizeof sig);
    put(&f, &fn, &fcap, comment, sizeof comment);
    put_le(&f, &fn, &fcap, (unsigned long)vn, 2);
    put(&f, &fn, &fcap, var, vn);
    put_le(&f, &fn, &fcap, sum & 0xFFFF, 2);
    free(var);
    *out = f;
    *outn = fn;
    return NULL;
bad_name:
    snprintf(err_buf, sizeof err_buf, "bad program name %s: 1 to 8 upper-case letters or digits, starting with a letter", name);
    return err_buf;
}

static int cmp_desc(const void *x, const void *y)
{
    unsigned long a = *(const unsigned long *)x, b = *(const unsigned long *)y;
    return a < b ? 1 : a > b ? -1 : 0;
}

static int ti_name(const char *s)
{
    size_t n = strlen(s), i;
    if (n < 1 || n > 8 || !islower((unsigned char)s[0])) return 0;
    for (i = 0; i < n; i++) if (!islower((unsigned char)s[i]) && !isdigit((unsigned char)s[i]) && s[i] != '_') return 0;
    return 1;
}

const char *pack_9xz(const unsigned char *bin, size_t size, const unsigned long *relocs, int nrelocs,
                     const char *name, const char *folder, unsigned char **out, size_t *outn)
{
    unsigned char *body = NULL, *f = NULL, *prog;
    size_t bn = 0, bcap = 0, fn = 0, fcap = 0, psize = size + (size & 1), i;
    unsigned long *rs;
    unsigned sum = 0;
    char nm[8] = { 0 }, fd[8] = { 0 };
    static const unsigned char zero[40] = { 0 };
    if (!ti_name(name) || !ti_name(folder)) {
        snprintf(err_buf, sizeof err_buf, "the name %s or the folder %s is not 1 to 8 letters, digits or _, starting with a letter", name, folder);
        return err_buf;
    }
    memcpy(nm, name, strlen(name));
    memcpy(fd, folder, strlen(folder));
    prog = xcalloc(psize + 1, 1);
    memcpy(prog, bin, size);
    put(&body, &bn, &bcap, prog, psize);
    put_be(&body, &bn, &bcap, 0, 2);
    rs = xmalloc(((size_t)nrelocs + 1) * sizeof *rs);
    memcpy(rs, relocs, (size_t)nrelocs * sizeof *rs);
    qsort(rs, (size_t)nrelocs, sizeof *rs, cmp_desc);
    for (i = 0; i < (size_t)nrelocs; i++) {
        unsigned long loc = rs[i], target;
        if ((loc & 1) || loc + 4 > psize) {
            snprintf(err_buf, sizeof err_buf, "relocation at %lXh: not a field of the program", loc);
            goto fail;
        }
        target = ((unsigned long)prog[loc] << 24) | ((unsigned long)prog[loc + 1] << 16) | ((unsigned long)prog[loc + 2] << 8) | prog[loc + 3];
        if (target > psize) {
            snprintf(err_buf, sizeof err_buf, "relocation at %lXh: the address %lXh is outside the program (assembled at org 0?)", loc, target);
            goto fail;
        }
        if (loc > 0x7FFF || target > 0x7FFF) {
            snprintf(err_buf, sizeof err_buf, "relocation at %lXh (to %lXh): the program is too large for AMS's table, which reaches 32 KB", loc, target);
            goto fail;
        }
        put_be(&body, &bn, &bcap, target, 2);
        put_be(&body, &bn, &bcap, loc, 2);
    }
    {
        unsigned char tag = 0xF3;
        put(&body, &bn, &bcap, &tag, 1);
    }
    if (bn > 0xFFF0) {
        snprintf(err_buf, sizeof err_buf, "the program is too large for a variable (%lu bytes)", (unsigned long)bn);
        goto fail;
    }
    {
        static const unsigned char a[6] = { 0x01, 0x00, 0x52, 0x00, 0x00, 0x00 }, sig[8] = { '*', '*', 'T', 'I', '9', '2', 'P', '*' };
        static const unsigned char fold[2] = { 0x01, 0x00 }, type[4] = { 0x21, 0, 0, 0 }, mark[6] = { 0xA5, 0x5A, 0, 0, 0, 0 };
        put(&f, &fn, &fcap, sig, 8);
        put(&f, &fn, &fcap, fold, 2);
        put(&f, &fn, &fcap, fd, 8);
        put(&f, &fn, &fcap, zero, 40);
        put(&f, &fn, &fcap, a, 6);
        put(&f, &fn, &fcap, nm, 8);
        put(&f, &fn, &fcap, type, 4);
        put_le(&f, &fn, &fcap, (unsigned long)(86 + 2 + bn + 2), 4);
        put(&f, &fn, &fcap, mark, 6);
    }
    {
        size_t start = fn;
        put_be(&f, &fn, &fcap, (unsigned long)bn, 2);
        put(&f, &fn, &fcap, body, bn);
        for (i = start; i < fn; i++) sum += f[i];
        put_le(&f, &fn, &fcap, sum & 0xFFFF, 2);
    }
    free(body);
    free(prog);
    free(rs);
    *out = f;
    *outn = fn;
    return NULL;
fail:
    free(body);
    free(prog);
    free(rs);
    free(f);
    return err_buf;
}

/* ---- Casio's FX-870P and VX-4: BASIC text. The program's bytes are hexadecimal in DATA lines, 24 in
 * each. DEFCHR$ of the four characters 252 to 255 puts the 24 bytes of a line at 153Ch, much faster
 * than POKE, and MODE110 calls the routine below, which moves them to their place and adds them up.
 * Before that, unless the machine's code area already goes far enough, BASIC gives it the space:
 * the area ends where the buffers of BASIC start, which the three addresses at 1895h say, and CLEAR
 * makes the rest agree with them. */

/* at 1A3Ch, in the ROM's buffer for input, which this BASIC program does not use:
 *         LDW $2,(where to) : PRE IZ,$2 : LDW $4,(sum) : PRE IX,&H153C : LD $7,$31 : LD $0,24
 *   loop: LDI $6,(IX+$31) : STI $6,(IZ+$31) : ADW $4,$6 : SB $0,$30 : JR NZ,loop
 *         PRE IX,&H1A3E : GRE IZ,$2 : STW $2,(IX+$31) : PRE IX,&H1A44 : STW $4,(IX+$31)
 *         PST UA,&H54 : RTN */
static const unsigned char vx_mover[48] = {
    0xD1, 0x02, 0x00, 0x00, 0x96, 0x42, 0xD1, 0x04, 0x00, 0x00, 0xD6, 0x00, 0x3C, 0x15, 0x02, 0x07,
    0x42, 0x00, 0x18, 0x2A, 0x06, 0x23, 0x06, 0x88, 0x64, 0x06, 0x09, 0x20, 0xB4, 0x8A, 0xD6, 0x00,
    0x3E, 0x1A, 0x9E, 0x42, 0xA0, 0x02, 0xD6, 0x00, 0x44, 0x1A, 0xA0, 0x04, 0x56, 0x60, 0x54, 0xF7
};

const char *pack_vxbas(const unsigned char *bin, size_t size, unsigned org, int room, const char *name,
                       unsigned char **out, size_t *outn)
{
    Buf b = { 0 };
    size_t i, k, lines = (size + 23) / 24;
    unsigned end = org + (unsigned)size + (unsigned)room, sum = 0;
    if (org < 0x1CD0 && end > 0x1000) return "the program does not fit in the machine's memory";
    for (i = 0; i < size; i++) sum += bin[i];
    sum &= 0xFFFF;
    buf_printf(&b, "10 ' %.40s, from pkforth: RUN\r\n", name);
    if (org >= 0x1CD0) {                    /* 640 bytes more: BASIC's variables and strings */
        buf_printf(&b, "20 IF PEEK(&H1895)+256*PEEK(&H1896)>=%u THEN 60\r\n", end);
        buf_printf(&b, "30 IF PEEK(&H18A7)+256*PEEK(&H18A8)>=%u THEN 50\r\n", end + 640);
        buf_printf(&b, "40 CLS:PRINT \"FIRST TYPE CLEAR 256,\";%u-PEEK(&H1897)-256*PEEK(&H1898):PRINT \"THEN RUN\":END\r\n", end + 656);
        buf_puts(&b, "50 ");
        for (i = 0; i < 6; i++) buf_printf(&b, "POKE &H%X,%u:", 0x1895 + (unsigned)i, i & 1 ? end >> 8 : end & 255);
        buf_puts(&b, "CLEAR 256\r\n");
    }
    buf_puts(&b, "60 CLS:RESTORE 200:FOR I=&H1A3C TO &H1A6B:READ A:POKE I,A:NEXT\r\n");
    buf_printf(&b, "70 FOR I=1 TO %u:LOCATE 0,0:PRINT \"LOADING\";I;\"/%u\";\r\n", (unsigned)lines, (unsigned)lines);
    buf_puts(&b, "80 READ A$,B$,C$,D$:DEFCHR$(252)=A$:DEFCHR$(253)=B$:DEFCHR$(254)=C$:DEFCHR$(255)=D$\r\n");
    buf_puts(&b, "90 MODE110(&H1A3C):NEXT:CLS\r\n");
    buf_printf(&b, "100 IF PEEK(&H1A44)+256*PEEK(&H1A45)<>%u THEN PRINT \"ERROR IN THE DATA\":END\r\n", sum);
    buf_printf(&b, "110 MODE110(%u):END\r\n", org);
    for (i = 0; i < 48; i++) {
        unsigned v = i == 2 ? org & 255 : i == 3 ? org >> 8 : vx_mover[i];
        if (i % 24 == 0) buf_printf(&b, "%s%u DATA ", i ? "\r\n" : "", (unsigned)(200 + i / 24));
        buf_printf(&b, i % 24 ? ",%u" : "%u", v);
    }
    for (i = 0; i < lines; i++) {
        buf_printf(&b, "\r\n%u DATA ", (unsigned)(300 + i));
        for (k = 0; k < 24; k++)
            buf_printf(&b, "%s%02X", k && k % 6 == 0 ? "," : "", 24 * i + k < size ? bin[24 * i + k] : 0);
    }
    buf_puts(&b, "\r\n\x1A");
    *out = (unsigned char *)b.s;
    *outn = strlen(b.s);
    if (org >= 0x1CD0 && end + *outn > 0x10000) {   /* the area and the BASIC program, in 64 KB; the machine checks its own RAM */
        free(*out);
        *out = NULL;
        return "the program does not fit in the machine's memory";
    }
    return NULL;
}

/* Jun Amano's format PBF: NAME,first address,last address,start address; then the bytes, 120 in
 * each line, in hexadecimal, a comma and their sum. Zeros are added up to a multiple of 24 bytes, the
 * step of tools/vxload.bas. */
void pack_pbf(const unsigned char *bin, size_t size, unsigned org, const char *name, unsigned char **out, size_t *outn)
{
    Buf b = { 0 };
    size_t i, k, n = (size + 23) / 24 * 24;
    buf_printf(&b, "%.40s,%u,%u,%u\r\n", name, org, org + (unsigned)n - 1, org);
    for (i = 0; i < n; i = k) {
        unsigned sum = 0;
        for (k = i; k < n && k < i + 120; k++) {
            unsigned v = k < size ? bin[k] : 0;
            buf_printf(&b, "%02X", v);
            sum += v;
        }
        buf_printf(&b, ",%u\r\n", sum);
    }
    *out = (unsigned char *)b.s;
    *outn = strlen(b.s);
}
