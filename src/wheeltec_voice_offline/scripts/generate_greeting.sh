#!/usr/bin/env bash
set -euo pipefail

PKG="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WS="$(cd "$PKG/../.." && pwd)"
RAW="$PKG/assets/greeting.pcm"

if ! command -v ros2 >/dev/null 2>&1; then
  echo "source /opt/ros/humble/setup.bash first"
  exit 1
fi

mkdir -p "$(dirname "$RAW")"
WAV="$(mktemp --suffix=.wav)"
RAW_TMP="$(mktemp "${RAW}.XXXXXX")"
trap 'rm -f "$WAV" "$RAW_TMP"' EXIT
# --sid 需与 config/offline_voice.yaml 的 tts_speaker_id 保持一致
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/sherpa-onnx-vits-zh-ll" \
  --text "请问有什么指示。" \
  --sid 1 \
  --output "$WAV" \
  --raw "$RAW_TMP"

mv "$RAW_TMP" "$RAW"
chmod 644 "$RAW"
echo "wrote $RAW"
echo "资产安装在 share 目录，需重新 build/install 后生效"
