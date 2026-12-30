# RecordStream 0.1.0

**Copyright © 2026 Jacob Dougherty. All rights reserved.**

This code is public for researchers and testers. For licensing and permissions,
contact [drop0ne@outlook.com](mailto:drop0ne@outlook.com). I’m open to fair,
good-faith proposals. [Read the full notice](LICENSE).

Read, validate and iterate over a line-oriented UTF-8 dataset. Each
implementation works offline using just its language standard library.
The programs consume nonseekable pipes as well as files. They process one
record at a time and never store the full corpus.

## Choose an interface

| Language | Files to copy | Entry point |
| --- | --- | --- |
| C11 | c/recordstream.h and c/recordstream.c | rs_read |
| C++17 | cpp/recordstream.hpp | recordstream::read |
| Python 3.9+ | python/recordstream.py | records |

Open input in binary mode and pass a blocking stream at its current position.
The caller owns the stream. Numbers and offsets restart at each call.
Each record carries a one-based number, zero-based byte offset, payload
data and eol, the terminator length in bytes. The C record has a size
field. In C++ use data.size() and in Python use len(data).

~~~python
from recordstream import records

with open("dataset.txt", "rb") as source:
    for row in records(source, limit=1048576):
        print(row.number, row.offset, row.data.decode("utf-8"))
~~~

The Python generator yields owned bytes. Stop by breaking out of the loop.
Validation raises RecordError with reason and offset. Invalid limits raise
ValueError when iteration starts. Stream errors and allocation failures
propagate as exceptions. The binary source must honor readline(size),
returning short unterminated records only at EOF.

~~~c
#include "recordstream.h"
static int consume(const rs_record *row, void *ctx) {
    (void)ctx;
    return row->number == 10;
}

int main(void) {
    rs_stats stats;
    rs_status code = rs_read(stdin, RS_DEFAULT_LIMIT, consume, NULL, &stats);
    return code == RS_OK || code == RS_STOP ? 0 : 1;
}
~~~

~~~cpp
#include "recordstream.hpp"
#include <iostream>
int main() {
    using namespace recordstream;
    const auto result = read(std::cin, default_limit, [](const Record &row) {
        return row.number == 10;
    });
    return result.status == Status::ok || result.status == Status::stop ? 0 : 1;
}
~~~

Native callbacks borrow the payload for one call only. It has an explicit
length and no guaranteed NUL terminator. Copy it to retain it. Return zero
to continue, nonzero to stop after the delivered record. Do not manipulate
the input stream from inside the callback. C requires a callback and a
non-null stats pointer. C++ returns a Result. Both report records and bytes
delivered, including the record that caused a stop. Invalid parameters, I/O,
allocation, length, UTF-8, NUL and counter overflow have distinct statuses.
C++ callback exceptions and nonstandard exceptions from custom stream buffers
can propagate. End-of-input may leave EOF and fail flags set.

## Record format

- Each LF ends a record. A CR immediately before that LF belongs to the
  terminator. Any other CR is payload. A final unterminated nonempty record
  is emitted with eol 0. LF gives 1 and CRLF gives 2. Empty input has zero
  records. A trailing terminator adds no phantom record.
- Keep empty rows and preserve the BOM, whitespace, case and Unicode spelling.
  Strict UTF-8 rejects overlong forms, surrogates and values above U+10FFFF.
  Embedded NUL is rejected. No Unicode normalization or schema checks occur.
- Limit payloads by bytes, excluding the terminator. The default is 1 MiB.
  The accepted range is 1 through 67,108,864. Counters span unsigned 64-bit
  byte offsets. Native readers use a single limit + 1 byte buffer and the
  Python implementation uses O(limit) temporary storage. Memory held by
  the downstream consumer is separate.
- Length validation precedes payload validation. For too-long records,
  error_offset points to the first excess byte. For malformed UTF-8 it
  points to the sequence start. For NUL it points to that byte. The faulty
  record is never emitted. After errors there is no promise of stream
  alignment. Reopen at the last delivered boundary to recover.

## Build, inspect and test

Use a POSIX shell, Make, C11 and C++17 compilers and Python 3.9 or newer.
The Python CLI also runs independently. In the native CLI only, the two
drivers share cli/driver.h. All three CLI commands read stdin.

~~~sh
make
printf 'one\r\ntwo\nlast' | ./build/recordstream-c
printf 'one\r\ntwo\nlast' | ./build/recordstream-cpp --scan
printf 'one\r\ntwo\nlast' | python3 python/recordstream_cli.py --emit --limit 128
make test
make bench
~~~

| Option | Output |
| --- | --- |
| --check (default) | Decimal record count, tab, total source bytes and LF after success |
| --scan | One TSV line per valid record with number, offset, eol and lowercase hex payload |
| --emit | Payload plus a single LF for each valid record |
| --limit N | Override the payload byte limit with positive decimal digits and no leading zeros |

Use --scan to preserve the original terminator information. --emit rewrites
terminators and can make a payload-ending CR look like part of a later CRLF.
Exit codes are 0 for success, 1 for stream or allocation failures, 2 for
usage or invalid data. Earlier valid records can reach a pipeline before
a later failure. Check the status before adopting output. Use temporary
output and commit it only after success when atomic behavior is needed.

## Measurements and regression checks

The benchmark builds 64 MiB of synthetic CRLF records, 65,536 rows of
1,024 bytes each, in a temporary file. Timings include process start and
reading through the filesystem cache. Each run checks exact totals.
These medians of three runs are observations on a shared Linux x86-64
host with GCC/G++ 14.2 at -O2 and Python 3.12.16.

| Implementation | Median seconds | MiB per second |
| --- | ---: | ---: |
| C | 0.5689 | 112.50 |
| C++ | 1.2027 | 53.21 |
| Python | 0.7232 | 88.49 |

For another size use python3 tests/bench.py --mib 128 --runs 3. The
regression suite checks direct APIs, callback stops, offsets, seeded
Unicode inputs, bad data, limit boundaries and CLI equivalence.
To repeat the native sanitizer pass with GCC on Linux, run the following.
Leak detection was disabled because this environment uses tracing.

~~~sh
make clean
flags='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie'
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  make test CFLAGS="$flags" CXXFLAGS="$flags"
make clean
~~~

## Version history

0.1.0 · 2026-12-30 · Initial version. Blocking sequential UTF-8
record ingestion, validation, bounded streaming and terminal examples.
Multi-line quoting, CSV parsing, JSON validation, compression, asynchronous
sources and automatic retries are outside this format.
