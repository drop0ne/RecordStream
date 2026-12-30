"""Cross-language contract and adverse input tests. Run via make test."""
from io import BytesIO, StringIO
from pathlib import Path
from random import Random
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "python"))
from recordstream import MAX_LIMIT, Record, RecordError, records

COMMANDS = [
    [ROOT / "build/recordstream-c"],
    [ROOT / "build/recordstream-cpp"],
    [sys.executable, ROOT / "python/recordstream_cli.py"],
]
RUNS = 0


class Contract(unittest.TestCase):
    def check(self, source, args, expected, status=0, error=None):
        global RUNS
        for cmd in COMMANDS:
            with self.subTest(tool=cmd[0], args=args, prefix=source[:20]):
                RUNS += 1
                result = subprocess.run(cmd + args, input=source, capture_output=True,
                                        timeout=30)
                self.assertEqual(result.returncode, status, result.stderr)
                self.assertEqual(result.stdout, expected)
                if status:
                    self.assertTrue(result.stderr)
                else:
                    self.assertFalse(result.stderr)
                if error:
                    self.assertEqual(result.stderr, error)

    def test_python_api(self):
        src = BytesIO(b"abc\r\nb\nc\x00d")
        self.assertEqual(next(records(src, 3)), Record(1, 0, b"abc", 2))
        self.assertEqual(src.tell(), 5)
        rows = records(src, 3)
        self.assertEqual(next(rows), Record(1, 0, b"b", 1))
        with self.assertRaises(RecordError) as caught:
            next(rows)
        self.assertEqual(caught.exception.offset, 3)
        for invalid in [False, 0, -1, MAX_LIMIT + 1, 2.5]:
            with self.assertRaises(ValueError):
                list(records(BytesIO(), invalid))
        with self.assertRaises(TypeError):
            list(records(StringIO("x")))

        class Broken:
            def readline(self, size):
                raise OSError("test")
        with self.assertRaises(OSError):
            list(records(Broken()))

    def test_terminators(self):
        self.check(b"", [], b"0\t0\n")
        self.check(b"\n\r\n\n", ["--scan"], b"1\t0\t1\t\n2\t1\t2\t\n3\t3\t1\t\n")
        self.check(b"a\r\nb\nc", ["--scan"], b"1\t0\t2\t61\n2\t3\t1\t62\n3\t5\t0\t63\n")
        self.check(b"a\r\r\nb\rc\r", ["--emit"], b"a\r\nb\rc\r\n")
        self.check(b"abc\r\nxy\nabc", ["--limit", "3"], b"3\t11\n")
        self.check(b"a\r", ["--limit", "1"], b"", 2, b"record too long at byte 1\n")
        self.check(b"a\rx", ["--limit", "1"], b"", 2, b"record too long at byte 1\n")
        self.check(b"a\r\n", ["--limit", "1"], b"1\t3\n")
        self.check("é\n".encode(), ["--limit", "1"], b"", 2, b"record too long at byte 1\n")

    def test_rejection_and_valid_prefix(self):
        valid = "é\n".encode()
        bad = [b"\x80", b"\xc0\xaf", b"\xc1\xbf", b"\xc2", b"\xe0\x9f\x80",
               b"\xed\xa0\x80", b"\xf0\x8f\xbf\xbf", b"\xf4\x90\x80\x80",
               b"\xf5\x80\x80\x80", b"\xff", b"\xc2\x00", b"\xf0\x9f\n"]
        for item in bad:
            self.check(valid + b"x" + item, ["--emit"], valid, 2, b"invalid UTF-8 at byte 4\n")
        self.check(valid + b"x\0\xff", [], b"", 2, b"embedded NUL at byte 4\n")
        self.check(valid + b"\x00ab\n", ["--limit", "2"], b"", 2,
                   b"record too long at byte 5\n")

    def test_seeded_equivalence(self):
        rng = Random(20261230)
        alphabet = "α界🧪é\u0301ṡ\ufeff\u2028\x7f\u0080\u07ff\u0800\ud7ff\ue000\U0010ffff"
        raw, scan, emit = bytearray(), bytearray(), bytearray()
        for i in range(1, 501):
            data = "".join(rng.choices(alphabet, k=rng.randrange(30))).encode()
            if i == 500:
                data += b"tail"
            term = rng.choice([b"\r\n", b"\n"]) if i < 500 else b""
            scan.extend(f"{i}\t{len(raw)}\t{len(term)}\t{data.hex()}\n".encode())
            raw.extend(data + term)
            emit.extend(data + b"\n")
        self.check(raw, ["--scan"], scan)
        self.check(raw, ["--emit"], emit)
        self.check(raw, ["--check"], f"500\t{len(raw)}\n".encode())

    def test_large_record_and_boundary(self):
        n = 1 << 20
        self.check(b"x" * n + b"\r\n", [], b"1\t1048578\n")
        self.check(b"x" * (n + 1), [], b"", 2, b"record too long at byte 1048576\n")
        self.check(b"x" * (4 * n), ["--limit", str(4 * n)], b"1\t4194304\n")

    def test_usage(self):
        for args in [["--limit"], ["--limit", "100000000000000000000"], ["--limit", "0"],
                     ["--limit", "01"], ["--scan", "--check"], ["--x"],
                     ["--limit", "1", "--limit", "2"], ["--limit", "67108865"]]:
            self.check(b"", args, b"", 2)


if __name__ == "__main__":
    suite = unittest.main(verbosity=2, exit=False)
    print(f"CLI invocations: {RUNS}")
    sys.exit(not suite.result.wasSuccessful())
