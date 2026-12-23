/* main.c - pkforth (Pocket Forth): compile a Forth850 program to the assembly of the
 * target machine's processor.
 *
 *   pkforth [options] prog.fs [-o prog.asm]
 */
#include "front/compile.h"
#include "analyze/analyze.h"
#include "target.h"
#include "platform.h"
#include "version.h"
#include <string.h>
#include <stdlib.h>

static void usage(void)
{
    fputs("usage: pkforth [options] prog.fs [-o out.asm]\n"
          "  --entry WORD     word to run (default: MAIN, else the last colon definition)\n"
          "  --target NAME    machine to compile for (default g850; --target help lists them)\n"
          "  --org ADDR       load address (default: the machine's, 0100h for g850; 0x.., ..h or $.. for hex)\n"
          "  --dstack N       data stack bytes reserved below the top (default 256)\n"
          "  --rstack N       memory return stack bytes, used by recursion and CATCH (default 128)\n"
          "  --bstack N       numbers on the B-stack of BASIC's numbers (default 16, 8 bytes each);\n"
          "                   only programs that use BASIC's numbers have one\n"
          "  --no-break       no BREAK-key checks\n"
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
          "  --cpu NAME       with --run: evaluate with that processor's cells instead of the target's:\n"
          "                   eval24 (24 bits) or eval32 (32 bits, high byte first), to test the front\n"
          "                   end for processors that have no back end yet\n"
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
    const char *in = NULL, *outname = NULL, *entry = NULL;
    const Cpu *run_cpu = NULL;
    int i, dump = 0, run = 0, dump_addr = -1, dump_len = 0;
    FILE *out;
    Loc nowhere = { NULL, 0, 0 };

    memset(&prog, 0, sizeof prog);
    memset(&an, 0, sizeof an);
    prog.org = -1;
    prog.plat = platforms[0];
    prog.dstack = 256;
    prog.rstack = 128;
    prog.bstack = 16;
    prog.brk_mode = 1;
    prog.opt = 1;
    prog.comments = 1;
    c = xcalloc(1, sizeof *c);
    compiler_init(c, &prog);

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--version")) { printf("pkforth " PKFORTH_VERSION "\n"); return 0; }
        else if (!strcmp(a, "-o") && i + 1 < argc) outname = argv[++i];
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
        else if (!strcmp(a, "--bstack") && i + 1 < argc) prog.bstack = parse_int(argv[++i]);
        else if (!strcmp(a, "--no-break")) prog.brk_mode = 0;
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
    if (run_cpu && !run && run_cpu != prog.plat->cpu) {
        fprintf(stderr, "pkforth: --cpu %s works only with --run: --target %s compiles for %s\n",
                run_cpu->name, prog.plat->name, prog.plat->cpu->name);
        return 2;
    }
    cpu_select(run_cpu ? run_cpu : prog.plat->cpu);
    compiler_start(c);
    if (prog.org < 0) prog.org = prog.plat->org;
    if (!prog.plat->brk) prog.brk_mode = 0;
    if (!outname) outname = default_output(in);
    {   /* INCLUDE also looks next to the main file */
        const char *slash = strrchr(in, '/');
        if (!slash) slash = strrchr(in, '\\');
        if (slash) VEC_PUSH(c->incdirs, xstrndup(in, (size_t)(slash - in)));
    }

    /* the prelude, then the program */
    c->in_prelude = 1;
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

    out = fopen(outname, "w");
    if (!out) { perror(outname); return 1; }
    if (prog.plat->cpu->backend->generate(&prog, &an, out)) { fclose(out); remove(outname); return 1; }
    fclose(out);
    return 0;
}
