#include "../c/recordstream.h"
#include <assert.h>
#include <string.h>

static int stop(const rs_record *row, void *ctx)
{
    const char *expected = ctx;
    assert(row->offset == 0 && row->number == 1);
    assert(row->size == strlen(expected));
    assert(memcmp(row->data, expected, row->size) == 0);
    assert(row->eol == 2);
    return 1;
}

static int skip(const rs_record *row, void *ctx)
{
    (void)ctx;
    assert(row->size == 1 && row->data[0] == 'b' && row->eol == 1);
    return 0;
}

int main(void)
{
    FILE *f = tmpfile();
    assert(f);
    const char sample[] = "abc\r\nb\nc\0d";
    assert(fwrite(sample, 1, sizeof sample - 1, f) == sizeof sample - 1);
    rewind(f);
    rs_stats stats;
    assert(rs_read(NULL, 1, stop, NULL, &stats) == RS_ARGUMENT);
    assert(rs_read(f, 0, stop, NULL, &stats) == RS_ARGUMENT);
    assert(rs_read(f, RS_MAX_LIMIT + 1, stop, NULL, &stats) == RS_ARGUMENT);
    assert(rs_read(f, 3, NULL, NULL, &stats) == RS_ARGUMENT);
    assert(rs_read(f, 3, stop, NULL, NULL) == RS_ARGUMENT);
    assert(ftell(f) == 0);
    char first[] = "abc";
    assert(rs_read(f, 3, stop, first, &stats) == RS_STOP);
    assert(stats.bytes == 5 && stats.records == 1 && ftell(f) == 5);
    assert(rs_read(f, 3, skip, NULL, &stats) == RS_NUL);
    assert(stats.records == 1 && stats.bytes == 2 && stats.error_offset == 3);
    assert(rs_read(f, 3, skip, NULL, &stats) == RS_OK);
    assert(stats.records == 0 && stats.bytes == 0);
    assert(fclose(f) == 0);
    puts("C API passed");
}
