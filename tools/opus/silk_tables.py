"""Writes the tables of the SILK half of Opus: silk_tables.py OUT. Reads libopus 1.5.2 from its repository."""
import re
import sys
import urllib.request

BASE = "https://raw.githubusercontent.com/xiph/opus/v1.5.2/silk/"


def source(name):
    text = urllib.request.urlopen(BASE + name + ".c", timeout=30).read().decode("utf-8", "replace")
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def numbers(text, name):
    at = text.index("{", re.search(r"\b" + name + r"\s*\[[^=;]*=", text).end() - 1)
    depth, end = 0, at
    while True:
        depth += {"{": 1, "}": -1}.get(text[end], 0)
        end += 1
        if depth == 0:
            return re.findall(r"-?\d+", text[at:end])


def const(name, kind, values):
    rows = [", ".join(values[i:i + 16]) for i in range(0, len(values), 16)]
    body = ",\n    ".join(rows)
    return f"pub const {name}: [{kind}; {len(values)}] = [\n    {body},\n]\n"


WANTED = {
    "tables_NLSF_CB_NB_MB": [("NB_BASE", "u8", "silk_NLSF_CB1_NB_MB_Q8"), ("NB_WEIGHT", "i64", "silk_NLSF_CB1_Wght_Q9"), ("NB_FIRST", "u8", "silk_NLSF_CB1_iCDF_NB_MB"),
                             ("NB_SELECT", "u8", "silk_NLSF_CB2_SELECT_NB_MB"), ("NB_REST", "u8", "silk_NLSF_CB2_iCDF_NB_MB"), ("NB_PREDICT", "u8", "silk_NLSF_PRED_NB_MB_Q8"),
                             ("NB_APART", "i64", "silk_NLSF_DELTA_MIN_NB_MB_Q15")],
    "tables_NLSF_CB_WB": [("WB_BASE", "u8", "silk_NLSF_CB1_WB_Q8"), ("WB_WEIGHT", "i64", "silk_NLSF_CB1_WB_Wght_Q9"), ("WB_FIRST", "u8", "silk_NLSF_CB1_iCDF_WB"),
                          ("WB_SELECT", "u8", "silk_NLSF_CB2_SELECT_WB"), ("WB_REST", "u8", "silk_NLSF_CB2_iCDF_WB"), ("WB_PREDICT", "u8", "silk_NLSF_PRED_WB_Q8"),
                          ("WB_APART", "i64", "silk_NLSF_DELTA_MIN_WB_Q15")],
    "tables_LTP": [("LTP_PERIODICITY", "u8", "silk_LTP_per_index_iCDF")],
    "tables_gain": [("GAIN", "u8", "silk_gain_iCDF"), ("GAIN_CHANGE", "u8", "silk_delta_gain_iCDF")],
    "tables_other": [("STEREO_LEVELS", "i64", "silk_stereo_pred_quant_Q13"), ("STEREO_JOINT", "u8", "silk_stereo_pred_joint_iCDF")]
    + [(n.upper(), "u8", f"silk_{c}") for n, c in [("mid_only", "stereo_only_code_mid_iCDF"), ("copies_2", "LBRR_flags_2_iCDF"), ("copies_3", "LBRR_flags_3_iCDF"),
        ("low_bit", "lsb_iCDF"), ("ltp_scale", "LTPscale_iCDF"), ("kind_active", "type_offset_VAD_iCDF"), ("kind_quiet", "type_offset_no_VAD_iCDF"),
        ("between", "NLSF_interpolation_factor_iCDF"), ("uniform3", "uniform3_iCDF"), ("uniform4", "uniform4_iCDF"), ("uniform5", "uniform5_iCDF"),
        ("uniform6", "uniform6_iCDF"), ("uniform8", "uniform8_iCDF"), ("beyond", "NLSF_EXT_iCDF")]],
    "tables_pitch_lag": [("LAG", "u8", "silk_pitch_lag_iCDF"), ("LAG_CHANGE", "u8", "silk_pitch_delta_iCDF"), ("CONTOUR", "u8", "silk_pitch_contour_iCDF"),
                         ("CONTOUR_NB", "u8", "silk_pitch_contour_NB_iCDF"), ("CONTOUR_10", "u8", "silk_pitch_contour_10_ms_iCDF"), ("CONTOUR_10_NB", "u8", "silk_pitch_contour_10_ms_NB_iCDF")],
    "tables_pulses_per_block": [("PULSES", "u8", "silk_pulses_per_block_iCDF"), ("RATE", "u8", "silk_rate_levels_iCDF"), ("SHELL_AT", "u64", "silk_shell_code_table_offsets"),
                                ("SIGN", "u8", "silk_sign_iCDF")],
    "table_LSF_cos": [("COSINE", "i64", "silk_LSFCosTab_FIX_Q12")],
    "pitch_est_tables": [("LAGS_NB", "i64", "silk_CB_lags_stage2"), ("LAGS", "i64", "silk_CB_lags_stage3"), ("LAGS_10_NB", "i64", "silk_CB_lags_stage2_10_ms"), ("LAGS_10", "i64", "silk_CB_lags_stage3_10_ms")],
    "resampler_rom": [("BETWEEN_SAMPLES", "i64", "silk_resampler_frac_FIR_12")],
}
# Tables that libopus keeps apart and that are looked up as one here.
JOINED = {
    "tables_LTP": [("LTP_GAIN", "u8", [f"silk_LTP_gain_iCDF_{i}" for i in range(3)]), ("LTP_TAPS", "i64", [f"silk_LTP_gain_vq_{i}" for i in range(3)])],
    "tables_pulses_per_block": [("SHELL", "u8", [f"silk_shell_code_table{i}" for i in range(4)])],
}

out = ["/// Tables of the SILK half of Opus. Written by tools/opus/silk_tables.py; do not edit.\nnamespace opus.silk_tables\n"]
for file, wanted in WANTED.items():
    text = source(file)
    out += [const(name, kind, numbers(text, c)) for name, kind, c in wanted]
    out += [const(name, kind, [x for c in parts for x in numbers(text, c)]) for name, kind, parts in JOINED.get(file, [])]
open(sys.argv[1], "w", newline="\n").write("\n".join(out))
