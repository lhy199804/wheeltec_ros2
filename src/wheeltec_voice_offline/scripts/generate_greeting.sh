#!/usr/bin/env bash
set -euo pipefail

PKG="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WS="$(cd "$PKG/../.." && pwd)"
RAW="$PKG/assets/greeting.pcm"
TEXT="请问有什么指示。"

ZIP_DIR="$WS/models/sherpa-onnx-zipvoice-distill-int8-zh-en-emilia"
VOCODER="$WS/models/vocos_24khz.onnx"
REFERENCE="$PKG/assets/tts_reference.wav"
VITS_DIR="$WS/models/sherpa-onnx-vits-zh-ll"

if ! command -v ros2 >/dev/null 2>&1; then
  echo "source /opt/ros/humble/setup.bash and install/setup.bash first"
  exit 1
fi

mkdir -p "$(dirname "$RAW")"
WAV="$(mktemp --suffix=.wav)"
RAW_TMP="$(mktemp "${RAW}.XXXXXX")"
trap 'rm -f "$WAV" "$RAW_TMP"' EXIT

if [ -f "$ZIP_DIR/encoder.int8.onnx" ] && [ -f "$ZIP_DIR/decoder.int8.onnx" ] &&
   [ -f "$VOCODER" ] && [ -f "$REFERENCE" ]; then
  echo "generating greeting with ZipVoice cloned voice"
  ros2 run wheeltec_voice_offline tts_file_test \
    --model-dir "$ZIP_DIR" \
    --vocoder "$VOCODER" \
    --reference-wav "$REFERENCE" \
    --num-steps 4 \
    --num-threads 4 \
    --guidance-scale 2.0 \
    --target-rms 0.2 \
    --text "$TEXT" \
    --output "$WAV" \
    --raw "$RAW_TMP"
else
  echo "ZipVoice assets missing; falling back to VITS zh-ll (--sid 1)"
  # --sid 需与 config/offline_voice.yaml 的 tts_speaker_id 保持一致
  ros2 run wheeltec_voice_offline tts_file_test \
    --model-dir "$VITS_DIR" \
    --text "$TEXT" \
    --sid 1 \
    --output "$WAV" \
    --raw "$RAW_TMP"
fi

mv "$RAW_TMP" "$RAW"
chmod 644 "$RAW"
echo "wrote $RAW"
echo "资产安装在 share 目录，需重新 build/install 后生效"
