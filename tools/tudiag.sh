#!/system/bin/sh
# Turnip 진단 수집 (ssch71). 인자로 TU_DEBUG 값을 추가할 수 있음 (예: gmem, sysmem)
D=/sdcard/Download
OUT=$D/tudiag${1:+_$1}.txt
[ "$(id -u)" = 0 ] || { echo "루트로 실행하세요"; exit 1; }
RP=$(command -v resetprop || ls /data/adb/ksu/bin/resetprop /data/adb/magisk/resetprop 2>/dev/null | head -1)
[ -n "$RP" ] || { echo "resetprop 없음"; exit 1; }
logcat -G 16M
logcat -c
OPT=startup${1:+,$1}
$RP vendor.mesa.tu.debug "$OPT"
setprop debug.hwui.renderer skiavk
OLD=$(pidof com.android.systemui)
killall com.android.systemui
sleep 8
PID=$(pidof com.android.systemui)
T0=$(cut -d. -f1 /proc/uptime)
echo "SystemUI: $OLD -> $PID"
echo "이제 잠금 풀고 2분 동안 평소처럼 쓰세요. 상단바가 깨지는지 보세요."
sleep 120
{
  FAULTS=$(dmesg | tr -d "[]" | awk -v t="$T0" '$1+0>=t && /GPU PAGE FAULT/')
  echo "FAULT $(echo "$FAULTS" | grep -c "PAGE FAULT")"
  echo "$FAULTS" | tail -40
  echo "opt=$OPT pid=$PID now=$(pidof com.android.systemui) renderer=$(getprop debug.hwui.renderer)"
  echo "preempt=$(cat /sys/class/kgsl/kgsl-3d0/preemption)"
  cat /data/adb/modules/turnip_z3q/module.prop
  echo "--- 전체 개수"
  logcat -d -s TUDIAG:V > $D/.tudiag.raw
  for k in OVERRUN OVERLAP FREED-LIVE FULL BIND; do echo "$k $(grep -c "$k" $D/.tudiag.raw)"; done
  echo "--- 문제 줄"
  grep -v " BIND " $D/.tudiag.raw | head -3000
  echo "--- SystemUI BIND"
  grep " BIND " $D/.tudiag.raw | grep " $PID " | head -3000
  echo "--- GPU 오류"
  dmesg | grep -i -E "kgsl|adreno|smmu" | tail -60
} > $OUT 2>&1
rm -f $D/.tudiag.raw
grep -E "^(FAULT|OVERRUN|OVERLAP|FREED-LIVE|FULL|BIND) " $OUT
echo "저장: $OUT"
