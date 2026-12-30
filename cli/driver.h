#ifndef RECORDSTREAM_DRIVER_H
#define RECORDSTREAM_DRIVER_H

/* Command-line plumbing only. Standalone libraries do not use this header. */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum rs_mode { CHECK, EMIT, SCAN };
typedef struct {
    enum rs_mode mode;
    size_t limit;
} options;

static const char help[] =
    "Usage: recordstream [--check | --emit | --scan] [--limit BYTES]\n"
    "Read UTF-8 records from stdin. Default: count records and source bytes.\n"
    "--emit writes LF-delimited payloads. --scan writes TSV with hex payloads.\n";

static int parse(int argc, char **argv, options *o)
{
    int seen_mode = 0, seen_limit = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--limit") == 0) {
            if (seen_limit || ++i == argc || argv[i][0] == '0' || !argv[i][0]) return 0;
            seen_limit = 1;
            size_t n = 0;
            for (const char *s = argv[i]; *s; ++s) {
                if (*s < '0' || *s > '9') return 0;
                n = 10 * n + (unsigned)(*s - '0');
                if (n > 67108864) return 0;
            }
            o->limit = n;
        } else {
            if (seen_mode) return 0;
            seen_mode = 1;
            if (strcmp(argv[i], "--emit") == 0) o->mode = EMIT;
            else if (strcmp(argv[i], "--scan") == 0) o->mode = SCAN;
            else if (strcmp(argv[i], "--check") != 0) return 0;
        }
    }
    return 1;
}

static int write_record(enum rs_mode mode, uint64_t number, uint64_t offset,
                        const unsigned char *data, size_t n, unsigned eol)
{
    if (mode == CHECK) return 0;
    if (mode == EMIT) {
        if (fwrite(data, 1, n, stdout) != n) return 1;
    } else {
        if (printf("%" PRIu64 "\t%" PRIu64 "\t%u\t", number, offset, eol) < 0) return 1;
        for (size_t i = 0; i < n; ++i)
            if (printf("%02x", (unsigned)data[i]) < 0) return 1;
    }
    return putchar('\n') == EOF;
}

static int drive(int argc, char **argv, int (*run)(options *, uint64_t *, uint64_t *, uint64_t *))
{
    options o = {CHECK, 1048576};
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        fputs(help, stdout);
        return 0;
    }
    if (!parse(argc, argv, &o)) {
        fputs(help, stderr);
        return 2;
    }
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 ||
        _setmode(_fileno(stdout), _O_BINARY) < 0) return 1;
#endif
    uint64_t count = 0, bytes = 0, offset = 0;
    int status = run(&o, &count, &bytes, &offset);
    if (status == 0 && o.mode == CHECK &&
        printf("%" PRIu64 "\t%" PRIu64 "\n", count, bytes) < 0) status = 1;
    if (fflush(stdout) != 0) status = 1;
    if (status == 0) return 0;
    /* Native status enums use the same order. STOP indicates a write error. */
    const char *reason = status == 5 ? "record too long" :
                         status == 6 ? "invalid UTF-8" :
                         status == 7 ? "embedded NUL" :
                         status == 8 ? "offset overflow" : NULL;
    if (reason) {
        fprintf(stderr, "%s at byte %" PRIu64 "\n", reason, offset);
        return 2;
    }
    fputs("stream or allocation failure\n", stderr);
    return 1;
}
#endif
