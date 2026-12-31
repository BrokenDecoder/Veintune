#!/bin/sh
# Compares the sound filters with Java on the same made-up sound, bit by bit where it can.
# usage: tools/sound/run.sh   (needs java, blood, clang and upstream/lavaplayer)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
base=com/sedmelluq/discord/lavaplayer
from="$root/upstream/lavaplayer/main/src/main/java/$base"
mkdir -p "$work/java/$base/filter/equalizer" "$work/java/$base/filter/volume" "$work/java/$base/format" "$work/port"
cp "$from/filter/AudioFilter.java" "$from/filter/FloatPcmAudioFilter.java" "$work/java/$base/filter/"
cp "$from/filter/equalizer/Equalizer.java" "$from/filter/equalizer/EqualizerConfiguration.java" "$work/java/$base/filter/equalizer/"
cp "$from/filter/volume/PcmVolumeProcessor.java" "$work/java/$base/filter/volume/"
# The equalizer only asks this class for its sample rate; the real one needs all of lavaplayer.
echo 'package com.sedmelluq.discord.lavaplayer.format; public class AudioDataFormat { public int sampleRate; }' > "$work/java/$base/format/AudioDataFormat.java"
cp "$here/Reference.java" "$here/compare.py" "$work/"
cp -r "$root/sound/package.blood" "$root/sound/src" "$work/port/"
cp "$here/compare.blood" "$work/port/src/main.blood"
cd "$work"
javac -encoding UTF-8 -sourcepath java -d classes Reference.java
java -cp classes Reference > java.txt
(cd port && blood build --dev sound.main -o ../compare.exe)
./compare.exe > blood.txt
python compare.py java.txt blood.txt
