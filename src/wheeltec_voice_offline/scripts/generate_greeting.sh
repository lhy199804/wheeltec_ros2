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
ros2 run wheeltec_voice_offline tts_file_test \
  --model-dir "$WS/models/vits-zh-hf-fanchen-C" \
  --text "请问有什么指示。" \
  --output /tmp/greeting.wav \
  --raw "$RAW"

echo "wrote $RAW"
