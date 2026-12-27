/* source.h - where INCLUDE finds a file, and how it reads it: a path, relative to the file
 * that includes it unless it is absolute, or a URL of one of the protocols of source.c's
 * table (file://, http://, https://). */
#ifndef SOURCE_H
#define SOURCE_H

/* 1 if ref starts with a URL's scheme, "letters://" */
int src_is_url(const char *ref);
/* 1 if ref is an absolute path: /..., \..., or a drive letter, C:... */
int src_is_absolute(const char *ref);
/* ref as seen from the file named from (a path or a URL; NULL: the current folder): ref itself
 * if it is a URL or an absolute path, else in from's folder. A new string. */
char *src_resolve(const char *from, const char *ref);

/* Read the file or URL ref. Returns its text (a new string) and sets *name to the name to give
 * it (a file:// URL becomes its path); NULL if it cannot be read, with *missing set to 1 if it
 * is not there (so that another name may be tried) and *why to the reason (a static string). */
char *src_load(const char *ref, char **name, int *missing, const char **why);

#endif
