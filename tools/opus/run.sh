#!/bin/sh
# Holds our Opus decoder and encoder against the library inside Edge, on packets that Edge makes.
# usage: tools/opus/run.sh   (needs blood, clang, python and Edge)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work=${OPUS_WORK:-$(mktemp -d)}
[ -n "${OPUS_WORK:-}" ] || trap 'rm -rf "$work"' EXIT
[ -d "$work/made" ] || python "$here/make.py" "$work/made"
rm -rf "$work/port"
mkdir -p "$work/port"
cp -r "$root/opus/package.blood" "$root/opus/src" "$work/port/"
rm -f "$work/port/src/"*_tests.blood
cp "$here/compare.blood" "$work/port/src/main.blood"
(cd "$work/port" && blood build opus.main -o ../compare.exe)
# Our own packets, which Edge must decode as we do.
mkdir -p "$work/own"
for kind in music speech; do for rate in 64000 96000 128000 256000; do
    "$work/compare.exe" encode "$work/made/$kind.f32" "$work/own/${kind}_$rate.pkt" $rate
done; done
python "$here/make.py" "$work/own" "$work"/own/*.pkt > /dev/null
# Damaged packets must not stop the decoder.
for f in "$work"/made/*.pkt; do "$work/compare.exe" damage "$f" 1; done
for f in "$work"/made/*.pkt "$work"/own/*.pkt; do "$work/compare.exe" "$f" "${f%.pkt}.ours"; done
python "$here/compare.py" "$work/made" "$work/own"
