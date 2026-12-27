#!/system/bin/sh
MODDIR=${0%/*}
# 부팅을 두 번 연속 못 끝냈으면 모듈을 스스로 끔 (부팅에 성공하면 service.sh가 0으로 되돌림)
N=$(cat "$MODDIR/.boot_tries" 2>/dev/null)
N=${N:-0}
if [ "$N" -ge 2 ]; then
  touch "$MODDIR/disable"
  echo 0 > "$MODDIR/.boot_tries"
  exit 0
fi
echo $((N + 1)) > "$MODDIR/.boot_tries"

# 기존 Adreno 블롭이 만든 파이프라인/셰이더 캐시가 남아있으면 크래시 날 수 있어서 1회 정리
if [ ! -f "$MODDIR/.cache_cleared" ]; then
  rm -rf /data/misc/gpu/* 2>/dev/null
  find /data/user_de -maxdepth 3 -type d -name "*shaders_cache*" -exec rm -rf {} + 2>/dev/null
  touch "$MODDIR/.cache_cleared"
fi
