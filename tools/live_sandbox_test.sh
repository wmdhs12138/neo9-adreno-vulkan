#!/system/bin/sh
# Safe, zero-modification sandbox live test of a candidate Adreno driver on real GPU hardware.
# Usage (via su):
#   su -c '/system/bin/sh tools/live_sandbox_test.sh /path/to/staging/v800.77'

set -e
STAGE="$1"
PROJ="/data/data/com.termux/files/home/projects/neo9-adreno-vulkan"

if [ -z "$STAGE" ] || [ ! -d "$STAGE/vendor/lib64" ]; then
    echo "Usage: $0 <staging_dir_containing_vendor/lib64>"
    exit 1
fi

L64="$STAGE/vendor/lib64"
# Prepend candidate dirs BEFORE host vendor/system dirs
export LD_LIBRARY_PATH="$L64:$L64/egl:$L64/hw:/vendor/lib64:/vendor/lib64/egl:/vendor/lib64/hw:/system/lib64:/apex/com.android.vndk.v33/lib64"

echo "============================================================"
echo "[1/2] Direct Vulkan HAL Live Test: $L64/hw/vulkan.adreno.so"
echo "============================================================"
"$PROJ/tools/vk_probe" "$L64/hw/vulkan.adreno.so"

echo ""
echo "============================================================"
echo "[2/2] Direct EGL/GLES3 Live Test: $L64/egl/libEGL_adreno.so"
echo "============================================================"
"$PROJ/tools/egl_probe" "$L64/egl/libEGL_adreno.so" "$L64/egl/libGLESv2_adreno.so"
