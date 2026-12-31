#!/bin/sh
# Compares the spotDL port with upstream's own Python on 3000 random cases.
# usage: tools/parity/run.sh   (needs python, blood, clang and upstream/spotify-downloader)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -r "$here/gen.py" "$here/stubs" "$work/"
mkdir "$work/port"
cp -r "$root/spotdl/package.blood" "$root/spotdl/package.lock" "$root/spotdl/src" "$work/port/"
cp "$here/compare.blood" "$work/port/src/main.blood"
cd "$work"
python gen.py "$root/upstream/spotify-downloader"
(cd port && blood build --dev spotdl.main -o ../compare.exe)
./compare.exe cases.json
