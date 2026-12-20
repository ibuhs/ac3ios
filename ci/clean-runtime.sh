#!/bin/bash
# Only operate on staged copies, never on the maintainer's original libraries.
set -euo pipefail
cd "$1"
strip -S xenios-gpu/ios/librexgpu-xenos-metal.dylib
for lib in rexglue-source/out/ios-arm64/*.dylib; do
  while IFS= read -r path; do
    install_name_tool -delete_rpath "$path" "$lib"
  done < <(otool -l "$lib" | awk '/cmd LC_RPATH/{getline; getline; sub(/^ *path /,""); sub(/ \(offset .*/,""); if ($0 ~ /^\//) print}')
done
