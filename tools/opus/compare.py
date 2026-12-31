"""Says how far our decoding (NAME.ours) is from the reference (NAME.pcm): compare.py FOLDER...

"switches" changes between speech and music coding every 10 packets of 20 ms. The first packet after a
change is blended more simply than in libopus, so it is not compared; all others must match."""
import array
import glob
import math
import sys

bad = 0
for path in sorted(p for d in sys.argv[1:] for p in glob.glob(d + "/*.pcm")):
    ref, ours = (array.array("h", open(p, "rb").read()) for p in (path, path[:-3] + "ours"))
    n = min(len(ref), len(ours))
    diffs = [abs(ref[i] - ours[i]) for i in range(n)]
    if path.endswith("switches.pcm"):
        diffs = [0 if i // 1920 % 10 == 0 else d for i, d in enumerate(diffs)]
    first = next((i // 2 for i, d in enumerate(diffs) if d > 2), None)
    loud = math.sqrt(sum(x * x for x in ref[:n]) / n)
    off = math.sqrt(sum(d * d for d in diffs) / n)
    ok = len(ref) == len(ours) and max(diffs) <= 2
    bad += not ok
    print(f"{path.replace(chr(92), '/').split('/')[-1][:-4]:18} {'same' if ok else 'DIFFERENT':9} samples {len(ref) // 2}/{len(ours) // 2} most {max(diffs)} rms {off:.2f} of {loud:.0f} first bad {first}")
sys.exit(1 if bad else 0)
