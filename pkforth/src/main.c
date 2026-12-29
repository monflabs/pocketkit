/* main.c - pkforth (Pocket Forth): compile a Forth850 program to the assembly of the
 * target machine's processor, and assemble it.
 *
 *   pkforth [options] prog.fs [-o prog.asm|prog.bin|prog.com|prog.prg|prog.z1|prog.bas|prog.pbf|prog.8xp|prog.9xz]
 *   pkforth [options] prog.asm -o prog.bin       (only assemble)
 */
#include "front/compile.h"
#include "analyze/analyze.h"
#include "target.h"
#include "gen/gen.h"
#include "platform.h"
#include "version.h"
#include "asm/asm.h"
#include "asm/pack.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

static void usage(void)
{
    fputs("usage: pkforth [options] prog.fs [-o out.asm|out.bin|out.com|out.prg|out.z1|out.bas|out.pbf|out.8xp|out.9xz]\n"
          "       pkforth [options] prog.asm -o out.bin   (assemble a file, for --target's processor)\n"
          "  -o FILE          the output, by its extension: .asm the assembly (the default), .bin the\n"
          "                   program's bytes, .com a DOS program, .prg a Commodore 64 program, .z1 a file\n"
          "                   for a Casio FX-890P, Z-1 or Z-1GR, .bas a BASIC program that loads it on a\n"
          "                   Casio FX-870P or VX-4, .pbf a file for a loader there,\n"
          "                   .8xp a TI-84 Plus CE program, .9xz a TI-92 Plus program\n"
          "  -l FILE          also write a listing of the assembly (addresses and bytes)\n"
          "  --name NAME      the program's name on a calculator (default: the output file's)\n"
          "  --entry WORD     word to run (default: MAIN, else the last colon definition)\n"
          "  --target NAME    machine to compile for (default g850; --target help lists them)\n"
          "  --org ADDR       load address (default: the machine's, 0100h for g850; 0x.., ..h or $.. for hex)\n"
          "  --dstack N       data stack bytes reserved below the top (default 256)\n"
          "  --rstack N       memory return stack bytes, used by recursion and CATCH (default 128)\n"
          "  --float FORMAT   the floating-point numbers: f32 (the default: IEEE 754 single precision,\n"
          "                   two cells on the data stack), f32-stack (the same on a float stack),\n"
          "                   f64 (IEEE 754 double precision, four cells on the data stack),\n"
          "                   f64-stack (the same on a float stack) or bcd (BASIC's 10-digit\n"
          "                   numbers on a float stack, --target g850 or pc1500)\n"
          "  --fstack N       numbers on the float stack of --float f32-stack, f64-stack or bcd\n"
          "                   (default 16)\n"
          "  --no-break       no BREAK-key checks\n"
          "  --playground     KEY, KEY?, ACCEPT and the other input words on the plain machines (z80...),\n"
          "                   for the playground's page and for their emulators' --keys option\n"
          "  --size           smaller code: jr instead of jp where the target is in reach, floating-point\n"
          "                   words called instead of inline, table loops with a variable count not\n"
          "                   doubled (1 byte less per jump, 2 T-states more when a jr is taken)\n"
          "  --no-opt         no IR optimiser (no inlining, folding or IR peepholes)\n"
          "  --comments MODE  Forth source in the asm: none, lines (default: each source line\n"
          "                   once) or code (also the exact Forth words above each code snippet)\n"
          "  -I DIR           add DIR to the INCLUDE search path\n"
          "  --dump-ir        print the IR of every compiled word to stderr\n"
          "  --run            run the entry word in the compiler's evaluator (output to stdout)\n"
          "  --dump ADDR LEN  with --run: print LEN bytes of memory from ADDR in hex afterwards\n"
          "  --cpu NAME       the processor, when the machine's has a more capable relative: 80186 (its\n"
          "                   instructions are used) for a target with an 8086. With --run: evaluate with\n"
          "                   that processor's cells instead of the target's: eval24 (24 bits) or eval32\n"
          "                   (32 bits, high byte first), to test the front end for processors that have\n"
          "                   no back end yet\n"
          "  --model MODEL    8086 family: tiny, the code and the data in one segment of 64 KB, or small,\n"
          "                   in a segment each (default: the machine's)\n"
          "  --version        print the version of pkforth\n", stderr);
    exit(2);
}

static int parse_int(const char *s)
{
    size_t n = strlen(s);
    if (n > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return (int)strtol(s + 2, NULL, 16);
    if (n > 1 && (s[n - 1] == 'h' || s[n - 1] == 'H')) return (int)strtol(s, NULL, 16);
    if (s[0] == '$') return (int)strtol(s + 1, NULL, 16);
    return (int)strtol(s, NULL, 10);
}

static const char *file_ext(const char *f)
{
    const char *dot = strrchr(f, '.'), *slash = strrchr(f, '/'), *bslash = strrchr(f, '\\');
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    return dot && (!slash || dot > slash) ? dot : "";
}

static char *base_name(const char *f)
{
    const char *slash = strrchr(f, '/'), *bslash = strrchr(f, '\\'), *ext = file_ext(f);
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    if (slash) f = slash + 1;
    return xstrndup(f, *ext ? (size_t)(ext - f) : strlen(f));
}

static int write_file(const char *name, const void *data, size_t n, int text)
{
    FILE *f = fopen(name, text ? "w" : "wb");
    if (!f) { perror(name); return 1; }
    if (n && fwrite(data, 1, n, f) != n) { perror(name); fclose(f); return 1; }
    if (fclose(f)) { perror(name); return 1; }
    return 0;
}

/* Assemble text for the platform's processor and write outname, by its extension; listing:
 * a listing file too, or NULL. mine: the text is pkforth's own output (an error in it is
 * pkforth's). */
static int assemble_and_write(const Platform *pl, const char *srcname, const char *text, const char *outname,
                              const char *listing, const char *calcname, int mine)
{
    const AsmCpu *ac = asm_cpu_for(cpu->name);
    const char *ext = file_ext(outname);
    int as_text = !*ext || asm_ieq(ext, ".asm") || asm_ieq(ext, ".s"), rc = 0;
    AsmResult r;
    if (!ac) {
        if (!as_text || listing) { fprintf(stderr, "pkforth: no assembler for the %s yet: write a .asm\n", cpu->name); return 1; }
        return write_file(outname, text, strlen(text), 1);
    }
    if (asm_run(ac, srcname, text, listing != NULL, &r)) {
        if (mine && !r.code_errors) fprintf(stderr, "pkforth: internal error: its assembly for %s does not assemble (above)\n", pl->name);
        if (mine && as_text && !r.code_errors) write_file(outname, text, strlen(text), 1);     /* to look at */
        asm_result_free(&r);
        return 1;
    }
    if (listing) rc |= write_file(listing, r.listing, strlen(r.listing), 1);
    if (as_text) rc |= write_file(outname, r.text, strlen(r.text), 1);
    else if (asm_ieq(ext, ".bin")) rc |= write_file(outname, r.bin, r.size, 0);
    else if (asm_ieq(ext, ".prg")) {          /* a Commodore program: its load address, low byte first, then its bytes */
        if (strcmp(pl->cpu->name, "6502")) { fprintf(stderr, "pkforth: %s: a .prg holds a 6502 program: --target c64\n", outname); rc = 1; }
        else {
            unsigned char *f = xmalloc(r.size + 2);
            f[0] = (unsigned char)(r.org & 0xFF);
            f[1] = (unsigned char)((r.org >> 8) & 0xFF);
            memcpy(f + 2, r.bin, r.size);
            rc |= write_file(outname, f, r.size + 2, 0);
            free(f);
        }
    } else if (asm_ieq(ext, ".com")) {          /* a DOS program: its bytes, for offset 0100h */
        if (strcmp(pl->name, "dos")) { fprintf(stderr, "pkforth: %s: a .com holds a program for --target dos\n", outname); rc = 1; }
        else if (r.size > 0xFF00 - 4096) { fprintf(stderr, "pkforth: %s: %lu bytes, too many for a .com with its stacks\n", outname, (unsigned long)r.size); rc = 1; }
        else rc |= write_file(outname, r.bin, r.size, 0);
    } else if (asm_ieq(ext, ".z1")) {           /* what BLOAD of Casio's Z-1 family reads, as its BSAVE writes it */
        if (!pl->room || strcmp(pl->cpu->family, "8086")) { fprintf(stderr, "pkforth: %s: a .z1 holds a program for --target fx890p or z1gr\n", outname); rc = 1; }
        else {
            size_t n = r.size + 16;
            unsigned area = (unsigned)((r.org - pl->org + (long)r.size + pl->room + 255) / 256 * 256);
            unsigned char *f = xcalloc(n, 1);
            f[0] = 0xFF; f[1] = 0xFE; f[2] = 0x4D;
            f[3] = (unsigned char)(n & 0xFF); f[4] = (unsigned char)(n >> 8 & 0xFF);    /* the file's size, 32 bits */
            f[5] = (unsigned char)(n >> 16 & 0xFF);
            f[8] = f[12] = (unsigned char)(r.org & 0xFF);                               /* where it goes, and where it starts */
            f[9] = f[13] = (unsigned char)(r.org >> 8 & 0xFF);
            memcpy(f + 16, r.bin, r.size);
            rc |= write_file(outname, f, n, 0);
            free(f);
            if (!rc) printf("%s: before BLOAD, CLEAR 1024,%u,%u (or a larger area); then CALL %ld\n", outname, area, area + 2048, (long)r.org);
        }
    } else if (asm_ieq(ext, ".bas") || asm_ieq(ext, ".pbf")) {          /* a BASIC program that loads it, on Casio's FX-870P and VX-4 */
        unsigned char *f = NULL;
        size_t fn = 0;
        char *nm = base_name(outname);
        int pbf = asm_ieq(ext, ".pbf");
        const char *err = NULL;
        if (!pl->room || strcmp(pl->cpu->family, "hd61700")) err = "a .bas or .pbf holds a program for --target fx870p or vx4";
        else if (pbf) pack_pbf(r.bin, r.size, (unsigned)r.org, nm, &f, &fn);
        else err = pack_vxbas(r.bin, r.size, (unsigned)r.org, pl->room, nm, &f, &fn);
        if (err) { fprintf(stderr, "pkforth: %s: %s\n", outname, err); rc = 1; }
        else rc |= write_file(outname, f, fn, 0);
        if (!rc && !pbf) printf("%s: LOAD \"COM0:6\" on the machine (4800 bits a second), then RUN; MODE110(%ld) starts the program again\n", outname, (long)r.org);
        free(f);
        free(nm);
    } else if (asm_ieq(ext, ".8xp") || asm_ieq(ext, ".9xz")) {
        unsigned char *f = NULL;
        size_t fn = 0;
        const char *err;
        char *nm = calcname ? xstrdup(calcname) : base_name(outname), *c;
        if (asm_ieq(ext, ".8xp")) {
            for (c = nm; *c; c++) *c = (char)toupper((unsigned char)*c);
            err = strcmp(pl->cpu->name, "ez80") ? "a .8xp holds an eZ80 program: --target ti84ce" : pack_8xp(r.bin, r.size, nm, &f, &fn);
        } else {
            for (c = nm; *c; c++) *c = (char)tolower((unsigned char)*c);
            if (strcmp(pl->cpu->name, "m68k") || r.org != 0) err = "a .9xz holds a 68000 program assembled at 0: --target ti92p";
            else if (r.unmovable) err = "the program has addresses AMS cannot move (an address computed from a label)";
            else err = pack_9xz(r.bin, r.size, r.relocs, r.nrelocs, nm, "main", &f, &fn);
        }
        if (err) { fprintf(stderr, "pkforth: %s: %s\n", outname, err); rc = 1; }
        else rc |= write_file(outname, f, fn, 0);
        free(f);
        free(nm);
    } else {
        fprintf(stderr, "pkforth: %s: the output is .asm, .bin, .com, .prg, .z1, .bas, .pbf, .8xp or .9xz\n", outname);
        rc = 1;
    }
    asm_result_free(&r);
    return rc;
}

static char *default_output(const char *in)
{
    const char *dot = strrchr(in, '.');
    const char *slash = strrchr(in, '/'), *bslash = strrchr(in, '\\');   /* both work on Windows */
    if (bslash && (!slash || bslash > slash)) slash = bslash;
    size_t n = (dot && (!slash || dot > slash)) ? (size_t)(dot - in) : strlen(in);
    char *o = xmalloc(n + 5);
    memcpy(o, in, n);
    strcpy(o + n, ".asm");
    return o;
}

int main(int argc, char **argv)
{
    Program prog;
    Compiler *c;
    Analysis an;
    const char *in = NULL, *outname = NULL, *entry = NULL, *listing = NULL, *calcname = NULL;
    const Cpu *run_cpu = NULL;
    int i, dump = 0, run = 0, playground = 0, dump_addr = -1, dump_len = 0;
    Loc nowhere = { NULL, 0, 0 };

    memset(&prog, 0, sizeof prog);
    memset(&an, 0, sizeof an);
    prog.org = -1;
    prog.model = -1;
    prog.plat = platforms[0];
    prog.dstack = 256;
    prog.rstack = 128;
    prog.fstack = 16;
    prog.brk_mode = 1;
    prog.opt = 1;
    prog.comments = 1;
    c = xcalloc(1, sizeof *c);
    compiler_init(c, &prog);

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--version")) { printf("pkforth " PKFORTH_VERSION "\n"); return 0; }
        else if (!strcmp(a, "-o") && i + 1 < argc) outname = argv[++i];
        else if (!strcmp(a, "-l") && i + 1 < argc) listing = argv[++i];
        else if (!strcmp(a, "--name") && i + 1 < argc) calcname = argv[++i];
        else if (!strcmp(a, "--entry") && i + 1 < argc) entry = argv[++i];
        else if (!strcmp(a, "--target") && i + 1 < argc) {
            const char *t = argv[++i];
            prog.plat = platform_find(t);
            if (!prog.plat) {
                int k;
                if (strcmp(t, "help")) fprintf(stderr, "pkforth: unknown target %s\n", t);
                fputs("targets:\n", stderr);
                for (k = 0; platforms[k]; k++) fprintf(stderr, "  %-8s %s\n", platforms[k]->name, platforms[k]->desc);
                return strcmp(t, "help") ? 2 : 0;
            }
        }
        else if (!strcmp(a, "--org") && i + 1 < argc) prog.org = parse_int(argv[++i]);
        else if (!strcmp(a, "--dstack") && i + 1 < argc) prog.dstack = parse_int(argv[++i]);
        else if (!strcmp(a, "--rstack") && i + 1 < argc) prog.rstack = parse_int(argv[++i]);
        else if (!strcmp(a, "--fstack") && i + 1 < argc) prog.fstack = parse_int(argv[++i]);
        else if (!strcmp(a, "--float") && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "f32")) prog.fmode = FM_F32;
            else if (!strcmp(m, "f32-stack")) prog.fmode = FM_F32S;
            else if (!strcmp(m, "f64")) prog.fmode = FM_F64;
            else if (!strcmp(m, "f64-stack")) prog.fmode = FM_F64S;
            else if (!strcmp(m, "bcd")) prog.fmode = FM_BCD;
            else { fprintf(stderr, "pkforth: --float %s: f32, f32-stack, f64, f64-stack or bcd\n", m); return 2; }
        }
        else if (!strcmp(a, "--model") && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "tiny")) prog.model = MODEL_TINY;
            else if (!strcmp(m, "small")) prog.model = MODEL_SMALL;
            else { fprintf(stderr, "pkforth: --model %s: tiny or small\n", m); return 2; }
        }
        else if (!strcmp(a, "--no-break")) prog.brk_mode = 0;
        else if (!strcmp(a, "--playground")) playground = 1;
        else if (!strcmp(a, "--size")) prog.opt_size = 1;
        else if (!strcmp(a, "--no-opt")) prog.opt = 0;
        else if (!strcmp(a, "--comments") && i + 1 < argc) {
            const char *m = argv[++i];
            if (!strcmp(m, "none")) prog.comments = 0;
            else if (!strcmp(m, "lines")) prog.comments = 1;
            else if (!strcmp(m, "code")) prog.comments = 2;
            else usage();
        }
        else if (!strcmp(a, "--dump-ir")) dump = 1;
        else if (!strcmp(a, "--run")) run = 1;
        else if (!strcmp(a, "--cpu") && i + 1 < argc) {
            const char *t = argv[++i];
            run_cpu = cpu_find(t);
            if (!run_cpu) {
                int k;
                fprintf(stderr, "pkforth: unknown CPU %s; CPUs:", t);
                for (k = 0; cpus[k]; k++) fprintf(stderr, " %s", cpus[k]->name);
                fputc('\n', stderr);
                return 2;
            }
        }
        else if (!strcmp(a, "--dump") && i + 2 < argc) { dump_addr = parse_int(argv[++i]); dump_len = parse_int(argv[++i]); }
        else if (!strcmp(a, "-I") && i + 1 < argc) VEC_PUSH(c->incdirs, argv[++i]);
        else if (a[0] == '-' && a[1]) usage();
        else if (!in) in = a;
        else usage();
    }
    if (!in) usage();
    if (run_cpu && !run && strcmp(run_cpu->family, prog.plat->cpu->family)) {
        fprintf(stderr, "pkforth: --cpu %s works only with --run: --target %s compiles for %s\n",
                run_cpu->name, prog.plat->name, prog.plat->cpu->name);
        return 2;
    }
    if (run_cpu && !run && run_cpu->level < prog.plat->cpu->level) run_cpu = NULL;  /* the machine has no less */
    cpu_select(run_cpu ? run_cpu : prog.plat->cpu);
    if (!platform_select(prog.plat, playground)) {
        fprintf(stderr, "pkforth: --playground is for the plain machines, such as --target z80: not for --target %s\n", prog.plat->name);
        return 2;
    }
    if (prog.model >= 0 && !cpu->segments) {
        fprintf(stderr, "pkforth: --model is for the 8086 family: --target %s compiles for %s\n", prog.plat->name, cpu->name);
        return 2;
    }
    if (prog.model < 0) prog.model = prog.plat->model;
    if (prog.model == MODEL_SMALL && prog.plat->one_segment) {
        fprintf(stderr, "pkforth: --model small: a program for --target %s is in one segment\n", prog.plat->name);
        return 2;
    }
    if (asm_ieq(file_ext(in), ".asm") || asm_ieq(file_ext(in), ".s")) {  /* only assemble */
        char *text = read_file(in, NULL);
        int rc;
        if (!text) { fprintf(stderr, "pkforth: cannot read %s\n", in); return 1; }
        if (!outname) { char *b = base_name(in); outname = xmalloc(strlen(b) + 5); snprintf((char *)outname, strlen(b) + 5, "%s.bin", b); }
        if (!strcmp(outname, in)) { fprintf(stderr, "pkforth: %s would overwrite its input\n", in); return 2; }
        rc = assemble_and_write(prog.plat, in, text, outname, listing, calcname, 0);
        free(text);
        return rc;
    }
    if (prog.fmode == FM_BCD && !platform_provides(prog.plat, "rt_b_add")) {
        char buf[200];
        fprintf(stderr, "pkforth: --float bcd is only available with %s\n", platforms_providing("rt_b_add", buf, sizeof buf));
        return 2;
    }
    if (prog.fstack < 1 || prog.fstack > 1000) { fprintf(stderr, "pkforth: --fstack: 1 to 1000 numbers\n"); return 2; }
    compiler_start(c);
    if (prog.org < 0) prog.org = prog.plat->org;
    if (!prog.plat->brk) prog.brk_mode = 0;
    if (!outname) outname = default_output(in);

    /* the prelude, then the program */
    c->in_prelude = 1;
    {   /* the constants that say what the program is compiled for, for [IF] (05-words.md) */
        static const struct { const char *name, *cpu; } cpu_flags[] = {
            { "CPU-Z80", "z80" }, { "CPU-EZ80", "ez80" }, { "CPU-68000", "m68k" },
            { "CPU-LH5801", "lh5801" }, { "CPU-6502", "6502" }, { "CPU-6809", "6809" }, { "CPU-8086", "8086" },
            { "CPU-HD61700", "hd61700" }, { NULL, NULL } };
        Buf b = { 0 };
        int major = 0, minor = 0;
        sscanf(PKFORTH_VERSION, "%d.%d", &major, &minor);
        for (i = 0; cpu_flags[i].name; i++)
            buf_printf(&b, "%d CONSTANT %s\n", !strcmp(cpu->family, cpu_flags[i].cpu) ? -1 : 0, cpu_flags[i].name);
        buf_printf(&b, "%d CONSTANT CPU-80186\n", !strcmp(cpu->name, "80186") ? -1 : 0);
        for (i = 0; platforms[i]; i++) {
            const char *s;
            buf_printf(&b, "%d CONSTANT TARGET-", platforms[i] == prog.plat ? -1 : 0);
            for (s = platforms[i]->name; *s; s++) buf_putc(&b, (char)toupper((unsigned char)*s));
            buf_printf(&b, "\n");
        }
        buf_printf(&b, "%d CONSTANT /CELL\n%d CONSTANT BIG-ENDIAN\n%d CONSTANT PKFORTH\n",
                   cpu->cell_bits / 8, cpu->big_endian ? -1 : 0, 100 * major + minor);
        lex_push_text(&c->lx, "(constants)", b.s);
        compile_source(c);
        buf_free(&b);
    }
    {
        const EmbeddedDir *lib = embedded_dir("lib");
        const EmbeddedFile *own = platform_lib(prog.plat);
        for (i = 0; i < lib->n; i++) {
            lex_push_text(&c->lx, lib->files[i].name, lib->files[i].text);
            compile_source(c);
        }
        if (own) {                                          /* the machine's own prelude */
            lex_push_text(&c->lx, own->name, own->text);
            compile_source(c);
        }
        if (playground) {
            own = embedded_file("lib/playground", "prelude.fs");
            lex_push_text(&c->lx, own->name, own->text);
            compile_source(c);
        }
        float_mode_start(c);                                /* the float words of --float */
        {   /* the constants of --float */
            Buf b = { 0 };
            buf_printf(&b, "1 FLOATS CONSTANT /FLOAT\n%d CONSTANT FLOAT-STACK\n%d CONSTANT FLOAT-F32\n"
                       "%d CONSTANT FLOAT-F64\n%d CONSTANT FLOAT-BCD\n",
                       FMODE_STACK(prog.fmode) || prog.fmode == FM_BCD ? -1 : 0,
                       prog.fmode == FM_F32 || prog.fmode == FM_F32S ? -1 : 0,
                       prog.fmode == FM_F64 || prog.fmode == FM_F64S ? -1 : 0, prog.fmode == FM_BCD ? -1 : 0);
            lex_push_text(&c->lx, "(constants)", b.s);
            compile_source(c);
            buf_free(&b);
        }
    }
    c->in_prelude = 0;
    c->latest = NULL;
    {
        char *text = read_file(in, NULL);
        if (!text) { fprintf(stderr, "pkforth: cannot read %s\n", in); return 1; }
        lex_push_text(&c->lx, in, text);
        free(text);
    }
    compile_source(c);
    if (c->nifs) diag_error(c->if_loc, "[IF] without [THEN]");
    if (g_errors) return 1;

    if (entry) prog.entry = dict_find(c, entry);
    else {
        prog.entry = dict_find(c, "MAIN");
        if (prog.entry && prog.entry->from_prelude) prog.entry = NULL;
        for (i = prog.words.n - 1; !prog.entry && i >= 0; i--)
            if (prog.words.a[i]->kind == W_COLON && !prog.words.a[i]->from_prelude && !strstr(prog.words.a[i]->name, "~does"))
                prog.entry = prog.words.a[i];
    }
    if (!prog.entry || prog.entry->kind != W_COLON) {
        diag_error(nowhere, entry ? "entry word %s is not a colon definition" : "no colon definition to run%s", entry ? entry : "");
        return 1;
    }

    if (run) {
        eval_out = stdout;
        eval_word(c, prog.entry);
        fputc('\n', stdout);
        if (dump_addr >= 0) {
            for (i = 0; i < dump_len; i++) printf("%02X", *hram_at(c, ((unsigned long)dump_addr + i) & cell_mask(), 1));
            fputc('\n', stdout);
        }
        return g_errors ? 1 : 0;
    }

    analyze(&prog, &an);
    if (prog.opt && !g_errors) {
        optimize(&prog, &an, 32);
        analyze_reset(&prog, &an);
        analyze(&prog, &an);
    }
    if (dump)
        for (i = 0; i < an.code.n; i++) ir_dump(stderr, &prog, an.code.a[i]);
    if (g_errors) return 1;

    {
        Buf text = { 0 };
        char *srcname;
        int rc;
        if (prog.opt)
            for (i = 0; i < an.code.n; i++) shape_code(an.code.a[i]->def);
        if (cpu->backend->generate(&prog, &an, &text)) return 1;
        srcname = asm_ieq(file_ext(outname), ".asm") ? xstrdup(outname) : default_output(in);
        rc = assemble_and_write(prog.plat, srcname, text.s ? text.s : "", outname, listing, calcname, 1);
        free(srcname);
        buf_free(&text);
        return rc;
    }
}
