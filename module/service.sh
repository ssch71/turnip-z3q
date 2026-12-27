#!/system/bin/sh
MODDIR=${0%/*}
# 부팅이 끝나고 30초 버티면 성공으로 봄
while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 2; done
sleep 30
echo 0 > "$MODDIR/.boot_tries"
