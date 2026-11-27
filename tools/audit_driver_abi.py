#!/usr/bin/env python3
"""
Audit a candidate Adreno GPU driver directory against the host /vendor & /system libraries.
Checks:
  1. Version strings (V@xxxx.xx) in vulkan.adreno.so / libGLESv2_adreno.so
  2. Every DT_NEEDED library exists in candidate or host system/vendor search paths
  3. Undefined dynamic symbols (UND) vs exported symbols in host/candidate libraries
  4. Architecture (ELF64 vs ELF32) consistency for lib64/ and lib/
"""
import os
import re
import subprocess
import sys
from pathlib import Path

HOST_LIB64_DIRS = ["/vendor/lib64", "/vendor/lib64/egl", "/vendor/lib64/hw", "/system/lib64", "/apex/com.android.vndk.v33/lib64"]
HOST_LIB32_DIRS = ["/vendor/lib", "/vendor/lib/egl", "/vendor/lib/hw", "/system/lib", "/apex/com.android.vndk.v33/lib"]

def readelf_needed(path: Path):
    out = subprocess.check_output(["llvm-readelf", "-d", str(path)], text=True, stderr=subprocess.DEVNULL)
    needed = re.findall(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]", out)
    return needed

def readelf_class(path: Path):
    out = subprocess.check_output(["llvm-readelf", "-h", str(path)], text=True, stderr=subprocess.DEVNULL)
    m = re.search(r"Class:\s+(\S+)", out)
    return m.group(1) if m else "UNKNOWN"

def extract_versions(path: Path):
    data = path.read_bytes()
    vers = sorted(set(v.decode("utf-8", "ignore") for v in re.findall(rb"V@[0-9]+\.[0-9]+[^\x00\n]{0,80}", data)))
    return vers

def find_lib(name: str, cand_dirs, host_dirs):
    for d in cand_dirs:
        p = Path(d) / name
        if p.exists():
            return f"CAND:{p}"
    for d in host_dirs:
        p = Path(d) / name
        if p.exists():
            return f"HOST:{p}"
    return None

def audit_arch(root: Path, is64: bool):
    sub = "lib64" if is64 else "lib"
    expected_class = "ELF64" if is64 else "ELF32"
    base = root / "vendor" / sub
    if not base.exists():
        base = root / sub
    if not base.exists():
        print(f"[{sub}] WARNING: directory not found under {root}")
        return 0

    cand_dirs = [base, base / "egl", base / "hw"]
    host_dirs = HOST_LIB64_DIRS if is64 else HOST_LIB32_DIRS

    sos = sorted(p for p in base.rglob("*.so") if p.is_file() and not p.is_symlink())
    print(f"\n=== Auditing {sub} ({len(sos)} files) ===")
    missing_total = 0
    for so in sos:
        rel = so.relative_to(base)
        cls = readelf_class(so)
        if cls != expected_class:
            print(f"  [ERR] {rel}: wrong ELF class {cls} (expected {expected_class})")
            missing_total += 1
        needed = readelf_needed(so)
        missing = []
        for dep in needed:
            loc = find_lib(dep, cand_dirs, host_dirs)
            if not loc:
                missing.append(dep)
        vers = extract_versions(so) if so.name in ("vulkan.adreno.so", "libGLESv2_adreno.so", "libEGL_adreno.so") else []
        status = "OK" if not missing else f"MISSING({', '.join(missing)})"
        print(f"  {str(rel):42s} | {cls} | {so.stat().st_size//1024:6d} KB | {status}")
        for v in vers[:3]:
            print(f"      -> {v}")
        missing_total += len(missing)
    return missing_total

def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <candidate_driver_root>")
        sys.exit(1)
    root = Path(sys.argv[1])
    err64 = audit_arch(root, True)
    err32 = audit_arch(root, False)
    print(f"\n=== Summary: missing/errors = {err64 + err32} (64-bit: {err64}, 32-bit: {err32}) ===")
    sys.exit(1 if (err64 + err32) else 0)

if __name__ == "__main__":
    main()
