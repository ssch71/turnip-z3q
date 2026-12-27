#!/system/bin/sh
SKIPUNZIP=0

SOC=$(getprop ro.board.platform)
if [ "$SOC" != "kona" ]; then
  ui_print "! SM8250(kona) 전용입니다. 현재: $SOC"
  abort "! 설치 중단"
fi

DEV="$(getprop ro.product.vendor.device) $(getprop ro.product.device) $(getprop ro.boot.em.model)"
ui_print "- Turnip 설치 중 (Adreno 650): $DEV"

# 탭 S7은 아직 UI Vulkan 검증 전이라 앱/게임만 Turnip, UI는 순정 GL
case "$DEV" in
  *gts7*|*SM-T87*|*SM-T97*)
    ui_print "- 탭 S7: UI는 skiagl로 시작"
    sed -i 's/^debug.hwui.renderer=.*/debug.hwui.renderer=skiagl/' "$MODPATH/system.prop"
    ;;
esac

set_perm_recursive "$MODPATH" 0 0 0755 0644
# vendor HAL 라이브러리는 앱 프로세스에서 로드되므로 컨텍스트 맞춰줌
for f in "$MODPATH"/system/vendor/lib*/hw/*.so; do
  set_perm "$f" 0 0 0644 u:object_r:same_process_hal_file:s0
done

ui_print "- 셰이더 캐시 정리는 첫 부팅 때 수행"
