"""Holds two lists of samples against each other; floats are given as their bits."""
import struct
import sys

# The size of one step of 16-bit sound is 3e-5; differences must stay far below it.
ALLOWED = 1e-6


def read(path):
    with open(path, encoding="utf-8") as f:
        return [line.split() for line in f if line.strip()]


def number(bits):
    return struct.unpack("<f", struct.pack("<I", int(bits)))[0]


def main():
    ours, theirs = read(sys.argv[2]), read(sys.argv[1])
    if len(ours) != len(theirs):
        sys.exit(f"{len(theirs)} lines from Java, {len(ours)} from Blood")
    seen = {}
    for (name, a), (other, b) in zip(theirs, ours):
        if name != other:
            sys.exit(f"{name} was compared with {other}")
        count, unequal, worst = seen.get(name, (0, 0, 0.0))
        gap = abs(int(a) - int(b)) if name.startswith("pcm") else abs(number(a) - number(b))
        seen[name] = (count + 1, unequal + (a != b), gap if gap != gap else max(worst, gap))
    bad = False
    for name, (count, unequal, worst) in seen.items():
        limit = 0 if name.startswith("pcm") else ALLOWED
        ok = worst <= limit
        bad = bad or not ok
        print(f"{name:12} {count:5} samples  {unequal:5} not identical  worst {worst:.2e}  {'ok' if ok else 'DIFFERENT'}")
    sys.exit(1 if bad else 0)


main()
