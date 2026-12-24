#!/usr/bin/env bash
# 현재 커밋을 푸시하고, 빌드해서, 맞는 zip만 검사 후 설치 (ssch71)
# Termux의 $ 프롬프트에서: bash tools/update.sh
set -euo pipefail
cd "$(dirname "$0")/.."
B=$(git branch --show-current)
git push -u origin "$B"
SHA=$(git rev-parse HEAD)
Q="[.[] | select(.headSha==\"$SHA\" and .conclusion!=\"failure\" and .conclusion!=\"cancelled\")][0].databaseId // empty"
find_run() { gh run list -b "$B" -L 10 --json databaseId,headSha,conclusion -q "$Q"; }
ID=$(find_run)
if [ -z "$ID" ]; then
  gh workflow run build.yml --ref "$B" -f mesa_ref=main -f sdk=30
  for _ in $(seq 30); do sleep 3; ID=$(find_run); [ -n "$ID" ] && break; done
fi
[ -n "$ID" ] || { echo "빌드를 못 찾음"; exit 1; }
echo "빌드 $ID 기다리는 중..."
gh run watch "$ID" --exit-status >/dev/null || { echo "빌드 실패: gh run view $ID --log-failed"; exit 1; }
D=$HOME/tz; rm -rf "$D"; gh run download "$ID" -D "$D"
Z=$(find "$D" -name '*magisk*.zip' ! -name '*debugshim*' | head -1)
[ -n "$Z" ] || { echo "magisk zip 없음"; exit 1; }
echo "설치: $Z"
su -c "/data/adb/ksud module install '$Z'"
echo "끝. 재부팅하세요: su -c reboot"
