#!/system/bin/sh
# Disarm bootloop watchdog once Android reaches sys.boot_completed=1.
MODDIR="${0%/*}"
LOG="/data/adb/neo9_adreno_vulkan.log"
if [ -f "$MODDIR/.boot_attempt" ]; then
    rm -f "$MODDIR/.boot_attempt"
    echo "$(date '+%H:%M:%S') [boot-completed] Boot succeeded! Watchdog disarmed." >> "$LOG"
fi
