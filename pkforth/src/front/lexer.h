/* lexer.h - Forth source reader: whitespace-delimited words, PARSE-style delimited text,
 * nested INCLUDE files, and Forth850 number syntax. */
#ifndef LEXER_H
#define LEXER_H

#include "../util.h"
#include "../cell.h"

typedef struct Src {
    char *name;
    char *text;
    size_t pos, len;
    int line, col;
    struct Src *prev;
} Src;

typedef struct { Src *src; } Lexer;

void lex_push_text(Lexer *lx, const char *name, const char *text);
int  lex_push_file(Lexer *lx, const char *path);       /* 0 if the file cannot be read */
/* Next word into out (NUL-terminated). Returns its length, 0 at the end of all input. */
int  lex_word(Lexer *lx, char *out, size_t cap, Loc *loc);
/* Text up to delim, after skipping the single blank that ended the previous word.
 * Returns 1 if delim was found. */
int  lex_parse(Lexer *lx, char delim, Buf *out);
void lex_skip_line(Lexer *lx);
Loc  lex_loc(Lexer *lx);

/* Forth850 number syntax: optional '-', $ # % base prefixes, 'c' character literals,
 * a '.' anywhere makes a double. Returns 0 if s is not a number. */
int parse_number(const char *s, int base, int64_t *value, int *is_double);

#endif
