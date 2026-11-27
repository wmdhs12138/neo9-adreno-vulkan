#!/usr/bin/env python3
"""
Surgical patcher for Qualcomm Adreno V@0863.1 (vulkan.ad0863.so) on Adreno 740 (SM8550):
  1. At 0x452430 (ro.build.version.sdk switch): `mov w21, w0` -> `mov w21, #36`
     Prevents V@0863.1 from stripping Vulkan 1.4 mandatory extensions on Android 14 (SDK 34).
  2. In A7x HwInitSettings (0x46b2b0..0x46c500): `mov wRd, #-0x15` -> `mov wRd, #-0x5`
     Preserves bit 4 (Vulkan 1.4) in supportedVulkanVersions while keeping ALL A8xx-only
     hardware feature disables (mesh_shader, ray_tracing_pipeline, etc.) 100% intact!
"""
import struct
import sys
from pathlib import Path

def patch_v863(src: Path, dst: Path):
    data = bytearray(src.read_bytes())

    # 1. SDK 34 -> 36 inside driver's own ro.build.version.sdk switch
    orig_sdk = struct.unpack_from("<I", data, 0x452430)[0]
    if orig_sdk == 0x2a0003f5:
        struct.pack_into("<I", data, 0x452430, 0x52800495)  # mov w21, #36
    elif orig_sdk != 0x52800495:
        raise RuntimeError(f"Unexpected instruction at 0x452430: 0x{orig_sdk:08x}")

    # 2. Preserve Vulkan 1.4 bit (bit 4) in A7x chip mask without touching any hardware ext clears
    patched = 0
    for off in range(0x46b2b0, 0x46c500, 4):
        insn = struct.unpack_from("<I", data, off)[0]
        if (insn & 0xffffffe0) == 0x12800280:  # movn wRd, #0x14 (#-0x15)
            rd = insn & 0x1f
            struct.pack_into("<I", data, off, 0x12800080 | rd)  # movn wRd, #0x04 (#-0x5)
            patched += 1

    dst.write_bytes(data)
    print(f"[patch_v863] {src.name} -> {dst.name} | SDK=36 gate OK, bit-4 masks patched={patched}")

if __name__ == "__main__":
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <in_vulkan.ad0863.so> <out_vulkan.adreno.so>")
        sys.exit(1)
    patch_v863(Path(sys.argv[1]), Path(sys.argv[2]))
