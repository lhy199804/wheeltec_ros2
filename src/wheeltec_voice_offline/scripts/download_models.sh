#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ROOT="$(cd "$ROOT/.." && pwd)"
MODELS="$ROOT/models"
DL="$MODELS/downloads"
BASE="https://gh-proxy.com/https://github.com/k2-fsa/sherpa-onnx/releases/download"

ASR_DIR="sherpa-onnx-streaming-zipformer-small-bilingual-zh-en-2023-02-16"
ASR_TAR="$ASR_DIR.tar.bz2"
TTS_DIR="vits-zh-hf-fanchen-C"
TTS_TAR="$TTS_DIR.tar.bz2"

mkdir -p "$DL"

asr_ready() {
  local d="$MODELS/$ASR_DIR"
  [ -f "$d/encoder-epoch-99-avg-1.int8.onnx" ] &&
    [ -f "$d/decoder-epoch-99-avg-1.int8.onnx" ] &&
    [ -f "$d/joiner-epoch-99-avg-1.int8.onnx" ] &&
    [ -f "$d/tokens.txt" ]
}

tts_ready() {
  local d="$MODELS/$TTS_DIR"
  [ -f "$d/vits-zh-hf-fanchen-C.onnx" ] && [ -f "$d/tokens.txt" ] && [ -f "$d/lexicon.txt" ]
}

fetch() {
  local url="$1" out="$2"
  echo "fetching $url"
  curl -L -C - --retry 50 --retry-all-errors --retry-delay 10 -o "$out" "$url"
}

if ! asr_ready; then
  fetch "$BASE/asr-models/$ASR_TAR" "$DL/$ASR_TAR"
  tar -xjf "$DL/$ASR_TAR" -C "$MODELS" --wildcards \
    "*/encoder-epoch-99-avg-1.int8.onnx" \
    "*/decoder-epoch-99-avg-1.int8.onnx" \
    "*/joiner-epoch-99-avg-1.int8.onnx" \
    "*/tokens.txt" \
    "*/test_wavs/*"
fi

if ! tts_ready; then
  fetch "$BASE/tts-models/$TTS_TAR" "$DL/$TTS_TAR"
  tar -xjf "$DL/$TTS_TAR" -C "$MODELS"
fi

echo "models ready:"
ls -1 "$MODELS/$ASR_DIR" "$MODELS/$TTS_DIR"
