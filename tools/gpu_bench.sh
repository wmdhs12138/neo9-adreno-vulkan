#!/system/bin/sh
# Neo9 Adreno Vulkan & Power Telemetry Snapshot Tool
# Run under su: su -c '/system/bin/sh tools/gpu_bench.sh [seconds] [pkg_for_gfxinfo]'

DUR="${1:-15}"
PKG="${2:-}"

echo "=== Neo9 GPU / Vulkan Telemetry (${DUR}s) ==="
echo "Date   : $(date '+%Y-%m-%d %H:%M:%S')"
echo "Kernel : $(uname -r)"
echo "GPU    : $(cat /sys/class/kgsl/kgsl-3d0/gpu_model 2>/dev/null)"
echo "Driver : $(strings /vendor/lib64/egl/libGLESv2_adreno.so 2>/dev/null | grep -m1 'V@[0-9]')"

if [ -n "$PKG" ]; then
    dumpsys gfxinfo "$PKG" reset >/dev/null 2>&1
fi

CLK_BEFORE=$(cat /sys/class/kgsl/kgsl-3d0/gpu_clock_stats 2>/dev/null)
TEMP_START=$(cat /sys/class/kgsl/kgsl-3d0/temp 2>/dev/null)
VOLT_SUM=0
CURR_SUM=0
PWR_SUM=0
BUSY_SUM=0
SAMPLES=0

i=0
while [ "$i" -lt "$DUR" ]; do
    V=$(cat /sys/class/power_supply/battery/voltage_now 2>/dev/null)
    C=$(cat /sys/class/power_supply/battery/current_now 2>/dev/null)
    B=$(cat /sys/class/kgsl/kgsl-3d0/gpu_busy_percentage 2>/dev/null | tr -dc '0-9')
    [ -z "$V" ] && V=0
    [ -z "$C" ] && C=0
    [ -z "$B" ] && B=0
    # abs(C) in uA, V in uV -> mW = (V/1000)*(abs(C)/1000)/1000
    [ "$C" -lt 0 ] && C=$(( -C ))
    # Handle mA vs uA heuristic (vivo reports uA typically > 10000)
    if [ "$C" -gt 10000 ]; then
        MW=$(( (V / 1000) * (C / 1000) / 1000 ))
    else
        MW=$(( (V / 1000) * C / 1000 ))
    fi
    PWR_SUM=$(( PWR_SUM + MW ))
    BUSY_SUM=$(( BUSY_SUM + B ))
    SAMPLES=$(( SAMPLES + 1 ))
    sleep 1
    i=$(( i + 1 ))
done

TEMP_END=$(cat /sys/class/kgsl/kgsl-3d0/temp 2>/dev/null)
AVG_MW=$(( PWR_SUM / SAMPLES ))
AVG_BUSY=$(( BUSY_SUM / SAMPLES ))

echo "GPU Temp   : start=${TEMP_START}mC end=${TEMP_END}mC"
echo "Avg GPU %  : ${AVG_BUSY}%"
echo "Avg Power  : ~${AVG_MW} mW (battery rail, screen+SoC)"

if [ -n "$PKG" ]; then
    echo "=== gfxinfo ($PKG) ==="
    dumpsys gfxinfo "$PKG" 2>/dev/null | grep -E "Total frames|Janky frames|50th percentile|90th percentile|95th percentile|99th percentile|Number Missed Vsync"
fi
