#!/bin/sh
# Checks voice/ against the MLS working group's test vectors.
# usage: tools/mls/run.sh DIR   (needs blood and clang)
# DIR holds passive-client-welcome.json, passive-client-handling-commit.json, treekem.json and
# tree-validation.json from https://github.com/mlswg/mls-implementations/tree/main/test-vectors
# (checked with commit 66e31c515528f7e69c4ad440fcedb733f4b0bf33). They have no license, so they
# are not part of this project.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
dir=$(cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/voice"
cp -r "$root/voice/src" "$work/voice/"
cp "$here/vectors.blood" "$work/voice/src/vectors.blood"
cp "$here/package.blood" "$here/package.lock" "$work/voice/"
cd "$work/voice"
blood build --dev voice.main -o ../vectors.exe
../vectors.exe "$dir"
