#!/usr/bin/env python3
"""
Package the verified Qualcomm closed-source hybrid stack:
  - Vulkan 1.4.295 : Qualcomm V@0863.1 (with surgical SDK=36 + bit-4 patch & isolated not* libs)
  - OpenGL ES 3.2  : Qualcomm V@0800.77 (full EGL/GLES3/SurfaceFlinger stack)
  - OpenCL 3.0     : Preserved stock host libOpenCL.so/libCB.so/libllvm-qcom.so (camera-safe)
into a self-contained, metamodule-free, bootloop-safe KernelSU/Magisk module zip.
"""
import shutil
import sys
import zipfile
from pathlib import Path

PROJ = Path("/data/data/com.termux/files/home/projects/neo9-adreno-vulkan")
STAGE_800 = PROJ / "staging/v800.77/vendor/lib64"
STAGE_863 = PROJ / "staging/v863.1"
TMPL = PROJ / "module_template"
OUT_ZIP = PROJ / "out/Neo9-Adreno740-V863-Vulkan1.4-KSU-v2.0.zip"

# Files from V@0800.77 (EGL / GLES / common helpers)
FILES_800 = [
    "egl/libEGL_adreno.so",
    "egl/libGLESv1_CM_adreno.so",
    "egl/libGLESv2_adreno.so",
    "egl/eglSubDriverAndroid.so",
    "egl/libq3dtools_adreno.so",
    "egl/libq3dtools_esx.so",
    "egl/libVkLayer_ADRENO_qprofiler.so",
    "libadreno_utils.so",
    "libgsl.so",
    "libllvm-glnext.so",
    "libllvm-qgl.so",
    "libc35.so",
    "libmapperutils.so",
    "android.hardware.graphics.allocator-V2-ndk.so",
]

# Files from V@0863.1 (Vulkan 1.4.295 + isolated not* companion stack)
FILES_863 = [
    ("vulkan.ad0863_vk14_clean.so", "hw/vulkan.adreno.so"),
    ("adrenoutils_extra.so",        "adrenoutils_extra.so"),
    ("notadreno_utils.so",          "notadreno_utils.so"),
    ("notgsl.so",                   "notgsl.so"),
    ("notllvm-glnext.so",           "notllvm-glnext.so"),
    ("notllvm-qgl.so",              "notllvm-qgl.so"),
    ("notllvm-qcom.so",             "notllvm-qcom.so"),
]

def main():
    build_dir = PROJ / "out/ksu_staging_v2"
    if build_dir.exists():
        shutil.rmtree(build_dir)
    build_dir.mkdir(parents=True)

    for name in ["module.prop", "customize.sh", "post-fs-data.sh", "boot-completed.sh"]:
        shutil.copy2(TMPL / name, build_dir / name)

    meta_dir = build_dir / "META-INF/com/google/android"
    meta_dir.mkdir(parents=True)
    (meta_dir / "update-binary").write_text("#!/sbin/sh\n# Dummy for KernelSU/Magisk\nexit 0\n")
    (meta_dir / "updater-script").write_text("#MAGISK\n")

    for rel in FILES_800:
        src = STAGE_800 / rel
        if not src.exists():
            print(f"[ERROR] Missing v800.77 file: {src}")
            sys.exit(1)
        dst = build_dir / "payload/vendor/lib64" / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)

    for src_name, dst_rel in FILES_863:
        src = STAGE_863 / src_name
        if not src.exists():
            print(f"[ERROR] Missing v863.1 file: {src}")
            sys.exit(1)
        dst = build_dir / "payload/vendor/lib64" / dst_rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)

    OUT_ZIP.parent.mkdir(parents=True, exist_ok=True)
    if OUT_ZIP.exists():
        OUT_ZIP.unlink()
    with zipfile.ZipFile(OUT_ZIP, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for p in sorted(build_dir.rglob("*")):
            if p.is_file():
                zf.write(p, p.relative_to(build_dir).as_posix())

    sz_mb = OUT_ZIP.stat().st_size / (1024 * 1024)
    total_raw = sum(p.stat().st_size for p in (build_dir / "payload/vendor/lib64").rglob("*.so")) / (1024 * 1024)
    print(f"[OK] Built {OUT_ZIP} ({sz_mb:.2f} MB zip | {total_raw:.2f} MB uncompressed tmpfs usage / 128 MB cap) | libs={len(FILES_800)+len(FILES_863)}")

if __name__ == "__main__":
    main()
