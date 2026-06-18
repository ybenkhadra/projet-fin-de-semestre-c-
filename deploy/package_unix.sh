#!/bin/sh
set -e
if [ ! -f bin/app ]; then
  echo "Build not found. Run make first."
  exit 1
fi
mkdir -p release
ZIP=release/translation-unix.zip
rm -f "$ZIP"
zip -j "$ZIP" bin/*
echo "Packaged: $ZIP"
