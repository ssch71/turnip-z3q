#!/system/bin/sh
MODDIR=${0%/*}
# 기존 Adreno 블롭이 만든 파이프라인/셰이더 캐시가 남아있으면 크래시 날 수 있어서 1회 정리
if [ ! -f "$MODDIR/.cache_cleared" ]; then
  rm -rf /data/misc/gpu/* 2>/dev/null
  find /data/user_de -maxdepth 3 -type d -name "*shaders_cache*" -exec rm -rf {} + 2>/dev/null
  touch "$MODDIR/.cache_cleared"
fi
