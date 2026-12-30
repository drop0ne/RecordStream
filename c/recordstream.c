#include "recordstream.h"

#include <limits.h>
#include <stdlib.h>

_Static_assert(CHAR_BIT == 8 && SIZE_MAX >= UINT32_MAX, "need octets and 32-bit size_t");

/* Reject malformed, overlong, surrogate and out-of-range UTF-8 sequences.
   Report the lead byte, even when a following byte was malformed. */
static rs_status validate(const unsigned char *s, size_t n, rs_stats *stats)
{
    for (size_t i = 0; i < n;) {
        unsigned b = s[i];
        if (b > 0 && b < 128) { ++i; continue; }
        stats->error_offset = stats->bytes + i;
        if (b == 0) return RS_NUL;
        if (b < 0xc2 || b > 0xf4) return RS_UTF8;
        size_t width = b < 0xe0 ? 2u : b < 0xf0 ? 3u : 4u;
        if (n - i < width) return RS_UTF8;
        unsigned next = s[i + 1];
        if ((b == 0xe0 && next < 0xa0) || (b == 0xed && next >= 0xa0) ||
            (b == 0xf0 && next < 0x90) || (b == 0xf4 && next >= 0x90))
            return RS_UTF8;
        for (size_t j = 1; j < width; ++j)
            if ((s[i + j] & 0xc0u) != 0x80u) return RS_UTF8;
        i += width;
    }
    stats->error_offset = 0;
    return RS_OK;
}

static rs_status scan(FILE *source, unsigned char *line, size_t limit,
                      rs_callback emit, void *ctx, rs_stats *stats)
{
    size_t n = 0;
    for (;;) {
        int c = fgetc(source);
        if (c == EOF) {
            if (ferror(source)) {
                stats->error_offset = stats->bytes + n;
                return RS_IO;
            }
            if (n == 0) return RS_OK;
        } else if (UINT64_MAX - stats->bytes <= n) {
            stats->error_offset = UINT64_MAX;
            return RS_OVERFLOW;
        }

        if (c != EOF && c != '\n') {
            /* One extra CR may still become the first half of CRLF. */
            if (n < limit || (n == limit && c == '\r')) {
                line[n++] = (unsigned char)c;
                continue;
            }
            stats->error_offset = stats->bytes + limit;
            return RS_TOO_LONG;
        }
        unsigned eol = c == EOF ? 0u : 1u;
        if (eol && n && line[n - 1] == '\r') { --n; ++eol; }
        if (n > limit) {
            stats->error_offset = stats->bytes + limit;
            return RS_TOO_LONG;
        }
        rs_status status = validate(line, n, stats);
        if (status != RS_OK) return status;
        rs_record r = {stats->records + 1, stats->bytes, line, n, eol};
        ++stats->records;
        stats->bytes += n + eol;
        if (emit(&r, ctx)) return RS_STOP;
        if (c == EOF) return RS_OK;
        n = 0;
    }
}

rs_status rs_read(FILE *source, size_t limit, rs_callback emit, void *ctx,
                  rs_stats *stats)
{
    if (!stats) return RS_ARGUMENT;
    *stats = (rs_stats){0, 0, 0};
    if (!source || !emit || limit == 0 || limit > RS_MAX_LIMIT) return RS_ARGUMENT;
    if (ferror(source)) return RS_IO;
    unsigned char *line = malloc(limit + 1);
    if (!line) return RS_MEMORY;
    rs_status status = scan(source, line, limit, emit, ctx, stats);
    free(line);
    return status;
}
