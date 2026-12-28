/* simapi.h - what pkforth's plain machines (z80sim...) share: their console, and the functions
 * that the playground's page (pkforth-playground/) calls to run a program in slices.
 *
 * Each simulator includes this file and writes sim_load, sim_run, sim_cycles and sim_message.
 * Compiled with SIM_LIBRARY, it has no main(): the page calls these functions, the output goes
 * to a buffer and the input comes from sim_key. Without, it is the command, whose output goes
 * to stdout and whose input is the text of --in or --keys (<N> in the latter is the byte N). One program per process, or per
 * WebAssembly instance: nothing is set back to its first state.
 *
 * The console has three registers, whose addresses each simulator chooses:
 *   data     a write prints a character; a read gives the next byte of the input, 0 if none
 *   status   1 if there is a byte to read, else 0
 *   wait     the same, but if there is none, the simulator stops after the instruction, with
 *            SIM_INPUT. The program reads it in a loop, which goes on once a key has come.
 * The last two exist with --keys and in the page only (con_keyboard).
 */
#ifndef SIMAPI_H
#define SIMAPI_H

#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    SIM_SLICE,          /* the cycles are used up */
    SIM_INPUT,          /* the program waits for a key: call sim_key, then sim_run */
    SIM_OUTPUT,         /* the output buffer is full: call sim_output, then sim_run */
    SIM_RETURNED,       /* the program has returned */
    SIM_ERROR           /* it cannot go on: sim_message says why */
};

int sim_load(const unsigned char *program, int size);   /* at the machine's address; 0 if it is too large */
int sim_run(double cycles);         /* run about that many more, and say why it stopped (SIM_...) */
double sim_cycles(void);            /* since the start */
const char *sim_message(void);      /* after SIM_ERROR */
int sim_key(int byte);              /* a key typed; 0 if 4096 of them wait already */
int sim_output_size(void);          /* bytes printed since the last sim_output */
const unsigned char *sim_output(void);  /* these bytes, valid until the next sim_run */

#ifdef __cplusplus
}
#endif

/* ---------------------------------------------------------------- the console */

static int con_stop;                /* SIM_INPUT or SIM_OUTPUT: stop after this instruction */

#ifdef SIM_LIBRARY

enum { CON_KEYS = 4096, CON_OUT = 65536 };
static unsigned char con_keys[CON_KEYS], con_out[CON_OUT];
static unsigned con_head, con_tail;     /* keys taken and typed, counted from the start */
static int con_n;
static const int con_keyboard = 1;

static inline int con_ready(void) { return con_head != con_tail; }
static inline int con_get(void) { return con_ready() ? con_keys[con_head++ % CON_KEYS] : 0; }

static inline void con_put(int c)
{
    if (con_n < CON_OUT) con_out[con_n++] = (unsigned char)c;
    if (con_n > CON_OUT - 256) con_stop = SIM_OUTPUT;       /* room left for one instruction */
}

int sim_key(int byte)
{
    if (con_tail - con_head >= CON_KEYS) return 0;
    con_keys[con_tail++ % CON_KEYS] = (unsigned char)byte;
    return 1;
}

int sim_output_size(void) { return con_n; }
const unsigned char *sim_output(void) { con_n = 0; return con_out; }

#else

#include <stdlib.h>

static unsigned char *con_text;     /* the bytes of --in or --keys */
static size_t con_n, con_at;        /* how many, and how many are read */
static int con_keyboard;            /* --keys */

static inline int con_ready(void) { return con_at < con_n; }
static inline int con_get(void) { return con_ready() ? con_text[con_at++] : 0; }
static inline void con_put(int c) { putchar(c); }

/* the text of an option; with numbers, <N> in it is the byte N */
static inline void con_input(const char *text, int numbers)
{
    con_n = con_at = 0;
    con_text = (unsigned char *)malloc(strlen(text) + 1);
    if (!con_text) return;
    for (; *text; text++) {
        char *end = NULL;
        long v = numbers && *text == '<' ? strtol(text + 1, &end, 10) : 0;
        if (end && *end == '>') { con_text[con_n++] = (unsigned char)v; text = end; }
        else con_text[con_n++] = (unsigned char)*text;
    }
}

/* the options --in TEXT and --keys TEXT: 1 if opt is one of them */
static inline int con_option(const char *opt, const char *text, int numbers)
{
    int keys = !strcmp(opt, "--keys");
    if (!text || (!keys && strcmp(opt, "--in"))) return 0;
    con_input(text, numbers || keys);
    con_keyboard = keys;
    return 1;
}

#endif

/* a read of the wait register */
static inline int con_wait(void)
{
    if (!con_ready()) con_stop = SIM_INPUT;
    return con_ready();
}

#endif
