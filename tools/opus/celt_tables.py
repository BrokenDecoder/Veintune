"""Writes opus/src/celt_tables.blood from the tables of libopus 1.5.2, so no number is copied by hand."""
import re
import sys
import urllib.request

BASE = "https://raw.githubusercontent.com/xiph/opus/v1.5.2/celt/"
COLUMNS = 177
CEILING = 0xFFFFFFFF


def source(name):
    text = urllib.request.urlopen(BASE + name, timeout=30).read().decode("utf-8", "replace")
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def numbers(text, start):
    """The numbers of the braces that follow the last `start` (the floating-point one comes last)."""
    at = text.index("{", text.rindex(start))
    depth, end = 0, at
    while True:
        depth += {"{": 1, "}": -1}.get(text[end], 0)
        end += 1
        if depth == 0:
            break
    return re.findall(r"-?\d+\.?\d*(?:e-?\d+)?", re.sub(r"(?<=[\d.])f\b", "", text[at:end]))


def const(name, kind, values, note):
    rows = [", ".join(values[i:i + 16]) for i in range(0, len(values), 16)]
    body = ",\n    ".join(rows)
    return f"/// {note}\npub const {name}: [{kind}; {len(values)}] = [\n    {body},\n]\n"


def pulse_counts():
    """U(n, k) of the pulse code, cut off at 32 bits; row n has COLUMNS entries."""
    rows = [[1] + [0] * (COLUMNS - 1)]
    for _ in range(14):
        above, row = rows[-1], [0]
        for k in range(1, COLUMNS):
            row.append(above[k] + row[k - 1] + above[k - 1])
        rows.append(row)
    return [str(min(x, CEILING)) for row in rows for x in row]


modes, static, quant = source("modes.c"), source("static_modes_float.h"), source("quant_bands.c")
floats = [x if "." in x else x + ".0" for x in numbers(static, "window120[120] =")]
out = ["/// Tables of the CELT half of Opus. Written by tools/opus/celt_tables.py; do not edit.\nnamespace opus.celt_tables\n"]
out += [
    const("BANDS", "u64", numbers(modes, "eband5ms[]"), "Where each band starts, in steps of 200 Hz."),
    const("ALLOCATION", "i64", numbers(modes, "band_allocation[]"), "Bits for each band at eleven qualities."),
    const("LOG_WIDTH", "i64", numbers(static, "logN400[21] ="), "Logarithm of each band's width, in eighths."),
    const("CACHE_INDEX", "i64", numbers(static, "cache_index50[105] ="), "Where a band's pulse costs start in `CACHE_BITS`."),
    const("CACHE_BITS", "u8", numbers(static, "cache_bits50[392] ="), "The cost of each number of pulses."),
    const("CACHE_CAPS", "i64", numbers(static, "cache_caps50[168] ="), "The most a band can use."),
    const("WINDOW", "f32", floats, "The rising half of the window."),
    const("MEANS", "f32", numbers(quant, "eMeans[25] ="), "The usual loudness of each band."),
    const("ENERGY_MODEL", "u8", numbers(quant, "e_prob_model[4][2][42] ="), "How likely each change of loudness is."),
    const("PULSES", "u64", pulse_counts(), "Row n, column k: how many pulse patterns come before."),
]
open(sys.argv[1], "w", newline="\n").write("\n".join(out))
