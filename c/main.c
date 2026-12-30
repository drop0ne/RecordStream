#include "recordstream.h"
#include "../cli/driver.h"

static int emit(const rs_record *record, void *ctx)
{
    const options *o = ctx;
    return write_record(o->mode, record->number, record->offset, record->data,
                        record->size, record->eol);
}

static int run(options *o, uint64_t *count, uint64_t *bytes, uint64_t *offset)
{
    rs_stats result;
    rs_status status = rs_read(stdin, o->limit, emit, o, &result);
    *count = result.records;
    *bytes = result.bytes;
    *offset = result.error_offset;
    return (int)status;
}

int main(int argc, char **argv) { return drive(argc, argv, run); }
