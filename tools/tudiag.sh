#!/system/bin/sh
# Turnip 진단 수집 (ssch71). su -c "sh /sdcard/Download/tudiag.sh"
D=/sdcard/Download
OUT=$D/tudiag.txt
[ "$(id -u)" = 0 ] || { echo "루트로 실행하세요"; exit 1; }
RP=$(command -v resetprop || ls /data/adb/ksu/bin/resetprop /data/adb/magisk/resetprop 2>/dev/null | head -1)
[ -n "$RP" ] || { echo "resetprop 없음"; exit 1; }
logcat -G 16M
logcat -c
$RP vendor.mesa.tu.debug startup
setprop debug.hwui.renderer skiavk
OLD=$(pidof com.android.systemui)
killall com.android.systemui
sleep 8
PID=$(pidof com.android.systemui)
echo "SystemUI: $OLD -> $PID"
echo "이제 잠금 풀고 2분 동안 평소처럼 쓰세요. 상단바가 깨지는지 보세요."
sleep 120
{
  echo "pid=$PID now=$(pidof com.android.systemui) renderer=$(getprop debug.hwui.renderer)"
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
grep -E "^(OVERRUN|OVERLAP|FREED-LIVE|FULL|BIND) " $OUT
echo "저장: $OUT"
