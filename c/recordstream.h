#ifndef RECORDSTREAM_C_H
#define RECORDSTREAM_C_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RS_DEFAULT_LIMIT 1048576u
#define RS_MAX_LIMIT 67108864u

typedef enum {
    RS_OK, RS_STOP, RS_ARGUMENT, RS_IO, RS_MEMORY,
    RS_TOO_LONG, RS_UTF8, RS_NUL, RS_OVERFLOW
} rs_status;

typedef struct {
    uint64_t number, offset;   /* One-based number, zero-based byte start. */
    const unsigned char *data; /* Borrowed for the callback only. */
    size_t size;               /* Payload bytes, excluding the terminator. */
    unsigned eol;              /* 0 = EOF, 1 = LF, 2 = CRLF. */
} rs_record;

typedef struct {
    uint64_t records, bytes, error_offset;
} rs_stats;

/* Return zero to continue or nonzero to stop after this record. */
typedef int (*rs_callback)(const rs_record *record, void *ctx);

/* Read a caller-owned blocking binary stream from its current position.
   Stats include only complete, validated records delivered to the callback.
   All pointers except ctx are required. */
rs_status rs_read(FILE *source, size_t limit, rs_callback emit, void *ctx,
                  rs_stats *stats);

#ifdef __cplusplus
}
#endif
#endif
