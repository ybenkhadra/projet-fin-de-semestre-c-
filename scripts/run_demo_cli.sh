#!/usr/bin/env bash
# Simple wrapper to run the compiled app in demo mode with auto-learn enabled
DIR=$(cd "$(dirname "$0")" && pwd)
BIN="$DIR/../bin/app"
if [ ! -x "$BIN" ]; then
  echo "Binary not found. Build first: make or use the provided tasks."
  exit 1
fi
TRANSLATION_API_MODE=demo AUTO_LEARN=1 "$BIN"
