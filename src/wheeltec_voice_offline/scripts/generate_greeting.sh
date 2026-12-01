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
trap 'rm -f "$WAV"' EXIT
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/sherpa-onnx-vits-zh-ll" \
  --text "请问有什么指示。" \
  --sid 1 \
  --output "$WAV" \
  --raw "$RAW"

echo "wrote $RAW"
