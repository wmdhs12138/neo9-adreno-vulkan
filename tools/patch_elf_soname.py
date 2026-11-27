#!/usr/bin/env python3
"""
Safely replace an exact-length DT_NEEDED or DT_SONAME string in an ELF32/ELF64 binary
by parsing section headers (.dynamic and its linked .dynstr) — never blind byte search.
"""
import struct
import sys
from pathlib import Path

DT_NULL = 0
DT_NEEDED = 1
DT_SONAME = 14
SHT_DYNAMIC = 6

def patch_elf(path: Path, old_name: str, new_name: str, mode: str = "needed"):
    old_b = old_name.encode("ascii") + b"\x00"
    new_b = new_name.encode("ascii") + b"\x00"
    if len(new_b) > len(old_b):
        raise ValueError(f"new name {new_name!r} longer than old name {old_name!r}")
    padded_new = new_b + b"\x00" * (len(old_b) - len(new_b))

    data = bytearray(path.read_bytes())
    if data[:4] != b"\x7fELF":
        raise ValueError(f"{path} is not an ELF file")

    ei_class = data[4]  # 1=ELF32, 2=ELF64
    ei_data = data[5]   # 1=LE
    if ei_data != 1:
        raise ValueError("Only little-endian ELF supported")

    if ei_class == 2:
        e_shoff = struct.unpack_from("<Q", data, 40)[0]
        e_shentsize, e_shnum = struct.unpack_from("<HH", data, 58)
    elif ei_class == 1:
        e_shoff = struct.unpack_from("<I", data, 32)[0]
        e_shentsize, e_shnum = struct.unpack_from("<HH", data, 46)
    else:
        raise ValueError(f"Unknown ELF class {ei_class}")

    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        if ei_class == 2:
            sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link = struct.unpack_from("<IIQQQQI", data, off)
        else:
            sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link = struct.unpack_from("<IIIIIII", data, off)
        sections.append((sh_type, sh_offset, sh_size, sh_link))

    dyn_sec = [s for s in sections if s[0] == SHT_DYNAMIC]
    if not dyn_sec:
        raise ValueError(f"No SHT_DYNAMIC in {path}")

    _, dyn_off, dyn_sz, dyn_link = dyn_sec[0]
    _, str_off, str_sz, _ = sections[dyn_link]

    target_tag = DT_NEEDED if mode == "needed" else DT_SONAME
    step = 16 if ei_class == 2 else 8
    fmt = "<qQ" if ei_class == 2 else "<iI"

    patched = 0
    for pos in range(dyn_off, dyn_off + dyn_sz, step):
        d_tag, d_val = struct.unpack_from(fmt, data, pos)
        if d_tag == DT_NULL:
            break
        if d_tag == target_tag:
            s_start = str_off + d_val
            s_end = data.index(b"\x00", s_start, str_off + str_sz) + 1
            cur = bytes(data[s_start:s_end])
            if cur == old_b:
                data[s_start:s_start + len(old_b)] = padded_new
                patched += 1

    if patched:
        path.write_bytes(data)
    print(f"[patch_elf] {path.name}: {mode} {old_name} -> {new_name} (patched={patched})")
    return patched

if __name__ == "__main__":
    if len(sys.argv) < 5:
        print(f"Usage: {sys.argv[0]} <needed|soname> <old> <new> <elf1> [elf2 ...]")
        sys.exit(1)
    mode, old_s, new_s = sys.argv[1], sys.argv[2], sys.argv[3]
    for p in sys.argv[4:]:
        patch_elf(Path(p), old_s, new_s, mode)
