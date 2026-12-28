/* source.c - where INCLUDE finds a file, and how it reads it (source.h).
 *
 * A URL is read by the entry of its scheme in `schemes`: a protocol is added there. http://
 * and https:// are read by the curl command (macOS, Linux, Windows 10 and later have it), run
 * without a shell: pkforth itself has no network or TLS code. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L     /* posix_spawnp, mkstemp */
#endif
#include "source.h"
#include "../util.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <process.h>
#include <io.h>
#elif !defined(__EMSCRIPTEN__)
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
#ifndef S_ISREG                     /* MSVC */
#define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
#endif

int src_is_url(const char *ref)
{
    const char *p = ref;
    if (!isalpha((unsigned char)*p)) return 0;
    while (isalnum((unsigned char)*p) || *p == '+' || *p == '-' || *p == '.') p++;
    return p - ref >= 2 && !strncmp(p, "://", 3);       /* one letter: a drive, C:/... */
}

int src_is_absolute(const char *ref)
{
    return ref[0] == '/' || ref[0] == '\\' || (isalpha((unsigned char)ref[0]) && ref[1] == ':');
}

char *src_resolve(const char *from, const char *ref)
{
    const char *slash;
    Buf b = { 0 };
    if (!from || src_is_url(ref) || src_is_absolute(ref)) return xstrdup(ref);
    slash = strrchr(from, '/');
    if (!src_is_url(from)) {
        const char *bs = strrchr(from, '\\');
        if (bs && (!slash || bs > slash)) slash = bs;
    } else if (slash && slash < strstr(from, "://") + 3) slash = NULL;    /* https://host */
    if (slash) buf_printf(&b, "%.*s", (int)(slash - from + 1), from);
    else if (src_is_url(from)) buf_printf(&b, "%s/", from);
    buf_puts(&b, ref);
    return b.s;
}

/* ---- a file ---- */

static char *load_path(const char *path, int *missing, const char **why)
{
    struct stat st;
    char *t;
    if (stat(path, &st) != 0) { *missing = 1; *why = "no such file"; return NULL; }
    if (!S_ISREG(st.st_mode)) { *missing = 1; *why = "not a file"; return NULL; }
    t = read_file(path, NULL);
    if (!t) *why = "cannot be read";
    return t;
}

static int hexval(int c)
{
    return isdigit(c) ? c - '0' : isxdigit(c) ? tolower(c) - 'a' + 10 : -1;
}

/* file://[localhost]/path, with %XX escapes; on Windows, file:///C:/path */
static char *file_url_path(const char *url)
{
    const char *p = url + strlen("file://");
    Buf b = { 0 };
    if (!strncmp(p, "localhost/", 10)) p += 9;
    if (p[0] == '/' && isalpha((unsigned char)p[1]) && p[2] == ':') p++;
    for (; *p; p++) {
        int h, l;
        if (*p == '%' && (h = hexval((unsigned char)p[1])) >= 0 && (l = hexval((unsigned char)p[2])) >= 0) {
            buf_putc(&b, (char)(h * 16 + l));
            p += 2;
        } else buf_putc(&b, *p);
    }
    return b.s ? b.s : xstrdup("");
}

static char *load_file_url(const char *url, char **name, int *missing, const char **why)
{
    char *path = file_url_path(url), *t;
    if (path[0] != '/' && !src_is_absolute(path)) {
        free(path);
        *why = "a file:// URL names a file of this machine: file:///path";
        return NULL;
    }
    t = load_path(path, missing, why);
    if (t) *name = path;
    else free(path);
    return t;
}

/* ---- http:// and https://, by curl ---- */

#ifdef __EMSCRIPTEN__           /* the playground's pkforth: no other program to run */
static char *load_http(const char *url, char **name, int *missing, const char **why)
{
    (void)url; (void)name; (void)missing;
    *why = "reading a URL is not possible in the playground";
    return NULL;
}
#else

/* run argv[0], found on the PATH, without a shell: its exit status, -1 if it cannot be run */
static int run(char *const argv[])
{
#ifdef _WIN32
    /* _spawnvp joins the arguments with spaces: quote those that hold one */
    char *q[16];
    int i, rc;
    for (i = 0; argv[i] && i < 15; i++) {
        if (strpbrk(argv[i], " \t")) { Buf b = { 0 }; buf_printf(&b, "\"%s\"", argv[i]); q[i] = b.s; }
        else q[i] = xstrdup(argv[i]);
    }
    q[i] = NULL;
    rc = (int)_spawnvp(_P_WAIT, argv[0], (const char *const *)q);
    while (i--) free(q[i]);
    return rc;
#else
    pid_t pid;
    int st;
    if (posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ) != 0) return -1;
    while (waitpid(pid, &st, 0) < 0)
        if (errno != EINTR) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
#endif
}

/* a new temporary file's name; NULL if none can be made */
static char *temp_name(void)
{
#ifdef _WIN32
    char *t = _tempnam(NULL, "pkf");
    char *r = t ? xstrdup(t) : NULL;
    free(t);
    return r;
#else
    const char *dir = getenv("TMPDIR");
    Buf b = { 0 };
    int fd;
    buf_printf(&b, "%s/pkforth-XXXXXX", dir && *dir ? dir : "/tmp");
    fd = mkstemp(b.s);
    if (fd < 0) { buf_free(&b); return NULL; }
    close(fd);
    return b.s;
#endif
}

static char *load_http(const char *url, char **name, int *missing, const char **why)
{
    char *tmp, *t = NULL;
    int rc;
    if (strpbrk(url, "\" \t")) { *why = "a URL has no spaces or quotes: write them %20 and %22"; return NULL; }
    if (!(tmp = temp_name())) { *why = "no temporary file can be made"; return NULL; }
    {
        /* -f: an HTTP error is an error, -s: curl says nothing (pkforth says why), -L: follow
           redirections, but only to http and https */
        char *argv[] = { "curl", "-fsL", "--proto", "=http,https", "--proto-redir", "=http,https",
                         "--connect-timeout", "20", "--max-time", "120", "-o", tmp, (char *)url, NULL };
        rc = run(argv);
    }
    switch (rc) {
    case 0: t = read_file(tmp, NULL); if (!t) *why = "the download cannot be read"; break;
    case -1: *why = "reading an http:// or https:// URL needs the curl command, which cannot be run"; break;
    case 22: *missing = 1; *why = "the server has no such file (an HTTP error)"; break;
    case 6: *why = "the host is unknown"; break;
    case 7: *why = "the server cannot be reached"; break;
    case 28: *why = "the server took too long"; break;
    case 35: case 51: case 58: case 60: *why = "the secure connection failed (SSL/TLS)"; break;
    default: *why = "curl failed"; break;
    }
    remove(tmp);
    free(tmp);
    if (t) *name = xstrdup(url);
    return t;
}
#endif

/* ---- the protocols ---- */

static const struct {
    const char *prefix;         /* in lower case */
    char *(*load)(const char *url, char **name, int *missing, const char **why);
} schemes[] = {
    { "file://", load_file_url },
    { "http://", load_http },
    { "https://", load_http },
    { NULL, NULL }
};

char *src_load(const char *ref, char **name, int *missing, const char **why)
{
    char *t;
    int i;
    *name = NULL;
    *missing = 0;
    *why = NULL;
    if (src_is_url(ref)) {
        for (i = 0; schemes[i].prefix; i++) {
            size_t n = strlen(schemes[i].prefix), k;
            for (k = 0; k < n && tolower((unsigned char)ref[k]) == schemes[i].prefix[k]; k++) ;
            if (k == n) return schemes[i].load(ref, name, missing, why);
        }
        *why = "this protocol is not supported: file://, http:// and https:// are";
        return NULL;
    }
    t = load_path(ref, missing, why);
    if (t) *name = xstrdup(ref);
    return t;
}
