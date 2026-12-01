#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ROOT="$(cd "$ROOT/.." && pwd)"
MODELS="$ROOT/models"
DL="$MODELS/downloads"
BASE="https://gh-proxy.com/https://github.com/k2-fsa/sherpa-onnx/releases/download"

ASR_DIR="sherpa-onnx-streaming-zipformer-zh-14M-2023-02-23"
ASR_TAR="$ASR_DIR.tar.bz2"
TTS_DIR="sherpa-onnx-vits-zh-ll"
TTS_TAR="$TTS_DIR.tar.bz2"
ZIP_DIR="sherpa-onnx-zipvoice-distill-int8-zh-en-emilia"
ZIP_TAR="$ZIP_DIR.tar.bz2"
VOCODER="vocos_24khz.onnx"
EN_LEXICON="lexicon-en-us.txt"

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
  [ -f "$d/model.onnx" ] && [ -f "$d/tokens.txt" ] && [ -f "$d/lexicon.txt" ]
}

zipvoice_ready() {
  local d="$MODELS/$ZIP_DIR"
  [ -f "$d/encoder.int8.onnx" ] &&
    [ -f "$d/decoder.int8.onnx" ] &&
    [ -f "$d/tokens.txt" ] &&
    [ -f "$d/lexicon.txt" ] &&
    [ -f "$MODELS/$VOCODER" ]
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

if ! zipvoice_ready; then
  if [ ! -f "$MODELS/$ZIP_DIR/encoder.int8.onnx" ] ||
     [ ! -f "$MODELS/$ZIP_DIR/decoder.int8.onnx" ]; then
    fetch "$BASE/tts-models/$ZIP_TAR" "$DL/$ZIP_TAR"
    tar -xjf "$DL/$ZIP_TAR" -C "$MODELS"
  fi
  if [ ! -f "$MODELS/$VOCODER" ]; then
    fetch "$BASE/vocoder-models/$VOCODER" "$DL/$VOCODER"
    mv "$DL/$VOCODER" "$MODELS/$VOCODER"
  fi
fi

if [ ! -f "$MODELS/$EN_LEXICON" ]; then
  fetch "$BASE/tts-models/$EN_LEXICON" "$DL/$EN_LEXICON"
  mv "$DL/$EN_LEXICON" "$MODELS/$EN_LEXICON"
fi

echo "models ready:"
ls -1 "$MODELS/$ASR_DIR" "$MODELS/$TTS_DIR" "$MODELS/$ZIP_DIR" "$MODELS/$VOCODER"
