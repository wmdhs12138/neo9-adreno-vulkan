#!/system/bin/sh
# Self-contained, metamodule-free, bootloop-safe KernelSU GPU driver mounter.
# Runs in post-fs-data BEFORE SurfaceFlinger and zygote start.
# Mounts closed-source Qualcomm V@0863.1 (Vulkan 1.4.295) + V@0800.77 (OpenGL ES 3.2)
# via a 128MB read-only tmpfs + kernel read-only dual-lowerdir overlayfs on /vendor/lib64.

MODDIR="${0%/*}"
LOG="/data/adb/neo9_adreno_vulkan.log"
LOCK_FILE="$MODDIR/.boot_attempt"
PAYLOAD="$MODDIR/payload/vendor/lib64"
STAGE="/dev/.neo9_adreno_v800"

log() {
    echo "$(date '+%H:%M:%S') [post-fs-data] $*" >> "$LOG"
}

echo "========================================" >> "$LOG"
log "Starting Neo9 Adreno V@0863.1(VK1.4) + V@0800.77(GLES) overlay check"

if [ ! -d "$PAYLOAD" ] || [ ! -f "$PAYLOAD/libc35.so" ] || [ ! -f "$PAYLOAD/hw/vulkan.adreno.so" ]; then
    log "ERROR: payload incomplete under $PAYLOAD, aborting safely"
    exit 0
fi

# Bootloop watchdog: if previous boot never reached boot-completed, auto-disable!
if [ -f "$LOCK_FILE" ]; then
    log "WATCHDOG TRIGGERED: previous boot did not complete! Auto-disabling module and falling back to stock driver."
    rm -f "$LOCK_FILE"
    touch "$MODDIR/disable"
    exit 0
fi

# Arm watchdog BEFORE mounting
date '+%s' > "$LOCK_FILE"
sync

# Clear stale GPU shader caches once per module version change
CUR_VER=$(grep '^version=' "$MODDIR/module.prop" 2>/dev/null)
PREV_VER=$(cat "$MODDIR/.last_applied_ver" 2>/dev/null)
if [ "$CUR_VER" != "$PREV_VER" ]; then
    log "Version changed ($PREV_VER -> $CUR_VER); clearing GPU shader caches"
    rm -rf /data/user_de/0/com.android.systemui/code_cache/*shader* \
           /data/user_de/0/com.android.launcher*/code_cache/*shader* \
           /data/system/graphicsstats/* \
           /data/misc/gpu/* 2>/dev/null
    echo "$CUR_VER" > "$MODDIR/.last_applied_ver"
fi

# Stage all libs into a clean 128MB read-only tmpfs (fscrypt-free lowerdir for overlayfs)
rm -rf "$STAGE"
mkdir -p "$STAGE"
if ! mount -t tmpfs -o size=128M,mode=0755 tmpfs "$STAGE"; then
    log "ERROR: tmpfs mount failed at $STAGE, aborting safely"
    rm -f "$LOCK_FILE"
    exit 0
fi

mkdir -p "$STAGE/egl" "$STAGE/hw"
if ! cp "$PAYLOAD"/*.so "$STAGE/" || \
   ! cp "$PAYLOAD/egl"/*.so "$STAGE/egl/" || \
   ! cp "$PAYLOAD/hw"/*.so "$STAGE/hw/"; then
    log "ERROR: cp into tmpfs failed (ENOSPC?), aborting safely"
    umount "$STAGE" 2>/dev/null
    rmdir "$STAGE" 2>/dev/null
    rm -f "$LOCK_FILE"
    exit 0
fi

# Match exact stock /vendor/lib64 directory & file SELinux contexts
chmod 0755 "$STAGE" "$STAGE/egl" "$STAGE/hw"
chcon u:object_r:vendor_file:s0 "$STAGE"
chcon u:object_r:same_process_hal_file:s0 "$STAGE/egl"
chcon u:object_r:vendor_hal_file:s0 "$STAGE/hw"

chmod 0644 "$STAGE"/*.so "$STAGE/egl"/*.so "$STAGE/hw"/*.so
chcon u:object_r:same_process_hal_file:s0 "$STAGE"/*.so "$STAGE/egl"/*.so "$STAGE/hw"/*.so

mount -o remount,ro "$STAGE"

# Atomically overlay /vendor/lib64 with read-only dual-lowerdir overlayfs
if mount -t overlay KSU_ADRENO -o ro,lowerdir="$STAGE:/vendor/lib64" /vendor/lib64; then
    log "SUCCESS: mounted V@0863.1(VK1.4)+V@0800.77(GLES) overlayfs on /vendor/lib64. Watchdog armed."
else
    log "ERROR: overlayfs mount on /vendor/lib64 failed! Cleaning up and leaving stock driver active."
    umount "$STAGE" 2>/dev/null
    rmdir "$STAGE" 2>/dev/null
    rm -f "$LOCK_FILE"
fi
