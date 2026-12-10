"""Embed a Windows .ico into an existing PE executable.

Uses the Win32 resource API through ctypes, so no extra tools are needed.
Useful for the 7-Zip SFX installer, whose icon otherwise stays 7-Zip's.

Usage:
    python tools/set_exe_icon.py dist\\IskraSetup-0.1.0.exe assets\\icon\\iskra.ico
"""

from __future__ import annotations

import ctypes
import struct
import sys
from ctypes import wintypes

RT_ICON = 3
RT_GROUP_ICON = 14
LOAD_LIBRARY_AS_DATAFILE = 0x00000002

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

ENUMRESNAMEPROC = ctypes.WINFUNCTYPE(
    wintypes.BOOL,
    wintypes.HMODULE,
    ctypes.c_void_p,
    ctypes.c_void_p,
    ctypes.c_void_p,
)


def _parse_ico(path: str):
    with open(path, "rb") as handle:
        data = handle.read()

    reserved, kind, count = struct.unpack_from("<HHH", data, 0)
    if reserved != 0 or kind != 1 or count == 0:
        raise ValueError(f"{path} is not a valid .ico file")

    images = []
    offset = 6
    for _ in range(count):
        width, height, colors, _, planes, bits, size, image_offset = struct.unpack_from(
            "<BBBBHHII", data, offset
        )
        offset += 16
        blob = data[image_offset:image_offset + size]
        if len(blob) != size:
            raise ValueError("truncated icon image")
        images.append((width, height, colors, planes, bits, blob))
    return images


def _group_icon(images) -> bytes:
    out = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    for index, (width, height, colors, planes, bits, blob) in enumerate(images):
        out += struct.pack(
            "<BBBBHHIH",
            width,
            height,
            colors,
            0,
            planes,
            bits,
            len(blob),
            index + 1,
        )
    return bytes(out)


def _find_group_ids(path: str) -> list[int]:
    module = kernel32.LoadLibraryExW(path, None, LOAD_LIBRARY_AS_DATAFILE)
    if not module:
        raise OSError(ctypes.get_last_error(), "LoadLibraryExW failed")

    found: list[int] = []

    @ENUMRESNAMEPROC
    def callback(_module, _type, name, _param):
        if name is not None and name < 0x10000:
            found.append(int(name))
        return True

    try:
        kernel32.EnumResourceNamesW(
            module, ctypes.c_void_p(RT_GROUP_ICON), callback, None
        )
    finally:
        kernel32.FreeLibrary(module)

    return found


def _api_signatures() -> None:
    kernel32.BeginUpdateResourceW.argtypes = [wintypes.LPCWSTR, wintypes.BOOL]
    kernel32.BeginUpdateResourceW.restype = wintypes.HANDLE

    kernel32.UpdateResourceW.argtypes = [
        wintypes.HANDLE,
        ctypes.c_void_p,
        ctypes.c_void_p,
        wintypes.WORD,
        ctypes.c_char_p,
        wintypes.DWORD,
    ]
    kernel32.UpdateResourceW.restype = wintypes.BOOL

    kernel32.EndUpdateResourceW.argtypes = [wintypes.HANDLE, wintypes.BOOL]
    kernel32.EndUpdateResourceW.restype = wintypes.BOOL


def set_icon(exe_path: str, ico_path: str) -> None:
    images = _parse_ico(ico_path)
    group = _group_icon(images)
    group_ids = set(_find_group_ids(exe_path)) or {1}
    group_ids.add(1)  # Explorer picks the lowest icon-group id.

    _api_signatures()
    update = kernel32.BeginUpdateResourceW(exe_path, False)
    if not update:
        raise OSError(ctypes.get_last_error(), "BeginUpdateResourceW failed")

    try:
        for index, (_w, _h, _c, _p, _b, blob) in enumerate(images):
            if not kernel32.UpdateResourceW(
                update, ctypes.c_void_p(RT_ICON), ctypes.c_void_p(index + 1), 0,
                blob, len(blob),
            ):
                raise OSError(ctypes.get_last_error(), "UpdateResourceW(RT_ICON) failed")

        for group_id in sorted(group_ids):
            if not kernel32.UpdateResourceW(
                update, ctypes.c_void_p(RT_GROUP_ICON), ctypes.c_void_p(group_id), 0,
                group, len(group),
            ):
                raise OSError(ctypes.get_last_error(), "UpdateResourceW(RT_GROUP_ICON) failed")

        if not kernel32.EndUpdateResourceW(update, False):
            raise OSError(ctypes.get_last_error(), "EndUpdateResourceW failed")
    except BaseException:
        kernel32.EndUpdateResourceW(update, True)
        raise


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print(__doc__.strip())
        return 2
    set_icon(argv[1], argv[2])
    print(f"icon set: {argv[1]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
