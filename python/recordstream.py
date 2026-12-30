"""Read UTF-8 records from a caller-owned, blocking binary stream."""
from typing import BinaryIO, Iterator, NamedTuple

DEFAULT_LIMIT = 1 << 20
MAX_LIMIT = 64 << 20
_MAX_OFFSET = (1 << 64) - 1


class Record(NamedTuple):
    number: int
    offset: int
    data: bytes
    eol: int


class RecordError(ValueError):
    """Reject a record at an absolute byte offset relative to this read."""

    def __init__(self, reason: str, offset: int):
        self.reason, self.offset = reason, offset
        super().__init__(f"{reason} at byte {offset}")


def records(source: BinaryIO, limit: int = DEFAULT_LIMIT) -> Iterator[Record]:
    """Yield owned byte records. Break the loop to stop between records."""
    if type(limit) is not int or not 1 <= limit <= MAX_LIMIT:
        raise ValueError("limit must be an integer in 1..67108864")
    number = offset = 0
    while True:
        raw = source.readline(limit + 2)
        if not isinstance(raw, bytes):
            raise TypeError("expected a blocking binary stream")
        if not raw:
            return
        if len(raw) > _MAX_OFFSET - offset:
            raise RecordError("offset overflow", _MAX_OFFSET)
        eol = 2 if raw.endswith(b"\r\n") else int(raw.endswith(b"\n"))
        if len(raw) - eol > limit:
            raise RecordError("record too long", offset + limit)
        payload = raw[:-eol] if eol else raw
        nul = payload.find(b"\x00")
        try:
            # Check bytes preceding a NUL for an earlier UTF-8 error.
            (payload if nul < 0 else payload[:nul]).decode("utf-8")
        except UnicodeDecodeError as exc:
            raise RecordError("invalid UTF-8", offset + exc.start) from None
        if nul >= 0:
            raise RecordError("embedded NUL", offset + nul)
        number += 1
        yield Record(number, offset, payload, eol)
        offset += len(raw)
        if not eol:
            return
