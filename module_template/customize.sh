#!/system/bin/sh
# KernelSU / Magisk module installation script for Neo9 Adreno 740 V@0863.1 (Vulkan 1.4) + V@0800.77 (GLES)

ui_print "**************************************************"
ui_print "  Neo9 Adreno 740 Closed-Source Driver v2.0"
ui_print "  Vulkan : Qualcomm V@0863.1 -> Vulkan 1.4.295"
ui_print "  GLES   : Qualcomm V@0800.77 -> OpenGL ES 3.2"
ui_print "  Self-Contained tmpfs+overlayfs | Auto Watchdog"
ui_print "**************************************************"

GPU_MODEL=$(cat /sys/class/kgsl/kgsl-3d0/gpu_model 2>/dev/null)
ui_print "- Detected GPU: ${GPU_MODEL:-unknown}"

case "$GPU_MODEL" in
  *Adreno740*|*Adreno750*|*Adreno735*)
    ui_print "- GPU architecture verified compatible (Adreno 7xx)"
    ;;
  *)
    abort "! Unsupported GPU (${GPU_MODEL:-unknown}). This module is built for Adreno 740 (SM8550)."
    ;;
esac

if ! grep -qw overlay /proc/filesystems; then
    abort "! Kernel does not support overlayfs."
fi

ui_print "- Setting permissions..."
set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/post-fs-data.sh" 0 0 0755
set_perm "$MODPATH/boot-completed.sh" 0 0 0755

ui_print "- Clearing previous watchdog & disable state..."
rm -f "$MODPATH/.boot_attempt" "$MODPATH/disable"

ui_print "- Installation complete! Reboot to activate Vulkan 1.4.295."
ui_print "- Safety: if boot ever fails, force-reboot once to auto-disable."
