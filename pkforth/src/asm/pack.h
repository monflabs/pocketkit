/* pack.h - a program as the file a calculator takes (see pack.c). Each returns NULL, and
 * the file's bytes in *out (malloc'd), or a message. */
#ifndef PACK_H
#define PACK_H

#include "../util.h"

/* the TI-84 Plus CE: program NAME (1 to 8 upper-case letters or digits) */
const char *pack_8xp(const unsigned char *code, size_t size, const char *name, unsigned char **out, size_t *outn);

/* the TI-92 Plus: a program assembled at 0, with the 32-bit fields that hold an address */
const char *pack_9xz(const unsigned char *bin, size_t size, const unsigned long *relocs, int nrelocs,
                     const char *name, const char *folder, unsigned char **out, size_t *outn);

/* Casio's FX-870P and VX-4: a BASIC program (text, for LOAD) that puts bin at org and calls it;
 * room: the bytes the program needs after its own */
const char *pack_vxbas(const unsigned char *bin, size_t size, unsigned org, int room, const char *name,
                       unsigned char **out, size_t *outn);

/* the same machines: a file for a loader on them (tools/vxload.bas), in the format PBF */
void pack_pbf(const unsigned char *bin, size_t size, unsigned org, const char *name, unsigned char **out, size_t *outn);

#endif
