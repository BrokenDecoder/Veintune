"""Writes veintune.ico into a built program: python stamp.py veintune.exe. Run it after each `blood build`."""
import ctypes, pathlib, struct, sys
from ctypes import wintypes as w

ICON, GROUP = 3, 14  # RT_ICON and RT_GROUP_ICON.


def main(exe):
    ico = (pathlib.Path(__file__).parent / "veintune.ico").read_bytes()
    count = struct.unpack_from("<H", ico, 4)[0]
    api = ctypes.WinDLL("kernel32", use_last_error=True)
    api.BeginUpdateResourceW.argtypes, api.BeginUpdateResourceW.restype = [w.LPCWSTR, w.BOOL], w.HANDLE
    api.UpdateResourceW.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, w.WORD, ctypes.c_char_p, w.DWORD]
    api.EndUpdateResourceW.argtypes = [w.HANDLE, w.BOOL]
    update = api.BeginUpdateResourceW(exe, False)
    if not update:
        raise ctypes.WinError(ctypes.get_last_error())
    group = struct.pack("<HHH", 0, 1, count)
    parts = []
    for i in range(count):
        entry = ico[6 + 16 * i:22 + 16 * i]
        size, at = struct.unpack_from("<II", entry, 8)
        parts.append((ICON, i + 1, ico[at:at + size]))
        group += entry[:12] + struct.pack("<H", i + 1)
    for kind, number, data in parts + [(GROUP, 1, group)]:
        if not api.UpdateResourceW(update, kind, number, 0, data, len(data)):
            raise ctypes.WinError(ctypes.get_last_error())
    if not api.EndUpdateResourceW(update, False):
        raise ctypes.WinError(ctypes.get_last_error())


if __name__ == "__main__":
    main(sys.argv[1])
