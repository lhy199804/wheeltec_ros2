#!/usr/bin/env bash
set -euo pipefail

VERSION="${SHERPA_ONNX_VERSION:-v2.0.3}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ROOT="$(cd "$ROOT/.." && pwd)"   # workspace root

case "$(uname -m)" in
  x86_64)          ARCH="linux-x64" ;;
  aarch64|arm64)   ARCH="linux-aarch64" ;;
  *) echo "unsupported architecture: $(uname -m)"; exit 1 ;;
esac

DEST="$ROOT/third_party/sherpa-onnx/$ARCH"
if [ -f "$DEST/include/sherpa-onnx/c-api/c-api.h" ] && [ -f "$DEST/lib/libsherpa-onnx-c-api.so" ]; then
  echo "sherpa-onnx already present: $DEST"
  exit 0
fi

NAME="sherpa-onnx-${VERSION}-${ARCH}-shared.tar.bz2"
URL="https://gh-proxy.com/https://github.com/k2-fsa/sherpa-onnx/releases/download/${VERSION}/${NAME}"
mkdir -p "$ROOT/third_party/downloads" "$DEST"
TAR="$ROOT/third_party/downloads/$NAME"

echo "downloading $URL"
curl -L -C - --retry 50 --retry-all-errors --retry-delay 5 -o "$TAR" "$URL"
tar -xjf "$TAR" -C "$DEST" --strip-components=1

# Some release tarballs ship bin/lib only; fetch the matching C API header if missing.
if [ ! -f "$DEST/include/sherpa-onnx/c-api/c-api.h" ]; then
  mkdir -p "$DEST/include/sherpa-onnx/c-api"
  curl -L --retry 20 --retry-all-errors -o "$DEST/include/sherpa-onnx/c-api/c-api.h" \
    "https://raw.githubusercontent.com/k2-fsa/sherpa-onnx/${VERSION}/sherpa-onnx/c-api/c-api.h"
fi
test -f "$DEST/include/sherpa-onnx/c-api/c-api.h"
echo "installed sherpa-onnx ${VERSION} into $DEST"
