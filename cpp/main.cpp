#include "recordstream.hpp"
#include "../cli/driver.h"
#include <iostream>

static int run(options *o, uint64_t *count, uint64_t *bytes, uint64_t *offset) {
    const auto r = recordstream::read(std::cin, o->limit, [o](const recordstream::Record &row) {
        return write_record(o->mode, row.number, row.offset,
                            reinterpret_cast<const unsigned char *>(row.data.data()),
                            row.data.size(), row.eol);
    });
    *count = r.records;
    *bytes = r.bytes;
    *offset = r.error_offset;
    return static_cast<int>(r.status);
}

int main(int argc, char **argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    return drive(argc, argv, run);
}
