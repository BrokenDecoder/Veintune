"""Plays short tones on the real speakers: python e2e.py PATH_TO_BLOODLINK. Takes about 15 seconds."""
import math, os, re, struct, subprocess, sys, tempfile, wave

here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.abspath(sys.argv[1])


def play(path):
    r = subprocess.run([exe, "play", path], stdin=subprocess.DEVNULL, stderr=subprocess.PIPE, timeout=30)
    text = r.stderr.decode("utf8", "replace").strip()
    return r.returncode, re.split(r"[\r\n]+", text)[-1].strip()


def main(folder):
    # A name that is not ASCII, with characters that addresses treat specially.
    wav = os.path.join(folder, "\u0924\u0941\u092e #1 100%.wav")
    with wave.open(wav, "wb") as w:
        w.setparams((1, 2, 22050, 0, "NONE", ""))
        w.writeframes(b"".join(struct.pack("<h", int(4000 * math.sin(i / 8))) for i in range(55125)))
    # Ten packets in the middle of an Ogg file, overwritten.
    data = bytearray(open(os.path.join(here, "tone.ogg"), "rb").read())
    pages = [m.start() for m in re.finditer(b"OggS", data)]
    at = pages[2] + 27 + data[pages[2] + 26]
    for i in range(at + 400, at + 1600):
        data[i] = 0xFF
    broken = os.path.join(folder, "broken.ogg")
    open(broken, "wb").write(data)
    junk = os.path.join(folder, "junk.mp3")
    open(junk, "wb").write(b"not music" * 500)

    # The FLAC file is one sample short of three seconds after its rate is changed.
    good = {"0:02": [wav, broken, "tone.ogg", "tone.flac"], "0:03": ["tone.mp3", "tone-aac.m4a", "tone-alac.m4a"]}
    for length, files in good.items():
        for f in files:
            code, last = play(os.path.join(here, f))
            print(ascii(os.path.basename(f)), code, last)
            assert (code, last) == (0, "finished after " + length)
    code, last = play(junk)
    print("junk", code, last)
    assert code == 1 and "cannot play this kind of file" in last
    print("e2e ok")


with tempfile.TemporaryDirectory() as folder:
    main(folder)
