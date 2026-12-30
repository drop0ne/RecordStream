"""RecordStream command-line driver."""
import re
import sys

from recordstream import DEFAULT_LIMIT, MAX_LIMIT, records

HELP = """Usage: recordstream [--check | --emit | --scan] [--limit BYTES]
Read UTF-8 records from stdin. Default: count records and source bytes.
--emit writes LF-delimited payloads. --scan writes TSV with hex payloads."""


def parse(args):
    mode = limit = None
    args = iter(args)
    for arg in args:
        if arg == "--limit" and limit is None:
            size = next(args, "")
            if not re.fullmatch(r"[1-9][0-9]{0,7}", size) or int(size) > MAX_LIMIT:
                raise ValueError(HELP)
            limit = int(size)
        elif arg in ("--check", "--emit", "--scan") and mode is None:
            mode = arg
        else:
            raise ValueError(HELP)
    return mode or "--check", limit or DEFAULT_LIMIT


def main(args):
    if args == ["--help"]:
        print(HELP)
        return 0
    out = sys.stdout.buffer
    try:
        mode, limit = parse(args)
        count = total = 0
        for row in records(sys.stdin.buffer, limit):
            count = row.number
            total = row.offset + len(row.data) + row.eol
            if mode == "--emit":
                out.write(row.data)
                out.write(b"\n")
            elif mode == "--scan":
                out.write(f"{count}\t{row.offset}\t{row.eol}\t".encode("ascii"))
                for i in range(0, len(row.data), 4096):
                    out.write(row.data[i:i + 4096].hex().encode("ascii"))
                out.write(b"\n")
        if mode == "--check":
            out.write(f"{count}\t{total}\n".encode("ascii"))
        out.flush()
    except ValueError as exc:
        print(exc, file=sys.stderr)
        return 2
    except (OSError, MemoryError):
        print("stream or allocation failure", file=sys.stderr)
        try:
            out.close()
        except OSError:
            pass
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
