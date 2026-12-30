"""Generate a synthetic corpus on disk and check exact totals while timing."""
import argparse
from pathlib import Path
from statistics import median
import subprocess
import sys
from tempfile import TemporaryFile
from time import perf_counter

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--mib", type=int, default=64)
parser.add_argument("--runs", type=int, default=3)
opts = parser.parse_args()
if not 1 <= opts.mib <= 1024 or not 1 <= opts.runs <= 10:
    parser.error("expected 1..1024 MiB and 1..10 runs")

text = "line π 東京 🌎".encode()
record = text.ljust(1022, b"x") + b"\r\n"
block = record * 1024
size = opts.mib * len(block)
expected = f"{opts.mib * 1024}\t{size}\n".encode()
print("tool\tMiB\trecords\truns\tmedian_seconds\tMiB_per_second")
with TemporaryFile() as f:
    for _ in range(opts.mib):
        f.write(block)
    f.flush()
    for name, command in [
        ("C", [ROOT / "build/recordstream-c"]),
        ("C++", [ROOT / "build/recordstream-cpp"]),
        ("Python", [sys.executable, ROOT / "python/recordstream_cli.py"]),
    ]:
        timings = []
        for _ in range(opts.runs):
            f.seek(0)
            start = perf_counter()
            result = subprocess.run(command, stdin=f, capture_output=True, check=True,
                                    timeout=300)
            timings.append(perf_counter() - start)
            if result.stdout != expected or result.stderr:
                raise AssertionError((name, result.stdout, result.stderr))
        seconds = median(timings)
        print(f"{name}\t{opts.mib}\t{size // 1024}\t{opts.runs}\t"
              f"{seconds:.4f}\t{opts.mib / seconds:.2f}")
